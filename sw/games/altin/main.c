/* ALTIN KANCA: 1-2 player mining game for AMIRAL 64.
 * Swinging hook (-60..+60 deg): hold A to extend rope, release A to retract.
 * Grab gold, diamonds, mystery bags, moles; avoid heavy rocks and explosive TNT barrels.
 * B throws dynamite to blow up a heavy caught object. Shop between stages.
 * Modes: 1 OYUNCU, 2P KARSILIKLI (first to 3 rounds, rope collision!), 2P ORTAK (shared cash).
 * Loaded at $0400 with EKDATA (art + music) at $B000. High score slot 8 (rekor.h). */
#include "konsol.h"
#include "bigtext.h"
#include "ses.h"
#include "fade.h"
#include "kutu.h"
#include "rekor.h"
#include "durak.h"
#pragma static-locals (on)
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#include "muzik.h"
#pragma rodata-name (pop)

/* Palettes */
#define PAL_SKY   4
#define PAL_STR   5
#define PAL_GOLD  6
#define PAL_ROCK  7
#define PAL_GEM   8
#define PAL_P1    9
#define PAL_P2    10
#define PAL_HOOK  11
#define PAL_FX    12
#define PAL_BIG   13
#define PAL_UI    14

/* Screens */
#define SCR_TITLE 0
#define SCR_PLAY  1
#define SCR_SHOP  2
#define SCR_OVER  3
#define SCR_WIN   4

/* Modes */
#define MODE_1P   0
#define MODE_2VS  1
#define MODE_2CO  2

/* Hook states */
#define H_SWING   0
#define H_EXTEND  1
#define H_RETRACT 2

/* Object types */
#define OBJ_NONE   0
#define OBJ_GOLD_S 1
#define OBJ_GOLD_M 2
#define OBJ_GOLD_L 3
#define OBJ_DIAM   4
#define OBJ_ROCK_S 5
#define OBJ_ROCK_L 6
#define OBJ_BONE   7
#define OBJ_BAG    8
#define OBJ_TNT    9
#define OBJ_MOLE   10   /* virtual carried type for caught mole */
#define OBJ_MOLED  11   /* caught mole with diamond */

#define MAX_OBJ   22
#define MAX_MOLE  3
#define PIVOT_Y   58
#define MIN_LEN   14
#define MAX_LEN   208
#define REKOR_SLOT 8

/* Globals (some read/written by test_sw.py) */
unsigned int loops;
unsigned char screen;
unsigned char mode;
unsigned char stage;
unsigned char theme;
unsigned int money[2];
unsigned int goal;
unsigned char timer_sec;
unsigned char timer_sub;
unsigned char wins[2];
unsigned char vs_round;
unsigned char dyn[2];
unsigned char buff_pwr, buff_clv, buff_pol, buff_bok;
unsigned char dbg_seed;
unsigned char story_seen;

/* Hook state per player (0 = P1, 1 = P2) */
unsigned char h_state[2];
signed char h_ang[2];          /* -60 .. +60 degrees */
signed char h_dir[2];          /* +1 or -1 */
unsigned char h_ang_sub[2];
unsigned int h_len4[2];        /* rope length in quarter-pixels */
unsigned int h_len[2];         /* rope length in pixels */
unsigned int h_pivx[2];        /* pulley pivot X in pixels */
signed char h_grab[2];         /* -1 none, 0..MAX_OBJ-1 object, 100+m mole */
unsigned char h_carry[2];      /* OBJ_* type currently held */
unsigned int h_cval[2];        /* value of held item */
unsigned char h_cspeed[2];     /* retract speed (quarter-pixels/frame) */
unsigned char h_cheer[2];      /* miner cheer timer */
unsigned char h_strain[2];     /* heavy pull indicator */

/* Stationary underground objects (drawn on BG tilemap) */
unsigned char ob_type[MAX_OBJ];
unsigned char ob_tx[MAX_OBJ];  /* top-left tile X (1..37) */
unsigned char ob_ty[MAX_OBJ];  /* top-left tile Y (9..27) */
unsigned char ob_w[MAX_OBJ];   /* width in tiles: 2 or 4 */

/* Moving moles (sprites) */
unsigned char ml_on[MAX_MOLE];
unsigned int ml_x[MAX_MOLE];
unsigned char ml_y[MAX_MOLE];
signed char ml_dx[MAX_MOLE];
unsigned char ml_diam[MAX_MOLE];

/* Explosions & flying coin FX */
unsigned char ex_t, ex_x, ex_y;
unsigned char co_t, co_sx, co_sy, co_tx, co_ty;
unsigned char sp_t, sp_x, sp_y;
unsigned char msg_t;
char msg_buf[14];
unsigned char anim_f;
unsigned char has_flow;

/* Shop state */
unsigned int shop_price[5];
unsigned char shop_bought[5];
unsigned char shop_sel;

/* Bigtext tile slots (0..31 = 8 slots + 220..251 = 8 slots = 16 slots) */
static const unsigned char big_slots[16] = {
    0, 4, 8, 12, 16, 20, 24, 28,
    220, 224, 228, 232, 236, 240, 244, 248
};

/* sin(0..60) * 128 and cos(0..60) * 128 */
static const unsigned char sin_tab[61] = {
      0,  2,  4,  7,  9, 11, 13, 16, 18, 20,
     22, 24, 27, 29, 31, 33, 35, 37, 40, 42,
     44, 46, 48, 50, 52, 54, 56, 58, 60, 62,
     64, 66, 68, 70, 72, 73, 75, 77, 79, 81,
     82, 84, 86, 87, 89, 90, 92, 93, 95, 96,
     98, 99,101,102,104,105,106,107,109,110,111
};
static const unsigned char cos_tab[61] = {
    128,128,128,128,128,128,127,127,127,126,
    126,126,125,125,124,124,123,122,122,121,
    120,119,119,118,117,116,115,114,113,112,
    111,110,109,107,106,105,104,102,101, 99,
     98, 97, 95, 94, 92, 91, 89, 87, 86, 84,
     82, 81, 79, 77, 75, 74, 72, 70, 68, 66, 64
};

/* Theme names */
static const char *const theme_names[3] = {
    "TOPRAK DAMAR", "KRISTAL MAGARA", "LAV CEKIRDEGI"
};

/* Shop item names & descriptions */
static const char *const sh_names[5] = {
    "DINAMIT", "GUC IKSIRI", "SANS YONCASI", "ELMAS CILASI", "TAS BILGISI"
};
static const char *const sh_desc[5] = {
    "B ILE AGIR YUKU PATLATIR",
    "AGIR NESNELERI HIZLI CEKER",
    "CUVALDAN DAHA IYI ODUL CIKAR",
    "ELMASLAR YUZDE 50 DAHA DEGERLI",
    "TASLAR UC KAT DAHA DEGERLI"
};

