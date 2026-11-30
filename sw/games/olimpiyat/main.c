/* Mahalle Olimpiyati v2: 1-4 players, six events, one after the other or one by one.
 *   KOSU 100 M   sprint, all lanes at once: press A and B in turn (the camera follows the leader)
 *   ENGELLI      the same with hurdles: jump with Up just before each one
 *   UZUN ATLAMA  run, jump with Up before the line, then stop the angle gauge with A; wind helps or hurts
 *   GULLE        spin with A, B, A, B ..., then release with Up when the gauge is near the top
 *   HALTER       press A on the beat and keep the bar level with Left/Right
 *   REFLEKS      wait for the pistol, then press A; early is a foul
 * With one player the empty lanes are filled by computer runners (easy, normal, hard).
 * Every event gives 4/3/2/1 points; the best total wins the podium. Records: the totals are in the shared
 * table (slot 5), every event's best mark is kept while the board is on. Keys: Shift = A, Ctrl = B.
 * Text lines are never on adjacent tile rows (the 8x8 font has no line gap). */
#include "konsol.h"
#include "bigtext.h"
#include "ses.h"
#include "fade.h"
#include "kamera.h"
#include "rekor.h"
#include "durak.h"
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#pragma rodata-name (pop)
#include "muzik.h"

typedef unsigned char u8;
typedef signed char s8;

#define SPR_ATH 0           /* 4 athletes */
#define SPR_SHA 4           /* 4 shadows (the podium and the medals reuse them) */
#define SPR_DUS 8           /* 4 dust puffs */
#define SPR_HUR 12          /* 12 hurdles */
#define SPR_MISC 24         /* ball, pistol, flag */
#define SPR_CON 28          /* 12 confetti */
#define PAL_SCENE 4
#define PAL_TRACK 5
#define PAL_STAND 6
#define PAL_ATH 8
#define PAL_FX 12
#define PAL_BIG 13
#define PAL_UI 15
#define START_X 40          /* world pixel of the start line */
#define RACE_LEN 1000       /* 100 m in pixels */
#define LANE_Y0 96          /* top of lane 0 */
#define HUD 4               /* rows kept still on top: 0 title / values, 2 speaker */

enum { E_KOSU, E_ENGELLI, E_ATLAMA, E_GULLE, E_HALTER, E_REFLEKS, N_EV };
static const char *const ev_name[N_EV] = { "KOSU 100 M", "ENGELLI KOSU", "UZUN ATLAMA", "GULLE ATMA", "HALTER", "REFLEKS" };
static const char *const pl_name[4] = { "KIRMIZI", "MAVI", "YESIL", "SARI" };
static const unsigned def_rec[N_EV] = { 900, 1100, 400, 800, 60, 350 };   /* kosu: frames, atlama/gulle: cm, halter: kg, refleks: ms */
static const u8 low_wins[N_EV] = { 1, 1, 0, 0, 0, 1 };

/* ---------------------------------------------------------------- state (globals: the tests read them) */
u8 nplayers, diff, nl, mode_ev;               /* players, difficulty, lanes, 255 = all events */
u8 cur_ev, cur;
unsigned res[4];
u8 pts[4], gain[4], medal[4];
unsigned rec[N_EV];
u8 fresh_rec;
int wind;                                      /* -3 .. 3 */
unsigned dbg_loops;
u8 dbg_ev, dbg_auto;                           /* test hooks: start with this event + 1 (0 = off); the computer presses for the humans */
u8 scene;
u8 paused_restart;                             /* 1 when DURAK_YENIDEN was chosen in pause menu */

#define OL_SAVE ((volatile u8 *)0x02CE)        /* 'O','L', rec[0..5] (12 bytes), xor^0xA5 (15 bytes in $02CE..$02DC) */
static u8 ol_sv[15];

static void rec_save(void) {
    u8 i, c = 0xA5;
    ol_sv[0] = 'O'; ol_sv[1] = 'L';
    for (i = 0; i < N_EV; ++i) {
        ol_sv[2 + i * 2] = (u8)rec[i];
        ol_sv[3 + i * 2] = (u8)(rec[i] >> 8);
    }
    for (i = 2; i < 14; ++i) c ^= ol_sv[i];
    ol_sv[14] = c;
    for (i = 0; i < 15; ++i) OL_SAVE[i] = ol_sv[i];
}

static void rec_load(void) {
    u8 i, c = 0xA5;
    for (i = 0; i < 15; ++i) ol_sv[i] = OL_SAVE[i];
    for (i = 0; i < N_EV; ++i) rec[i] = def_rec[i];
    if (ol_sv[0] != 'O' || ol_sv[1] != 'L') return;
    for (i = 2; i < 14; ++i) c ^= ol_sv[i];
    if (c != ol_sv[14]) return;
    for (i = 0; i < N_EV; ++i)
        rec[i] = (unsigned)ol_sv[2 + i * 2] | ((unsigned)ol_sv[3 + i * 2] << 8);
}

static unsigned rpos[4], rspd[4];              /* pos >> 4 = pixels */
static u8 rjump[4], rdone[4], rstun[4];
static u8 last_btn[4];
unsigned frame_t;
static unsigned frame_ctr;
static const unsigned hurdle_x[8] = { 220, 320, 420, 520, 620, 720, 820, 920 };

static int iabs(int v) { return v < 0 ? -v : v; }
static void wait(u8 n) { while (n--) k_wait_frame(); }
static u8 any_new(void) { return pad_new[0] | pad_new[1] | pad_new[2] | pad_new[3]; }

