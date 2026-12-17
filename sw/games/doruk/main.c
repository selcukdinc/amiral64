/* DORUK'UN YOLCULUGU: a side-scrolling platform game. Doruk, a blacksmith's apprentice, walks, jumps and swings his
 * hammer through four worlds to rescue Princess Lale from the Mould King. Levels are 14 metatiles (16x16) high and
 * any number wide; they are read from the cartridge column by column (the .dat after the game's extra data, see
 * tools/doruk_levels.py) and scrolled with lib/kamera.c. Physics in 1/16 pixel: tools/doruk_bot.py plays them in tests.
 * Loaded at $0400 (game_c_ek.cfg). */
#include "konsol.h"
#include "ses.h"
#include "kamera.h"
#include "durak.h"
#include "bigtext.h"
#include "kutu.h"
#include "rekor.h"
#include "fade.h"
#include "muzik.h"
#pragma static-locals (on)
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#pragma rodata-name (pop)

#define REG24L REG(0x8710)
#define CART_ADDR_M REG(0x8711)
#define CART_ADDR_H REG(0x8712)
#define CART_DATA   REG(0x8713)
#define CART_STATUS REG(0x8714)

/* ---------------------------------------------------------------- physics constants (1/16 pixel, frames) */
#define ACC 3
#define FRICTION 2
#define MAXRUN 24
#define JUMP_V (-56)
#define JUMP_CUT (-24)
#define GRAVITY 3
#define MAXFALL 48
#define COYOTE 4
#define JBUFFER 5
#define HERO_W 10
#define HERO_H 24
#define STOMP_V (-44)

#define ROWS 14
#define HUD_ROWS 2
#define PAL_EARTH 4
#define PAL_WOOD 5
#define PAL_LEAF 6
#define PAL_HAZ 7
#define PAL_HERO 8
#define PAL_MUSH 9
#define PAL_ITEM 10
#define PAL_BIG 11
#define PAL_SKY 12
#define PAL_HILL 13
#define PAL_HUD 14
#define PAL_LALE 15
static const unsigned pal_lale[8] = { 0, 0x211, 0xFC3, 0xFB8, 0xE5B, 0xB39, 0xFFF, 0x37C };
#define SCEN_ROWS 14             /* map rows 0-13: the HUD and the sky scenery (parallax band); the level's metarows 0-5 stay empty */

enum { ST_PLAY, ST_DEAD, ST_CLEAR };
enum { E_NONE, E_START, E_FLY, E_KUF, E_BELL, E_ZIP, E_SPK, E_CLD, E_SHD, E_HEART, E_FIRE = 12, E_BOSS, E_SPORE, E_DUST };
#define SLOT(x) (2 + (x) - S_kuf_walk0)       /* VRAM pattern slot of a resident sprite (slots 0-1: Doruk's streamed frames) */
#define MAXE 14
#define BOSS_SLOT 44              /* VRAM sprite pattern slots 44-47: the level's boss, loaded when the level opens */
#define BANNER_SLOT 48           /* 48-58: the level-end banner letters */

/* ---------------------------------------------------------------- level data from the cartridge */
#define DAT_BUF ((unsigned char *)0xD300)    /* shared unpack buffer ($D300-$DFFF = 3328 B; EKDATA ends ~$D080, largest block 3072 B) */
#define ek_load ((void (__fastcall__ *)(void *))0xFFF3)
static unsigned long dat_base;               /* where the .dat starts on the cartridge */
static const unsigned char *lvl_cols;        /* the unpacked level's column offset table inside DAT_BUF */
unsigned lvl_w;                              /* level width in metatiles */
static unsigned char lvl_nsp, lvl_tileset;
unsigned lvl_time;
static unsigned char spawn_x[64], spawn_y[64], spawn_k[64];
unsigned char colbuf[32 * ROWS];             /* the metatile columns around the camera: column c in slot c & 31 */
static unsigned col_id[32];

static void cart_seek(unsigned long a) {
    REG24L = (unsigned char)a; CART_ADDR_M = (unsigned char)(a >> 8); CART_ADDR_H = (unsigned char)(a >> 16);
}
static unsigned char cart_byte(void) {
    while (!(CART_STATUS & 1)) ;
    return CART_DATA;
}

static unsigned long cart_here(void) {
    return (unsigned long)REG24L | (unsigned long)CART_ADDR_M << 8 | (unsigned long)CART_ADDR_H << 16;
}

/* the .dat's header: 24 offsets of 3 bytes: 0-15 the levels, 16 the story pages, 17 the boss and Lale sprites, 18 the tile patterns,
 * 19 the resident sprites (the Kufcuk on), 20 the demo's pad record (raw), 21 Doruk's 14 sprites */
static unsigned long dat_block(unsigned char n) {
    unsigned long b;
    cart_seek(dat_base + 3 * (unsigned long)n);
    b = cart_byte(); b |= (unsigned long)cart_byte() << 8; b |= (unsigned long)cart_byte() << 16;
    return dat_base + b;
}
static void dat_unpack(unsigned char n) {
    cart_seek(dat_block(n));
    ek_load(DAT_BUF);
}

static void load_col(unsigned c) {
    unsigned char *d = colbuf + (c & 31) * ROWS;
    unsigned char n = 0, cnt, v;
    const unsigned char *q = lvl_cols + (c << 1);
    const unsigned char *p = DAT_BUF + (q[0] | ((unsigned)q[1] << 8));
    while (n < ROWS) {
        cnt = *p++; v = *p++;
        while (cnt--) d[n++] = v;
    }
    col_id[c & 31] = c;
}

static void ensure_col(unsigned c) {
    if (c < lvl_w && col_id[c & 31] != c) load_col(c);
}

static void level_open(unsigned char n) {
    unsigned char i;
    const unsigned char *p = DAT_BUF;
    dat_unpack(n);
    lvl_w = p[0] | ((unsigned)p[1] << 8);
    lvl_nsp = p[2];
    lvl_time = p[3] | ((unsigned)p[4] << 8);
    lvl_tileset = p[5];
    p += 6;
    for (i = 0; i < lvl_nsp && i < 64; ++i) { spawn_x[i] = *p++; spawn_y[i] = *p++; spawn_k[i] = *p++; }
    lvl_cols = DAT_BUF + 6 + 3 * (unsigned)lvl_nsp;
    for (i = 0; i < 32; ++i) col_id[i] = 0xFFFF;
}

static void cart_sprites(unsigned char first, unsigned char n, unsigned char slot) {       /* n 16x16 patterns (the bosses 0-15, Lale 16-17) into the sprite pattern slots */
    dat_unpack(17);
    k_vcopy(0x2000 + (unsigned)slot * 128, DAT_BUF + (unsigned)first * 128, (unsigned)n * 128);
}
static char sbuf[200];                    /* the story page being shown */
static void story_text(unsigned char n) {
    const unsigned char *p;
    unsigned off, i = 0;
    dat_unpack(16);
    p = DAT_BUF + 1 + ((unsigned)n << 1);
    off = p[0] | ((unsigned)p[1] << 8);
    p = DAT_BUF + off;
    while (i < 199 && (sbuf[i] = *p++)) ++i;
    sbuf[i] = 0;
}

/* ---------------------------------------------------------------- metatiles: id -> 4 tiles, palette, solid */
static const unsigned char mt_first[16] = { 0, T_m_ground_0, T_m_dirt_0, T_m_brick_0, T_m_qblock_0, T_m_plank_0, T_m_trunk_0, T_m_leaves_0,
                                            T_m_tuft_0, T_m_spikes_0, T_m_spring_0, T_m_stone_0, T_m_hard_0, T_m_chestopen_0, 0, 0 };
static const unsigned char mt_pal[16] = { 0, PAL_EARTH, PAL_EARTH, PAL_WOOD, PAL_EARTH, PAL_WOOD, PAL_WOOD, PAL_LEAF,
                                          PAL_LEAF, PAL_HAZ, PAL_WOOD, PAL_EARTH, PAL_EARTH, PAL_EARTH, 0, 0 };
