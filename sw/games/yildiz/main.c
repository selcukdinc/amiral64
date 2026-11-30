/* Yildiz Muhafizi v2: a side-scrolling space shooter in four sectors (asteroid belt, violet nebula, mining
 * station, mothership). Every sector has four waves of formations and a boss with a weak point and phases.
 * Power-ups: weapon level (single, double, triple fan, piercing laser), speed, shield, satellites, smart bombs.
 * Chain multiplier, results after every sector, high score table, continues, story and ending.
 * Pad: arrows fly, A fires (hold for auto fire), B is the smart bomb, Start pauses, Select+Start is the menu.
 * Layers: the stars are a tile band that scrolls slowly (raster split under the score line), three streak
 * sprites rush past in front of it. Positions of enemies and enemy bullets are in quarter pixels. */
#include "konsol.h"
#include "bigtext.h"
#include "ses.h"
#include "fade.h"
#include "rekor.h"
#include "muzik.h"
/* graphics, tables and the menu code live in the cartridge's extra data (game_c_ekc.cfg) */
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#include "bossdata.h"
#pragma rodata-name (pop)

typedef unsigned char u8;
typedef signed char s8;

/* ---------------------------------------------------------------- sprite slots (64 in all) */
#define N_SHOT 12
#define N_EN   9
#define N_EB   10
#define N_PU   2
#define N_FX   4
#define N_PAR  3
#define N_STK  3
#define SPR_SHIP 0
#define SPR_AURA 1
#define SPR_EB   2
#define SPR_PU   (SPR_EB + N_EB)
#define SPR_BOSS (SPR_PU + N_PU)
#define SPR_EN   (SPR_BOSS + 16)
#define SPR_SHOT (SPR_EN + N_EN)
#define SPR_OPT  (SPR_SHOT + N_SHOT)
#define SPR_FX   (SPR_OPT + 2)
#define SPR_PAR  (SPR_FX + N_FX)
#define SPR_STK  (SPR_PAR + N_PAR)

/* palettes (see tools/art/yildiz_art.py) */
#define PAL_BG 4
#define PAL_PL 5
#define PAL_WL 6
#define PAL_BIG 7
#define PAL_SHIP 8
#define PAL_MAG 9
#define PAL_GRN 10
#define PAL_ROK 11
#define PAL_FX 12
#define PAL_PWR 13
#define PAL_BOSS 14
#define PAL_UI 15

enum { EN_NONE, EN_SAUCER, EN_DART, EN_MINE, EN_KAMI, EN_TURRET, EN_SHIELD, EN_ROCK, EN_ROCKS, EN_LAYER };
enum { F_ONE, F_LINE, F_V, F_COL, F_SNAKE, F_SINE, F_PINCER };
enum { PU_W, PU_S, PU_K, PU_U, PU_B };
enum { P_NONE, P_FAN3, P_FAN5, P_CURTAIN, P_SPIRAL, P_RING, P_ORB, P_KAMI, P_DUAL };

static const s8 sine[32] = {
    0, 2, 4, 6, 7, 8, 9, 10, 10, 10, 9, 8, 7, 6, 4, 2,
    0, -2, -4, -6, -7, -8, -9, -10, -10, -10, -9, -8, -7, -6, -4, -2 };
/* sixteen directions, clockwise from "right", speed 2.5 px in quarter pixels */
static const s8 dvx[16] = { 10, 9, 7, 4, 0, -4, -7, -9, -10, -9, -7, -4, 0, 4, 7, 9 };
static const s8 dvy[16] = { 0, 4, 7, 9, 10, 9, 7, 4, 0, -4, -7, -9, -10, -9, -7, -4 };

/* ---------------------------------------------------------------- state */
int px, py;
u8 lives, weapon, spdlv, shield, nopt, bombs, invuln, cool, pdead, continues;
unsigned score;                           /* in tens of points */
u8 chain, chain_t;
u8 sector, wave;
unsigned bgx;
u8 dirty;
int hist_x[32], hist_y[32];
u8 hist_i;

u8 sh_on[N_SHOT], sh_kind[N_SHOT];
int sh_x[N_SHOT], sh_y[N_SHOT];
s8 sh_vy[N_SHOT];

u8 en_type[N_EN], en_hp[N_EN], en_t[N_EN], en_mode[N_EN], en_drop[N_EN], en_fl[N_EN], en_ls[N_EN];
s8 en_a[N_EN];
int en_x[N_EN], en_y[N_EN], en_base[N_EN];

u8 eb_on[N_EB], eb_kind[N_EB];
int eb_x[N_EB], eb_y[N_EB];
s8 eb_vx[N_EB], eb_vy[N_EB];

u8 pu_on[N_PU], pu_kind[N_PU], pu_t[N_PU];
int pu_x[N_PU], pu_y[N_PU];

u8 fx_on[N_FX], fx_t[N_FX];
int fx_x[N_FX], fx_y[N_FX];
u8 par_life[N_PAR];
int par_x[N_PAR], par_y[N_PAR];
s8 par_vx[N_PAR], par_vy[N_PAR];
int stk_x[N_STK];
u8 stk_y[N_STK];

/* statistics of the sector (the results screen) */
unsigned st_fired, st_hit, st_boss_t;
u8 st_pu;

/* boss */
u8 bs_on, bs_type, bs_phase, bs_t, bs_flash, bs_dying, bs_ls;
int bs_x, bs_y, bs_hp, bs_max;
u8 bs_ta, bs_tb, bs_spin;

u8 dbg_sector, dbg_boss;                         /* test hooks: start in this sector (1..4), straight at the boss */

static const char *const sec_name[4] = { "ASTEROIT KUSAGI", "MOR BULUTSU", "MADEN ISTASYONU", "ANA GEMI" };
static const char *const boss_name[4] = { "TAS DEV", "HAYALET", "MADENCI", "ANA GEMI" };
static const unsigned backdrop_col[4] = { 0x001, 0x103, 0x012, 0x200 };
static const unsigned txt_col[4] = { 0xFFF, 0xFD3, 0x6EF, 0xF55 };

static const unsigned *const pal_bgs[4] = { pal_bg1, pal_bg2, pal_bg3, pal_bg4 };
static const unsigned *const pal_pls[4] = { pal_pl1, pal_pl2, pal_pl3, pal_pl4 };
static const unsigned *const pal_wls[4] = { pal_wl1, pal_wl2, pal_wl3, pal_wl4 };
static const unsigned *const pal_bss[4] = { pal_bs1, pal_bs2, pal_bs3, pal_bs4 };

/* ---------------------------------------------------------------- small helpers */
static int iabs(int v) { return v < 0 ? -v : v; }

static void wait(u8 n) { while (n--) k_wait_frame(); }

static void press_a(void) {
    do k_wait_frame(); while (!((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)));
}

/* the sector whose palettes the next fade-in shows (scenes are built while the screen is black) */
static u8 cur_pal;

static void load_palettes(u8 s) {
    unsigned t[2];
    u8 i;
    for (i = 0; i < 4; ++i) { t[0] = i ? 0 : backdrop_col[s]; t[1] = txt_col[i]; k_palette(i, t, 2); }
    k_palette(PAL_BG, pal_bgs[s], 16); k_palette(PAL_PL, pal_pls[s], 16); k_palette(PAL_WL, pal_wls[s], 16);
    k_palette(PAL_BIG, pal_big, 16); k_palette(PAL_SHIP, pal_ship, 16); k_palette(PAL_MAG, pal_mag, 16);
    k_palette(PAL_GRN, pal_grn, 16); k_palette(PAL_ROK, pal_rok, 16); k_palette(PAL_FX, pal_fx, 16);
    k_palette(PAL_PWR, pal_pwr, 16); k_palette(PAL_BOSS, pal_bss[s], 16); k_palette(PAL_UI, pal_ui, 16);
}

static void set_sector_palettes(u8 s) { cur_pal = s; }

static void fade_to(u8 from, u8 to) {        /* 0 -> 8: fade in the scene just built, 8 -> 0: fade it out */
    (void)from;
    if (to) { load_palettes(cur_pal); k_fade_in(16); } else k_fade_out(16);
}

/* ---------------------------------------------------------------- the background (deterministic, so parts can be redrawn) */
static u8 bt, ba, no_decor;
static const u8 rock_xy[8][2] = { { 3, 6 }, { 15, 20 }, { 26, 9 }, { 37, 24 }, { 44, 5 }, { 51, 17 }, { 58, 26 }, { 9, 14 } };

static void planet_at(u8 x, u8 y, u8 x0, u8 y0) {
    u8 dx = x - x0, dy = y - y0;
    if (dx < 4 && dy < 4) { bt = T_planet_0 + (dy >> 1) * 8 + (dx >> 1) * 4 + (dy & 1) * 2 + (dx & 1); ba = PAL_PL; }
}

