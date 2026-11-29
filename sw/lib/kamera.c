/* Scrolling camera with column streaming: see kamera.h */
#include "konsol.h"
#include "kamera.h"

unsigned kam_x;
static kam_fill_fn fill_fn;
static unsigned world_cols, lo, hi;       /* world columns [lo, hi) are in the map (never more than 64) */
static unsigned char hud;
static unsigned char tiles[30], attrs[30];

static void draw_col(unsigned col) {
    unsigned char r;
    unsigned a = 0x4000 + ((col & 63) << 1);
    fill_fn(col, tiles, attrs);
    for (r = hud; r < 30; ++r) {
        k_vaddr(a + ((unsigned)r << 7));
        PPU_VDATA = tiles[r];
        PPU_VDATA = attrs[r];
    }
}

static void stream(void) {
    unsigned c = kam_x >> 3, need = c + 41;
    if (need > world_cols) need = world_cols;
    while (hi < need) {
        draw_col(hi++);
        if (hi - lo > 64) lo = hi - 64;
    }
    while (lo > c) draw_col(--lo);
}

void kam_init(kam_fill_fn fill, unsigned cols, unsigned char hud_rows) {
    fill_fn = fill; world_cols = cols; hud = hud_rows;
    kam_x = lo = hi = 0;
}

void kam_ayarla(unsigned x) {
    unsigned maxx = world_cols * 8 - 320;
    kam_x = x > maxx ? maxx : x;
    lo = hi = kam_x >> 3;
    stream();
}

void kam_takip(unsigned target, unsigned char hiz) {
    unsigned maxx = world_cols * 8 - 320, want;
    want = target < 160 ? 0 : target - 160;
    if (want > maxx) want = maxx;
    if (want > kam_x) kam_x = want - kam_x > hiz ? kam_x + hiz : want;
    else if (want < kam_x) kam_x = kam_x - want > hiz ? kam_x - hiz : want;
    stream();
}

void kam_uygula(void) {
    if (hud) {
        k_scroll(0, 0);
        k_split(hud * 8 - 2, kam_x & 511, 0);
    } else {
        k_scroll(kam_x & 511, 0);
        k_split(0, 0, 0);
    }
}