/* ---------------------------------------------------------------- helpers */
static void load_theme_pals(unsigned char th) {
    const unsigned *pt = th == 0 ? pal_txt1 : th == 1 ? pal_txt2 : pal_txt3;
    const unsigned *ps = th == 0 ? pal_sky1 : th == 1 ? pal_sky2 : pal_sky3;
    const unsigned *pr = th == 0 ? pal_str1 : th == 1 ? pal_str2 : pal_str3;
    unsigned tpal[2];
    tpal[0] = pt[0]; tpal[1] = pt[1]; k_palette(0, tpal, 2);
    tpal[1] = pt[2]; k_palette(1, tpal, 2);
    tpal[1] = pt[3]; k_palette(2, tpal, 2);
    tpal[1] = pt[4]; k_palette(3, tpal, 2);
    k_palette(PAL_SKY, ps, 16);
    k_palette(PAL_STR, pr, 16);
}

static void load_common_pals(void) {
    k_palette(PAL_GOLD, pal_gold, 16);
    k_palette(PAL_ROCK, pal_rock, 16);
    k_palette(PAL_GEM,  pal_gem,  16);
    k_palette(PAL_P1,   pal_p1,   16);
    k_palette(PAL_P2,   pal_p2,   16);
    k_palette(PAL_HOOK, pal_hook, 16);
    k_palette(PAL_FX,   pal_fx,   16);
    k_palette(PAL_BIG,  pal_big,  16);
    k_palette(PAL_UI,   pal_ui,   16);
}

static void put_big(unsigned char tx, unsigned char ty, unsigned char t, unsigned char pal) {
    unsigned a = 0x4000 + ((unsigned)ty << 7) + ((unsigned)tx << 1);
    k_vaddr(a); PPU_VDATA = t; PPU_VDATA = pal; PPU_VDATA = t + 1; PPU_VDATA = pal;
    k_vaddr(a + 128); PPU_VDATA = t + 2; PPU_VDATA = pal; PPU_VDATA = t + 3; PPU_VDATA = pal;
}

static void draw_frame(unsigned char x, unsigned char y, unsigned char w, unsigned char h) {
    unsigned char i, j;
    k_tile(x, y, T_fr_tl, PAL_UI);
    k_tile(x + w - 1, y, T_fr_tr, PAL_UI);
    k_tile(x, y + h - 1, T_fr_bl, PAL_UI);
    k_tile(x + w - 1, y + h - 1, T_fr_br, PAL_UI);
    for (i = 1; i < w - 1; ++i) {
        k_tile(x + i, y, T_fr_t, PAL_UI);
        k_tile(x + i, y + h - 1, T_fr_b, PAL_UI);
    }
    for (j = 1; j < h - 1; ++j) {
        k_tile(x, y + j, T_fr_l, PAL_UI);
        k_tile(x + w - 1, y + j, T_fr_r, PAL_UI);
        k_fill_tiles(x + 1, y + j, w - 2, 1, ' ', 0);
    }
}

static void print_center(unsigned char y, const char *s, unsigned char pal) {
    unsigned char len = 0;
    const char *p = s;
    while (*p++) ++len;
    k_print((40 - len) >> 1, y, s, pal);
}

static unsigned char strata_tile(unsigned char x, unsigned char y) {
    unsigned char v = (x * 7 + y * 13) & 1;
    if (has_flow && (y == 16 || y == 17)) return T_flow0 + ((x + (anim_f >> 3)) & 1);
    if (y == 14) return T_seam1;
    if (y == 22) return T_seam2;
    if (y < 14) return T_dirt0 + v;
    if (y < 22) return T_mid0 + v;
    return T_deep0 + v;
}

static void restore_strata(unsigned char tx, unsigned char ty, unsigned char w, unsigned char h) {
    unsigned char x, y;
    for (y = ty; y < ty + h; ++y)
        for (x = tx; x < tx + w; ++x)
            k_tile(x, y, strata_tile(x, y), PAL_STR);
}

static void draw_obj_bg(unsigned char i) {
    unsigned char t = ob_type[i], tx = ob_tx[i], ty = ob_ty[i];
    switch (t) {
    case OBJ_GOLD_S: put_big(tx, ty, T_gold_s, PAL_GOLD); break;
    case OBJ_GOLD_M: put_big(tx, ty, T_gold_m, PAL_GOLD); break;
    case OBJ_GOLD_L:
        put_big(tx,     ty,     T_gold_l_0, PAL_GOLD);
        put_big(tx + 2, ty,     T_gold_l_1, PAL_GOLD);
        put_big(tx,     ty + 2, T_gold_l_2, PAL_GOLD);
        put_big(tx + 2, ty + 2, T_gold_l_3, PAL_GOLD);
        break;
    case OBJ_DIAM:   put_big(tx, ty, T_diamond, PAL_GEM); break;
    case OBJ_ROCK_S: put_big(tx, ty, T_rock_s, PAL_ROCK); break;
    case OBJ_ROCK_L: put_big(tx, ty, T_rock_l, PAL_ROCK); break;
    case OBJ_BONE:   put_big(tx, ty, T_bone, PAL_GOLD); break;
    case OBJ_BAG:    put_big(tx, ty, T_bag, PAL_GOLD); break;
    case OBJ_TNT:    put_big(tx, ty, T_tnt, PAL_ROCK); break;
    }
}

static void draw_mine_bg(void) {
    unsigned char x, y;
    k_clear_map();
    /* Row 0..2: dark HUD header (backdrop) */
    /* Row 3..6: sky gradient + clouds */
    k_fill_tiles(0, 3, 40, 1, T_sky0, PAL_SKY);
    k_fill_tiles(0, 4, 40, 1, T_sky1, PAL_SKY);
    k_fill_tiles(0, 5, 40, 2, T_sky2, PAL_SKY);
    /* Decorative clouds on row 4 */
    k_tile(5, 4, T_cld_l, PAL_SKY); k_tile(6, 4, T_cld_m, PAL_SKY); k_tile(7, 4, T_cld_r, PAL_SKY);
    k_tile(31, 4, T_cld_l, PAL_SKY); k_tile(32, 4, T_cld_m, PAL_SKY); k_tile(33, 4, T_cld_r, PAL_SKY);
    /* Row 7: surface crust */
    for (x = 0; x < 40; ++x) k_tile(x, 7, T_surf0 + (x & 1), PAL_SKY);
    /* Winch(es) on rows 5-6 + wooden support beam on row 7 */
    if (mode == MODE_1P) {
        put_big(18, 5, T_winch_l, PAL_SKY);
        put_big(20, 5, T_winch_r, PAL_SKY);
        k_fill_tiles(16, 7, 8, 1, T_beam, PAL_SKY);
    } else {
        put_big(11, 5, T_winch_l, PAL_SKY);
        put_big(13, 5, T_winch_r, PAL_SKY);
        k_fill_tiles(9, 7, 8, 1, T_beam, PAL_SKY);
        put_big(25, 5, T_winch_l, PAL_SKY);
        put_big(27, 5, T_winch_r, PAL_SKY);
        k_fill_tiles(23, 7, 8, 1, T_beam, PAL_SKY);
    }
    /* Rows 8..29: layered underground strata */
    for (y = 8; y < 30; ++y)
        for (x = 0; x < 40; ++x)
            k_tile(x, y, strata_tile(x, y), PAL_STR);
}