static void bg_cell(u8 x, u8 y) {
    u8 h, i, dx, dy;
    h = (u8)(x * 37 + y * 91 + (x ^ y) * 13 + ((unsigned)x * y >> 2));
    bt = ' '; ba = 0;
    if (y >= 2) {
        if ((h & 0xF8) == 0x20) { bt = T_star1; ba = PAL_BG; }
        else if (h == 0x60 || h == 0xA1) { bt = T_star2; ba = PAL_BG; }
        else if (h == 0x90) { bt = T_star3; ba = PAL_BG; }
    }
    if (no_decor) return;
    switch (sector) {
    case 0:
        for (i = 0; i < 8; ++i) {
            dx = x - rock_xy[i][0]; dy = y - rock_xy[i][1];
            if (dx < 2 && dy < 2) { bt = T_rock0 + (i % 3) * 4 + dy * 2 + dx; ba = PAL_BG; }
        }
        planet_at(x, y, 30, 15);
        break;
    case 1:
        if (y >= 3 && y < 30) {                               /* clouds: two slow waves across */
            i = (u8)(sine[(x + y * 2) & 31] + sine[(x * 2 + 40 - y * 3) & 31] + sine[(x * 3 + y) & 31] / 2) ;
            h = (s8)i;
            if ((s8)h > 12) { bt = (x + y) & 1 ? T_cloud_e : T_cloud_d; ba = PAL_BG; }
            else if ((s8)h > 8) { bt = T_cloud_c; ba = PAL_BG; }
            else if ((s8)h > 4) { bt = T_cloud_b; ba = PAL_BG; }
            else if ((s8)h > 1) { bt = T_cloud_a; ba = PAL_BG; }
        }
        planet_at(x, y, 40, 8);
        break;
    default:
        if (y >= 2 && y <= 4) {                               /* ceiling wall */
            if (y == 4) { bt = T_wall_lip; ba = PAL_WL; }
            else { bt = sector == 3 ? ((x & 3) == 2 ? T_hull_win : T_hull_a) : T_wall_a + (u8)((x * 5 + y * 3) % 5); ba = PAL_WL; }
        } else if (y >= 27 && y <= 29) {                      /* floor wall (flipped) */
            if (y == 27) { bt = T_wall_lip; ba = PAL_WL | ATTR_FLIPY; }
            else { bt = sector == 3 ? ((x & 3) == 0 ? T_hull_win : T_hull_a) : T_wall_a + (u8)((x * 3 + y * 7) % 5); ba = PAL_WL | ATTR_FLIPY; }
        } else if (sector == 2 && y > 4 && y < 27 && (x & 15) == 7) {
            bt = T_wall_strut; ba = PAL_WL;                   /* a strut across */
        }
        if (sector == 3) planet_at(x, y, 36, 12); else planet_at(x, y, 20, 11);
        break;
    }
}

static void draw_bg_rect(u8 x0, u8 y0, u8 w, u8 h) {
    u8 x, y;
    for (y = y0; y < y0 + h; ++y) {
        k_vaddr(0x4000 + ((unsigned)y << 7) + ((unsigned)(x0 & 63) << 1));
        for (x = x0; x < x0 + w; ++x) {
            if ((x & 63) == 0 && x != x0) k_vaddr(0x4000 + ((unsigned)y << 7));
            bg_cell(x & 63, y);
            PPU_VDATA = bt; PPU_VDATA = ba;
        }
    }
}

static void draw_bg(void) {
    k_fill_tiles(0, 0, 64, 2, ' ', 0);
    draw_bg_rect(0, 2, 64, 30);
}

/* ---------------------------------------------------------------- the score line */
#define D_SCORE 1
#define D_LIVES 2
#define D_BOMBS 4
#define D_CHAIN 8
#define D_POWER 16
#define D_WAVE 32
#define D_BOSS 64

#pragma code-name (push, "EKCODE")
static void hud_boss_bar(void) {
    unsigned px8, n;
    u8 i, t;
    px8 = (bs_max && bs_hp > 0) ? (unsigned)((unsigned long)bs_hp * 224 / bs_max) : 0;     /* 28 tiles x 8 pixels */
    k_vaddr(0x4000 + 128 + 22);
    for (i = 0; i < 28; ++i) {
        n = px8 > (unsigned)i * 8 ? px8 - (unsigned)i * 8 : 0;
        t = n >= 8 ? T_bar_f : n ? T_bar_1 + n - 1 : T_bar_e;
        PPU_VDATA = t; PPU_VDATA = PAL_UI;
    }
}

static void hud_update(void) {
    u8 i;
    if (!dirty) return;
    if (dirty & D_SCORE) { k_print_num(5, 0, score, 5, 0); k_print(10, 0, "0", 0); }
    if (dirty & D_LIVES) for (i = 0; i < 5; ++i) k_tile(13 + i, 0, i < lives ? T_i_ship : ' ', PAL_UI);
    if (dirty & D_BOMBS) for (i = 0; i < 5; ++i) k_tile(20 + i, 0, i < bombs ? T_i_bomb : ' ', PAL_UI);
    if (dirty & D_CHAIN) {
        i = 1 + (chain >> 2); if (i > 8) i = 8;
        k_print(27, 0, "X", 2); k_print_num(28, 0, i, 1, 2);
        k_tile(30, 0, chain ? T_pip_on : ' ', PAL_UI);
    }
    if (dirty & D_POWER) {
        for (i = 0; i < 3; ++i) k_tile(32 + i, 0, i < weapon ? T_pip_on : T_pip_off, PAL_UI);
        k_tile(35, 0, shield ? T_i_dot : ' ', PAL_UI);
        for (i = 0; i < 3; ++i) k_tile(36 + i, 0, i <= spdlv ? T_pip_on : T_pip_off, PAL_UI);
        k_tile(39, 0, nopt ? T_i_dot : ' ', PAL_UI);
    }
    if (dirty & D_WAVE) {
        k_fill_tiles(0, 1, 40, 1, ' ', 0);
        if (bs_on) k_print(0, 1, boss_name[sector], 3);
        else { k_print(0, 1, "SEKTOR", 1); k_print_num(7, 1, sector + 1, 1, 0); k_print(9, 1, "DALGA", 1); k_print_num(15, 1, wave, 1, 0); }
    }
    if ((dirty & D_BOSS) && bs_on) hud_boss_bar();
    dirty = 0;
}

#pragma code-name (pop)

/* ---------------------------------------------------------------- boxes */
static void panel(u8 x, u8 y, u8 w, u8 h) {
    u8 i;
    k_fill_tiles(x, y, w, h, T_pn_fill, PAL_UI);
    for (i = 1; i < w - 1; ++i) { k_tile(x + i, y, T_pn_top, PAL_UI); k_tile(x + i, y + h - 1, T_pn_bot, PAL_UI); }
    for (i = 1; i < h - 1; ++i) { k_tile(x, y + i, T_pn_left, PAL_UI); k_tile(x + w - 1, y + i, T_pn_right, PAL_UI); }
    k_tile(x, y, T_pn_tl, PAL_UI); k_tile(x + w - 1, y, T_pn_tr, PAL_UI);
    k_tile(x, y + h - 1, T_pn_bl, PAL_UI); k_tile(x + w - 1, y + h - 1, T_pn_br, PAL_UI);
}

/* ---------------------------------------------------------------- pools */
static void clear_pools(void) {
    u8 i;
    for (i = 0; i < N_SHOT; ++i) sh_on[i] = 0;
    for (i = 0; i < N_EN; ++i) en_type[i] = EN_NONE;
    for (i = 0; i < N_EB; ++i) eb_on[i] = 0;
    for (i = 0; i < N_PU; ++i) pu_on[i] = 0;
    for (i = 0; i < N_FX; ++i) fx_on[i] = 0;
    for (i = 0; i < N_PAR; ++i) par_life[i] = 0;
    bs_on = 0; bs_dying = 0;
}

static void new_fx(int x, int y) {
    u8 i;
    for (i = 0; i < N_FX; ++i) if (!fx_on[i]) { fx_on[i] = 1; fx_t[i] = 0; fx_x[i] = x; fx_y[i] = y; return; }
}

static void debris(int x, int y, u8 n) {
    u8 i, k;
    for (i = 0, k = 0; i < N_PAR && k < n; ++i)
        if (!par_life[i]) {
            par_life[i] = 14 + (k_rand() & 7); par_x[i] = x; par_y[i] = y;
            par_vx[i] = (s8)(k_rand() & 7) - 3; par_vy[i] = (s8)(k_rand() & 7) - 3; ++k;
        }
}

static void boom(int x, int y, u8 big) {
    new_fx(x, y);
    debris(x + 4, y + 4, big ? 3 : 2);
    if (big) { k_shake(3, 14); ses_efekt(sfx_buyuk); } else ses_efekt(sfx_patlama);
}

static void ebullet(int x4, int y4, s8 vx, s8 vy, u8 kind) {
    u8 i;
    for (i = 0; i < N_EB; ++i)
        if (!eb_on[i]) { eb_on[i] = 1; eb_kind[i] = kind; eb_x[i] = x4; eb_y[i] = y4; eb_vx[i] = vx; eb_vy[i] = vy; return; }
}

/* direction index 0..15 from (x, y) towards the ship */
static u8 aim16(int x, int y) {
    int dx = px - x, dy = py - y, ax = iabs(dx), ay = iabs(dy);
    u8 seg;
    if (ay * 5 < ax) seg = 0;
    else if (ay * 3 < ax * 2) seg = 1;
    else if (ay * 2 < ax * 3) seg = 2;
    else if (ay < ax * 5) seg = 3;
    else seg = 4;
    if (dx >= 0) return dy >= 0 ? seg : (16 - seg) & 15;
    return dy >= 0 ? 8 - seg : 8 + seg;
}