/* ---------------------------------------------------------------- the world (scenery column by column) */
enum { SC_RACE, SC_HURDLE, SC_JUMP, SC_FIELD, SC_TITLE, SC_STAGE, SC_PODIUM, SC_TRACK };
static void fill(unsigned col, u8 *t, u8 *a) {
    u8 r, lane, k, dy, dx;
    for (r = 0; r < 30; ++r) { t[r] = ' '; a[r] = 0; }
    t[2] = T_sky0; t[3] = T_sky0; t[4] = T_sky1; t[5] = T_sky2; t[6] = T_sky2; t[7] = T_sky2;
    for (r = 2; r < 8; ++r) a[r] = PAL_SCENE;
    k = col % 13;
    if (k < 2) { t[4] = T_cloud + k; t[5] = T_cloud + 2 + k; }          /* clouds (big, 2 x 2) */
    k = (col >> 1) % 7;
    if ((col & 1) == 0 && k < 3) { t[6] = T_house1 + 4 * k; t[7] = T_house1 + 4 * k + 2; }
    else if (col > 0 && ((col - 1) & 1) == 0 && ((col - 1) >> 1) % 7 < 3) {
        k = ((col - 1) >> 1) % 7; t[6] = T_house1 + 4 * k + 1; t[7] = T_house1 + 4 * k + 3;
    }
    t[8] = T_stand_wall; a[8] = PAL_STAND;
    t[9] = T_crowd0 + (col & 3); a[9] = PAL_STAND;
    t[10] = T_rail; a[10] = PAL_STAND;
    t[11] = T_grass; a[11] = PAL_TRACK;
    if (scene == SC_RACE && col >= 6 && ((col - 6) % 12) == 0) t[11] = T_mark;
    if (col % (scene == SC_PODIUM ? 3 : 10) == (scene == SC_PODIUM ? 0 : 4)) { t[11] = T_flag_a + ((col / 3) & 1); a[11] = PAL_SCENE; }
    if (scene == SC_FIELD) {
        for (r = 12; r < 24; ++r) { t[r] = (r & 1) ? T_grass : T_grass2; a[r] = PAL_TRACK; }
        dx = col; dy = col >= 10 ? (col - 10) >> 1 : 99;
        if (dy < 8) { t[19 - dy] = T_diag_a; t[19 + dy < 24 ? 19 + dy : 23] = T_diag_b; }
        if (col >= 6 && col < 10) for (r = 17; r < 21; ++r) { t[r] = T_ring_0 + 4 * (((r - 17) >> 1) * 2 + ((col - 6) >> 1)) + ((r - 17) & 1) * 2 + ((col - 6) & 1); }
        return;
    }
    if (scene == SC_STAGE) {
        for (r = 12; r < 18; ++r) { t[r] = T_curtain; a[r] = PAL_TRACK; }
        if ((col >= 4 && col < 7) || (col >= 33 && col < 36)) { t[15] = t[16] = T_plates; t[17] = T_plates; }
        t[18] = T_wood_top; for (r = 19; r < 24; ++r) t[r] = T_wood;
        for (r = 18; r < 24; ++r) a[r] = PAL_TRACK;
        return;
    }
    if (scene == SC_PODIUM) {
        for (r = 12; r < 22; ++r) { t[r] = T_track; a[r] = PAL_TRACK; }
        for (k = 0; k < 3; ++k) {
            static const u8 left[3] = { 16, 8, 24 }, top[3] = { 15, 17, 18 };
            if (col >= left[k] && col < left[k] + 8) {
                t[top[k]] = T_step_top;
                for (r = top[k] + 1; r < 22; ++r) t[r] = T_step_side;
                for (r = top[k]; r < 22; ++r) a[r] = PAL_TRACK;
                if (col == left[k] + 3 || col == left[k] + 4) { t[top[k] + 1] = T_num1 + 4 * k + (col - left[k] - 3); t[top[k] + 2] = T_num1 + 4 * k + 2 + (col - left[k] - 3); }
            }
        }
        return;
    }
    for (lane = 0; lane < 4; ++lane) {
        r = 12 + lane * 3;
        t[r] = T_track_top; t[r + 1] = T_track; t[r + 2] = lane == 3 ? T_track : T_lane;
        a[r] = a[r + 1] = a[r + 2] = PAL_TRACK;
        if (scene <= SC_HURDLE && col == 6) t[r + 1] = T_line_red;
        if (scene <= SC_HURDLE && col == 131) t[r] = t[r + 1] = t[r + 2] = T_finish;
        if (scene == SC_JUMP && col >= 90 && col <= 120) t[r] = t[r + 1] = t[r + 2] = T_sand;
        if (scene == SC_JUMP && col == 89) t[r + 1] = T_line_red;
    }
    if (scene == SC_TITLE && col >= 3 && col < 37) for (r = 13; r < 22; ++r) { t[r] = ' '; a[r] = 0; }
}

/* ---------------------------------------------------------------- palettes, crowd */
static const unsigned txt_col[4] = { 0xFFF, 0xFD3, 0x6EF, 0xF55 };
static void load_pal(void) {
    unsigned t[2];
    u8 i;
    for (i = 0; i < 4; ++i) { t[0] = i ? 0 : 0x235; t[1] = txt_col[i]; k_palette(i, t, 2); }
    k_palette(PAL_SCENE, pal_scene, 16); k_palette(PAL_TRACK, pal_track, 16); k_palette(PAL_STAND, pal_stand, 16);
    k_palette(8, pal_r1, 16); k_palette(9, pal_r2, 16); k_palette(10, pal_r3, 16); k_palette(11, pal_r4, 16);
    k_palette(PAL_FX, pal_fx, 16); k_palette(PAL_BIG, pal_big, 16); k_palette(PAL_UI, pal_ui, 16);
}