static void draw_hud(void) {
    /* Row 1 only (row 0 empty, row 2 empty) */
    if (mode == MODE_1P) {
        k_print(1, 1, "PARA:", 1);
        k_print_num(6, 1, money[0], 5, 0);
        k_print(12, 1, "HEDEF:", 2);
        k_print_num(18, 1, goal, 5, 0);
        k_print(24, 1, "BOL:", 1);
        k_print_num(28, 1, stage, 2, 0);
        k_print(31, 1, "SURE:", timer_sec <= 10 ? 3 : 2);
        k_print_num(36, 1, timer_sec, 2, timer_sec <= 10 ? 3 : 0);
    } else if (mode == MODE_2VS) {
        k_print(1, 1, "1P:", 2);
        k_print_num(4, 1, money[0], 5, 0);
        k_print(10, 1, "2P:", 3);
        k_print_num(13, 1, money[1], 5, 0);
        k_print(20, 1, "TUR", 1);
        k_print_num(23, 1, vs_round, 1, 1);
        k_print_num(25, 1, wins[0], 1, 2);
        k_print(26, 1, "-", 0);
        k_print_num(27, 1, wins[1], 1, 3);
        k_print(31, 1, "SURE:", timer_sec <= 10 ? 3 : 2);
        k_print_num(36, 1, timer_sec, 2, timer_sec <= 10 ? 3 : 0);
    } else {
        k_print(1, 1, "KASA:", 1);
        k_print_num(6, 1, money[0], 5, 0);
        k_print(12, 1, "HEDEF:", 2);
        k_print_num(18, 1, goal, 5, 0);
        k_print(24, 1, "BOL:", 1);
        k_print_num(28, 1, stage, 2, 0);
        k_print(31, 1, "SURE:", timer_sec <= 10 ? 3 : 2);
        k_print_num(36, 1, timer_sec, 2, timer_sec <= 10 ? 3 : 0);
    }
    /* Dynamite icons on row 3 (row 2 is empty; inset from left/right edges) */
    k_tile(2, 3, T_ic_dyn, PAL_UI);
    k_print_num(3, 3, dyn[0], 1, 1);
    if (mode != MODE_1P) {
        k_tile(35, 3, T_ic_dyn, PAL_UI);
        k_print_num(36, 3, dyn[1], 1, 3);
    }
    k_seg_number(money[0]);
}

/* ---------------------------------------------------------------- stage generation */
static unsigned char obj_overlaps(unsigned char tx, unsigned char ty, unsigned char w) {
    unsigned char i;
    for (i = 0; i < MAX_OBJ; ++i) {
        if (!ob_type[i]) continue;
        if (tx + w > ob_tx[i] && ob_tx[i] + ob_w[i] > tx &&
            ty + w > ob_ty[i] && ob_ty[i] + ob_w[i] > ty)
            return 1;
    }
    return 0;
}

static void add_obj(unsigned char type, unsigned char tx, unsigned char ty) {
    unsigned char i, w = (type == OBJ_GOLD_L) ? 4 : 2;
    if (tx < 2) tx = 2;
    if (tx + w > 38) tx = 38 - w;
    if (ty < 10) ty = 10;
    if (ty + w > 28) ty = 28 - w;
    if (obj_overlaps(tx, ty, w)) return;
    for (i = 0; i < MAX_OBJ; ++i) {
        if (!ob_type[i]) {
            ob_type[i] = type; ob_tx[i] = tx; ob_ty[i] = ty; ob_w[i] = w;
            return;
        }
    }
}

/* Hand-crafted template anchors per theme, plus seeded random fill */
static void generate_stage(void) {
    unsigned char i, k, t, tx, ty, n_moles;
    unsigned int sd;
    for (i = 0; i < MAX_OBJ; ++i) ob_type[i] = OBJ_NONE;
    for (i = 0; i < MAX_MOLE; ++i) ml_on[i] = 0;

    theme = ((stage - 1) / 3) % 3;
    has_flow = ((stage % 3) == 0) ? 1 : 0;
    sd = dbg_seed ? ((unsigned int)dbg_seed * 137 + stage * 31) : (0x1234 + (unsigned int)stage * 0x5A3 + (unsigned int)vs_round * 97);
    k_seed(sd);

    /* Hand-crafted reliable anchors (ensures good layout & deterministic targets for tests) */
    if (theme == 0) {
        /* Toprak Damar: reachable medium gold right below center, giant gold deep left/right, rock & bag */
        add_obj(OBJ_GOLD_M, 19, 13);
        add_obj(OBJ_GOLD_L, 7, 22);
        add_obj(OBJ_GOLD_L, 28, 22);
        add_obj(OBJ_ROCK_L, 14, 17);
        add_obj(OBJ_BAG, 25, 16);
        add_obj(OBJ_GOLD_S, 11, 12);
        add_obj(OBJ_GOLD_S, 27, 12);
        add_obj(OBJ_TNT, 19, 21);
        add_obj(OBJ_DIAM, 4, 24);
    } else if (theme == 1) {
        /* Kristal Magara: rich diamonds, rocks guarding them, TNT */
        add_obj(OBJ_GOLD_M, 19, 13);
        add_obj(OBJ_DIAM, 9, 18);
        add_obj(OBJ_DIAM, 29, 19);
        add_obj(OBJ_GOLD_L, 18, 23);
        add_obj(OBJ_ROCK_L, 12, 15);
        add_obj(OBJ_ROCK_L, 25, 15);
        add_obj(OBJ_TNT, 14, 22);
        add_obj(OBJ_BAG, 22, 18);
    } else {
        /* Lav Cekirdegi: giant golds, diamonds, explosive barrels */
        add_obj(OBJ_GOLD_M, 19, 13);
        add_obj(OBJ_GOLD_L, 6, 21);
        add_obj(OBJ_GOLD_L, 29, 21);
        add_obj(OBJ_DIAM, 18, 25);
        add_obj(OBJ_DIAM, 33, 15);
        add_obj(OBJ_TNT, 12, 18);
        add_obj(OBJ_TNT, 25, 18);
        add_obj(OBJ_BAG, 15, 14);
    }

    /* Seeded random distribution for remaining objects */
    for (k = 0; k < 28; ++k) {
        t = k_rand() & 15;
        if (t < 3) t = OBJ_GOLD_S;
        else if (t < 6) t = OBJ_GOLD_M;
        else if (t < 7) t = OBJ_GOLD_L;
        else if (t < 9) t = OBJ_ROCK_S;
        else if (t < 11) t = OBJ_ROCK_L;
        else if (t < 12) t = OBJ_BONE;
        else if (t < 13) t = OBJ_BAG;
        else if (t < 14 && stage >= 2) t = OBJ_TNT;
        else t = OBJ_DIAM;
        tx = 2 + (k_rand() % 33);
        ty = 11 + (k_rand() % 15);
        add_obj(t, tx, ty);
    }

    /* Moles (stage >= 2 or theme >= 1, or 1 mole in stage 1 deep) */
    n_moles = stage == 1 ? 1 : (stage <= 3 ? 2 : 3);
    for (i = 0; i < n_moles; ++i) {
        ml_on[i] = 1;
        ml_x[i] = 48 + (unsigned int)i * 96;
        ml_y[i] = 116 + i * 38;
        ml_dx[i] = (i & 1) ? -1 : 1;
        ml_diam[i] = (i == 0 && (stage >= 2 || (k_rand() & 1))) ? 1 : 0;
    }
}