static void shoot_dir(int x, int y, u8 d, u8 kind) {      /* x, y in pixels */
    d &= 15;
    ebullet((x + 4) * 4, (y + 4) * 4, dvx[d], dvy[d], kind);
}

static void drop_pu(int x, int y) {
    u8 i, r, k;
    for (i = 0; i < N_PU; ++i) if (!pu_on[i]) break;
    if (i == N_PU) return;
    r = k_rand() & 15;
    k = r < 5 ? PU_W : r < 7 ? PU_S : r < 10 ? PU_K : r < 13 ? PU_U : PU_B;
    pu_on[i] = 1; pu_kind[i] = k; pu_x[i] = x; pu_y[i] = y; pu_t[i] = 0;
}

/* ---------------------------------------------------------------- enemies */
static const u8 en_hp0[10] = { 0, 1, 1, 3, 1, 3, 3, 4, 1, 4 };
static const u8 en_pts[10] = { 0, 2, 3, 5, 4, 6, 8, 4, 1, 7 };

static u8 spawn_en(u8 type, int x, int y, u8 mode, s8 aux) {
    u8 i;
    for (i = 0; i < N_EN; ++i) if (en_type[i] == EN_NONE) break;
    if (i == N_EN) return 255;
    en_type[i] = type; en_hp[i] = en_hp0[type]; en_t[i] = 0; en_mode[i] = mode; en_a[i] = aux; en_drop[i] = 0; en_fl[i] = 0; en_ls[i] = 0;
    en_x[i] = x * 4; en_y[i] = y * 4; en_base[i] = y * 4;
    if (type == EN_SHIELD) en_a[i] = 60 + (k_rand() & 63);      /* where it turns round (pixels) */
    return i;
}

#pragma code-name (push, "EKCODE")
static void spawn_form(u8 type, u8 form, u8 y, u8 n, u8 drop) {
    u8 i, e = 255;
    int yy;
    switch (form) {
    case F_ONE: e = spawn_en(type, 330, y, 0, 0); break;
    case F_LINE: for (i = 0; i < n; ++i) e = spawn_en(type, 330 + i * 28, y, 0, 0); break;
    case F_V:
        for (i = 0; i < n; ++i) {
            yy = (int)y + ((int)i - (n >> 1)) * 16;
            e = spawn_en(type, 330 + (i < (n >> 1) ? (n >> 1) - i : i - (n >> 1)) * 20, yy < 24 ? 24 : yy > 216 ? 216 : yy, 0, 0);
        }
        break;
    case F_COL: for (i = 0; i < n; ++i) { yy = (int)y + i * 30; e = spawn_en(type, 330, yy > 216 ? 216 : yy, 0, 0); } break;
    case F_SNAKE: for (i = 0; i < n; ++i) e = spawn_en(type, 330 + i * 22, y, 1, 0); break;
    case F_SINE: for (i = 0; i < n; ++i) { e = spawn_en(type, 330 + i * 24, y, 0, 0); if (e != 255) en_t[e] = i * 6; } break;
    case F_PINCER:
        for (i = 0; i < n; ++i)
            e = (i & 1) ? spawn_en(type, 330 + (i >> 1) * 26, 212, 2, -6) : spawn_en(type, 330 + (i >> 1) * 26, 24, 2, 6);
        break;
    }
    if (drop && e != 255) en_drop[e] = 1;
}

#pragma code-name (pop)

static u8 en_count(void) {
    u8 i, n = 0;
    for (i = 0; i < N_EN; ++i) if (en_type[i]) ++n;
    return n;
}

static void add_score(u8 pts) {
    u8 m = 1 + (chain >> 2);
    unsigned long s;
    if (m > 8) m = 8;
    s = (unsigned long)score + (unsigned)pts * m;
    score = s > 65000UL ? 65000U : (unsigned)s;
    if (chain < 250) ++chain;
    chain_t = 150;
    dirty |= D_SCORE | D_CHAIN;
}

static void kill_en(u8 i) {
    u8 t = en_type[i], d;
    int x = en_x[i] >> 2, y = en_y[i] >> 2;
    add_score(en_pts[t]);
    boom(x, y, 0);
    en_type[i] = EN_NONE;
    if (t == EN_ROCK) {
        spawn_en(EN_ROCKS, x, y - 6, 0, -6);
        spawn_en(EN_ROCKS, x, y + 6, 0, 6);
    } else if (t == EN_MINE && en_a[i] == 0) {
        for (d = 0; d < 16; d += 4) shoot_dir(x + 4, y + 4, d + 2, 0);
    }
    if (en_drop[i] || (en_pts[t] >= 5 && (k_rand() & 15) == 0)) drop_pu(x, y);
}

static void hurt_en(u8 i, u8 d) {
    if (en_hp[i] <= d) { kill_en(i); return; }
    en_hp[i] -= d; en_fl[i] = 3;
    ses_efekt(sfx_isabet);
}

static void ship_hit(void);

static int ex_[N_EN], ey_[N_EN];             /* pixel positions this frame, for the shot loop */
static u8 act[N_EN], nact;

static void update_enemies(void) {
    static u8 i, t, rate;
    static int x, y;
    nact = 0;
    rate = sector == 0 ? 127 : sector == 1 ? 95 : sector == 2 ? 79 : 63;
    for (i = 0; i < N_EN; ++i) {
        t = en_type[i];
        if (!t) continue;
        ++en_t[i];
        switch (t) {
        case EN_SAUCER:
            en_x[i] -= 5 + (sector > 1);
            if (en_mode[i] == 1) en_y[i] = en_base[i] + sine[((en_x[i] >> 5) & 31)] * 8;
            else if (en_mode[i] == 2) { en_y[i] += en_a[i]; if (en_t[i] > 40) { en_mode[i] = 0; en_base[i] = en_y[i]; en_t[i] = 0; } }
            else en_y[i] = en_base[i] + sine[(en_t[i] >> 1) & 31] * 8;
            if ((en_t[i] & rate) == 40 && en_x[i] < 1200 && en_x[i] > 160) {
                x = en_x[i] >> 2; y = en_y[i] >> 2;
                shoot_dir(x, y, sector ? aim16(x, y) : 8, 0);
            }
            break;
        case EN_DART:
            en_x[i] -= 12 + sector;
            if (en_mode[i] == 2) en_y[i] += en_a[i];
            break;
        case EN_MINE: en_x[i] -= 4; if (en_a[i]) en_y[i] += 1; break;
        case EN_KAMI:
            if (en_t[i] < 44) {
                en_x[i] -= 6;
                if (en_t[i] < 36) { y = py * 4; en_y[i] += en_y[i] < y - 8 ? 4 : en_y[i] > y + 8 ? -4 : 0; }
            } else {
                if (en_t[i] == 44) { en_a[i] = aim16(en_x[i] >> 2, en_y[i] >> 2); if (en_a[i] > 4 && en_a[i] < 12) en_a[i] = en_a[i] < 8 ? 4 : 12; else en_a[i] = 8; }
                en_x[i] += dvx[(u8)en_a[i]] * 2; en_y[i] += dvy[(u8)en_a[i]] * 2;
            }
            break;
        case EN_TURRET:
            en_x[i] -= 4;
            x = en_x[i] >> 2; y = en_y[i] >> 2;
            if ((en_t[i] & 63) == 30 && x < 300 && x > 40) shoot_dir(x, y + (en_mode[i] ? 6 : 0), aim16(x, y), 0);
            break;
        case EN_SHIELD:
            if (en_mode[i] == 0) { en_x[i] -= 6; if ((en_x[i] >> 2) < (int)(u8)en_a[i] + 20) en_mode[i] = 1; }
            else { en_x[i] += 8; y = py * 4; en_y[i] += en_y[i] < y - 8 ? 2 : en_y[i] > y + 8 ? -2 : 0; }
            if ((en_t[i] & 63) == 20 && en_x[i] < 1200 && en_x[i] > 0) { x = en_x[i] >> 2; y = en_y[i] >> 2; shoot_dir(x, y, en_mode[i] ? 0 : 8, 0); }
            break;
        case EN_ROCK: en_x[i] -= 5; en_y[i] += en_a[i] >> 1; break;
        case EN_ROCKS: en_x[i] -= 6; en_y[i] += en_a[i]; break;
        case EN_LAYER:
            en_x[i] -= 6;
            if ((en_t[i] & 31) == 16 && en_x[i] < 1220 && en_x[i] > 100) spawn_en(EN_MINE, (en_x[i] >> 2) + 4, (en_y[i] >> 2) + 8, 0, 1);
            break;
        }
        if (en_x[i] < -80 || en_x[i] > 1400 || en_y[i] < -80 || en_y[i] > 1100) { en_type[i] = EN_NONE; continue; }
        if (en_fl[i]) --en_fl[i];
        x = en_x[i] >> 2; y = en_y[i] >> 2;
        ex_[i] = x; ey_[i] = y; act[nact++] = i;
        if (!pdead && !invuln) {
            x -= px; y -= py;
            if (x > -11 && x < 11 && y > -9 && y < 9) ship_hit();
        }
    }
}

