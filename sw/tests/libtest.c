/* Test program for the shared library parts (fade, kamera, msprite, kutu, rekor, durak, k_split2).
 * tests/test_sw.py (section "kutuphane") puts a command in `cmd`, runs frames, and waits for `done` to follow it. */
#include "konsol.h"
#include "ses.h"
#include "fade.h"
#include "kamera.h"
#include "msprite.h"
#include "kutu.h"
#include "rekor.h"
#include "durak.h"

volatile unsigned char cmd, done, res;
volatile unsigned char a1, a2;
volatile unsigned lw;                    /* a 16 bit argument */
volatile unsigned long lres;
volatile unsigned char log_dx[40], log_dy[40];
volatile char name[4];

static const unsigned pal_a[4] = { 0x113, 0xF84, 0x4C8, 0x84F };

static void fill(unsigned col, unsigned char *t, unsigned char *a) {
    unsigned char r;
    for (r = 0; r < 30; ++r) { t[r] = (unsigned char)(col * 3 + r); a[r] = (unsigned char)(col & 7); }
}

static const msp_part_t hero_parts[3] = { { -8, -16, 5, 1 }, { 8, -16, 6, 2 }, { -8, 0, 7, 3 } };
static const msp_t hero = { 3, hero_parts };
static const msp_part_t hero2_parts[1] = { { 0, 0, 9, 1 } };
static const msp_t hero2 = { 1, hero2_parts };
static const msp_t *const walk_frames[2] = { &hero, &hero2 };
static const anim_t walk = { 2, 3, walk_frames };
static anim_state_t as;
static unsigned char pat_a[128], pat_b[128];
static const char *const texts[3] = { "HELLO WORLD THIS IS A LONG TEXT|SECOND PAGE", "ONE\nTWO", "" };

void main(void) {
    unsigned char i;
    k_init();
    k_palette(1, pal_a, 4);
    for (;;) {
        k_wait_frame();
        if (!cmd) continue;
        switch (cmd) {
        case 1: k_fade_out(a1); break;
        case 2: k_palette(1, pal_a, 4); k_fade_in(a1); break;
        case 3: k_flash(a1); break;
        case 4:
            k_shake(a1, a2);
            for (i = 0; i < 40; ++i) { k_wait_frame(); k_shake_tick(); log_dx[i] = shake_dx; log_dy[i] = shake_dy; }
            break;
        case 5: kam_init(fill, lw, a1); kam_ayarla(0); break;
        case 6: kam_takip(lw, a1); kam_uygula(); break;
        case 7: kam_ayarla(lw); kam_uygula(); break;
        case 8:
            k_scroll(0, 0); k_split(40, 100, 0); k_split2(a1 ? 0 : 120, 200, 0); break;
        case 9:
            i = msp_draw(a1, 100, 100, &hero, a2, 0xFF);
            res = i; break;
        case 10:
            anim_set(&as, &walk);
            for (i = 0; i < a1; ++i) { res = (&hero == anim_step(&as)) ? 0 : 1; log_dx[i] = res; }
            break;
        case 11:
            for (i = 0; i < 128; ++i) { pat_a[i] = i; pat_b[i] = 255 - i; }
            msp_pattern(3, pat_a); msp_pattern(4, pat_b);
            for (i = 0; i < 6; ++i) msp_pattern(10 + i, pat_a);
            res = 1; break;
        case 12: msp_flush(); break;
        case 13: kutu_ac(2, 2, a1, a2, 0); kutu_yaz(texts[lw]); break;
        case 14: res = kutu_adim(); break;
        case 15: rekor_baslat(a1, lw); break;
        case 16: lres = rekor_puan(a1, a2); break;
        case 17: res = (unsigned char)rekor_sira(a1, lres); break;
        case 18: rekor_ekle(a1, a2, (const char *)name, lres); break;
        case 19: rekor_isim_gir((char *)name, lres, a1, 0); break;
        case 20: res = durak(0); break;
        }
        done = cmd;
        cmd = 0;
    }
}