static void init_hooks(void) {
    unsigned char p;
    for (p = 0; p < 2; ++p) {
        h_state[p] = H_SWING;
        h_ang[p] = p == 0 ? -40 : 40;
        h_dir[p] = p == 0 ? 1 : -1;
        h_ang_sub[p] = 0;
        h_len[p] = MIN_LEN;
        h_len4[p] = MIN_LEN * 4;
        h_grab[p] = -1;
        h_carry[p] = OBJ_NONE;
        h_cval[p] = 0;
        h_cspeed[p] = 16;
        h_cheer[p] = 0;
        h_strain[p] = 0;
    }
    if (mode == MODE_1P) {
        h_pivx[0] = 160;
    } else {
        h_pivx[0] = 104;
        h_pivx[1] = 216;
    }
}

static void start_stage(void) {
    unsigned char i;
    generate_stage();
    init_hooks();
    timer_sec = 60;
    timer_sub = 60;
    ex_t = 0; co_t = 0; sp_t = 0; msg_t = 0;
    if (mode == MODE_1P) goal = 650 + (unsigned int)(stage - 1) * 450;
    else if (mode == MODE_2CO) goal = 1000 + (unsigned int)(stage - 1) * 700;
    else { goal = 0; money[0] = 0; money[1] = 0; }
    load_theme_pals(theme);
    load_common_pals();
    draw_mine_bg();
    for (i = 0; i < MAX_OBJ; ++i)
        if (ob_type[i]) draw_obj_bg(i);
    draw_hud();
    k_hide_sprites(0);
    ses_muzik(mus_oyun);
}

/* ---------------------------------------------------------------- physics & collision */
static void hook_tip(unsigned char p, int *tx, int *ty) {
    signed char ang = h_ang[p];
    unsigned char a = ang < 0 ? (unsigned char)(-ang) : (unsigned char)ang;
    int dx = ((int)h_len[p] * (int)sin_tab[a]) >> 7;
    int dy = ((int)h_len[p] * (int)cos_tab[a]) >> 7;
    if (ang < 0) dx = -dx;
    *tx = (int)h_pivx[p] + dx;
    *ty = PIVOT_Y + dy;
}

static unsigned int obj_value(unsigned char t) {
    switch (t) {
    case OBJ_GOLD_S: return 50;
    case OBJ_GOLD_M: return 150;
    case OBJ_GOLD_L: return 500;
    case OBJ_DIAM:   return buff_pol ? 900 : 600;
    case OBJ_ROCK_S: return buff_bok ? 45 : 15;
    case OBJ_ROCK_L: return buff_bok ? 90 : 30;
    case OBJ_BONE:   return 25;
    case OBJ_MOLE:   return 20;
    case OBJ_MOLED:  return buff_pol ? 950 : 650;
    default:         return 0;
    }
}

static unsigned char obj_speed(unsigned char t) {
    unsigned char s;
    switch (t) {
    case OBJ_GOLD_S: s = 11; break;
    case OBJ_GOLD_M: s = 7;  break;
    case OBJ_GOLD_L: s = 3;  break;   /* very heavy! */
    case OBJ_DIAM:   s = 14; break;
    case OBJ_ROCK_S: s = 5;  break;
    case OBJ_ROCK_L: s = 4;  break;
    case OBJ_BONE:   s = 13; break;
    case OBJ_BAG:    s = 11; break;
    case OBJ_MOLE:
    case OBJ_MOLED:  s = 13; break;
    default:         s = 16; break;
    }
    if (buff_pwr && s < 12) { s = s + s; if (s > 13) s = 13; }
    return s;
}

static void explode_at(int cx, int cy) {
    unsigned char i;
    int ox, oy, dx, dy;
    ex_t = 24;
    ex_x = (unsigned char)(cx < 8 ? 8 : cx > 304 ? 304 : cx);
    ex_y = (unsigned char)(cy < 8 ? 8 : cy > 224 ? 224 : cy);
    k_shake(5, 16);
    ses_efekt(sfx_patla);
    /* Destroy nearby objects */
    for (i = 0; i < MAX_OBJ; ++i) {
        if (!ob_type[i]) continue;
        ox = (int)ob_tx[i] * 8 + (int)ob_w[i] * 4;
        oy = (int)ob_ty[i] * 8 + (int)ob_w[i] * 4;
        dx = ox - cx; if (dx < 0) dx = -dx;
        dy = oy - cy; if (dy < 0) dy = -dy;
        if (dx < 44 && dy < 44) {
            restore_strata(ob_tx[i], ob_ty[i], ob_w[i], ob_w[i]);
            ob_type[i] = OBJ_NONE;
        }
    }
    /* Destroy nearby moles */
    for (i = 0; i < MAX_MOLE; ++i) {
        if (!ml_on[i]) continue;
        dx = (int)ml_x[i] - cx; if (dx < 0) dx = -dx;
        dy = (int)ml_y[i] - cy; if (dy < 0) dy = -dy;
        if (dx < 44 && dy < 44) ml_on[i] = 0;
    }
}

static void set_msg(const char *s) {
    unsigned char i = 0;
    while (s[i] && i < 13) { msg_buf[i] = s[i]; ++i; }
    msg_buf[i] = 0;
    msg_t = 50;
}

static void cash_in(unsigned char p) {
    unsigned char t = h_carry[p];
    unsigned int val = h_cval[p];
    unsigned char dest = (mode == MODE_2CO) ? 0 : p;
    unsigned char r;

    if (t == OBJ_BAG) {
        r = k_rand() & 7;
        if (r == 0 && !buff_clv) {
            val = 100;
            set_msg("CUVAL +100");
        } else if (r <= 2) {
            ++dyn[p];
            val = 0;
            set_msg("+1 DINAMIT!");
            ses_efekt(sfx_al);
        } else if (r == 3) {
            buff_pwr = 1;
            val = 0;
            set_msg("GUC ARTTI!");
            ses_efekt(sfx_al);
        } else {
            val = buff_clv ? 550 : 300;
            set_msg(buff_clv ? "CUVAL +550" : "CUVAL +300");
        }
    }
    if (val) {
        money[dest] += val;
        if (t == OBJ_DIAM || t == OBJ_MOLED) ses_efekt(sfx_elmas);
        else ses_efekt(sfx_cin);
        /* Flying coin from winch to counter */
        co_t = 18;
        co_sx = (unsigned char)h_pivx[p];
        co_sy = PIVOT_Y - 8;
        co_tx = dest == 0 ? 56 : 120;
        co_ty = 8;
    }
    h_cheer[p] = 24;
    h_grab[p] = -1;
    h_carry[p] = OBJ_NONE;
    h_cval[p] = 0;
    h_strain[p] = 0;
    draw_hud();
}