/* ---------------------------------------------------------------- the player */
static void ship_hit(void) {
    if (pdead || invuln) return;
    chain = 0; dirty |= D_CHAIN;
    if (shield) {
        shield = 0; invuln = 60; ses_efekt(sfx_kalkan); dirty |= D_POWER; k_shake(2, 6);
        return;
    }
    ses_efekt(sfx_vuruldu);
    boom(px, py, 1);
    new_fx(px - 8, py + 6);
    if (lives) --lives;
    if (weapon) --weapon;
    if (spdlv) --spdlv;
    nopt = 0;
    pdead = 90; invuln = 0;
    dirty |= D_LIVES | D_POWER;
}

static void fire(void) {
    u8 i, n, k;
    static const s8 vys[3] = { -2, 0, 2 };
    n = weapon == 0 ? 1 : weapon == 1 ? 2 : weapon == 2 ? 3 : 2;
    for (k = 0; k < n; ++k) {
        for (i = 0; i < N_SHOT; ++i) if (!sh_on[i]) break;
        if (i == N_SHOT) break;
        sh_on[i] = 1; sh_kind[i] = weapon == 3;
        sh_x[i] = px + 12; sh_y[i] = py;
        sh_vy[i] = 0;
        if (weapon == 1 || weapon == 3) sh_y[i] = py + (k ? 5 : -5);
        else if (weapon == 2) sh_vy[i] = vys[k];
        ++st_fired;
    }
    for (k = 0; k < nopt; ++k) {
        for (i = 0; i < N_SHOT; ++i) if (!sh_on[i]) break;
        if (i == N_SHOT) break;
        sh_on[i] = 1; sh_kind[i] = 0; sh_vy[i] = 0;
        sh_x[i] = hist_x[(hist_i - 8 * (k + 1)) & 31] + 12; sh_y[i] = hist_y[(hist_i - 8 * (k + 1)) & 31];
    }
    cool = weapon == 3 ? 6 : weapon == 0 ? 9 : 8;
    ses_efekt(weapon == 3 ? sfx_lazer : sfx_ates);
}

static void smart_bomb(void) {
    u8 i;
    --bombs; dirty |= D_BOMBS;
    invuln = 40; k_shake(4, 20);
    ses_efekt(sfx_bomba);
    for (i = 0; i < N_EB; ++i) if (eb_on[i]) { eb_on[i] = 0; debris(eb_x[i] >> 2, eb_y[i] >> 2, 1); }
    for (i = 0; i < N_EN; ++i)
        if (en_type[i]) { if (en_type[i] == EN_SHIELD || en_type[i] == EN_TURRET) hurt_en(i, 3); else kill_en(i); }
    if (bs_on && !bs_dying) { bs_hp -= 8 + sector * 2; bs_flash = 4; dirty |= D_BOSS; }
    k_flash(6);
}

static void get_pu(u8 k) {
    ++st_pu;
    ses_efekt(sfx_guc);
    add_score(5);
    switch (k) {
    case PU_W: if (weapon < 3) ++weapon; else add_score(20); break;
    case PU_S: if (spdlv < 2) ++spdlv; else add_score(10); break;
    case PU_K: shield = 1; break;
    case PU_U: if (nopt < 2) ++nopt; else add_score(10); break;
    case PU_B: if (bombs < 5) ++bombs; else add_score(10); break;
    }
    dirty |= D_POWER | D_BOMBS;
}

static void update_player(void) {
    u8 p = pad[0] | pad[1], spd = 2 + spdlv;
    if (pdead) {
        if (--pdead == 0) {
            if (lives) { px = 30; py = 120; invuln = 120; }
            else pdead = 1;                       /* stays dead: the caller sees lives == 0 */
        }
        return;
    }
    if (p & BTN_UP && py > 18) py -= spd;
    if (p & BTN_DOWN && py < 224) py += spd;
    if (p & BTN_LEFT && px > 4) px -= spd;
    if (p & BTN_RIGHT && px < 280) px += spd;
    hist_i = (hist_i + 1) & 31; hist_x[hist_i] = px; hist_y[hist_i] = py;
    if (cool) --cool;
    if (!cool && (p & BTN_A)) fire();
    if (((pad_new[0] | pad_new[1]) & BTN_B) && bombs) smart_bomb();
    if (invuln) --invuln;
    if (chain_t && --chain_t == 0) { chain = 0; dirty |= D_CHAIN; }
}

/* ---------------------------------------------------------------- shots, bullets, power-ups */
/* the weak point of each boss: x, y, width, height inside its picture */
static const u8 b_core[4][4] = { { 5, 16, 18, 16 }, { 5, 15, 18, 18 }, { 18, 17, 14, 14 }, { 5, 22, 20, 20 } };
static const u8 b_w[4] = { 48, 64, 64, 64 }, b_h[4] = { 48, 48, 48, 64 };

static void update_shots(void) {
    static u8 i, j, n;
    static int dx, dy, sx, sy;
    for (i = 0; i < N_SHOT; ++i) {
        if (!sh_on[i]) continue;
        sx = sh_x[i] += sh_kind[i] ? 10 : 8;
        sy = sh_y[i] += sh_vy[i];
        if (sx > 318 || sy < 10 || sy > 232) { sh_on[i] = 0; continue; }
        for (n = 0; n < nact; ++n) {
            j = act[n];
            dx = ex_[j] - sx;
            if (dx <= -10 || dx >= 12) continue;
            dy = ey_[j] - sy;
            if (dy <= -10 || dy >= 10) continue;
            if (en_type[j] == EN_SHIELD && en_mode[j] == 0) {          /* the shield takes it */
                sh_on[i] = 0; ses_efekt(sfx_kalkan); debris(sx + 8, sy, 1); break;
            }
            if (sh_kind[i]) { if (en_ls[j] == i + 1) continue; en_ls[j] = i + 1; }
            else sh_on[i] = 0;
            ++st_hit;
            hurt_en(j, 1);
            if (!sh_on[i]) break;
        }
        if (sh_on[i] && bs_on && !bs_dying) {
            dx = sx + 10 - bs_x; dy = sy + 8 - bs_y;
            if (dx > 4 && dx < b_w[bs_type] && dy > 0 && dy < b_h[bs_type]) {
                dx -= b_core[bs_type][0]; dy -= b_core[bs_type][1];
                if (dx > -4 && dx < b_core[bs_type][2] + 4 && dy > -4 && dy < b_core[bs_type][3] + 4) {
                    if (sh_kind[i]) { if (bs_ls == i + 1) continue; bs_ls = i + 1; }
                    else sh_on[i] = 0;
                    ++st_hit; --bs_hp; bs_flash = 2; dirty |= D_BOSS;
                    ses_efekt(sfx_isabet);
                    if (!(bs_hp & 3)) debris(sx + 8, sy, 1);
                } else if (!sh_kind[i]) { sh_on[i] = 0; ses_efekt(sfx_kalkan); debris(sx + 8, sy, 1); }
            }
        }
    }
}

static void update_bullets(void) {
    static u8 i;
    static int x, y;
    for (i = 0; i < N_EB; ++i) {
        if (!eb_on[i]) continue;
        x = (eb_x[i] += eb_vx[i]) >> 2; y = (eb_y[i] += eb_vy[i]) >> 2;
        if (x < -16 || x > 330 || y < 8 || y > 236) { eb_on[i] = 0; continue; }
        if (!pdead && !invuln) {
            x -= px + 4; y -= py + 4;
            if (eb_kind[i] ? (x > -7 && x < 7 && y > -6 && y < 6) : (x > -6 && x < 6 && y > -5 && y < 5)) { eb_on[i] = 0; ship_hit(); }
        }
    }
}

static void update_powerups(void) {
    u8 i;
    int x, y;
    for (i = 0; i < N_PU; ++i) {
        if (!pu_on[i]) continue;
        ++pu_t[i];
        pu_x[i] -= (pu_t[i] & 1) ? 1 : 0;
        pu_y[i] += sine[(pu_t[i] >> 2) & 31] >> 3;
        if (pu_x[i] < -16) { pu_on[i] = 0; continue; }
        if (!pdead) {
            x = pu_x[i] - px; y = pu_y[i] - py;
            if (iabs(x) < 14 && iabs(y) < 14) { pu_on[i] = 0; get_pu(pu_kind[i]); }
        }
    }
}

static void update_fx(void) {
    u8 i;
    for (i = 0; i < N_FX; ++i) if (fx_on[i] && ++fx_t[i] >= 16) fx_on[i] = 0;
    for (i = 0; i < N_PAR; ++i)
        if (par_life[i]) { --par_life[i]; par_x[i] += par_vx[i]; par_y[i] += par_vy[i]; }
    for (i = 0; i < N_STK; ++i) {
        stk_x[i] -= 5 + i * 2;
        if (stk_x[i] < -16) { stk_x[i] = 320 + (k_rand() & 31); stk_y[i] = 20 + (k_rand() % 205); }
    }
}