static void cycle(void) {                      /* the crowd's colours ripple (palette 6, colours 5..14) */
    static const unsigned cr[10] = { 0xE33, 0x37F, 0x3C3, 0xFC2, 0xE4C, 0x4CD, 0xF82, 0xFFF, 0xCCD, 0x999 };
    u8 i, o;
    if (frame_count & 7) return;
    o = (frame_count >> 3) % 10;
    k_vaddr(0x5000 + (PAL_STAND << 5) + 10);
    for (i = 0; i < 10; ++i) { PPU_VDATA = (u8)cr[(i + o) % 10]; PPU_VDATA = cr[(i + o) % 10] >> 8; }
}

/* ---------------------------------------------------------------- text helpers */
static void say(const char *s, u8 pal) { k_fill_tiles(1, 1, 38, 1, ' ', 0); k_print(2, 1, s, pal); }
static void speaker(const char *s) { k_fill_tiles(1, 3, 38, 1, ' ', 0); k_print(2, 3, s, 2); }
static void ctext(u8 y, const char *s, u8 pal) { k_print(20 - (big_len(s) >> 1), y, s, pal); }
static const u8 pl_pal[4] = { 3, 2, 0, 1 };      /* text palettes that go with the shirts: red, cyan, white, yellow */
static void lane_label(u8 i, u8 x, u8 y, const char *nm) { k_tile(x, y, T_badge, PAL_ATH + i); k_print(x + 2, y, nm, pl_pal[i]); }
static void bar8(u8 x, u8 y, u8 n) { k_fill_tiles(x, y, 8, 1, T_bar_e, PAL_UI); if (n) k_fill_tiles(x, y, n > 8 ? 8 : n, 1, T_bar_f, PAL_UI); }

static void show_value(u8 ev, u8 x, u8 y, unsigned v, u8 pal) {
    if (ev == E_KOSU || ev == E_ENGELLI) {
        k_print_num(x, y, v / 60, 2, pal); k_print(x + 2, y, ".", pal); k_print_num(x + 3, y, (v % 60) * 5 / 3, 2, pal);
    } else if (ev == E_ATLAMA || ev == E_GULLE) {
        k_print_num(x, y, v / 100, 2, pal); k_print(x + 2, y, ".", pal); k_print_num(x + 3, y, v % 100, 2, pal);
    } else if (ev == E_HALTER) { k_print_num(x, y, v, 3, pal); k_print(x + 3, y, " KG", pal); }
    else { k_print_num(x, y, v, 3, pal); k_print(x + 3, y, " MS", pal); }
}

/* ---------------------------------------------------------------- scenes */
static void build(u8 sc, unsigned cols) {
    scene = sc;
    k_hide_sprites(0);
    k_fade_out(10);
    k_clear_map();
    kam_init(fill, cols, HUD);
    kam_ayarla(0);
    k_split2(190, 0, 0);                    /* the score panel at the bottom stays put while the world scrolls */
    load_pal();
    k_fade_in(10);
}