static void check_rope_collision(void) {
    /* In 2P modes, if both ropes are out and any point along them gets close, both retract! */
    int x0, y0, x1, y1, dx, dy;
    unsigned int d0, d1;
    signed char a0, a1;
    unsigned char ua0, ua1;
    if (mode == MODE_1P) return;
    if (h_state[0] == H_SWING || h_state[1] == H_SWING) return;
    if (h_state[0] == H_RETRACT && h_state[1] == H_RETRACT) return;
    a0 = h_ang[0]; ua0 = a0 < 0 ? (unsigned char)(-a0) : (unsigned char)a0;
    a1 = h_ang[1]; ua1 = a1 < 0 ? (unsigned char)(-a1) : (unsigned char)a1;
    for (d0 = 16; d0 <= h_len[0] + 12; d0 += 12) {
        unsigned int ld0 = d0 > h_len[0] ? h_len[0] : d0;
        dx = ((int)ld0 * (int)sin_tab[ua0]) >> 7; if (a0 < 0) dx = -dx;
        x0 = (int)h_pivx[0] + dx;
        y0 = PIVOT_Y + (((int)ld0 * (int)cos_tab[ua0]) >> 7);
        for (d1 = 16; d1 <= h_len[1] + 12; d1 += 12) {
            unsigned int ld1 = d1 > h_len[1] ? h_len[1] : d1;
            dx = ((int)ld1 * (int)sin_tab[ua1]) >> 7; if (a1 < 0) dx = -dx;
            x1 = (int)h_pivx[1] + dx;
            y1 = PIVOT_Y + (((int)ld1 * (int)cos_tab[ua1]) >> 7);
            dx = x0 - x1; if (dx < 0) dx = -dx;
            dy = y0 - y1; if (dy < 0) dy = -dy;
            if (dx < 12 && dy < 12) {
                h_state[0] = H_RETRACT;
                h_state[1] = H_RETRACT;
                sp_t = 16;
                sp_x = (unsigned char)((x0 + x1) >> 1);
                sp_y = (unsigned char)((y0 + y1) >> 1);
                ses_efekt(sfx_carp);
                k_shake(3, 8);
                return;
            }
            if (ld1 == h_len[1]) break;
        }
        if (ld0 == h_len[0]) break;
    }
}

static void update_hooks(void) {
    unsigned char np = (mode == MODE_1P) ? 1 : 2;
    unsigned char p, i;
    int tx, ty, x0, y0, x1, y1;

    for (p = 0; p < np; ++p) {
        if (h_cheer[p]) --h_cheer[p];
        if (h_state[p] == H_SWING) {
            /* Pendulum swing -60..+60 */
            h_ang[p] += h_dir[p];
            if (h_ang[p] >= 60) { h_ang[p] = 60; h_dir[p] = -1; }
            else if (h_ang[p] <= -60) { h_ang[p] = -60; h_dir[p] = 1; }
            if (pad[p] & BTN_A) {
                h_state[p] = H_EXTEND;
                h_grab[p] = -1;
                h_carry[p] = OBJ_NONE;
                h_cspeed[p] = 16;
                ses_efekt(sfx_at);
            }
        } else if (h_state[p] == H_EXTEND) {
            /* Hold A to extend; releasing A immediately retracts! */
            if (!(pad[p] & BTN_A)) {
                h_state[p] = H_RETRACT;
                h_cspeed[p] = 16;
                continue;
            }
            h_len4[p] += 12; /* 3 px/frame */
            h_len[p] = h_len4[p] >> 2;
            hook_tip(p, &tx, &ty);
            if (tx < 8 || tx > 312 || ty > 232 || h_len[p] >= MAX_LEN) {
                h_state[p] = H_RETRACT;
                h_cspeed[p] = 16;
                continue;
            }
            /* Check moving moles first */
            for (i = 0; i < MAX_MOLE; ++i) {
                if (!ml_on[i]) continue;
                if (tx >= (int)ml_x[i] - 9 && tx <= (int)ml_x[i] + 9 &&
                    ty >= (int)ml_y[i] - 8 && ty <= (int)ml_y[i] + 8) {
                    ml_on[i] = 0;
                    h_grab[p] = (signed char)(100 + i);
                    h_carry[p] = ml_diam[i] ? OBJ_MOLED : OBJ_MOLE;
                    h_cval[p] = obj_value(h_carry[p]);
                    h_cspeed[p] = obj_speed(h_carry[p]);
                    h_state[p] = H_RETRACT;
                    ses_efekt(sfx_kap);
                    break;
                }
            }
            if (h_state[p] != H_EXTEND) continue;
            /* Check stationary BG objects */
            for (i = 0; i < MAX_OBJ; ++i) {
                if (!ob_type[i]) continue;
                x0 = (int)ob_tx[i] * 8 + 1;
                y0 = (int)ob_ty[i] * 8 + 1;
                x1 = x0 + (int)ob_w[i] * 8 - 2;
                y1 = y0 + (int)ob_w[i] * 8 - 2;
                if (tx >= x0 && tx <= x1 && ty >= y0 && ty <= y1) {
                    if (ob_type[i] == OBJ_TNT) {
                        restore_strata(ob_tx[i], ob_ty[i], ob_w[i], ob_w[i]);
                        ob_type[i] = OBJ_NONE;
                        explode_at(tx, ty);
                        h_state[p] = H_RETRACT;
                        h_cspeed[p] = 16;
                    } else {
                        h_grab[p] = (signed char)i;
                        h_carry[p] = ob_type[i];
                        h_cval[p] = obj_value(ob_type[i]);
                        h_cspeed[p] = obj_speed(ob_type[i]);
                        h_strain[p] = (h_cspeed[p] <= 6) ? 1 : 0;
                        restore_strata(ob_tx[i], ob_ty[i], ob_w[i], ob_w[i]);
                        ob_type[i] = OBJ_NONE;
                        h_state[p] = H_RETRACT;
                        ses_efekt(sfx_kap);
                    }
                    break;
                }
            }
        } else {
            /* H_RETRACT */
            /* B: dynamite destroys carried item and frees rope! */
            if (h_carry[p] != OBJ_NONE && (pad_new[p] & BTN_B) && dyn[p] > 0) {
                --dyn[p];
                hook_tip(p, &tx, &ty);
                ex_t = 20;
                ex_x = (unsigned char)(tx < 8 ? 8 : tx > 304 ? 304 : tx);
                ex_y = (unsigned char)(ty < 8 ? 8 : ty > 224 ? 224 : ty);
                h_grab[p] = -1;
                h_carry[p] = OBJ_NONE;
                h_cval[p] = 0;
                h_cspeed[p] = 16;
                h_strain[p] = 0;
                k_shake(4, 12);
                ses_efekt(sfx_patla);
                draw_hud();
            }
            if (h_strain[p] && (anim_f & 15) == 0) ses_efekt(sfx_agir);
            if (h_len4[p] > MIN_LEN * 4 + h_cspeed[p]) {
                h_len4[p] -= h_cspeed[p];
                h_len[p] = h_len4[p] >> 2;
            } else {
                h_len4[p] = MIN_LEN * 4;
                h_len[p] = MIN_LEN;
                if (h_carry[p] != OBJ_NONE) cash_in(p);
                h_state[p] = H_SWING;
                h_strain[p] = 0;
            }
        }
    }
    check_rope_collision();
}