/* ---------------------------------------------------------------- the boss */
static const int b_hp0[4] = { 50, 70, 90, 130 };
/* attacks per phase: pattern A, period A, pattern B, period B (frames) */
static const u8 b_atk[4][3][4] = {
    { { P_FAN3, 80, P_NONE, 0 },     { P_FAN3, 70, P_SPIRAL, 9 },      { P_RING, 70, P_FAN5, 90 } },
    { { P_CURTAIN, 110, P_NONE, 0 }, { P_FAN3, 80, P_CURTAIN, 100 },   { P_SPIRAL, 7, P_CURTAIN, 90 } },
    { { P_DUAL, 60, P_NONE, 0 },     { P_DUAL, 50, P_CURTAIN, 120 },   { P_SPIRAL, 8, P_DUAL, 70 } },
    { { P_FAN5, 80, P_ORB, 120 },    { P_CURTAIN, 100, P_KAMI, 150 },  { P_SPIRAL, 6, P_RING, 80 } } };

#pragma code-name (push, "EKCODE")
static void boss_attack(u8 pat) {
    int cx = bs_x + 8, cy = bs_y + b_h[bs_type] / 2 - 4, y;
    u8 d, k, n;
    switch (pat) {
    case P_FAN3: case P_FAN5:
        n = pat == P_FAN3 ? 3 : 5;
        d = aim16(cx, cy) + 16 - (n >> 1);
        for (k = 0; k < n; ++k) shoot_dir(cx, cy, d + k, 1);
        ses_efekt(sfx_ates);
        break;
    case P_ORB:
        shoot_dir(cx, cy, aim16(cx, cy), 1); shoot_dir(cx, cy - 20, aim16(cx, cy - 20), 1); shoot_dir(cx, cy + 20, aim16(cx, cy + 20), 1);
        break;
    case P_CURTAIN:
        d = k_rand() % 5;
        for (k = 0; k < 7; ++k) if (k != d && k != d + 1) ebullet((bs_x + 4) * 4, (28 + k * 30) * 4, -8, 0, 1);
        ses_efekt(sfx_uyari);
        break;
    case P_SPIRAL: shoot_dir(cx, cy, bs_spin, 0); bs_spin = (bs_spin + 1) & 15; break;
    case P_RING: for (d = 0; d < 16; d += 2) shoot_dir(cx, cy, d + (bs_t & 1), 0); ses_efekt(sfx_ates); break;
    case P_DUAL:
        y = bs_y + 2; d = aim16(cx, y); shoot_dir(cx, y, d, 0); shoot_dir(cx, y, d + 1, 0);
        y = bs_y + b_h[bs_type] - 8; d = aim16(cx, y); shoot_dir(cx, y, d, 0); shoot_dir(cx, y, d + 15, 0);
        ses_efekt(sfx_ates);
        break;
    case P_KAMI: spawn_en(EN_KAMI, cx, cy, 0, 0); break;
    }
}

#pragma code-name (pop)

static void boss_start(u8 s) {
    bs_on = 1; bs_type = s; bs_hp = b_hp0[s]; bs_max = bs_hp; bs_phase = 0; bs_t = 0; bs_dying = 0; bs_flash = 0; bs_ls = 0;
    bs_x = 340; bs_y = 120 - b_h[s] / 2; bs_ta = bs_tb = 40; bs_spin = 0;
    st_boss_t = 0;
    dirty |= D_WAVE | D_BOSS;
}

static void update_boss(void) {
    u8 ph, n;
    int target;
    if (!bs_on) return;
    ++st_boss_t;
    if (bs_dying) {
        if (--bs_dying == 0) {
            new_fx(bs_x + 4, bs_y + 4); new_fx(bs_x + b_w[bs_type] - 20, bs_y + 4);
            new_fx(bs_x + 4, bs_y + b_h[bs_type] - 20); new_fx(bs_x + b_w[bs_type] - 20, bs_y + b_h[bs_type] - 20);
            debris(bs_x + b_w[bs_type] / 2, bs_y + b_h[bs_type] / 2, 3);
            k_shake(4, 20); k_flash(6); ses_efekt(sfx_buyuk);
            bs_on = 0; return;
        }
        if (!(bs_dying & 3)) {
            new_fx(bs_x + (k_rand() % b_w[bs_type]) - 8, bs_y + (k_rand() % b_h[bs_type]) - 8);
            ses_efekt(sfx_patlama); k_shake(3, 10);
            debris(bs_x + (k_rand() % b_w[bs_type]), bs_y + (k_rand() % b_h[bs_type]), 2);
        }
        return;
    }
    ++bs_t;
    target = 320 - b_w[bs_type] - 12;
    if (bs_x > target) { bs_x -= 2; return; }
    bs_y = 120 - b_h[bs_type] / 2 + sine[(bs_t >> 1) & 31] * (bs_type == 0 ? 6 : bs_type == 1 ? 7 : bs_type == 2 ? 5 : 4);
    if (bs_type == 3 && bs_phase == 2) bs_x = target - 16 + sine[(bs_t >> 2) & 31];
    if (bs_flash) --bs_flash;
    if (bs_hp <= 0) {
        bs_dying = 100; k_shake(4, 24); k_flash(6); ses_efekt(sfx_buyuk); ses_sondur(4);
        add_score(100);
        for (n = 0; n < N_EB; ++n) eb_on[n] = 0;
        dirty |= D_BOSS;
        return;
    }
    ph = bs_hp * 3 > bs_max * 2 ? 0 : bs_hp * 3 > bs_max ? 1 : 2;
    if (ph != bs_phase) {
        bs_phase = ph; k_shake(4, 16); k_flash(3); ses_efekt(sfx_uyari);
        for (n = 0; n < N_EB; ++n) eb_on[n] = 0;
        bs_ta = bs_tb = 40;
    }
    if (bs_ta && --bs_ta == 0) { boss_attack(b_atk[bs_type][bs_phase][0]); bs_ta = b_atk[bs_type][bs_phase][1]; }
    if (b_atk[bs_type][bs_phase][3] && bs_tb && --bs_tb == 0) { boss_attack(b_atk[bs_type][bs_phase][2]); bs_tb = b_atk[bs_type][bs_phase][3]; }
    if (!pdead && !invuln && px + 12 > bs_x + 6 && px < bs_x + b_w[bs_type] - 6 && py + 12 > bs_y + 6 && py < bs_y + b_h[bs_type] - 6) ship_hit();
}

static void boss_cells_draw(void) {
    u8 k, n = 0;
    const unsigned char (*c)[4] = b1_cells;
    if (bs_on) {
        switch (bs_type) {
        case 0: c = b1_cells; n = B1_N; break;
        case 1: c = b2_cells; n = B2_N; break;
        case 2: c = b3_cells; n = B3_N; break;
        default: c = b4_cells; n = B4_N; break;
        }
        for (k = 0; k < n; ++k) k_sprite(SPR_BOSS + k, bs_x + c[k][0], bs_y + c[k][1], c[k][2], PAL_BOSS | c[k][3]);
    }
    for (k = n; k < 16; ++k) oam[SPR_BOSS + k].y = 0xF0;
}

/* ---------------------------------------------------------------- drawing */
static const u8 en_pat[10] = { 0, S_saucer, S_dart, S_mine, S_kamikaze, S_turret_l, S_shielded, S_rock_big, S_rock_a, S_layer };
static const u8 en_pal[10] = { 0, PAL_MAG, PAL_GRN, PAL_GRN, PAL_ROK, PAL_GRN, PAL_MAG, PAL_ROK, PAL_ROK, PAL_GRN };
static const u8 pu_pat[5] = { S_pw_w, S_pw_s, S_pw_k, S_pw_u, S_pw_b };
static const u8 fx_pat[4] = { S_boom0, S_boom1, S_boom2, S_boom3 };

static sprite_t *so;
static int tx, ty;
/* write one sprite straight into the OAM shadow (k_sprite without the call) */
#define PUTS(X, Y, P, A) do { tx = (X); ty = (Y); \
    if (tx < 0 || tx >= 320 || ty < 0 || ty >= 240) so->y = 0xF0; \
    else { so->y = ty; so->x = tx; so->pattern = (P); so->attr = (A) | (tx >= 256 ? 0x80 : 0); } } while (0)