static const unsigned char mt_solid[16] = { 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0 };

/* the scenery: a periodic 64 column pattern in map rows 2-13 (the parallax band scrolls it at a quarter speed): a sky of four
 * colour bands, far hills, and the Rotten Tower on the horizon */
static const unsigned char hill_h[64] = {
    14, 16, 19, 22, 25, 27, 29, 30, 30, 29, 27, 25, 22, 19, 16, 14, 12, 11, 11, 12, 14, 17, 20, 23, 26, 28, 29, 29, 28, 26, 23, 20,
    17, 14, 12, 11, 11, 12, 14, 16, 18, 20, 22, 23, 24, 24, 23, 21, 19, 17, 15, 13, 12, 12, 13, 15, 18, 21, 24, 26, 27, 26, 23, 19 };
extern unsigned char world;
static unsigned char scen[64 * 12];       /* the scenery tiles of map rows 2-13 for each of the 64 columns (made once) */
static void scenery_col(unsigned char c, unsigned char *tl, unsigned char *at) {
    unsigned char r, h = hill_h[c & 63], top, k;
    for (r = HUD_ROWS; r < SCEN_ROWS; ++r) { tl[r] = T_sky0 + (r - HUD_ROWS) / 3; at[r] = PAL_SKY; }
    top = 13 - ((h - 1) >> 3);
    k = 7 - ((h - 1) & 7);
    for (r = 11; r < SCEN_ROWS; ++r) {
        if (r > top) { tl[r] = T_hf; at[r] = PAL_HILL; }
        else if (r == top) { tl[r] = T_hs0 + k; at[r] = PAL_HILL; }
    }
    if (world == 2) {                                           /* the cave: stalactites hang from the ceiling (hill tiles, flipped) */
        k = (unsigned char)((c * 2 + (c >> 3) * 5) & 15);
        h = 4 + (k < 8 ? k : 15 - k) * 3;
        for (r = HUD_ROWS; r < HUD_ROWS + ((h - 1) >> 3); ++r) { tl[r] = T_hf; at[r] = PAL_HILL; }
        tl[r] = T_hs0 + 7 - ((h - 1) & 7); at[r] = PAL_HILL | ATTR_FLIPY;
    } else if ((world == 1 && ((c & 63) == 44 || (c & 63) == 45)) || (world == 4 && ((c & 31) == 12 || (c & 31) == 13)))
        for (r = 8; r < SCEN_ROWS; ++r) { tl[r] = T_tw0_0 + (r - 8) * 2 + (c & 1); at[r] = PAL_HILL; }
}

static unsigned char scen_world;
static void scenery_init(void) {
    unsigned char c, r, tl[30], at[30];
    scen_world = world;
    for (c = 0; c < 64; ++c) {
        scenery_col(c, tl, at);
        for (r = HUD_ROWS; r < SCEN_ROWS; ++r) scen[c * 12 + r - HUD_ROWS] = tl[r];
    }
}

static void fill(unsigned col, unsigned char *tl, unsigned char *at) {
    unsigned char r, id, sub = (unsigned char)(col & 1);
    unsigned mc = col >> 1;
    const unsigned char *d = colbuf + (mc & 31) * ROWS;
    ensure_col(mc);
    {
        const unsigned char *sc = scen + ((col & 63) * 12);
        for (r = HUD_ROWS; r < SCEN_ROWS; ++r) { id = *sc++; tl[r] = id; at[r] = id <= T_sky3 ? PAL_SKY : PAL_HILL; }
    }
    for (r = SCEN_ROWS; r < 30; ++r) {
        id = mc < lvl_w ? d[(r - HUD_ROWS) >> 1] : 0;
        if (id) { tl[r] = mt_first[id] + (((r & 1) << 1) | sub); at[r] = mt_pal[id]; }
        else { tl[r] = T_hf; at[r] = PAL_HILL; }             /* the distant land behind the level */
    }
}

static unsigned char solid_px(int px, int py) {
    unsigned char row;
    if (px < 0 || (unsigned)(px >> 4) >= lvl_w) return 1;
    if (py < 0) return 0;
    row = (unsigned char)(py >> 4);
    if (row >= ROWS) return 0;
    return mt_solid[colbuf[((px >> 4) & 31) * ROWS + row]];
}

static unsigned char cell_px(int px, int py) {
    unsigned char row;
    if (px < 0 || (unsigned)(px >> 4) >= lvl_w || py < 0) return 0;
    row = (unsigned char)(py >> 4);
    return row < ROWS ? colbuf[((px >> 4) & 31) * ROWS + row] : 0;
}

/* ---------------------------------------------------------------- the hero */
unsigned hx16, hy16;                      /* top-left of the hit box, 1/16 pixel */
signed char hvx, hvy;
unsigned char face;                       /* 0 right, 1 left */
unsigned char on_ground, coyote, jbuf, hurt_t, chain, hp = 2, lives = 3;
unsigned char state;
unsigned char hammer_t;                   /* frames of the swing left */
unsigned cp_x, cp_y;                      /* the last campfire (pixels; 0 = none) */
unsigned score, flies;
static void set_meta(unsigned mc, unsigned char row, unsigned char id);
static void spawn_entity(unsigned char k, unsigned px, unsigned py);
unsigned char boss_alive;                 /* bosses still standing: the bell does not ring while one is */
static unsigned boss_cx[14];              /* a boss's patrol centre (1/16 px) */
static unsigned char bt[14];              /* a boss's behaviour clock */
unsigned char boss_hp;                    /* the standing boss's hits left (the HUD hearts) */
static unsigned arena_l, arena_r;         /* the boss arena (pixels): the hero cannot get past the right end, and once in, not out of the left */
static unsigned char arena_lock;
static unsigned char anim_n;
unsigned char world = 1, stage = 1;                /* (the tests patch these initial values to start elsewhere) */
unsigned long start_x16, start_y16;

#define HX() ((int)(hx16 >> 4))
#define HY() ((int)(hy16 >> 4))

static void hero_place(unsigned px, unsigned py) { hx16 = px << 4; hy16 = py << 4; hvx = hvy = 0; coyote = jbuf = 0; chain = 0; }

static unsigned char box_solid_x(int x, int y0, int y1) {      /* is the column x solid anywhere between y0 and y1 */
    int y;
    for (y = y0; y < y1; y += 8) if (solid_px(x, y)) return 1;
    return solid_px(x, y1 - 1);
}
static unsigned char box_solid_y(int y, int x0, int x1) {
    int x;
    for (x = x0; x < x1; x += 8) if (solid_px(x, y)) return 1;
    return solid_px(x1 - 1, y);
}

static void hero_move(void) {
    int nx, ny;
    /* horizontal */
    hx16 += hvx;
    nx = HX();
    if (hvx > 0 && box_solid_x(nx + HERO_W - 1, HY(), HY() + HERO_H)) {
        nx = ((nx + HERO_W - 1) & ~15) - HERO_W; hx16 = (unsigned)nx << 4; hvx = 0;
    } else if (hvx < 0 && box_solid_x(nx, HY(), HY() + HERO_H)) {
        nx = (nx & ~15) + 16; hx16 = (unsigned)nx << 4; hvx = 0;
    }
    /* vertical */
    hy16 += hvy;
    ny = HY();
    on_ground = 0;
    if (hvy > 0 && box_solid_y(ny + HERO_H - 1, HX(), HX() + HERO_W)) {
        ny = ((ny + HERO_H - 1) & ~15) - HERO_H; hy16 = (unsigned)ny << 4; hvy = 0; on_ground = 1;
    } else if (hvy < 0 && ny >= 0 && box_solid_y(ny, HX(), HX() + HERO_W)) {
        if (cell_px(HX() + HERO_W / 2, ny) == 4) {                          /* a ? block: the item pops out */
            set_meta((unsigned)((HX() + HERO_W / 2) >> 4), (unsigned char)(ny >> 4), 13);
            spawn_entity(E_FLY, (unsigned)(((HX() + HERO_W / 2) >> 4) * 16), (unsigned)((ny >> 4) * 16 - 16)); ses_efekt(sfx_sandik);
        }
        ny = (ny & ~15) + 16; hy16 = (unsigned)ny << 4; hvy = 0;
    } else if (hvy >= 0 && box_solid_y(HY() + HERO_H, HX(), HX() + HERO_W)) { hy16 -= hvy; on_ground = 1; hvy = 0; }        /* standing on it */
}