static void update_moles_and_flow(void) {
    unsigned char i;
    for (i = 0; i < MAX_MOLE; ++i) {
        if (!ml_on[i]) continue;
        if (anim_f & 1) {
            ml_x[i] = (unsigned int)((int)ml_x[i] + ml_dx[i]);
            if (ml_x[i] <= 20) ml_dx[i] = 1;
            else if (ml_x[i] >= 300) ml_dx[i] = -1;
        }
    }
    /* Underground current shifts objects in rows 16..17 every 45 frames */
    if (has_flow && (anim_f & 63) == 32) {
        for (i = 0; i < MAX_OBJ; ++i) {
            if (!ob_type[i] || ob_w[i] > 2) continue;
            if (ob_ty[i] == 16) {
                restore_strata(ob_tx[i], ob_ty[i], 2, 2);
                ob_tx[i] = (ob_tx[i] >= 35) ? 3 : ob_tx[i] + 1;
                draw_obj_bg(i);
            }
        }
    }
}

/* ---------------------------------------------------------------- sprites */
static unsigned char draw_carried(unsigned char oam_i, unsigned char p, int tx, int ty) {
    unsigned char t = h_carry[p], pat = 0, pal = PAL_GOLD;
    if (t == OBJ_GOLD_L) {
        k_sprite(oam_i++, tx - 16, ty - 4,  S_sgold_l0, PAL_GOLD);
        k_sprite(oam_i++, tx,      ty - 4,  S_sgold_l1, PAL_GOLD);
        k_sprite(oam_i++, tx - 16, ty + 12, S_sgold_l2, PAL_GOLD);
        k_sprite(oam_i++, tx,      ty + 12, S_sgold_l3, PAL_GOLD);
        return oam_i;
    }
    switch (t) {
    case OBJ_GOLD_S: pat = S_sgold_s; pal = PAL_GOLD; break;
    case OBJ_GOLD_M: pat = S_sgold_m; pal = PAL_GOLD; break;
    case OBJ_DIAM:   pat = S_sdiam;   pal = PAL_GEM;  break;
    case OBJ_ROCK_S: pat = S_srock_s; pal = PAL_ROCK; break;
    case OBJ_ROCK_L: pat = S_srock_l; pal = PAL_ROCK; break;
    case OBJ_BONE:   pat = S_sbone;   pal = PAL_GOLD; break;
    case OBJ_BAG:    pat = S_sbag;    pal = PAL_GOLD; break;
    case OBJ_MOLE:   pat = S_mole0;   pal = PAL_HOOK; break;
    case OBJ_MOLED:  pat = S_moled0;  pal = PAL_HOOK; break;
    default: return oam_i;
    }
    k_sprite(oam_i++, tx - 8, ty - 2, pat, pal);
    return oam_i;
}

static void draw_sprites(void) {
    unsigned char oam_i = 0, np = (mode == MODE_1P) ? 1 : 2, p, i, ua, pat, flip, mpat;
    unsigned int d;
    int sx, sy, tx, ty;

    /* Miners next to winches */
    for (p = 0; p < np; ++p) {
        if (h_cheer[p]) mpat = S_m_cheer;
        else if (h_state[p] == H_RETRACT && h_strain[p]) mpat = S_m_strain0 + ((anim_f >> 3) & 1);
        else if (h_state[p] == H_RETRACT) mpat = S_m_crank0 + ((anim_f >> 2) & 1);
        else mpat = S_m_idle;
        sx = (p == 0) ? (int)h_pivx[0] - 28 : (int)h_pivx[1] + 12;
        k_sprite(oam_i++, sx, 40, mpat, (p == 0 ? PAL_P1 : PAL_P2) | (p == 1 ? ATTR_FLIPX : 0));
    }

    /* Ropes, hooks and carried items */
    for (p = 0; p < np; ++p) {
        ua = h_ang[p] < 0 ? (unsigned char)(-h_ang[p]) : (unsigned char)h_ang[p];
        flip = h_ang[p] < 0 ? ATTR_FLIPX : 0;
        pat = S_rope_0 + (unsigned char)((ua + 2) / 5);
        for (d = 8; d + 6 < h_len[p] && oam_i < 54; d += 14) {
            sx = ((int)d * (int)sin_tab[ua]) >> 7;
            if (h_ang[p] < 0) sx = -sx;
            sy = ((int)d * (int)cos_tab[ua]) >> 7;
            k_sprite(oam_i++, (int)h_pivx[p] + sx - 8, PIVOT_Y + sy - 8, pat, PAL_HOOK | flip);
        }
        hook_tip(p, &tx, &ty);
        if (h_carry[p] != OBJ_NONE) {
            pat = S_hook_c0 + (unsigned char)((ua + 15) / 30);
            k_sprite(oam_i++, tx - 8, ty - 8, pat, PAL_HOOK | flip);
            oam_i = draw_carried(oam_i, p, tx, ty);
        } else {
            pat = S_hook_o0 + (unsigned char)((ua + 7) / 15);
            k_sprite(oam_i++, tx - 8, ty - 8, pat, PAL_HOOK | flip);
        }
    }

    /* Moving moles */
    for (i = 0; i < MAX_MOLE && oam_i < 60; ++i) {
        if (!ml_on[i]) continue;
        pat = (ml_diam[i] ? S_moled0 : S_mole0) + ((anim_f >> 3) & 1);
        k_sprite(oam_i++, (int)ml_x[i] - 8, (int)ml_y[i] - 8, pat, PAL_HOOK | (ml_dx[i] < 0 ? ATTR_FLIPX : 0));
    }

    /* Explosion FX */
    if (ex_t && oam_i < 63) {
        pat = S_exp0 + (unsigned char)((24 - ex_t) / 6);
        if (pat > S_exp3) pat = S_exp3;
        k_sprite(oam_i++, (int)ex_x - 8, (int)ex_y - 8, pat, PAL_FX);
        --ex_t;
    }

    /* Rope collision spark FX */
    if (sp_t && oam_i < 63) {
        k_sprite(oam_i++, (int)sp_x - 8, (int)sp_y - 8, S_sspark, PAL_FX);
        --sp_t;
    }

    /* Flying coin to counter */
    if (co_t && oam_i < 63) {
        unsigned char k = 18 - co_t;
        sx = (int)co_sx + (((int)co_tx - (int)co_sx) * (int)k) / 18;
        sy = (int)co_sy + (((int)co_ty - (int)co_sy) * (int)k) / 18;
        k_sprite(oam_i++, sx - 8, sy - 8, S_scoin, PAL_FX);
        --co_t;
    }

    k_hide_sprites(oam_i);
}

/* ---------------------------------------------------------------- shop screen */
static void init_shop(void) {
    unsigned char i;
    static const unsigned int base_p[5] = { 120, 180, 150, 220, 110 };
    k_seed(0x4321 + (unsigned int)stage * 83 + money[0]);
    for (i = 0; i < 5; ++i) {
        shop_price[i] = base_p[i] + ((unsigned int)(k_rand() & 15) * 10);
        shop_bought[i] = 0;
    }
    shop_sel = 0;
    buff_pwr = buff_clv = buff_pol = buff_bok = 0;
}