static void draw_all(void) {
    static u8 i, t, a;
    static int x, y;
    so = &oam[SPR_SHIP];
    if (pdead || (invuln & 4 && !shield)) so->y = 0xF0;
    else {
        t = S_ship; a = PAL_SHIP;
        if ((pad[0] | pad[1]) & BTN_UP) t = S_ship_up;
        else if ((pad[0] | pad[1]) & BTN_DOWN) { t = S_ship_up; a |= ATTR_FLIPY; }
        PUTS(px, py, t, a);
    }
    so = &oam[SPR_AURA];
    if (shield && !pdead) PUTS(px, py, S_aura, PAL_SHIP | ((frame_count >> 2) & 1 ? 0 : ATTR_FLIPX));
    else so->y = 0xF0;
    so = &oam[SPR_OPT];
    for (i = 0; i < 2; ++i, ++so)
        if (i < nopt && !pdead) PUTS(hist_x[(hist_i - 8 * (i + 1)) & 31] - 2, hist_y[(hist_i - 8 * (i + 1)) & 31] + (i ? 14 : -14), S_option, PAL_SHIP);
        else so->y = 0xF0;
    so = &oam[SPR_SHOT];
    for (i = 0; i < N_SHOT; ++i, ++so) {
        if (sh_on[i]) PUTS(sh_x[i], sh_y[i], sh_kind[i] ? S_laser : S_shot, PAL_FX); else so->y = 0xF0;
    }
    so = &oam[SPR_EN];
    for (i = 0; i < N_EN; ++i, ++so) {
        t = en_type[i];
        if (!t) { so->y = 0xF0; continue; }
        a = en_fl[i] ? PAL_FX : en_pal[t];
        x = en_x[i] >> 2; y = en_y[i] >> 2;
        if (t == EN_SHIELD && en_mode[i]) a |= ATTR_FLIPX;
        if (t == EN_TURRET) {
            if (en_mode[i]) a |= ATTR_FLIPY;
            PUTS(x, y, (frame_count >> 5) & 1 ? S_turret_ul : S_turret_l, a);
        } else if (t == EN_ROCKS && (en_t[i] & 8)) PUTS(x, y, S_rock_a, a | ATTR_FLIPX | ATTR_FLIPY);
        else PUTS(x, y, en_pat[t], a);
    }
    so = &oam[SPR_EB];
    for (i = 0; i < N_EB; ++i, ++so) {
        if (eb_on[i]) PUTS(eb_x[i] >> 2, eb_y[i] >> 2, eb_kind[i] ? S_orb : S_ebul, PAL_FX); else so->y = 0xF0;
    }
    so = &oam[SPR_PU];
    for (i = 0; i < N_PU; ++i, ++so) {
        if (pu_on[i]) PUTS(pu_x[i], pu_y[i], pu_pat[pu_kind[i]], PAL_PWR); else so->y = 0xF0;
    }
    so = &oam[SPR_FX];
    for (i = 0; i < N_FX; ++i, ++so) {
        if (fx_on[i]) PUTS(fx_x[i], fx_y[i], fx_pat[fx_t[i] >> 2], PAL_FX); else so->y = 0xF0;
    }
    so = &oam[SPR_PAR];
    for (i = 0; i < N_PAR; ++i, ++so) {
        if (par_life[i]) PUTS(par_x[i], par_y[i], par_life[i] > 6 ? S_spark : S_bit, PAL_FX); else so->y = 0xF0;
    }
    so = &oam[SPR_STK];
    for (i = 0; i < N_STK; ++i, ++so) PUTS(stk_x[i], stk_y[i], S_streak, PAL_BG);
    boss_cells_draw();
}

/* palette tricks: the ship's flame, the boss's core, the lights of the walls and the nebula */
static void put_col(unsigned c) { PPU_VDATA = (unsigned char)c; PPU_VDATA = c >> 8; }

static void cycle_palettes(void) {
    static const unsigned flame[4][3] = { { 0xFF8, 0xFA2, 0xE52 }, { 0xFFC, 0xFC4, 0xF72 }, { 0xFF6, 0xF92, 0xD42 }, { 0xFFE, 0xFB3, 0xE62 } };
    static const unsigned light[4] = { 0xFA2, 0xFD4, 0xE33, 0xFD4 };
    unsigned f = frame_count >> 2;
    u8 i;
    if (!(frame_count & 3)) {
        k_vaddr(0x5000 + (PAL_SHIP << 5) + 16);
        for (i = 0; i < 3; ++i) put_col(flame[f & 3][i]);
        if (sector >= 2) { k_vaddr(0x5000 + (PAL_WL << 5) + 16); put_col(light[(frame_count >> 4) & 3]); }
        if (sector == 1) { k_vaddr(0x5000 + (PAL_BG << 5) + 14); put_col((frame_count >> 5) & 1 ? 0x70B : 0x608); }
    }
    if (bs_on) {                                    /* the core glows; white when hit */
        k_vaddr(0x5000 + (PAL_BOSS << 5) + 14);
        put_col(bs_flash ? 0xFFF : (frame_count >> 3) & 1 ? 0xF33 : 0xF84);
        put_col(bs_flash ? 0xFFF : 0xFF8);
    }
}

static void screen_fx(void) {
    k_shake_tick();
    k_split_s(14, bgx, 0);
}

/* ---------------------------------------------------------------- one frame of play */
static void pause_game(void) {
    k_print(14, 1, "DURAKLATILDI", 3);
    ses_ses(3);
    do k_wait_frame(); while (!((pad_new[0] | pad_new[1]) & BTN_START));
    ses_ses(15);
    dirty |= D_WAVE;
}

u8 dbg_loops;