static const unsigned char *song_now;
static void play_song(const unsigned char *s) {            /* start a song unless it is the one playing; 0 = silence */
    if (s == song_now) return;
    song_now = s;
    if (s) ses_muzik(s); else ses_dur();
}
static void level_music(void) {
    play_song(world == 1 ? mus_orman : world == 2 ? mus_magara : world == 3 ? mus_bulut : mus_kule);
}

static void arena_step(void) {
    unsigned x = (unsigned)HX();
    if (!boss_alive) return;
    if (x > arena_r) { hx16 = arena_r << 4; hvx = 0; }
    if (arena_lock) { if (x < arena_l) { hx16 = arena_l << 4; hvx = 0; } }
    else if (x > arena_l + 24) { arena_lock = 1; play_song(mus_boss); }
}

static void hero_control(void) {
    unsigned char p = pad[0] | pad[1];
    unsigned char pn = pad_new[0] | pad_new[1];
    if (p & BTN_RIGHT) { if (hvx < MAXRUN) hvx += ACC; face = 0; }
    else if (p & BTN_LEFT) { if (hvx > -MAXRUN) hvx -= ACC; face = 1; }
    else if (hvx > 0) hvx = hvx > FRICTION ? hvx - FRICTION : 0;
    else if (hvx < 0) hvx = hvx < -FRICTION ? hvx + FRICTION : 0;
    if ((pn & BTN_B) && !hammer_t) { hammer_t = 14; ses_efekt(sfx_cekic); }
    if (pn & BTN_A) jbuf = JBUFFER; else if (jbuf) --jbuf;
    if (on_ground) coyote = COYOTE; else if (coyote) --coyote;
    if (jbuf && coyote) { hvy = JUMP_V; jbuf = coyote = 0; ses_efekt(sfx_ziplama); }
    if (!(p & BTN_A) && hvy < JUMP_CUT) hvy = JUMP_CUT;
    if (hvy < MAXFALL) hvy += GRAVITY;
    if (on_ground) chain = 0;
}

/* ---------------------------------------------------------------- entities */
unsigned char e_type[MAXE], e_state[MAXE], e_timer[MAXE];
unsigned e_x16[MAXE], e_y16[MAXE];
signed char e_vx[MAXE], e_vy[MAXE];
static unsigned char next_spawn;

static void spawn_entity(unsigned char k, unsigned px, unsigned py) {
    unsigned char i;
    for (i = 0; i < MAXE; ++i) if (!e_type[i]) {
        e_type[i] = k; e_state[i] = 0; e_timer[i] = 0; e_x16[i] = px << 4; e_y16[i] = py << 4; e_vy[i] = 0;
        e_vx[i] = (k == E_KUF || k == E_SPK || k == E_SHD) ? -8 : k == E_CLD ? -6 : 0;
        if (k == E_DUST) e_timer[i] = 16;
        if (k == E_ZIP) e_timer[i] = 30;
        if (k == E_BOSS) { e_state[i] = world == 4 ? 5 : 3; e_timer[i] = 0; e_vx[i] = 10; boss_cx[i] = px << 4; ++boss_alive; boss_hp = e_state[i]; arena_l = px - 150; arena_r = px + 140; bt[i] = 0; }
        if (k == E_SPORE) e_vy[i] = 20;
        return;
    }
}

static void spawns_step(void) {
    unsigned limit = (kam_x + 320 + 48) >> 4;
    while (next_spawn < lvl_nsp && spawn_x[next_spawn] <= limit) {
        if (spawn_k[next_spawn] == E_START) {
            if (!start_x16) { start_x16 = (unsigned long)spawn_x[next_spawn] * 16 + 3; start_y16 = (unsigned long)spawn_y[next_spawn] * 16 - 8;       /* he stands on the ground below the start mark */ }
        } else spawn_entity(spawn_k[next_spawn], (unsigned)spawn_x[next_spawn] * 16, (unsigned)spawn_y[next_spawn] * 16 - (spawn_k[next_spawn] == E_BOSS ? 16 : 0));
        ++next_spawn;
    }
}


/* change one metatile: the map cells are redrawn on the spot (4 tiles) */
static void set_meta(unsigned mc, unsigned char row, unsigned char id) {
    unsigned char sx, sy;
    colbuf[(mc & 31) * ROWS + row] = id;
    for (sy = 0; sy < 2; ++sy)
        for (sx = 0; sx < 2; ++sx)
            k_tile((unsigned char)((mc * 2 + sx) & 63), HUD_ROWS + row * 2 + sy, id ? mt_first[id] + sy * 2 + sx : T_hf, id ? mt_pal[id] : PAL_HILL);
}

static void kill_entity(unsigned char i, unsigned pts) {
    score += pts;
    if (e_type[i] == E_SHD && e_state[i] == 0) { e_state[i] = 1; e_vx[i] = 0; return; }        /* into its shell */
    spawn_entity(E_DUST, e_x16[i] >> 4, e_y16[i] >> 4);
    e_type[i] = 0;
}

static unsigned char hurting(unsigned char t) { return t == E_KUF || t == E_ZIP || t == E_SPK || t == E_CLD || t == E_SHD; }

static void boss_damage(unsigned char i) {
    if (e_timer[i]) return;                                  /* just hit: a moment of grace */
    ses_efekt(sfx_bosvurus);
    boss_hp = --e_state[i];
    if (boss_hp) { e_timer[i] = 40; e_vx[i] = -e_vx[i]; return; }
    spawn_entity(E_DUST, e_x16[i] >> 4, e_y16[i] >> 4); spawn_entity(E_DUST, (e_x16[i] >> 4) + 16, (e_y16[i] >> 4) + 10);
    score += 1000; --boss_alive; e_type[i] = 0; ses_efekt(sfx_cankani); level_music();
}