static void draw_shop_cursor(unsigned char on) {
    unsigned char x = 4 + shop_sel * 7;
    if (on) {
        k_tile(x,     15, T_fr_tl, PAL_UI); k_tile(x + 1, 15, T_fr_t, PAL_UI);
        k_tile(x + 2, 15, T_fr_t,  PAL_UI); k_tile(x + 3, 15, T_fr_tr, PAL_UI);
        k_tile(x,     16, T_fr_l,  PAL_UI); k_tile(x + 3, 16, T_fr_r,  PAL_UI);
        k_tile(x,     17, T_fr_l,  PAL_UI); k_tile(x + 3, 17, T_fr_r,  PAL_UI);
        k_tile(x,     18, T_fr_bl, PAL_UI); k_tile(x + 1, 18, T_fr_b,  PAL_UI);
        k_tile(x + 2, 18, T_fr_b,  PAL_UI); k_tile(x + 3, 18, T_fr_br, PAL_UI);
    } else {
        k_fill_tiles(x, 15, 4, 1, ' ', 0);
        k_tile(x, 16, ' ', 0); k_tile(x + 3, 16, ' ', 0);
        k_tile(x, 17, ' ', 0); k_tile(x + 3, 17, ' ', 0);
        k_fill_tiles(x, 18, 4, 1, ' ', 0);
    }
}

static void draw_shop(void) {
    static const unsigned char sh_tile[5] = { T_sh_dyn, T_sh_pwr, T_sh_clv, T_sh_pol, T_sh_bok };
    static const unsigned char sh_pal[5]  = { PAL_ROCK, PAL_GEM,  PAL_GEM,  PAL_GEM,  PAL_GEM  };
    unsigned char i, x;

    load_theme_pals(1);
    load_common_pals();
    k_clear_map();
    k_hide_sprites(0);

    big_reset();
    big_center(2, "DUKKAN");

    /* Shopkeeper portrait & speech box */
    draw_frame(2, 6, 36, 7);
    put_big(4, 7, T_shopk_0, PAL_P2); put_big(6, 7, T_shopk_1, PAL_P2);
    put_big(4, 9, T_shopk_2, PAL_P2); put_big(6, 9, T_shopk_3, PAL_P2);
    k_print(10, 7, "HOS GELDIN, MADENCI!", 1);
    k_print(10, 9, "KASA:", 2);
    k_print_num(16, 9, money[0], 5, 0);
    k_print(23, 9, "BOLUM:", 2);
    k_print_num(30, 9, stage + 1, 2, 0);
    k_print(10, 11, "A: AL    START: DEVAM", 0);

    /* 5 items row */
    draw_frame(2, 14, 36, 9);
    for (i = 0; i < 5; ++i) {
        x = 5 + i * 7;
        put_big(x, 16, sh_tile[i], sh_pal[i]);
        if (shop_bought[i]) {
            k_print(x - 1, 20, "ALIN", 2);
        } else {
            k_print_num(x - 1, 20, shop_price[i], 3, i == shop_sel ? 1 : 0);
        }
    }
    draw_shop_cursor(1);

    /* Selected item info (with empty row between lines) */
    k_fill_tiles(3, 24, 34, 4, ' ', 0);
    print_center(24, sh_names[shop_sel], 1);
    print_center(26, sh_desc[shop_sel], 0);
    print_center(28, "SOL/SAG:SEC  A:AL  START:SONRAKI", 2);
}

static void run_shop(void) {
    unsigned char blink = 0;
    init_shop();
    screen = SCR_SHOP;
    draw_shop();
    ses_muzik(mus_dukkan);
    for (;;) {
        k_wait_frame();
        ++loops;
        ++blink;
        if ((blink & 15) == 0) draw_shop_cursor(((blink >> 4) & 1) == 0);
        if (pad_new[0] & BTN_LEFT) {
            shop_sel = shop_sel ? shop_sel - 1 : 4;
            blink = 0;
            ses_efekt(sfx_sec);
            draw_shop();
        } else if (pad_new[0] & BTN_RIGHT) {
            shop_sel = (shop_sel + 1) % 5;
            blink = 0;
            ses_efekt(sfx_sec);
            draw_shop();
        } else if (pad_new[0] & BTN_A) {
            if (!shop_bought[shop_sel] && money[0] >= shop_price[shop_sel]) {
                money[0] -= shop_price[shop_sel];
                shop_bought[shop_sel] = 1;
                if (shop_sel == 0) { ++dyn[0]; if (mode != MODE_1P) ++dyn[1]; }
                else if (shop_sel == 1) buff_pwr = 1;
                else if (shop_sel == 2) buff_clv = 1;
                else if (shop_sel == 3) buff_pol = 1;
                else if (shop_sel == 4) buff_bok = 1;
                blink = 0;
                ses_efekt(sfx_al);
                draw_shop();
            } else {
                ses_efekt(sfx_yok);
            }
        } else if (pad_new[0] & (BTN_START | BTN_B)) {
            ses_efekt(sfx_sec);
            return;
        }
    }
}

/* ---------------------------------------------------------------- title, story, over */
static void draw_title(void) {
    unsigned char x, i;
    char nm[4];
    unsigned long sc;
    load_theme_pals(0);
    load_common_pals();
    k_clear_map();
    k_hide_sprites(0);

    /* Decorative mine banner */
    big_reset();
    big_center(2, "ALTIN KANCA");
    for (x = 0; x < 40; ++x) k_tile(x, 5, T_beam, PAL_SKY);

    /* Gold & diamond decorations */
    put_big(3, 7, T_gold_m, PAL_GOLD);
    put_big(35, 7, T_diamond, PAL_GEM);
    print_center(7, "DEDENIN ESKI MADENI", 1);

    /* Mode menu (with 1 empty row between items) */
    draw_frame(8, 9, 24, 7);
    k_print(11, 10, mode == 0 ? "> 1 OYUNCU"        : "  1 OYUNCU",        mode == 0 ? 1 : 0);
    k_print(11, 12, mode == 1 ? "> 2P KARSILIKLI"   : "  2P KARSILIKLI",   mode == 1 ? 1 : 0);
    k_print(11, 14, mode == 2 ? "> 2P ORTAK"        : "  2P ORTAK",        mode == 2 ? 1 : 0);

    /* High scores (1 empty row between each entry) */
    print_center(17, "REKOR TABLOSU", 2);
    for (i = 0; i < 3; ++i) {
        rekor_isim(REKOR_SLOT, i, nm);
        nm[3] = 0;
        sc = rekor_puan(REKOR_SLOT, i);
        k_print_num(14, 19 + i * 2, i + 1, 1, 1);
        k_print(16, 19 + i * 2, nm, 0);
        k_print_num(20, 19 + i * 2, (unsigned)sc, 6, 0);
    }

    /* Controls hint (rows 25 & 27, empty row between them and inside edges) */
    print_center(25, "SHIFT:KANCA CTRL:DINAMIT SPACE:DURAK", 1);
    print_center(27, "2. OYUNCU: SAG SHIFT / SAG CTRL", 2);
}

static void run_title(void) {
    screen = SCR_TITLE;
    draw_title();
    ses_muzik(mus_baslik);
    for (;;) {
        k_wait_frame();
        ++loops;
        if (pad_new[0] & BTN_UP) {
            mode = mode ? mode - 1 : 2;
            ses_efekt(sfx_sec);
            draw_title();
        } else if (pad_new[0] & BTN_DOWN) {
            mode = (mode + 1) % 3;
            ses_efekt(sfx_sec);
            draw_title();
        } else if (pad_new[0] & (BTN_START | BTN_A)) {
            ses_efekt(sfx_sec);
            return;
        }
    }
}