static void play_frame(void) {
    k_wait_frame();
    ++dbg_loops;
    if (((pad[0] | pad[1]) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) k_menu();
    if ((pad_new[0] | pad_new[1]) & BTN_START) pause_game();
    if (!bs_dying) bgx = (bgx + 1) & 511;
    screen_fx();
    update_player();
    update_enemies();
    update_shots();
    update_bullets();
    update_powerups();
    update_fx();
    update_boss();
    draw_all();
    hud_update();
    cycle_palettes();
}

/* ---------------------------------------------------------------- waves: tables (dt in 4-frame units, y in pixels) */
typedef struct { u8 dt, type, form, y, n; } wv_t;
#pragma rodata-name (push, "EKDATA")
#define E(dt, type, form, y, n) { dt, type, form, y, n }
#define DROP 0x80
#define WEND { 0, 255, 0, 0, 0 }
#define SEND { 0, 254, 0, 0, 0 }

static const wv_t sec1[] = {
    E(30, EN_SAUCER, F_ONE, 100, 1), E(25, EN_SAUCER, F_ONE, 160, 1), E(25, EN_SAUCER, F_ONE, 60, 1), E(35, EN_DART, F_LINE, 120, 3),
    E(40, EN_SAUCER, F_V | DROP, 110, 3), E(45, EN_DART, F_COL, 50, 4), E(45, EN_SAUCER, F_SINE, 90, 3), E(35, EN_DART, F_LINE, 170, 3), WEND,
    E(25, EN_ROCK, F_ONE, 80, 1), E(20, EN_ROCK, F_ONE, 150, 1), E(25, EN_DART, F_V, 120, 5), E(30, EN_ROCK, F_COL | DROP, 60, 4),
    E(35, EN_SAUCER, F_SNAKE, 120, 5), E(45, EN_ROCK, F_ONE, 100, 1), E(15, EN_ROCK, F_ONE, 180, 1), E(30, EN_SAUCER, F_V, 150, 5), WEND,
    E(25, EN_MINE, F_ONE, 120, 1), E(30, EN_MINE, F_ONE, 70, 1), E(15, EN_MINE, F_ONE, 180, 1), E(35, EN_SAUCER, F_SNAKE | DROP, 90, 6),
    E(45, EN_DART, F_PINCER, 120, 6), E(40, EN_MINE, F_COL, 60, 4), E(40, EN_SAUCER, F_SINE, 150, 4), E(30, EN_ROCK, F_ONE, 110, 1), WEND,
    E(25, EN_TURRET, F_ONE, 208, 1), E(10, EN_TURRET, F_ONE, 30, 1), E(30, EN_KAMI, F_ONE, 120, 1), E(25, EN_ROCK, F_COL, 60, 3), E(30, EN_SAUCER, F_V | DROP, 110, 5),
    E(35, EN_DART, F_PINCER, 120, 8), E(30, EN_KAMI, F_ONE, 80, 1), E(10, EN_KAMI, F_ONE, 170, 1), E(35, EN_MINE, F_COL, 50, 4), E(35, EN_SAUCER, F_SNAKE, 100, 6), SEND };

static const wv_t sec2[] = {
    E(30, EN_SAUCER, F_SINE, 110, 4), E(30, EN_KAMI, F_ONE, 90, 1), E(25, EN_KAMI, F_ONE, 150, 1), E(35, EN_SHIELD, F_ONE | DROP, 120, 1),
    E(40, EN_SAUCER, F_V, 120, 5), E(35, EN_DART, F_PINCER, 120, 6), E(35, EN_SHIELD, F_ONE, 70, 1), E(15, EN_SHIELD, F_ONE, 170, 1), WEND,
    E(25, EN_LAYER, F_ONE, 70, 1), E(30, EN_KAMI, F_LINE, 130, 3), E(40, EN_SAUCER, F_SNAKE, 150, 6), E(35, EN_LAYER, F_ONE | DROP, 170, 1),
    E(40, EN_DART, F_COL, 40, 5), E(35, EN_SHIELD, F_ONE, 110, 1), E(30, EN_KAMI, F_V, 120, 3), WEND,
    E(25, EN_ROCK, F_COL, 60, 3), E(30, EN_SHIELD, F_ONE, 90, 1), E(10, EN_SHIELD, F_ONE, 160, 1), E(35, EN_SAUCER, F_SINE | DROP, 100, 5),
    E(40, EN_KAMI, F_LINE, 100, 4), E(35, EN_LAYER, F_ONE, 120, 1), E(40, EN_DART, F_PINCER, 120, 8), E(30, EN_MINE, F_COL, 50, 4), WEND,
    E(25, EN_SHIELD, F_ONE, 100, 1), E(10, EN_KAMI, F_ONE, 60, 1), E(10, EN_KAMI, F_ONE, 180, 1), E(35, EN_SAUCER, F_V, 120, 7), E(30, EN_LAYER, F_ONE, 70, 1),
    E(10, EN_LAYER, F_ONE | DROP, 170, 1), E(40, EN_KAMI, F_LINE, 120, 5), E(35, EN_SHIELD, F_ONE, 130, 1), E(35, EN_SAUCER, F_SNAKE, 100, 6), E(30, EN_DART, F_PINCER, 120, 8), SEND };

static const wv_t sec3[] = {
    E(20, EN_TURRET, F_ONE, 208, 1), E(15, EN_TURRET, F_ONE, 30, 1), E(30, EN_SAUCER, F_SINE, 110, 4), E(30, EN_TURRET, F_ONE | DROP, 208, 1),
    E(30, EN_DART, F_LINE, 110, 4), E(35, EN_SHIELD, F_ONE, 100, 1), E(15, EN_TURRET, F_ONE, 30, 1), E(35, EN_KAMI, F_LINE, 110, 3), WEND,
    E(25, EN_LAYER, F_ONE, 70, 1), E(20, EN_LAYER, F_ONE, 170, 1), E(30, EN_TURRET, F_ONE, 208, 1), E(20, EN_TURRET, F_ONE, 30, 1), E(30, EN_SAUCER, F_SNAKE | DROP, 110, 6),
    E(40, EN_SHIELD, F_ONE, 80, 1), E(10, EN_SHIELD, F_ONE, 160, 1), E(30, EN_DART, F_PINCER, 120, 6), WEND,
    E(25, EN_ROCK, F_COL, 60, 4), E(30, EN_TURRET, F_ONE, 208, 1), E(10, EN_TURRET, F_ONE, 30, 1), E(30, EN_KAMI, F_V, 120, 5), E(35, EN_LAYER, F_ONE | DROP, 120, 1),
    E(35, EN_SAUCER, F_SINE, 90, 5), E(35, EN_SHIELD, F_ONE, 130, 1), E(35, EN_DART, F_COL, 40, 5), E(30, EN_MINE, F_COL, 60, 4), WEND,
    E(20, EN_TURRET, F_ONE, 208, 1), E(8, EN_TURRET, F_ONE, 30, 1), E(25, EN_KAMI, F_LINE, 90, 4), E(30, EN_LAYER, F_ONE, 70, 1), E(10, EN_LAYER, F_ONE | DROP, 170, 1),
    E(35, EN_SHIELD, F_ONE, 90, 1), E(10, EN_SHIELD, F_ONE, 150, 1), E(35, EN_SAUCER, F_V, 120, 7), E(35, EN_DART, F_PINCER, 120, 8), E(30, EN_TURRET, F_ONE, 208, 1), SEND };

static const wv_t sec4[] = {
    E(25, EN_DART, F_PINCER, 120, 8), E(30, EN_SAUCER, F_V, 120, 5), E(30, EN_KAMI, F_LINE, 100, 3), E(35, EN_SHIELD, F_ONE | DROP, 120, 1),
    E(30, EN_TURRET, F_ONE, 208, 1), E(10, EN_TURRET, F_ONE, 30, 1), E(35, EN_SAUCER, F_SNAKE, 120, 6), E(35, EN_LAYER, F_ONE, 100, 1), WEND,
    E(20, EN_KAMI, F_LINE, 80, 4), E(25, EN_SHIELD, F_ONE, 70, 1), E(10, EN_SHIELD, F_ONE, 170, 1), E(30, EN_ROCK, F_COL | DROP, 50, 4), E(35, EN_DART, F_PINCER, 120, 8),
    E(30, EN_LAYER, F_ONE, 80, 1), E(10, EN_LAYER, F_ONE, 160, 1), E(35, EN_SAUCER, F_SINE, 100, 5), E(35, EN_MINE, F_COL, 50, 4), WEND,
    E(20, EN_TURRET, F_ONE, 208, 1), E(8, EN_TURRET, F_ONE, 30, 1), E(25, EN_KAMI, F_V, 120, 5), E(30, EN_SHIELD, F_ONE, 100, 1), E(30, EN_SAUCER, F_V | DROP, 110, 7),
    E(35, EN_DART, F_COL, 40, 5), E(30, EN_LAYER, F_ONE, 120, 1), E(35, EN_KAMI, F_LINE, 140, 4), E(30, EN_ROCK, F_COL, 60, 4), WEND,
    E(20, EN_DART, F_PINCER, 120, 8), E(25, EN_KAMI, F_LINE, 100, 4), E(25, EN_SHIELD, F_ONE, 90, 1), E(10, EN_SHIELD, F_ONE, 150, 1), E(30, EN_TURRET, F_ONE, 208, 1),
    E(8, EN_TURRET, F_ONE, 30, 1), E(30, EN_SAUCER, F_SNAKE | DROP, 110, 7), E(35, EN_LAYER, F_ONE, 80, 1), E(10, EN_LAYER, F_ONE, 170, 1), E(35, EN_KAMI, F_V, 120, 5),
    E(30, EN_DART, F_PINCER, 120, 8), SEND };

static const wv_t *const scripts[4] = { sec1, sec2, sec3, sec4 };
#pragma rodata-name (pop)

/* ---------------------------------------------------------------- the sector's play */
static void start_sector_play(void) {
    u8 i;
    k_hide_sprites(0);
    clear_pools();
    set_sector_palettes(sector);
    bgx = 0; k_shake(0, 1);
    draw_bg();
    k_split(14, 0, 0);
    px = 30; py = 120; pdead = 0; invuln = 120; chain = 0; chain_t = 0; cool = 0;
    st_fired = st_hit = st_boss_t = 0; st_pu = 0;
    for (i = 0; i < 32; ++i) { hist_x[i] = px; hist_y[i] = py; }
    hist_i = 0;
    wave = 1;
    dirty = 0xFF;
    k_print(0, 0, "PUAN", 1);
    for (i = 0; i < N_STK; ++i) { stk_x[i] = 40 + i * 110; stk_y[i] = 30 + i * 70; }
}

static void wave_banner(u8 w) {
    u8 i;
    wave = w; dirty |= D_WAVE;
    ses_efekt(sfx_dalga);
    for (i = 0; i < 60; ++i) play_frame();
}

static u8 play_sector(void) {     /* 1: the boss is beaten, 0: the last ship is gone */
    const wv_t *sp = scripts[sector];
    unsigned timer;
    u8 state = 0, i;
    start_sector_play();
    ses_muzik(sector == 1 ? mus_sek2 : sector == 2 ? mus_sek3 : sector == 3 ? mus_sek4 : mus_sek1);
    fade_to(0, 8);
    timer = sp->dt * 4;
    if (dbg_boss) state = 5;
    for (;;) {
        play_frame();
        if (pdead == 1 && !lives) { wait(40); return 0; }
        switch (state) {
        case 0:                                /* the script runs */
            if (timer) { --timer; break; }
            if (sp->type == 255) { state = 1; timer = 300; ++sp; break; }
            if (sp->type == 254) { state = 5; break; }
            spawn_form(sp->type, sp->form & 15, sp->y, sp->n, sp->form & DROP);
            ++sp;
            timer = sp->dt * 4;
            break;
        case 1:                                /* a wave is over: wait until the screen is empty */
            if (timer) --timer;
            if (!en_count() || !timer) { state = 2; timer = 60; }
            break;
        case 2:
            if (timer) { --timer; break; }
            wave_banner(wave + 1);
            state = 0; timer = sp->dt * 4;
            break;
        case 5:                                /* the last enemies, then the warning */
            if (dbg_boss || !en_count()) { state = 6; timer = 150; ses_sondur(3); k_print(5, 1, "!! DIKKAT: BOSS YAKLASIYOR !!", 3); }
            break;
        case 6:                                /* WARNING */
            if (!(timer & 31)) ses_efekt(sfx_uyari);
            if (--timer == 0) {
                dirty |= D_WAVE;
                boss_start(sector); ses_muzik(mus_boss);
                state = 7;
            }
            break;
        case 7:                                /* the boss fight */
            if (!bs_on) {
                for (i = 0; i < 20; ++i) play_frame();
                return 1;
            }
            break;
        }
    }
}

/* ---------------------------------------------------------------- screens (code and strings in the extra data) */
#pragma code-name (push, "EKCODE")
#pragma rodata-name (push, "EKDATA")
static void sky(void) {                        /* a clean starry screen for cards and menus */
    k_hide_sprites(0);
    k_split(0, 0, 0); k_scroll(0, 0);
    k_clear_map();
    no_decor = 1;
    draw_bg_rect(0, 0, 40, 30);
    no_decor = 0;
}

static void sector_card(void) {
    static const char *const nm[4] = { "SEKTOR 1", "SEKTOR 2", "SEKTOR 3", "SEKTOR 4" };
    set_sector_palettes(sector);
    sky();
    big_reset();
    big_center(9, nm[sector]);
    k_print(20 - (big_len(sec_name[sector]) >> 1), 14, sec_name[sector], 1);
    ses_muzik(mus_kart);
    fade_to(0, 8);
    wait(120);
    fade_to(8, 0);
}

static void results(void) {
    unsigned pct, secs, b1, b2, b3, left, add;
    u8 i;
    k_hide_sprites(0);
    ses_sondur(2);
    fade_to(8, 0);
    pct = st_fired ? (unsigned)((unsigned long)st_hit * 100 / st_fired) : 0;
    if (pct > 100) pct = 100;
    secs = st_boss_t / 60;
    b1 = pct * 2; b2 = st_pu * 10; b3 = secs < 60 ? (60 - secs) * 2 : 0;
    sky();
    big_reset();
    big_center(3, "SEKTOR TAMAM");
    panel(5, 9, 30, 13);
    k_print(8, 11, "ISABET ORANI", 2); k_print_num(23, 11, pct, 3, 0); k_print(26, 11, "%", 0);
    k_print(8, 13, "TOPLANAN GUC", 2); k_print_num(23, 13, st_pu, 3, 0);
    k_print(8, 15, "BOSS SURESI", 2); k_print_num(23, 15, secs, 3, 0); k_print(26, 15, "SN", 0);
    k_print(8, 18, "PUAN", 1); k_print_num(23, 18, score, 5, 0); k_print(28, 18, "0", 0);
    ses_muzik(mus_sonuc);
    fade_to(0, 8);
    wait(30);
    k_print(29, 11, "+", 1); k_print_num(30, 11, b1, 3, 1); ses_efekt(sfx_bonus); wait(30);
    k_print(29, 13, "+", 1); k_print_num(30, 13, b2, 3, 1); ses_efekt(sfx_bonus); wait(30);
    k_print(29, 15, "+", 1); k_print_num(30, 15, b3, 3, 1); ses_efekt(sfx_bonus); wait(30);
    left = b1 + b2 + b3;
    add = left / 20 + 1;
    for (i = 0; left; ++i) {
        if (add > left) add = left;
        left -= add; score += add;
        if (score > 65000U) score = 65000U;
        k_print_num(23, 18, score, 5, 0);
        if (!(i & 1)) ses_efekt(sfx_tik);
        k_wait_frame();
    }
    k_print(14, 20, "SHIFT: DEVAM", 1);
    wait(20);
    press_a();
    ses_sondur(4);
    fade_to(8, 0);
}

static void typewriter(u8 x, u8 y, const char *s) {
    char buf[2];
    u8 skip = 0;
    buf[1] = 0;
    for (; *s; ++s, ++x) {
        buf[0] = *s;
        k_print(x, y, buf, 0);
        if (*s != ' ' && !skip) { ses_efekt(sfx_tik); k_wait_frame(); if ((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)) skip = 1; }
    }
}

static void story(void) {
    sector = 0; set_sector_palettes(0);
    sky();
    panel(3, 5, 34, 17);
    k_print(6, 7, "GALAKSININ SON MUHAFIZISIN.", 1);
    fade_to(0, 8);
    typewriter(6, 10, "ANA GEMI DORT SEKTORU TEK TEK");
    typewriter(6, 12, "ISGAL ETTI: ASTEROIT KUSAGI,");
    typewriter(6, 14, "MOR BULUTSU, MADEN ISTASYONU.");
    typewriter(6, 17, "ONLARI GERI AL, ANA GEMIYI");
    typewriter(6, 19, "YOK ET. SON UMUT SENSIN.");
    wait(10);
    press_a();
    fade_to(8, 0);
}

static void hs_entry(void) {
    char name[3];
    unsigned long puan = (unsigned long)score * 10;
    signed char sira = rekor_sira(3, puan);
    if (sira < 0) return;
    sector = 0; set_sector_palettes(0);
    sky();
    ses_muzik(mus_zafer);
    fade_to(0, 8);
    name[0] = name[1] = name[2] = 'A';
    rekor_isim_gir(name, puan, sira, 1);
    rekor_ekle(3, sira, name, puan);
    fade_to(8, 0);
    sky();
    big_reset();
    big_center(3, "REKOR TABLOSU");
    rekor_goster(3, 14, 12, 0);
    fade_to(0, 8);
    wait(30);
    press_a();
    fade_to(8, 0);
}

static u8 continue_screen(void) {
    u8 n = 9, t = 0;
    ses_muzik(mus_bitti);
    k_hide_sprites(0);
    panel(8, 10, 24, 9);
    k_print(15, 12, "OYUN BITTI", 3);
    k_print(11, 14, continues ? "DEVAM?  SHIFT" : "DEVAM HAKKI YOK", continues ? 1 : 3);
    k_print(11, 16, "DEVAM HAKKI:", 0); k_print_num(24, 16, continues, 1, 2);
    for (;;) {
        k_wait_frame();
        if (++t == 60) { t = 0; if (--n == 0) return 0; ses_efekt(sfx_tik); }
        k_print_num(26, 14, n, 1, 3);
        if (continues && ((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START))) { --continues; return 1; }
    }
}

static void ending(void) {
    u8 i, j;
    k_hide_sprites(0);
    ses_muzik(mus_zafer);
    sector = 0; set_sector_palettes(0);
    sky();
    big_reset();
    big_center(4, "ZAFER!");
    fade_to(0, 8);
    for (i = 0; i < 120; ++i) {
        k_sprite(0, 140 + (i & 3), 120 + ((i >> 4) & 1), S_ship, PAL_SHIP);
        if (!(i & 15)) { new_fx(40 + (k_rand() % 220), 60 + (k_rand() % 120)); ses_efekt(sfx_patlama); }
        update_fx(); cycle_palettes();
        for (j = 0; j < N_FX; ++j) k_sprite(SPR_FX + j, fx_on[j] ? fx_x[j] : -32, fx_y[j], fx_pat[fx_t[j] >> 2], PAL_FX);
        k_wait_frame();
    }
    k_hide_sprites(0);
    panel(4, 10, 32, 13);
    typewriter(7, 12, "ANA GEMI DUSTU. GALAKSI");
    typewriter(7, 14, "SENIN SAYENDE OZGUR.");
    typewriter(7, 17, "YILDIZ MUHAFIZI TASARIM");
    typewriter(7, 19, "VE YAPIM: AMIRAL 64 EKIBI");
    wait(30);
    press_a();
    fade_to(8, 0);
}

static void title(void) {
    u8 f = 0, i;
    sector = 0; set_sector_palettes(0);
    sky();
    clear_pools();
    big_reset();
    big_center(3, "YILDIZ");
    big_center(6, "MUHAFIZI");
    k_print(10, 11, "SON GALAKSI MUHAFIZI", 2);
    k_print(11, 13, "OKLAR: GEMIYI SUR", 0);
    k_print(7, 15, "SHIFT: ATES  CTRL: BOMBA", 0);
    k_print(13, 17, "REKOR TABLOSU", 1);
    for (i = 0; i < 3; ++i) {
        char nm[4];
        nm[3] = 0; rekor_isim(3, i, nm);
        k_print_num(11, 19 + 2 * i, i + 1, 1, 2); k_print(13, 19 + 2 * i, nm, 0);
        k_print_num(18, 19 + 2 * i, (unsigned)(rekor_puan(3, i) / 10), 5, 0); k_print(23, 19 + 2 * i, "0", 0);
    }
    k_print(11, 25, "SPACE/ENTER: BASLA", 1);
    ses_muzik(mus_baslik);
    fade_to(0, 8);
    for (;;) {
        k_wait_frame(); ++f;
        if (dbg_sector) return;
        cycle_palettes();
        k_sprite(0, (f * 2) % 340 - 20, 216 + (sine[(f >> 2) & 31] >> 2), S_ship, PAL_SHIP);
        for (i = 0; i < 2; ++i) k_sprite(1 + i, 330 - (f * (2 + i)) % 360, 218 + i * 10, i ? S_dart : S_saucer, i ? PAL_GRN : PAL_MAG);
        if (((pad[0] | pad[1]) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) k_menu();
        if ((pad_new[0] | pad_new[1]) & (BTN_START | BTN_A)) break;
    }
    ses_efekt(sfx_secim);
    ses_sondur(3);
    fade_to(8, 0);
    k_scroll(0, 0);
}

static void new_game(void) {
    lives = 3; weapon = 0; spdlv = 0; shield = 0; nopt = 0; bombs = 3; score = 0; continues = 2;
}

static void run_game(void) {
    u8 skip_story = dbg_sector != 0;
    sector = dbg_sector ? dbg_sector - 1 : 0;
    dbg_sector = 0;
    new_game();
    if (!skip_story) story();
    while (sector < 4) {
        sector_card();
        while (!play_sector()) {
            if (!continue_screen()) goto over;
            lives = 3; weapon = 0; spdlv = 0; nopt = 0; shield = 0; bombs = 3;
            fade_to(8, 0);
            sector_card();
        }
        fade_to(8, 0);
        results();
        ++sector;
    }
    ending();
over:
    hs_entry();
}

#pragma rodata-name (pop)
#pragma code-name (pop)

void main(void) {
    static const u8 slots[12] = { 0, 4, 8, 12, 16, 20, 24, 28, 224, 228, 232, 236 };
    k_ek_yukle();
    k_init();
    PPU_CTRL = 0;
    k_vunpack(TILE_BASE * 32, tiles_data);
    k_vunpack(0x2000, sprites_data);
    big_init(slots, 12, PAL_BIG);
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR | CTRL_RASTER;
    k_seed(0xBEEF);
    rekor_baslat(3, 30000UL);
    for (;;) {
        title();
        run_game();
    }
}