static void entities_step(void) {
    unsigned char i, j;
    int ex, ey, fx;
    for (i = 0; i < MAXE; ++i) {
        if (!e_type[i]) continue;
        ex = (int)(e_x16[i] >> 4); ey = (int)(e_y16[i] >> 4);
        if ((ex + 64 < (int)kam_x && e_type[i] != E_BOSS) || ey > 14 * 16 + 40) { if (e_type[i] == E_BOSS) --boss_alive; e_type[i] = 0; continue; }          /* behind the camera, or fell out */
        switch (e_type[i]) {
        case E_DUST:
            if (!--e_timer[i]) e_type[i] = 0;
            break;
        case E_KUF: case E_SPK: case E_SHD:
            if (e_type[i] == E_KUF && e_state[i] == 1) { if (!--e_timer[i]) e_type[i] = 0; break; }       /* squashed */
            if (e_type[i] == E_SHD && e_state[i] == 1) break;                                              /* a shell lies still */
            e_x16[i] += e_vx[i];
            ex = (int)(e_x16[i] >> 4);
            fx = e_vx[i] < 0 ? ex + 1 : ex + 14;
            if (e_state[i] == 2) {                                         /* a kicked shell: bounces off walls, hits the others */
                if (solid_px(fx, ey + 8)) { e_vx[i] = -e_vx[i]; e_x16[i] += e_vx[i] * 2; }
                for (j = 0; j < MAXE; ++j)
                    if (j != i && hurting(e_type[j]) && !(e_type[j] == E_SHD && e_state[j])) {
                        int ox = (int)(e_x16[j] >> 4), oy = (int)(e_y16[j] >> 4);
                        if (ex + 14 > ox && ex + 2 < ox + 14 && ey + 14 > oy && ey < oy + 14) kill_entity(j, 200);
                    }
            } else if (solid_px(fx, ey + 8) || !solid_px(fx, ey + 16)) { e_vx[i] = -e_vx[i]; e_x16[i] += e_vx[i] * 2; }
            break;
        case E_BOSS:
            ++bt[i]; if (e_timer[i]) --e_timer[i];
            if (world == 2) {                                          /* the stalactite bat swoops across the arena */
                e_x16[i] += e_vx[i];
                e_y16[i] = (unsigned)(96 + ((bt[i] & 127) < 64 ? (bt[i] & 127) : 127 - (bt[i] & 127))) << 4;
            } else if (world == 3) {                                   /* the storm spore hovers and rains spores */
                e_x16[i] += e_vx[i]; e_y16[i] = (unsigned)(120 + (((bt[i] >> 1) & 63) < 32 ? ((bt[i] >> 1) & 63) : 63 - ((bt[i] >> 1) & 63))) << 4;
                if (!(bt[i] & 63)) spawn_entity(E_SPORE, (unsigned)ex + 8, (unsigned)ey + 24);
            } else {                                                   /* the big mould (and the Mould King) walks and hops */
                e_x16[i] += e_vx[i];
                e_vy[i] += 3; if (e_vy[i] > 40) e_vy[i] = 40;
                e_y16[i] += e_vy[i]; ey = (int)(e_y16[i] >> 4);
                if (e_vy[i] > 0 && solid_px(ex + 16, ey + 32)) { e_y16[i] = ((unsigned)((ey + 32) & ~15) - 32) << 4; e_vy[i] = 0; if (!(bt[i] & 63)) e_vy[i] = -44; }
                if (world == 4 && !(bt[i] & 127)) spawn_entity(E_KUF, (unsigned)ex + 8, (unsigned)ey + 16);
            }
            if (e_x16[i] > boss_cx[i] + 1600) e_vx[i] = -10; else if (e_x16[i] + 1600 < boss_cx[i]) e_vx[i] = 10;
            break;
        case E_SPORE:
            e_y16[i] += e_vy[i]; if (solid_px(ex + 8, (int)(e_y16[i] >> 4) + 8)) e_type[i] = 0;
            break;
        case E_ZIP:                                                         /* hops: gravity, a hop every 50 frames */
            if (e_state[i] == 1) { if (!--e_timer[i]) e_type[i] = 0; break; }
            e_vy[i] += 3; if (e_vy[i] > 40) e_vy[i] = 40;
            e_y16[i] += e_vy[i]; ey = (int)(e_y16[i] >> 4);
            if (e_vy[i] > 0 && solid_px(ex + 8, ey + 16)) { e_y16[i] = (unsigned)((ey + 16) & ~15) * 16 - 256; e_vy[i] = 0; e_vx[i] = 0; if (!e_timer[i]) { e_vy[i] = -44; e_vx[i] = HX() < ex ? -6 : 6; e_timer[i] = 50; } }
            if (e_timer[i] && e_vy[i] == 0) --e_timer[i];
            e_x16[i] += e_vx[i];
            break;
        case E_CLD:                                                         /* floats left on a wave */
            e_x16[i] += e_vx[i];
            e_y16[i] += (((anim_n >> 3) & 7) < 4) ? 2 : -2;
            break;
        }
    }
}

static void hurt(void) {
    if (hurt_t) return;
    if (hp > 1) { --hp; hurt_t = 90; hvy = -40; k_sfx(SFX_BOOM); }
    else { state = ST_DEAD; anim_n = 0; hvy = -48; hvx = 0; play_song(0); ses_efekt(sfx_olum); }
}

static void hammer_step(void) {
    int bx0, bx1, by0 = HY() + 2, by1 = HY() + HERO_H - 2, x, y, ex, ey;
    unsigned char i, id;
    if (!hammer_t) return;
    --hammer_t;
    if (hammer_t > 8) return;                                              /* the swing connects in its last frames */
    bx0 = face ? HX() - 16 : HX() + HERO_W;
    bx1 = face ? HX() : HX() + HERO_W + 16;
    for (i = 0; i < MAXE; ++i) {
        if (!hurting(e_type[i])) continue;
        ex = (int)(e_x16[i] >> 4); ey = (int)(e_y16[i] >> 4);
        if (ex + 14 > bx0 && ex + 2 < bx1 && ey + 14 > by0 && ey < by1) { kill_entity(i, 200); k_sfx(SFX_BOOM); }
    }
    for (i = 0; i < MAXE; ++i) {
        if (e_type[i] != E_BOSS) continue;
        ex = (int)(e_x16[i] >> 4); ey = (int)(e_y16[i] >> 4);
        if (ex + 30 > bx0 && ex + 2 < bx1 && ey + 30 > by0 && ey < by1) boss_damage(i);
    }
    for (x = bx0; x < bx1; x += 8)
        for (y = by0; y < by1; y += 8) {
            id = cell_px(x, y);
            if (id == 3 || id == 11) { set_meta((unsigned)(x >> 4), (unsigned char)(y >> 4), 0); score += 20; k_sfx(SFX_BOOM); }
            else if (id == 4) {
                set_meta((unsigned)(x >> 4), (unsigned char)(y >> 4), 13);
                spawn_entity(E_FLY, (unsigned)((x >> 4) * 16), (unsigned)((y >> 4) * 16 - 16)); spawn_entity(E_FLY, (unsigned)((x >> 4) * 16 + 10), (unsigned)((y >> 4) * 16 - 24));
                ses_efekt(sfx_sandik);
            }
        }
}

static void hero_vs_entities(void) {
    unsigned char i;
    int ex, ey, hx = HX(), hy = HY();
    for (i = 0; i < MAXE; ++i) {
        if (!e_type[i]) continue;
        ex = (int)(e_x16[i] >> 4); ey = (int)(e_y16[i] >> 4);
        if (e_type[i] == E_FLY) {
            if (hx + HERO_W > ex + 3 && hx < ex + 13 && hy + HERO_H > ey + 3 && hy < ey + 13) {
                e_type[i] = 0; ++flies; score += 10; ses_efekt(sfx_atesbocegi);
                if (flies >= 100) { flies -= 100; if (lives < 9) ++lives; ses_efekt(sfx_can); }
            }
        } else if (e_type[i] == E_BOSS) {
            if (hx + HERO_W > ex + 4 && hx < ex + 28 && hy + HERO_H > ey + 4 && hy < ey + 30) {
                if (hvy > 0 && hy + HERO_H <= ey + 16 && world != 2 && world != 3) { boss_damage(i); hvy = STOMP_V; }
                else hurt();
            }
        } else if (e_type[i] == E_SPORE) {
            if (hx + HERO_W > ex + 4 && hx < ex + 12 && hy + HERO_H > ey + 4 && hy < ey + 12) { e_type[i] = 0; hurt(); }
        } else if (e_type[i] == E_BELL) {
            if (!boss_alive && hx + HERO_W > ex && hx < ex + 16 && hy + HERO_H > ey && hy < ey + 32) { state = ST_CLEAR; anim_n = 0; play_song(0); ses_efekt(sfx_cankani); }
        } else if (e_type[i] == E_HEART) {
            if (hx + HERO_W > ex + 2 && hx < ex + 14 && hy + HERO_H > ey + 2 && hy < ey + 14) { e_type[i] = 0; hp = 2; score += 50; ses_efekt(sfx_can); }
        } else if (e_type[i] == E_FIRE) {
            if (hx + HERO_W > ex && hx < ex + 16 && hy + HERO_H > ey && hy < ey + 16 && !e_state[i]) { e_state[i] = 1; cp_x = (unsigned)ex + 3; cp_y = (unsigned)ey - 8; k_sfx(SFX_PICKUP); }
        } else if (hurting(e_type[i]) && !(e_type[i] == E_KUF && e_state[i] == 1)) {
            if (hx + HERO_W > ex + 2 && hx < ex + 14 && hy + HERO_H > ey + 4 && hy < ey + 16) {
                if (e_type[i] == E_SHD && e_state[i] == 1) {                       /* kick the shell */
                    e_state[i] = 2; e_vx[i] = hx + 5 < ex + 8 ? 40 : -40; e_x16[i] += e_vx[i] * 2; k_sfx(SFX_BLIP);
                } else if (e_type[i] == E_SPK) hurt();                           /* thorns: no stomping */
                else if (hvy > 0 && hy + HERO_H <= ey + 12) {
                    if (e_type[i] == E_SHD && e_state[i] == 2) { e_state[i] = 1; e_vx[i] = 0; }
                    else kill_entity(i, 100 << (chain < 4 ? chain : 3));
                    spawn_entity(E_DUST, (unsigned)ex, (unsigned)ey);
                    hvy = (pad[0] | pad[1]) & BTN_A ? -56 : STOMP_V;
                    ++chain; ses_perde(chain < 8 ? chain : 7); ses_efekt(sfx_ezme); ses_perde(0);
                } else hurt();
            }
        }
    }
}

