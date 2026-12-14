/* Palette fades, flash and screen shake: see fade.h */
#include "konsol.h"
#include "fade.h"
#pragma static-locals (on)

unsigned char fade_snap[512];           /* 256 colours as stored in the PPU: [GGGGBBBB, ----RRRR] */
static unsigned char snapped, faded;    /* faded = 1 while PPU palettes are held at black (level 0) */
unsigned char fade_scl[17 * 16];        /* scl[level * 16 + c] = c * level / 16, rounded (made on the first snapshot) */
static unsigned char scl_made;
static unsigned char fbuf[32];

static void snap_init(void) {
    unsigned char l, c;
    if (!scl_made) {
        for (l = 0; l <= 16; ++l)
            for (c = 0; c < 16; ++c) fade_scl[(l << 4) + c] = (unsigned char)(((unsigned)c * l + 8) >> 4);
        scl_made = 1;
    }
}

void k_fade_snap(void) {
    unsigned i;
    snap_init();
    k_vaddr(0x5000);
    for (i = 0; i < 512; ++i) fade_snap[i] = PPU_VDATA;
    snapped = 1;
    faded = 0;
}

/* After a fade to black, untouched palettes are still 0 in PPU RAM: merge only palettes the game rewrote
 * since the fade out (for palette 0, backdrop colour 0 and text/tile colours 1..15 are checked separately). */
static void fade_merge(void) {
    unsigned char p, k, nz, v;
    unsigned char *dst = fade_snap;
    snap_init();
    k_vaddr(0x5000);
    v = PPU_VDATA; k = PPU_VDATA;
    if (v | k) { dst[0] = v; dst[1] = k; }
    nz = 0;
    for (k = 2; k < 32; ++k) { v = PPU_VDATA; fbuf[k] = v; nz |= v; }
    if (nz) for (k = 2; k < 32; ++k) dst[k] = fbuf[k];
    dst += 32;
    for (p = 1; p < 16; ++p) {
        nz = 0;
        for (k = 0; k < 32; ++k) { v = PPU_VDATA; fbuf[k] = v; nz |= v; }
        if (nz) for (k = 0; k < 32; ++k) dst[k] = fbuf[k];
        dst += 32;
    }
    snapped = 1;
}

extern unsigned char fade_level_arg, fade_mask_arg;
void fade_apply(void);                    /* fadeapply.s */

/* the snapshot towards black (mask 0) or towards white (mask 15: the table is used on the complement)
 * by `level` 0..16 (16 = unchanged) */
static void apply(unsigned char level, unsigned char mask) {
    fade_level_arg = level; fade_mask_arg = mask;
    fade_apply();
}

void k_fade_level(unsigned char level) {
    if (!snapped) k_fade_snap();
    if (level > 16) level = 16;
    apply(level, 0);
    faded = (level == 0);
}

void k_fade_out(unsigned char frames) {
    unsigned char f;
    if (snapped && faded) { fade_merge(); return; }   /* already black: fading again would flash the old colours */
    k_fade_snap();
    for (f = 1; f <= frames; ++f) {
        k_wait_frame();
        apply(16 - (unsigned char)(((unsigned)f * 16) / frames), 0);
    }
    apply(0, 0);
    faded = 1;
}

void k_fade_in(unsigned char frames) {
    unsigned char f;
    if (snapped && faded) fade_merge(); else k_fade_snap();
    apply(0, 0);
    for (f = 1; f <= frames; ++f) {
        k_wait_frame();
        apply((unsigned char)(((unsigned)f * 16) / frames), 0);
    }
    apply(16, 0);
    faded = 0;
}

void k_flash(unsigned char frames) {
    unsigned char f;
    k_fade_snap();
    apply(0, 15);                         /* all white */
    for (f = 1; f <= frames; ++f) {
        k_wait_frame();
        apply((unsigned char)(((unsigned)f * 16) / frames), 15);
    }
    apply(16, 15);
}

signed char shake_dx, shake_dy;
static unsigned char sh_amp, sh_left, sh_total;

void k_shake(unsigned char amp, unsigned char frames) {
    sh_amp = amp; sh_left = sh_total = frames;
}

void k_shake_tick(void) {
    unsigned char a;
    if (!sh_left) { shake_dx = shake_dy = 0; return; }
    --sh_left;
    a = (unsigned char)(((unsigned)sh_amp * sh_left) / sh_total);   /* dies down */
    if (!a) { shake_dx = shake_dy = 0; return; }
    shake_dx = (signed char)(k_rand() % (2 * a + 1)) - (signed char)a;
    shake_dy = (signed char)(k_rand() % (2 * a + 1)) - (signed char)a;
}

void k_scroll_s(unsigned x, unsigned char y) { k_scroll(x + shake_dx, y + shake_dy); }
void k_split_s(unsigned char line, unsigned x, unsigned char y) { k_split(line, x + shake_dx, y + shake_dy); }