static void fr(void) {
    u8 r;
    k_wait_frame();
    ++dbg_loops; ++frame_ctr;
    cycle();
    if (((pad[0] | pad[1]) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) k_menu();
    if (!dbg_auto && scene != SC_PODIUM && scene != SC_TITLE && ((pad_new[0] | pad_new[1]) & BTN_START)) {
        k_hide_sprites(0);
        k_split(0, 0, 0); k_split2(0, 0, 0); k_scroll(0, 0);
        r = durak(0);
        if (r == DURAK_MENU) { k_fade_out(8); k_menu(); }
        if (r == DURAK_YENIDEN) paused_restart = 1;
        kam_uygula();
        k_split2(190, 0, 0);
    }
}

/* the computer presses for a human when the test says so */
static u8 padn(u8 p) { return pad_new[p] | (dbg_auto ? ((frame_ctr & 2) ? BTN_A : BTN_B) : 0); }

static void draw_runner(u8 i, int wx, int y, u8 pat, u8 shadow, int row_y) {
    int sx = wx - (int)kam_x;
    k_sprite(SPR_ATH + i, sx, y, pat, PAL_ATH + i);
    if (shadow) k_sprite(SPR_SHA + i, sx, row_y + 10, S_shadow, PAL_FX); else k_sprite(SPR_SHA + i, -32, 0, 0, 0);
}

/* ---------------------------------------------------------------- scoring and records */
static void award(u8 ev) {
    u8 i, j, place, top = 0;
    for (i = 0; i < nplayers; ++i) {
        place = 0;
        for (j = 0; j < nplayers; ++j)
            if (low_wins[ev] ? res[j] < res[i] : res[j] > res[i]) ++place;
        gain[i] = 4 - place; pts[i] += gain[i];
        if (pts[i] > top) top = pts[i];
    }
    k_seg_number((unsigned)top * 100);
}

static void check_record(u8 ev, u8 p) {
    if (res[p] == 0 || res[p] == 9999) return;
    if (low_wins[ev] ? res[p] < rec[ev] : res[p] > rec[ev]) {
        rec[ev] = res[p]; fresh_rec = 1;
        rec_save();
        speaker("YENI REKOR!");
        ses_efekt(sfx_rekor); k_flash(8);
    }
}

/* ---------------------------------------------------------------- 100 m and hurdles: all lanes at once */
static void race(u8 ev) {
    static u8 i, f, n_done, n, hurdles, ai[4];
    static unsigned lead_px;
    static int wy, sx;
    hurdles = ev == E_ENGELLI;
    build(ev == E_ENGELLI ? SC_HURDLE : SC_RACE, 150);
    say(ev_name[ev], 1);
    speaker(hurdles ? "A-B ILE KOS, YUKARI: ZIPLA" : "A VE B'YE SIRAYLA BAS!");
    nl = nplayers == 1 ? 4 : nplayers;
    for (i = 0; i < 4; ++i) { rpos[i] = 0; rspd[i] = 0; rdone[i] = 0; rjump[i] = 0; rstun[i] = 0; last_btn[i] = 0; res[i] = 9999; ai[i] = 20 + diff * 4 + (k_rand() & 3); }
    for (i = 0; i < nl; ++i) draw_runner(i, START_X, LANE_Y0 + i * 24 + 4, S_run0, 1, LANE_Y0 + i * 24);
    for (i = 0; i < nl; ++i) { lane_label(i, 1 + 20 * (i & 1), 25 + 2 * (i >> 1), i < nplayers ? pl_name[i] : (const char *)"RAKIP"); bar8(11 + 20 * (i & 1), 25 + 2 * (i >> 1), 0); }
    wait(30);
    speaker("HAZIRLAN..."); ses_efekt(sfx_geri); wait(50);
    k_sprite(SPR_MISC + 1, START_X + 24, LANE_Y0 - 36, S_pistol, PAL_FX);
    ses_efekt(sfx_kos); ses_muzik(mus_kosu);
    speaker("MARS!");
    frame_t = 0; n_done = 0;
    while (n_done < nl && frame_t < 3000) {
        fr(); if (paused_restart) return; ++frame_t;
        lead_px = 0;
        for (i = 0; i < nl; ++i) {
            if (rdone[i]) { rspd[i] -= rspd[i] > 2 ? 2 : rspd[i]; }
            else if (i < nplayers) {
                f = padn(i);
                if (rstun[i]) --rstun[i];
                else {
                    if ((f & BTN_A) && last_btn[i] != BTN_A) { rspd[i] += 7; last_btn[i] = BTN_A; }
                    else if ((f & BTN_B) && last_btn[i] != BTN_B) { rspd[i] += 7; last_btn[i] = BTN_B; }
                }
                if (rspd[i] > 64) rspd[i] = 64;
                if (hurdles && ((pad_new[i] & BTN_UP) || (dbg_auto && !rjump[i])) && !rjump[i]) { rjump[i] = 24; ses_efekt(sfx_atla); }
            } else {                                    /* computer runner */
                if (frame_t % 5 == 0 && rspd[i] < ai[i]) rspd[i] += 3;
                if (hurdles && !rjump[i])
                    for (f = 0; f < 8; ++f)
                        if (iabs((int)(rpos[i] >> 4) - (int)hurdle_x[f] + 20) < 3 && (k_rand() & 7) < 4 + diff * 2) rjump[i] = 24;
            }
            rspd[i] -= rspd[i] >> 5;
            if (rstun[i] && rspd[i] > 1) --rspd[i];
            rpos[i] += rspd[i];
            if (rjump[i]) --rjump[i];
            if (hurdles && !rjump[i] && !rdone[i])
                for (f = 0; f < 8; ++f)
                    if ((rpos[i] >> 4) + 16 > hurdle_x[f] && (rpos[i] >> 4) < hurdle_x[f] + 12 && !rstun[i] && rspd[i] > 8) {
                        rspd[i] >>= 1; rstun[i] = 20; if (i < nplayers) ses_efekt(sfx_faul);
                    }
            if ((rpos[i] >> 4) >= RACE_LEN && !rdone[i]) {
                rdone[i] = 1; res[i] = frame_t; ++n_done;
                if (n_done == 1) { speaker("BITIS CIZGISI!"); ses_efekt(sfx_bitis); }
            }
            if ((rpos[i] >> 4) > lead_px) lead_px = rpos[i] >> 4;
        }
        kam_takip(lead_px + START_X, 5);
        kam_uygula();
        for (i = 0; i < nl; ++i) {               /* the panel is redrawn every frame: the camera's column streaming writes over it */
            lane_label(i, 1 + 20 * (i & 1), 25 + 2 * (i >> 1), i < nplayers ? pl_name[i] : (const char *)"RAKIP");
            if (rdone[i]) { k_fill_tiles(11 + 20 * (i & 1), 25 + 2 * (i >> 1), 8, 1, ' ', 0); show_value(E_KOSU, 11 + 20 * (i & 1), 25 + 2 * (i >> 1), res[i], pl_pal[i]); }
            else bar8(11 + 20 * (i & 1), 25 + 2 * (i >> 1), rspd[i] >> 3);
        }
        for (i = 0; i < nl; ++i) {
            wy = LANE_Y0 + i * 24 + 4;
            if (rjump[i]) wy -= 12 - iabs((int)rjump[i] - 12);
            draw_runner(i, START_X + (rpos[i] >> 4), wy, rjump[i] ? S_jump : (rdone[i] ? S_cheer : (u8)(S_run0 + ((rpos[i] >> 6) & 3))), !rjump[i], LANE_Y0 + i * 24);
            sx = START_X + (rpos[i] >> 4) - 12 - (int)kam_x;
            k_sprite(SPR_DUS + i, rspd[i] > 30 && !rjump[i] ? sx : -32, LANE_Y0 + i * 24 + 8, S_dust, PAL_FX);
        }
        for (i = 0; i < 12; ++i) oam[SPR_HUR + i].y = 0xF0;
        if (hurdles)
            for (i = 0; i < nl; ++i) {
                n = 0;
                for (f = 0; f < 8 && n < 3; ++f) {
                    sx = START_X + hurdle_x[f] - (int)kam_x;
                    if (sx > -16 && sx < 320) { k_sprite(SPR_HUR + i * 3 + n, sx, LANE_Y0 + i * 24 + 8, S_hurdle, PAL_FX); ++n; }
                }
            }
    }
    wait(60);
}

/* ---------------------------------------------------------------- long jump */
static void atlama(void) {
    static u8 p, tries, f, jumped;
    static unsigned best, spd, t;
    static int x, d, ang, dir;
    int line_x = 800;
    build(SC_JUMP, 150);
    say(ev_name[E_ATLAMA], 1);
    wind = (int)(k_rand() % 7) - 3;
    for (p = 0; p < nplayers; ++p) {
        best = 0;
        for (tries = 0; tries < 2; ++tries) {
            cur = p; kam_ayarla(0);
            say(ev_name[E_ATLAMA], 1);
            lane_label(p, 2, 25, pl_name[p]);
            speaker("A-B: KOS  YUKARI: ZIPLA  A: ACI");
            ses_muzik(mus_atlama);
            x = 0; spd = 0; jumped = 0; last_btn[p] = 0;
            while (!jumped && x < line_x + 40) {
                fr(); if (paused_restart) return;
                f = padn(p);
                if ((f & BTN_A) && last_btn[p] != BTN_A) { spd += 7; last_btn[p] = BTN_A; }
                else if ((f & BTN_B) && last_btn[p] != BTN_B) { spd += 7; last_btn[p] = BTN_B; }
                if (spd > 64) spd = 64;
                spd -= spd >> 5;
                x += spd >> 3;
                if ((pad_new[p] & BTN_UP) || (dbg_auto && x > line_x - 12)) jumped = 1;
                kam_takip(START_X + x, 6); kam_uygula();
                lane_label(p, 2, 25, pl_name[p]);
                draw_runner(0, START_X + x, LANE_Y0 + 32, (u8)(S_run0 + ((x >> 3) & 3)), 1, LANE_Y0 + 24);
            }
            ses_dur();
            d = 0;
            if (!jumped || x > line_x) { say("FAUL!", 3); ses_efekt(sfx_faul); wait(60); }
            else {
                ses_efekt(sfx_atla);
                ang = 0; dir = 1; f = 0;
                for (t = 0; t < 200 && !f; ++t) {                    /* the angle gauge sweeps 0 .. 90 */
                    fr(); if (paused_restart) return; ang += dir * 3; if (ang >= 90) dir = -1; if (ang <= 0) dir = 1;
                    k_fill_tiles(10, 27, 20, 1, T_bar_e, PAL_UI); k_fill_tiles(10, 27, (u8)((ang * 20) / 90), 1, T_bar_f, PAL_UI);
                    draw_runner(0, START_X + x, LANE_Y0 + 20, S_jump, 0, 0);
                    if ((padn(p) & BTN_A) || (dbg_auto && ang > 40)) f = 1;
                }
                k_fill_tiles(10, 27, 20, 1, ' ', 0);
                d = 90 - iabs(ang - 45) * 2;                           /* 90 best */
                d = (int)(spd >> 1) * 7 + d * 3 + wind * 12 - (line_x - x) * 2;
                if (d < 60) d = 60;
                t = d / 60 + 1;
                for (f = 0; f < 36; ++f) {
                    fr(); if (paused_restart) return;
                    x += t;
                    kam_takip(START_X + x, 6); kam_uygula();
                    draw_runner(0, START_X + x, LANE_Y0 + 16 - (18 - iabs((int)f - 18)), S_jump, 0, 0);
                }
                draw_runner(0, START_X + x, LANE_Y0 + 32, S_cheer, 1, LANE_Y0 + 24);
                d += 300;
                say("OLCUM:", 1); show_value(E_ATLAMA, 9, 1, d, 1);
                ses_efekt(sfx_olcum);
                wait(60);
            }
            if ((unsigned)d > best) best = d;
        }
        res[p] = best;
        check_record(E_ATLAMA, p);
        wait(40);
    }
}

/* ---------------------------------------------------------------- shot put */
static void gulle(void) {
    static u8 p, f, rel;
    static unsigned spd, t;
    static int ang, dir, d, bx, by, k;
    build(SC_FIELD, 40);
    say(ev_name[E_GULLE], 1);
    wind = (int)(k_rand() % 7) - 3;
    for (p = 0; p < nplayers; ++p) {
        cur = p; say(ev_name[E_GULLE], 1);
        lane_label(p, 2, 25, pl_name[p]);
        speaker("DON: A-B  BIRAK: YUKARI");
        ses_muzik(mus_gulle);
        spd = 0; last_btn[p] = 0; rel = 0; ang = 0; dir = 1;
        for (t = 0; t < 400 && !rel; ++t) {
            fr(); if (paused_restart) return;
            f = padn(p);
            if ((f & BTN_A) && last_btn[p] != BTN_A) { spd += 8; last_btn[p] = BTN_A; }
            else if ((f & BTN_B) && last_btn[p] != BTN_B) { spd += 8; last_btn[p] = BTN_B; }
            if (spd > 70) spd = 70;
            spd -= spd >> 5;
            ang += dir * 2; if (ang >= 90) dir = -1; if (ang <= 0) dir = 1;
            k_fill_tiles(2, 27, 14, 1, T_bar_e, PAL_UI); k_fill_tiles(2, 27, (u8)((spd * 14) / 70), 1, T_bar_f, PAL_UI);
            k_fill_tiles(22, 27, 14, 1, T_bar_e, PAL_UI); k_fill_tiles(22, 27, (u8)((ang * 14) / 90), 1, T_bar_f, PAL_UI);
            draw_runner(0, 56, 138, (t >> 2) & 1 ? S_throw : S_run1, 1, 130);
            if ((pad_new[p] & BTN_UP) || (dbg_auto && t > 120 && ang > 40 && ang < 50)) rel = 1;
        }
        ses_efekt(sfx_gulle);
        d = 90 - iabs(ang - 45) * 2;
        d = (int)spd * 9 + d * 4 + wind * 15;
        if (d < 80) d = 80;
        bx = 72; by = 130;
        for (k = 0; k < 40; ++k) {
            fr(); if (paused_restart) return;
            bx += d / 90 + 2; by = 130 - (30 - iabs(k - 20) * 3 / 2) + (k > 20 ? (k - 20) / 2 : 0);
            k_sprite(SPR_MISC, bx, by, S_ball, PAL_FX);
            draw_runner(0, 56, 138, S_throw, 1, 130);
        }
        k_sprite(SPR_MISC, bx, 146, S_ball, PAL_FX);
        res[p] = (unsigned)(d + 300);
        say("OLCUM:", 1); show_value(E_GULLE, 9, 1, res[p], 1);
        ses_efekt(sfx_olcum);
        check_record(E_GULLE, p);
        wait(70);
        k_sprite(SPR_MISC, -32, 0, 0, 0);
    }
}

/* ---------------------------------------------------------------- weightlifting */
static void halter(void) {
    static u8 p, f, hits, beat;
    static int bal, drift;
    static unsigned t;
    build(SC_STAGE, 40);
    say(ev_name[E_HALTER], 1);
    for (p = 0; p < nplayers; ++p) {
        cur = p; say(ev_name[E_HALTER], 1);
        lane_label(p, 2, 25, pl_name[p]);
        speaker("A: RITIMDE BAS  SOL SAG: DENGE");
        ses_muzik(mus_halter);
        hits = 0; bal = 0; drift = 1;
        for (t = 0; t < 600; ++t) {
            fr(); if (paused_restart) return;
            if (!(t & 15)) drift = (int)(k_rand() % 5) - 2;
            bal += drift;
            f = pad[p];
            if (f & BTN_LEFT) bal -= 3;
            if (f & BTN_RIGHT) bal += 3;
            if (dbg_auto) bal = bal > 0 ? bal - 4 : bal + 4;
            if (iabs(bal) > 60) { say("DENGE KAYBETTIN!", 3); ses_efekt(sfx_faul); break; }
            beat = (u8)((t >> 3) & 7);                                    /* a marker runs along 8 slots */
            k_fill_tiles(10, 27, 20, 1, T_bar_e, PAL_UI); k_fill_tiles(10 + beat * 2, 27, 2, 1, T_bar_f, PAL_UI);
            k_fill_tiles(14, 29, 12, 1, T_bar_e, PAL_UI); k_tile(20 + bal / 6, 29, T_star, PAL_UI);
            draw_runner(0, 148 + bal / 12, 128 - (hits > 3 ? 4 : 0), S_lift, 1, 132);
            if ((padn(p) & BTN_A) && !(dbg_auto && !(beat >= 6 && (t & 7) == 0))) {
                if (beat >= 6) { ++hits; ses_efekt(sfx_olcum); k_flash(1); } else { ses_efekt(sfx_tik); if (hits) --hits; }
            }
            if (hits >= 10) break;
        }
        ses_dur();
        res[p] = hits * 10 + (hits >= 10 ? 20 : 0);
        say("KALDIRILAN:", 1); show_value(E_HALTER, 14, 1, res[p], 1);
        check_record(E_HALTER, p);
        wait(70);
    }
}

/* ---------------------------------------------------------------- reflex */
static void refleks(void) {
    static u8 p, early, t;
    static unsigned wt;
    build(SC_TRACK, 40);
    say(ev_name[E_REFLEKS], 1);
    for (p = 0; p < nplayers; ++p) {
        cur = p; say(ev_name[E_REFLEKS], 1);
        lane_label(p, 2, 25, pl_name[p]);
        speaker("TABANCAYI BEKLE, A'YA BAS");
        ses_muzik(mus_refleks);
        draw_runner(0, 140, LANE_Y0 + 28, S_run0, 1, LANE_Y0 + 20);
        k_sprite(SPR_MISC + 2, 220, LANE_Y0 + 16, S_flagpole, PAL_FX);
        wt = 90 + (k_rand() & 127) + (k_rand() & 63);
        early = 0;
        while (wt--) { fr(); if (paused_restart) return; if (pad_new[p] & BTN_A) { early = 1; break; } }
        if (early) { say("ERKEN! FAUL", 3); ses_efekt(sfx_faul); res[p] = 9999; }
        else {
            ses_dur(); ses_efekt(sfx_sinyal);
            k_sprite(SPR_MISC + 1, 150, LANE_Y0 + 4, S_pistol, PAL_FX); k_flash(2);
            speaker("SIMDI!");
            t = 0;
            do { fr(); if (paused_restart) return; ++t; } while (!(pad_new[p] & BTN_A) && t < 250 && !(dbg_auto && t > 14));
            res[p] = (unsigned)t * 50 / 3;
            say("SURE:", 1); show_value(E_REFLEKS, 9, 1, res[p], 1);
            check_record(E_REFLEKS, p);
            draw_runner(0, 140, LANE_Y0 + 28, S_cheer, 1, LANE_Y0 + 20);
        }
        wait(70);
        k_sprite(SPR_MISC + 1, -32, 0, 0, 0);
    }
}

#pragma code-name (push, "EKCODE")
#pragma rodata-name (push, "EKDATA")
/* ---------------------------------------------------------------- cards, tables, podium */
static void intro(u8 ev) {
    k_hide_sprites(0);
    k_fade_out(10);
    k_clear_map();
    big_reset();
    big_center(3, ev_name[ev]);
    k_print(8, 9, "MAHALLE REKORU:", 2); show_value(ev, 24, 9, rec[ev], 0);
    k_print(8, 12, ev == E_KOSU || ev == E_ENGELLI ? "SIRAYLA A VE B'YE BAS." : ev == E_ATLAMA ? "KOS, CIZGIDEN ONCE ZIPLA." : ev == E_GULLE ? "DON VE SAT." : ev == E_HALTER ? "RITIMDE BAS, DENGEDE KAL." : "SILAHI BEKLE, SONRA BAS.", 0);
    k_print(8, 15, "OYUNCU SAYISI:", 0); k_print_num(23, 15, nplayers, 1, 1);
    k_print(11, 24, "A: BASLA", 1);
    load_pal();
    ses_muzik(mus_baslik);
    k_fade_in(10);
    do k_wait_frame(); while (!(any_new() & (BTN_A | BTN_START)) && !dbg_auto);
    if (dbg_auto) wait(30);
}

static void table(u8 ev) {
    u8 i;
    k_fade_out(10);
    k_hide_sprites(0);
    k_clear_map();
    big_reset();
    big_center(2, ev_name[ev]);
    for (i = 0; i < nplayers; ++i) {
        k_print(7, 8 + 3 * i, pl_name[i], 2);
        if (res[i] == 9999) k_print(17, 8 + 3 * i, "FAUL", 3); else show_value(ev, 17, 8 + 3 * i, res[i], 0);
        k_print(27, 8 + 3 * i, "+", 1); k_print_num(28, 8 + 3 * i, gain[i], 1, 1);
    }
    k_print(10, 22, "DEVAM: A", 1);
    load_pal();
    ses_muzik(mus_sampiyon);
    k_fade_in(10);
    do k_wait_frame(); while (!(any_new() & (BTN_A | BTN_START)) && !dbg_auto);
    if (dbg_auto) wait(30);
}

static void podium(void) {
    static const u8 px_[4] = { 152, 88, 216, 264 }, top_[4] = { 15, 17, 18, 22 };
    u8 order[4], i, j, t, n, h;
    unsigned f;
    char nm[3];
    unsigned long puan;
    signed char sira;
    for (i = 0; i < nplayers; ++i) order[i] = i;
    for (i = 0; i < nplayers; ++i) for (j = i + 1; j < nplayers; ++j) if (pts[order[j]] > pts[order[i]]) { t = order[i]; order[i] = order[j]; order[j] = t; }
    for (i = 0; i < nplayers; ++i) medal[order[i]] = i;
    k_hide_sprites(0);
    k_fade_out(10);
    k_clear_map(); scene = SC_PODIUM;
    kam_init(fill, 40, HUD); kam_ayarla(0); k_split2(0, 0, 0);
    big_reset();
    big_center(1, "SAMPIYON");
    ctext(3, pl_name[order[0]], 1);
    for (i = 0; i < nplayers; ++i) {
        k_tile(8, 23 + i * 2, T_badge, PAL_ATH + order[i]);
        k_print(10, 23 + i * 2, pl_name[order[i]], i == 0 ? 1 : pl_pal[order[i]]);
        k_print_num(22, 23 + i * 2, pts[order[i]], 2, 0); k_print(25, 23 + i * 2, "PUAN", 0);
    }
    load_pal();
    ses_muzik(mus_podyum);
    k_fade_in(10);
    n = nplayers;
    for (f = 0; f < 700; ++f) {
        fr();
        for (i = 0; i < n; ++i) {
            j = order[i];
            h = top_[i] * 8 - 15 - (((f >> 3) & 1) && i < 3 ? 3 : 0);
            k_sprite(SPR_ATH + j, px_[i], h, i < 3 ? S_cheer : S_run0, PAL_ATH + j);
            k_sprite(SPR_SHA + j, px_[i], top_[i] * 8 - 4, S_shadow, PAL_FX);
            if (i < 3) k_sprite(SPR_DUS + j, px_[i] + 14, h - 8, S_medal, PAL_FX); else k_sprite(SPR_DUS + j, -32, 0, 0, 0);
        }
        for (t = 0; t < 12; ++t) k_sprite(SPR_CON + t, (20 + t * 27 + (f >> 1) * (t % 3 + 1)) % 300, 36 + ((f * (t % 3 + 2) + t * 37) % 140), S_conf0 + (t % 6), PAL_FX);
        if (f > 90 && (any_new() & (BTN_A | BTN_START))) break;
        if (dbg_auto && f > 120) break;
    }
    puan = (unsigned long)pts[order[0]] * 100;
    sira = rekor_sira(5, puan);
    if (sira >= 0) {
        k_hide_sprites(0); k_fade_out(10); k_clear_map();
        load_pal(); k_fade_in(10);
        nm[0] = nm[1] = nm[2] = 'A';
        if (!dbg_auto) rekor_isim_gir(nm, puan, sira, 1);
        rekor_ekle(5, sira, nm, puan);
    }
}

static u8 menu_event(void) {
    u8 sel = 0, p;
    load_pal();
    k_hide_sprites(0);
    k_clear_map();
    big_reset();
    big_center(2, "BRANS SEC");
    k_print(12, 8, "HEPSI", 1);
    for (p = 0; p < N_EV; ++p) k_print(12, 10 + p * 2, ev_name[p], 0);
    for (;;) {
        for (p = 0; p < 7; ++p) k_tile(10, 8 + p * 2, p == sel ? '>' : ' ', 1);
        k_wait_frame();
        if (((pad[0] | pad[1]) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) k_menu();
        if (dbg_auto) return 255;
        p = any_new();
        if ((p & BTN_DOWN) && sel < 6) { ++sel; ses_efekt(sfx_tik); }
        if ((p & BTN_UP) && sel) { --sel; ses_efekt(sfx_tik); }
        if (p & (BTN_A | BTN_START)) return sel == 0 ? 255 : sel - 1;
    }
}

static void title(void) {
    u8 f = 0, p;
    k_hide_sprites(0);
    k_fade_out(8);
    scene = SC_TITLE;
    k_clear_map(); k_scroll(0, 0); k_split(0, 0, 0);
    kam_init(fill, 40, HUD); kam_ayarla(0);
    big_reset();
    big_center(1, "MAHALLE");
    big_center(3, "OLIMPIYATI");
    ctext(12, "OYUNCU SAYISI:  ", 0);
    ctext(14, "ZORLUK:  ", 0);
    ctext(16, "SHIFT:A  CTRL:B  OKLAR:YON", 2);
    ctext(18, "SPACE:DUR   ESC:MENU", 2);
    ctext(20, "EN IYI PUAN", 1);
    rekor_goster(5, 14, 22, 0);
    ctext(27, "A / SPACE: BASLA", 1);
    load_pal();
    ses_muzik(mus_baslik);
    k_seg_number((unsigned)rekor_puan(5, 0));
    k_fade_in(10);
    for (;;) {
        k_wait_frame(); ++f; ++dbg_loops;
        cycle();
        kam_uygula();
        k_print_num(28, 12, nplayers, 1, 1);
        k_print(25, 14, diff == 0 ? "KOLAY " : diff == 1 ? "NORMAL" : "ZOR   ", nplayers == 1 ? 1 : 0);
        for (p = 0; p < 4; ++p) k_sprite(p, 60 + p * 64, 62 + ((f >> 4) & 1) * 2, (u8)(S_run0 + ((f >> 3) & 3)), PAL_ATH + p);
        if (((pad[0] | pad[1]) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) k_menu();
        p = any_new();
        if ((p & BTN_RIGHT) && nplayers < 4) { ++nplayers; ses_efekt(sfx_tik); }
        if ((p & BTN_LEFT) && nplayers > 1) { --nplayers; ses_efekt(sfx_tik); }
        if ((p & BTN_DOWN) && diff < 2) { ++diff; ses_efekt(sfx_tik); }
        if ((p & BTN_UP) && diff) { --diff; ses_efekt(sfx_tik); }
        if (p & (BTN_A | BTN_START)) break;
        if (dbg_ev) break;
    }
    ses_efekt(sfx_geri);
}
#pragma rodata-name (pop)
#pragma code-name (pop)

static void play_event(u8 ev) {
    u8 i;
    cur_ev = ev;
    do {
        paused_restart = 0;
        fresh_rec = 0;
        for (i = 0; i < 4; ++i) { res[i] = low_wins[ev] ? 9999 : 0; gain[i] = 0; }
        intro(ev);
        switch (ev) {
        case E_KOSU: case E_ENGELLI: race(ev); if (!paused_restart) for (i = 0; i < nplayers; ++i) check_record(ev, i); break;
        case E_ATLAMA: atlama(); break;
        case E_GULLE: gulle(); break;
        case E_HALTER: halter(); break;
        default: refleks(); break;
        }
    } while (paused_restart);
    award(ev);
    table(ev);
}

void main(void) {
    static const u8 slots[12] = { 0, 4, 8, 12, 16, 20, 24, 28, 224, 228, 232, 236 };
    u8 i, ev;
    k_ek_yukle();
    k_init();
    PPU_CTRL = 0;
    k_vunpack(TILE_BASE * 32, tiles_data);
    k_vunpack(0x2000, sprites_data);
    big_init(slots, 12, PAL_BIG);
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR | CTRL_RASTER;
    k_seed(0x0A11);
    rekor_baslat(5, 1200UL);
    rec_load();
    nplayers = 2; diff = 1;
    for (;;) {
        title();
        k_seed(0x0A11 + frame_count);
        for (i = 0; i < 4; ++i) pts[i] = 0;
        mode_ev = dbg_ev ? dbg_ev - 1 : menu_event();
        if (mode_ev == 255) { for (ev = 0; ev < N_EV; ++ev) play_event(ev); }
        else play_event(mode_ev);
        podium();
        dbg_ev = 0;
    }
}