/* ---------------------------------------------------------------- drawing */
static const char banner_word[] = "BOLUM TAMAM";
unsigned char banner_on;                  /* the level-end banner is up (sprite letters) */
#define HERO_FRAMES 7
static unsigned char hero_frame(void) {
    if (hammer_t) return 6;
    if (!on_ground) return hvy < 0 ? 4 : 5;
    if (hvx == 0) return 0;
    return 1 + ((anim_n >> 2) % 3);
}
#define HERO_SLOT 26                /* VRAM sprite pattern slots 26-39: Doruk's seven frames, top and bottom of each (resident: no streaming) */

static void draw(void) {
    unsigned char i, n = 2, f = hero_frame(), at;
    signed char sw;
    int sx = HX() - 3 - (int)kam_x, sy = HY() - 6 + HUD_ROWS * 8;     /* the HUD rows push the world down */
    if (hurt_t && (hurt_t & 4) && state == ST_PLAY) { k_sprite(0, -32, 0, 0, 0); k_sprite(1, -32, 0, 0, 0); }
    else {
        at = PAL_HERO | (face ? ATTR_FLIPX : 0);
        k_sprite(0, sx, sy, HERO_SLOT + 2 * f, at);
        k_sprite(1, sx, sy + 16, HERO_SLOT + 2 * f + 1, at);
    }
    for (i = 0; i < MAXE; ++i) {
        int ex = (int)(e_x16[i] >> 4) - (int)kam_x, ey = (int)(e_y16[i] >> 4) + HUD_ROWS * 8;
        if (!e_type[i]) continue;
        if (ex < -16 || ex > 320) continue;
        if (e_type[i] == E_KUF) {
            k_sprite(n++, ex, ey, SLOT(S_kuf_walk0) + (e_state[i] ? 2 : ((anim_n >> 3) & 1)), PAL_MUSH | (e_vx[i] > 0 ? ATTR_FLIPX : 0));
        } else if (e_type[i] == E_ZIP) {
            k_sprite(n++, ex, ey, SLOT(S_zip_a) + (e_vy[i] ? 1 : 0), PAL_MUSH);
        } else if (e_type[i] == E_SPK) {
            k_sprite(n++, ex, ey, SLOT(S_spk_walk0) + ((anim_n >> 3) & 1), PAL_MUSH | (e_vx[i] > 0 ? ATTR_FLIPX : 0));
        } else if (e_type[i] == E_CLD) {
            k_sprite(n++, ex, ey, SLOT(S_cloud_en0) + ((anim_n >> 3) & 1), PAL_MUSH);
        } else if (e_type[i] == E_SHD) {
            k_sprite(n++, ex, ey, e_state[i] ? SLOT(S_shell) : SLOT(S_shd_walk0) + ((anim_n >> 3) & 1), PAL_MUSH | (e_vx[i] > 0 ? ATTR_FLIPX : 0));
        } else if (e_type[i] == E_BOSS) {
            if (e_timer[i] & 4) continue;                                       /* flashes when hit */
            k_sprite(n++, ex, ey, BOSS_SLOT, PAL_MUSH); k_sprite(n++, ex + 16, ey, BOSS_SLOT + 1, PAL_MUSH);
            k_sprite(n++, ex, ey + 16, BOSS_SLOT + 2, PAL_MUSH); k_sprite(n++, ex + 16, ey + 16, BOSS_SLOT + 3, PAL_MUSH);
        } else if (e_type[i] == E_SPORE) {
            k_sprite(n++, ex, ey, SLOT(S_dust1), PAL_MUSH);
        } else if (e_type[i] == E_HEART) {
            k_sprite(n++, ex, ey + ((anim_n >> 3) & 1) * 2 - 1, SLOT(S_heartitem), PAL_ITEM);
        } else if (e_type[i] == E_FIRE) {
            k_sprite(n++, ex, ey, SLOT(S_fire0) + (e_state[i] ? ((anim_n >> 2) & 1) : 0), PAL_ITEM);
        } else if (e_type[i] == E_FLY) {
            k_sprite(n++, ex, ey + ((anim_n >> 3) & 1) * 2 - 1, SLOT(S_fly0) + ((anim_n >> 2) & 1), PAL_ITEM);
        } else if (e_type[i] == E_BELL) {
            sw = state == ST_CLEAR ? (((anim_n >> 3) & 1) ? 1 : -1) : 0;                  /* the bell swings once he rings it */
            k_sprite(n++, ex + sw, ey, SLOT(S_bell_t), PAL_ITEM | (sw > 0 ? ATTR_FLIPX : 0)); k_sprite(n++, ex + sw, ey + 16, SLOT(S_bell_b), PAL_ITEM | (sw > 0 ? ATTR_FLIPX : 0));
        } else if (e_type[i] == E_DUST) {
            k_sprite(n++, ex, ey - (int)(16 - e_timer[i]) / 3, SLOT(S_dust0) + ((e_timer[i] >> 2) & 1), PAL_MUSH);
        }
        if (n > 40) break;
    }
    k_hide_sprites(n);
    if (banner_on)
        for (i = 0; banner_word[i]; ++i)
            if (banner_word[i] != ' ') k_sprite(40 + i, 72 + i * 16, 88, BANNER_SLOT + i, PAL_BIG);
    if (world != 2) for (i = 0; i < 3; ++i)                           /* slow clouds in the sky (not in the cave) */
        k_sprite(60 + i, (int)((unsigned)(i * 130 + 300 - (kam_x >> 3) - (anim_n >> 2)) % 360) - 24, 24 + i * 14, SLOT(S_cloud0) + (i & 1), PAL_HILL);
}

#pragma code-name (push, "EKDATA")        /* (the HUD, the banner and the palettes run from the extra data too: RAM, same speed) */
#pragma rodata-name (push, "EKDATA")
static unsigned char hud_hp = 255, hud_fl = 255, hud_bh = 255;
static unsigned hud_sc = 65535, hud_t = 65535;
/* "BOLUM TAMAM" in big letters: bigtext makes the glyph tiles off screen (map columns 42-63, row 0), which are copied into
 * sprite patterns 20.. so the letters stand in the middle of the screen whatever the scroll, with no box round them */
static void make_banner(void) {
    unsigned char i, r, j, t0, b[8];
    unsigned tl;
    big_palette(8);
    big_text(42, 0, banner_word);
    for (i = 0; banner_word[i]; ++i) {
        if (banner_word[i] == ' ') continue;
        k_vaddr(0x4000 + ((unsigned)(42 + 2 * i) << 1));
        t0 = PPU_VDATA;
        for (r = 0; r < 16; ++r) {
            tl = (unsigned)(t0 + (r >> 3) * 2) * 32 + (r & 7) * 4;
            k_vaddr(tl);
            for (j = 0; j < 4; ++j) b[j] = PPU_VDATA;
            k_vaddr(tl + 32);
            for (j = 4; j < 8; ++j) b[j] = PPU_VDATA;
            k_vaddr(0x2000 + (unsigned)(BANNER_SLOT + i) * 128 + r * 8);
            for (j = 0; j < 8; ++j) PPU_VDATA = b[j];
        }
    }
    banner_on = 1;
}