static void run_story(void) {
    static const unsigned char box_t[9] = {
        T_fr_tl, T_fr_t, T_fr_tr, T_fr_l, T_fr_r, T_fr_bl, T_fr_b, T_fr_br, T_ic_arr
    };
    if (story_seen) return;
    story_seen = 1;
    k_clear_map();
    k_hide_sprites(0);
    big_reset();
    big_center(3, "ALTIN KANCA");
    put_big(18, 7, T_gold_l_0, PAL_GOLD);
    put_big(20, 7, T_gold_l_1, PAL_GOLD);
    put_big(18, 9, T_gold_l_2, PAL_GOLD);
    put_big(20, 9, T_gold_l_3, PAL_GOLD);
    kutu_cerceve(box_t);
    kutu_ac(3, 13, 34, 11, 0);
    kutu_yaz("DEDENIN ESKI MADENI YILLAR SONRA YENIDEN ACILDI.\n\nKANCAYI SAL, ALTIN VE ELMASLARI TOPLA, HEDEFE ULAS!");
    while (kutu_adim()) {
        k_wait_frame();
        ++loops;
        if (pad_new[0] & BTN_START) break;
    }
    kutu_kapat();
}

static void run_stage_clear(void) {
    unsigned char t;
    k_hide_sprites(0);
    draw_frame(6, 10, 28, 9);
    print_center(12, "BOLUM TAMAMLANDI!", 1);
    k_print(11, 14, "TOPLAM:", 2);
    k_print_num(19, 14, money[0], 5, 0);
    print_center(16, theme_names[theme], 0);
    ses_muzik(mus_zafer);
    for (t = 0; t < 110; ++t) {
        k_wait_frame();
        ++loops;
        if (t > 20 && (pad_new[0] & (BTN_A | BTN_START))) break;
    }
}

static void run_game_over(void) {
    signed char sr;
    char isim[4];
    screen = SCR_OVER;
    k_hide_sprites(0);
    load_theme_pals(2);
    load_common_pals();
    k_clear_map();
    big_reset();
    big_center(4, "OYUN BITTI");
    draw_frame(7, 9, 26, 11);
    print_center(11, "HEDEFE ULASILAMADI", 3);
    k_print(11, 13, "PARA :", 1); k_print_num(18, 13, money[0], 5, 0);
    k_print(11, 15, "HEDEF:", 2); k_print_num(18, 15, goal, 5, 0);
    k_print(11, 17, "BOLUM:", 1); k_print_num(18, 17, stage, 2, 0);
    print_center(23, "A VEYA START ILE DEVAM", 0);
    ses_muzik(mus_bitti);
    for (;;) {
        k_wait_frame();
        ++loops;
        if (pad_new[0] & (BTN_A | BTN_START)) break;
    }
    sr = rekor_sira(REKOR_SLOT, money[0]);
    if (sr >= 0) {
        k_clear_map();
        rekor_isim_gir(isim, money[0], (unsigned char)sr, 1);
        rekor_ekle(REKOR_SLOT, (unsigned char)sr, isim, money[0]);
    }
}

static void run_vs_result(unsigned char match_over) {
    unsigned char t;
    screen = match_over ? SCR_WIN : SCR_OVER;
    k_hide_sprites(0);
    draw_frame(5, 9, 30, 11);
    if (match_over) {
        print_center(11, wins[0] >= 3 ? "1. OYUNCU SAMPIYON!" : "2. OYUNCU SAMPIYON!", 1);
        ses_muzik(mus_zafer);
    } else {
        if (money[0] > money[1]) print_center(11, "TURU 1. OYUNCU ALDI!", 2);
        else if (money[1] > money[0]) print_center(11, "TURU 2. OYUNCU ALDI!", 3);
        else print_center(11, "TUR BERABERE!", 1);
        ses_muzik(mus_zafer);
    }
    k_print(9, 13, "1P:", 2); k_print_num(13, 13, money[0], 5, 0);
    k_print(21, 13, "2P:", 3); k_print_num(25, 13, money[1], 5, 0);
    k_print(12, 15, "SKOR:", 1);
    k_print_num(18, 15, wins[0], 1, 2);
    k_print(20, 15, "-", 0);
    k_print_num(22, 15, wins[1], 1, 3);
    print_center(17, "A VEYA START ILE DEVAM", 0);
    for (t = 0; t < 180; ++t) {
        k_wait_frame();
        ++loops;
        if (t > 15 && (pad_new[0] & (BTN_A | BTN_START))) break;
    }
}

/* ---------------------------------------------------------------- main play loop */
static unsigned char play_stage(void) {
    unsigned char r;
    screen = SCR_PLAY;
    start_stage();
    for (;;) {
        k_wait_frame();
        ++loops;
        ++anim_f;
        k_shake_tick();
        k_scroll_s(0, 0);

        /* Pause menu on Start */
        if (pad_new[0] & BTN_START) {
            k_hide_sprites(0);
            r = durak(0);
            if (r == DURAK_MENU) k_menu();
            if (r == DURAK_YENIDEN) return 2;
        }

        /* 60-second countdown */
        if (--timer_sub == 0) {
            timer_sub = 60;
            if (timer_sec > 0) {
                --timer_sec;
                if (timer_sec <= 10 && timer_sec > 0) ses_efekt(sfx_uyari);
                draw_hud();
            }
            if (timer_sec == 0) return 1;
        }

        /* Brief status message on row 3 center */
        if (msg_t) {
            if (msg_t == 50) print_center(3, msg_buf, 1);
            if (--msg_t == 0) k_fill_tiles(10, 3, 20, 1, T_sky0, PAL_SKY);
        }

        update_hooks();
        update_moles_and_flow();
        draw_sprites();
    }
}

void main(void) {
    unsigned char r;
    k_init();
    k_ek_yukle();
    k_vunpack(TILE_BASE * 32, tiles_data);
    k_vunpack(0x2000, sprites_data);
    big_init(big_slots, 16, PAL_BIG);
    rekor_baslat(REKOR_SLOT, 2000);
    mode = MODE_1P;
    loops = 0;

    for (;;) {
        run_title();
        money[0] = 0; money[1] = 0;
        dyn[0] = 1; dyn[1] = 1;
        buff_pwr = buff_clv = buff_pol = buff_bok = 0;
        stage = 1;
        wins[0] = 0; wins[1] = 0;
        vs_round = 1;

        if (mode != MODE_2VS) run_story();

        for (;;) {
            r = play_stage();
            if (r == 2) break; /* YENIDEN -> back to title */
            if (mode == MODE_2VS) {
                if (money[0] > money[1]) ++wins[0];
                else if (money[1] > money[0]) ++wins[1];
                if (wins[0] >= 3 || wins[1] >= 3) {
                    run_vs_result(1);
                    break;
                } else {
                    run_vs_result(0);
                    ++vs_round;
                    ++stage;
                }
            } else {
                if (money[0] >= goal) {
                    run_stage_clear();
                    run_shop();
                    ++stage;
                } else {
                    run_game_over();
                    break;
                }
            }
        }
    }
}