static void hud(unsigned char force) {          /* row 1 (one row in from the top edge), navy text on the sky */
    if (force) { hud_hp = 255; hud_sc = 65535; hud_t = 65535; hud_fl = 255;
        k_tile(6, 1, T_flyicon, PAL_ITEM); k_print(7, 1, "X", PAL_HUD); k_print(12, 1, "PUAN", PAL_HUD); k_print(23, 1, "SURE", PAL_HUD);
        k_print(33, 1, "D", PAL_HUD); k_print_num(34, 1, world, 1, PAL_HUD); k_print(35, 1, "-", PAL_HUD); k_print_num(36, 1, stage, 1, PAL_HUD); }
    {
        unsigned char bh = boss_alive ? boss_hp : 0, k;
        if (force) hud_bh = 255;
        if (bh != hud_bh) {
            hud_bh = bh;
            if (bh) { k_print(33, 1, "     ", PAL_HUD); for (k = 0; k < bh; ++k) k_tile(33 + k, 1, T_heart, PAL_HUD); }
            else { k_print(33, 1, "     ", PAL_HUD); k_print(33, 1, "D", PAL_HUD); k_print_num(34, 1, world, 1, PAL_HUD); k_print(35, 1, "-", PAL_HUD); k_print_num(36, 1, stage, 1, PAL_HUD); }
        }
    }
    if (hp != hud_hp) { hud_hp = hp; k_tile(1, 1, hp > 0 ? T_heart : 0, PAL_HUD); k_tile(3, 1, hp > 1 ? T_heart : 0, PAL_HUD); }
    if (flies != hud_fl) { hud_fl = (unsigned char)flies; k_print_num(8, 1, flies, 2, PAL_HUD); }
    if (score != hud_sc) { hud_sc = score; k_print_num(17, 1, score, 5, PAL_HUD); }
    if (lvl_time != hud_t) { hud_t = lvl_time; k_print_num(28, 1, lvl_time, 3, PAL_HUD); }
}

/* a palette set for each world: forest, cave, clouds, tower: sky bands (pal 12), the far hills (pal 13: colours 4-5 repeat the two
 * lowest sky bands), the HUD text, and a tint (red, green, blue in eighths, and an addition) for the ground, wood, leaf and hazard palettes */
static const unsigned w_sky[4][4] = { { 0x58E, 0x6AF, 0x8CF, 0xADE }, { 0x203, 0x203, 0x203, 0x203 }, { 0x5AF, 0x7CF, 0x9DF, 0xBEF }, { 0x400, 0x611, 0x822, 0xA33 } };
static const unsigned w_hill[4][9] = {
    { 0x6A9, 0x5A8, 0x546, 0xADE, 0x8CF, 0xA54, 0xFFF, 0xF93, 0xCDF }, { 0x546, 0x435, 0x324, 0x203, 0x203, 0x657, 0xFFF, 0xFC4, 0x657 },
    { 0xFFF, 0xEEF, 0xCCE, 0xBEF, 0x9DF, 0x99C, 0xFFF, 0xFA3, 0xDEF }, { 0x100, 0x211, 0x211, 0xA33, 0x822, 0x833, 0xB55, 0xFC3, 0x944 } };
static const unsigned w_hud[4] = { 0x124, 0xCEF, 0x124, 0xFEA };
static const unsigned char w_tint[4][4] = { { 8, 8, 8, 0 }, { 6, 6, 9, 0 }, { 10, 10, 11, 2 }, { 12, 5, 5, 0 } };
static unsigned tint(unsigned c, const unsigned char *t) {
    unsigned r = ((c >> 8) & 15) * t[0] / 8 + t[3], g = ((c >> 4) & 15) * t[1] / 8 + t[3], b = (c & 15) * t[2] / 8 + t[3];
    return (r > 15 ? 15 : r) << 8 | (g > 15 ? 15 : g) << 4 | (b > 15 ? 15 : b);
}
static void world_palettes(void) {
    unsigned char w = world - 1, i, j;
    unsigned p[16];
    const unsigned *src[4];
    src[0] = pal_earth; src[1] = pal_wood; src[2] = pal_leaf; src[3] = pal_haz;
    for (i = 0; i < 16; ++i) p[i] = 0;
    p[0] = w_sky[w][0]; p[1] = 0xFFF;
    k_palette(0, p, 2);
    p[0] = 0;
    for (i = 0; i < 4; ++i) p[1 + i] = w_sky[w][i];
    k_palette(PAL_SKY, p, 16);
    for (i = 0; i < 9; ++i) p[1 + i] = w_hill[w][i];
    k_palette(PAL_HILL, p, 16);
    for (i = 0; i < 16; ++i) p[i] = 0;
    p[1] = w_hud[w]; p[2] = pal_hud[2]; p[3] = pal_hud[3];
    k_palette(PAL_HUD, p, 16);
    k_palette(PAL_HERO, pal_hero, 16); k_palette(PAL_MUSH, pal_mush, 16); k_palette(PAL_ITEM, pal_item, 16);
    k_palette(PAL_LALE, pal_lale, 8);
    for (j = 0; j < 4; ++j) {
        for (i = 1; i < 13; ++i) p[i] = src[j][i] ? tint(src[j][i], w_tint[w]) : 0;
        p[0] = 0;
        k_palette(PAL_EARTH + j, p, 16);
    }
}
static void load_art(void) {
    dat_unpack(18);
    k_vcopy(96 * 32, DAT_BUF, TILE_COUNT * 32);
    dat_unpack(21);
    k_vcopy(0x2000 + HERO_SLOT * 128, DAT_BUF, 14 * 128);
    dat_unpack(19);
    k_vcopy(0x2000 + 2 * 128, DAT_BUF, (unsigned)(SPRITE_COUNT - S_kuf_walk0) * 128);
}

#pragma rodata-name (pop)
#pragma code-name (pop)
static unsigned last_mc = 0xFFFF;                  /* the first metacolumn of the camera at the last check */
/* ---------------------------------------------------------------- a level */
static void restart_level(void) {
    unsigned char i;
    for (i = 0; i < MAXE; ++i) e_type[i] = 0;
    next_spawn = 0; start_x16 = 0; hammer_t = 0; boss_alive = 0; boss_hp = 0; arena_lock = 0;
    if (scen_world != world) scenery_init();
    world_palettes();
    cart_sprites((world - 1) * 4, 4, BOSS_SLOT);
    level_open((unsigned char)((world - 1) * 4 + stage - 1));
    kam_init(fill, lvl_w * 2, HUD_ROWS);
    for (i = 0; i < 24; ++i) ensure_col(i);
    kam_ayarla(0);
    last_mc = 0xFFFF;
    spawns_step();
    if (cp_x) { hero_place(cp_x, cp_y); kam_ayarla(cp_x > 160 ? cp_x - 160 : 0); last_mc = 0xFFFF; }
    else hero_place((unsigned)(start_x16), (unsigned)(start_y16));
    banner_on = 0; level_music();
    hp = 2; hurt_t = 0; state = ST_PLAY; face = 0;
    lvl_time = 300;
}

/* ---------------------------------------------------------------- story scenes, the title, the world map, the save */
#pragma code-name (push, "EKDATA")        /* the scenes live in the extra data (RAM at $B000, loaded from the cartridge before main starts them) */
#pragma rodata-name (push, "EKDATA")
static const unsigned char big_slots[12] = { 4, 8, 12, 16, 20, 24, 28, 188, 192, 196, 200, 204 };
static const unsigned char fr_tiles[9] = { T_fr0, T_fr1, T_fr2, T_fr3, T_fr4, T_fr5, T_fr6, T_fr7, T_fr8 };
static const unsigned char blank_tiles[9] = { ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', T_fr8 };
#define SAVE_ADDR ((volatile unsigned char *)0x02F8)
unsigned char dev_skip = 255;            /* tests and tools patch this to 1: go straight into level `world`-`stage` */

static unsigned char save_load(void) {              /* the worlds opened so far: 'D' 'U' count check ($02F8-$02FB) */
    volatile unsigned char *s = SAVE_ADDR;
    return (s[0] == 'D' && s[1] == 'U' && s[2] >= 1 && s[2] <= 4 && s[3] == (unsigned char)(s[2] ^ 0x5A)) ? s[2] : 1;
}
static void save_store(unsigned char n) {
    volatile unsigned char *s = SAVE_ADDR;
    s[0] = 'D'; s[1] = 'U'; s[2] = n; s[3] = n ^ 0x5A;
}

static void meta4(unsigned char x, unsigned char y, unsigned char id) {          /* a metatile at map tile x, y */
    unsigned char sx, sy;
    for (sy = 0; sy < 2; ++sy) for (sx = 0; sx < 2; ++sx) k_tile(x + sx, y + sy, mt_first[id] + sy * 2 + sx, mt_pal[id]);
}

/* the picture behind a scene: the world's sky and far hills (the same columns as in the level), ground, and optionally the village */
static void scene_bg(unsigned char w, unsigned char village) {
    unsigned char c, r, tl[30], at[30];
    split_line = 0; split2_line = 0; k_scroll(0, 0);
    k_hide_sprites(0);
    world = w; scenery_init(); world_palettes();
    k_clear_map();
    for (c = 0; c < 40; ++c) {
        scenery_col(c, tl, at);
        for (r = HUD_ROWS; r < SCEN_ROWS; ++r) k_tile(c, r, tl[r], at[r]);
        for (r = SCEN_ROWS; r < 26; ++r) k_tile(c, r, T_hf, PAL_HILL);
        for (r = 26; r < 30; ++r) k_tile(c, r, mt_first[r < 28 ? 1 : 2] + (((r & 1) << 1) | (c & 1)), PAL_EARTH);
    }
    if (village)
        for (c = 0; c < 3; ++c)
            for (r = 0; r < 3 + (c & 1); ++r) {
                meta4(2 + 12 * c + 2 * r, 24, 5); meta4(2 + 12 * c + 2 * r, 22, 5);
                meta4(2 + 12 * c + 2 * r, 20, 3);
            }
}

static void scene_dark(void) {                 /* a dark backdrop and white text for the story boxes */
    unsigned p[4];
    p[0] = 0x113; p[1] = 0xFFF; k_palette(0, p, 2);
    p[0] = 0; p[1] = 0xFFF; p[2] = 0xD33; p[3] = 0xF88; k_palette(PAL_HUD, p, 4);
}

static void scene_actors(unsigned char kind, unsigned char t) {
    int y = 178 + ((t >> 4) & 1), kx = 232 - (kind == 0 ? 0 : 0);
    unsigned char n = 2;
    k_sprite(0, 56, y, HERO_SLOT, PAL_HERO); k_sprite(1, 56, y + 16, HERO_SLOT + 1, PAL_HERO);
    if (kind == 0 || kind == 4) {                                               /* the Mould King looms */
        int ky = 120 + (int)((t & 63) < 32 ? (t & 63) : 63 - (t & 63)) / 2;
        k_sprite(n++, kx, ky, BOSS_SLOT, PAL_MUSH); k_sprite(n++, kx + 16, ky, BOSS_SLOT + 1, PAL_MUSH);
        k_sprite(n++, kx, ky + 16, BOSS_SLOT + 2, PAL_MUSH); k_sprite(n++, kx + 16, ky + 16, BOSS_SLOT + 3, PAL_MUSH);
        k_sprite(n++, 190, 192, SLOT(S_kuf_walk0) + ((t >> 3) & 1), PAL_MUSH);
        k_sprite(n++, 268, 192, SLOT(S_kuf_walk0) + ((t >> 3) & 1), PAL_MUSH | ATTR_FLIPX);
    } else if (kind >= 5) {                                                      /* Princess Lale */
        k_sprite(n++, 92, y, 48, PAL_LALE); k_sprite(n++, 92, y + 16, 49, PAL_LALE);
    }
    k_hide_sprites(n);
}

static void story_box(void) {
    kutu_cerceve(fr_tiles); kutu_ac(2, 2, 36, 12, PAL_HUD);
    kutu_cerceve(blank_tiles); kutu_ac(3, 3, 34, 10, PAL_HUD);
}

/* story page n of the cartridge over world w's scenery; kind: 0 intro (village, the king), 1 a world's opening, 4 the Mould King's tower, 5 finale, 6 back home */
static void story(unsigned char n, unsigned char w, unsigned char kind) {
    unsigned char t = 0;
    k_fade_out(12);
    scene_bg(w, kind == 0 || kind == 6);
    scene_dark();
    play_song(kind >= 5 ? mus_final : mus_ara);
    cart_sprites(12, 4, BOSS_SLOT); cart_sprites(16, 2, 48);
    story_text(n);
    story_box(); kutu_yaz(sbuf);
    k_wait_frame(); scene_actors(kind, 0);
    k_fade_in(16);
    do { k_wait_frame(); ++t; scene_actors(kind, t); } while (kutu_adim());
}

static void credit_row(unsigned char r, int want) {   /* row r of the credit roll shows text line `want` (centred), or nothing */
    const char *s = sbuf;
    unsigned char len = 0, k;
    char b[41];
    k_fill_tiles(0, r, 40, 1, ' ', PAL_HUD);
    if (want < 0 || !r) return;
    while (want-- > 0 && *s) { while (*s && *s != '\n') ++s; if (*s) ++s; }
    while (s[len] && s[len] != '\n') ++len;
    if (!len || len > 38) return;
    for (k = 0; k < len; ++k) b[k] = s[k];
    b[len] = 0;
    k_print((40 - len) >> 1, r, b, PAL_HUD);
}

static void credits(void) {                    /* the credits slide up the screen */
    unsigned char r, y = 0;
    int line = 0;
    unsigned p;
    story_text(7);
    k_fade_out(12);
    scene_bg(4, 0); scene_dark();
    for (r = 0; r < 30; ++r) credit_row(r, -1);
    k_fade_in(16);
    for (p = 0; p < 2400; ++p) {
        k_wait_frame();
        if (p & 1) continue;                          /* a pixel every second frame */
        y = (y + 1) & 7; k_scroll(0, y);
        if (!y) { ++line; for (r = 0; r < 30; ++r) credit_row(r, line + r - 30); }
        if ((pad_new[0] & (BTN_START | BTN_A)) && p > 120) break;
    }
    k_scroll(0, 0);
}

static unsigned char title(void) {          /* 0: START pressed, 1: nothing pressed for a while (the demo plays) */
    unsigned t = 0;
    unsigned char i, j;
    char b[16];
    k_fade_out(8);
    scene_bg(1, 0);
    play_song(mus_baslik);
    big_reset(); big_palette(8);
    big_text(3, 6, "DORUKUN YOLCULUGU");
    k_print(11, 10, "PINARKOY'UN CEKICI", PAL_HUD);
    for (i = 0; i < 3; ++i) {
        j = 0;
        b[j++] = '1' + i; b[j++] = ' '; rekor_isim(7, i, b + j); j += 3; b[j] = 0;
        k_print(12, 16 + 2 * i, b, PAL_HUD); k_print_num(19, 16 + 2 * i, (unsigned)rekor_puan(7, i), 5, PAL_HUD);
    }
    k_fade_in(16);
    for (;;) {
        k_wait_frame(); ++t;
        k_sprite(0, 56, 178 + ((t >> 4) & 1), HERO_SLOT, PAL_HERO); k_sprite(1, 56, 194 + ((t >> 4) & 1), HERO_SLOT + 1, PAL_HERO);
        k_sprite(2, 250 - (int)((t >> 1) % 48), 192, SLOT(S_kuf_walk0) + ((t >> 3) & 1), PAL_MUSH);
        k_hide_sprites(3);
        k_print(8, 13, (t & 32) ? " > START: OYUNA BASLA < " : "   START: OYUNA BASLA   ", PAL_HUD);
        if (pad_new[0] & (BTN_START | BTN_A)) return 0;
        if (t > 1200) return 1;
    }
}

static const char *const nm1[4] = { "PINAR", "YANKI", "BULUT", "CURUK" };   /* (not function-local: cc65 would put them inside the code) */
static const char *const nm2[4] = { "ORMANI", "MAGARA", "KOPRU", "KULE" };
static unsigned char world_map(unsigned char unlocked, unsigned char sel) {
    unsigned char i, t = 0;
    char b[2];
    k_fade_out(10);
    scene_bg(sel, 0);
    big_reset(); big_palette(8);
    k_print(13, 4, "DUNYA HARITASI", PAL_HUD);
    for (i = 0; i < 4; ++i) {
        if (i < unlocked) { b[0] = '1' + i; b[1] = 0; big_text(4 + 10 * i, 8, b); k_print(3 + 10 * i, 12, nm1[i], PAL_HUD); k_print(3 + 10 * i, 14, nm2[i], PAL_HUD); }
        else { big_text(4 + 10 * i, 8, "?"); k_print(3 + 10 * i, 12, "-----", PAL_HUD); }
    }
    k_print(9, 18, "SEC: SOL SAG   BASLA: A", PAL_HUD);
    k_fade_in(16);
    for (;;) {
        k_wait_frame(); ++t;
        if ((pad_new[0] & BTN_LEFT) && sel > 1) { --sel; k_sfx(SFX_BLIP); }
        if ((pad_new[0] & BTN_RIGHT) && sel < unlocked) { ++sel; k_sfx(SFX_BLIP); }
        k_sprite(0, 24 + 80 * (sel - 1), 178 + ((t >> 4) & 1), HERO_SLOT, PAL_HERO); k_sprite(1, 24 + 80 * (sel - 1), 194 + ((t >> 4) & 1), HERO_SLOT + 1, PAL_HERO);
        k_hide_sprites(2);
        if (pad_new[0] & (BTN_START | BTN_A)) return sel;
    }
}

static void record_entry(void) {                /* the best scores (slot 7): a name when the score gets in */
    signed char r = rekor_sira(7, score);
    char name[3];
    if (r < 0) return;
    k_fade_out(12);
    k_clear_map(); k_hide_sprites(0); split_line = 0; split2_line = 0; k_scroll(0, 0);
    scene_dark();
    rekor_isim_gir(name, score, r, PAL_HUD);
    rekor_ekle(7, r, name, score);
}

#pragma rodata-name (pop)
#pragma code-name (pop)

static unsigned char time_t60;
unsigned loops;                           /* main loop passes (tests check one a frame) */

/* the demo: the title's idle mode plays level 1-1 from a recorded pad (block 20 of the .dat: pairs of pad value and frame count, ends with a zero count) */
unsigned char demo_on;                    /* (global: the tests read it) */
static unsigned char demo_left, demo_val, demo_prev, demo_end;
static unsigned long demo_pos;
static void demo_step(void) {
    if (!demo_left) {
        cart_seek(demo_pos);
        demo_val = cart_byte(); demo_left = cart_byte(); demo_pos += 2;
        if (!demo_left) { demo_end = 1; return; }
    }
    --demo_left;
    pad[0] = demo_val; pad_new[0] = demo_val & (unsigned char)~demo_prev; demo_prev = demo_val;
}

/* play levels from `world`-`stage`: 0 when the last life is gone, 1 when the world's last level is done, 2 when the demo is over */

static unsigned char play(void) {
    unsigned char i;
    for (;;) {
        k_wait_frame();
        kam_uygula();                                              /* right after the NMI, with the OAM of the same camera: the IRQ never reads half a value */
        k_split(14, (kam_x >> 2) & 511, 0);                        /* the sky scenery band scrolls at a quarter speed */
        k_split2(110, kam_x & 511, 0);                             /* the level from the horizon down */
        ++loops;
        ++anim_n;
        if (demo_on) {
            if (pad[0] & (BTN_START | BTN_A | BTN_B)) return 2;               /* a real button: back to the title */
            demo_step();
            if (demo_end || state != ST_PLAY) return 2;
        }
        if (state == ST_PLAY) {
            if (pad_new[0] & BTN_START) {
                i = durak(0);
                if (i == DURAK_MENU) k_menu();
                if (i == DURAK_YENIDEN) { restart_level(); hud(1); }
            }
            hero_control();
            hero_move();
            arena_step();
            if (hurt_t) --hurt_t;
            hammer_step();
            entities_step();
            hero_vs_entities();
            if (HY() > 14 * 16 + 24) hurt(), hp = 1, hurt_t = 0, hurt();
            if (++time_t60 >= 60) { time_t60 = 0; if (lvl_time) --lvl_time; }
        } else if (state == ST_DEAD) {
            hvy += GRAVITY; hy16 += hvy;
            if (++anim_n > 90) {
                if (lives > 1) { --lives; restart_level(); } else return 0;
            }
        } else {
            if (anim_n == 1) { SYS_TEST = 0xF1; make_banner(); ses_muzik(mus_zafer); song_now = mus_zafer; }
            if (lvl_time && !(anim_n & 1)) { --lvl_time; score += 10; if (!(anim_n & 7)) k_sfx(SFX_TICK); }
            else if (!lvl_time && (pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)) {         /* on to the next level */
                cp_x = 0;
                if (stage >= 4) return 1;
                ++stage; restart_level(); hud(1);
            }
        }
        kam_takip((unsigned)HX() + 8, 4);
        if ((kam_x >> 4) != last_mc) { last_mc = kam_x >> 4; for (i = 0; i < 24; ++i) ensure_col(last_mc + i); }
        spawns_step();
        draw();
        hud(0);
    }
}

static void begin_level(void) {                 /* fade out, set the level up, fade in */
    k_fade_out(12);
    restart_level(); hud(1);
    k_wait_frame(); draw();
    k_fade_in(16);
    SYS_TEST = 0xF0;
}

void main(void) {
    unsigned char w, unlocked, r;
    k_ek_yukle();
    dat_base = cart_here();
    k_init();
    PPU_CTRL = 0;
    big_init(big_slots, 12, PAL_BIG);
    load_art();
    rekor_baslat(7, 5000);
    k_clear_map();
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR;
    for (;;) {
        unlocked = save_load();
        if (dev_skip == 1) { dev_skip = 255; restart_level(); hud(1); SYS_TEST = 0xF0; play(); continue; }
        if (dev_skip == 2) { dev_skip = 255; story(5, 1, 5); story(6, 1, 6); credits(); continue; }      /* (tests: the ending) */
        if (dev_skip == 3) { dev_skip = 255; score = 9000; record_entry(); continue; }                      /* (tests: the name entry) */
        if (title()) {                          /* nothing pressed for a while: the demo plays level 1-1 */
            lives = 3; score = 0; flies = 0; cp_x = 0; world = 1; stage = 1;
            demo_on = 1; demo_left = 0; demo_prev = 0; demo_end = 0; demo_pos = dat_block(20);
            begin_level(); play();
            demo_on = 0; play_song(0);
            continue;
        }
        lives = 3; score = 0; flies = 0; cp_x = 0;
        if (unlocked == 1) story(0, 4, 0);
        w = world_map(unlocked, unlocked);
        for (;;) {
            story(w, w, 1);
            world = w; stage = 1; cp_x = 0;
            begin_level();
            if (!play()) { play_song(mus_bitti); break; }
            if (w == 4) { story(5, 1, 5); story(6, 1, 6); credits(); break; }
            if (w == unlocked) save_store(++unlocked);
            w = world_map(unlocked, w + 1);
        }
        record_entry();
    }
}
