/* Pause menu: see durak.h */
#include "konsol.h"
#include "ses.h"
#include "durak.h"

#define BX 11
#define BY 10
#define BW 18
#define BH 9

static unsigned char saved[BW * BH * 2];

static void rows(unsigned char save) {
    unsigned char r, i;
    unsigned char *p = saved;
    for (r = 0; r < BH; ++r) {
        k_vaddr(0x4000 + ((unsigned)(BY + r) << 7) + (BX << 1));
        if (save) for (i = 0; i < BW * 2; ++i) *p++ = PPU_VDATA;
        else for (i = 0; i < BW * 2; ++i) PPU_VDATA = *p++;
    }
}

static const char *const items[3] = { "DEVAM", "YENIDEN BASLA", "MENUYE DON" };

unsigned char durak(unsigned char pal) {
    unsigned char sel = 0, i, r;
    rows(1);
    k_fill_tiles(BX, BY, BW, BH, ' ', pal);
    k_tile(BX, BY, '+', pal); k_tile(BX + BW - 1, BY, '+', pal);
    k_tile(BX, BY + BH - 1, '+', pal); k_tile(BX + BW - 1, BY + BH - 1, '+', pal);
    for (i = 1; i < BW - 1; ++i) { k_tile(BX + i, BY, '-', pal); k_tile(BX + i, BY + BH - 1, '-', pal); }
    for (i = 1; i < BH - 1; ++i) { k_tile(BX, BY + i, ':', pal); k_tile(BX + BW - 1, BY + i, ':', pal); }
    k_print(BX + 5, BY + 2, "DURAKLADI", pal);
    for (i = 0; i < 3; ++i) k_print(BX + 4, BY + 4 + i, items[i], pal);
    ses_ses(4);
    k_sfx(SFX_BLIP);
    for (;;) {
        for (i = 0; i < 3; ++i) k_tile(BX + 2, BY + 4 + i, i == sel ? '>' : ' ', pal);
        k_wait_frame();
        if ((pad_new[0] | pad_new[1]) & BTN_UP && sel) { --sel; k_sfx(SFX_BLIP); }
        if ((pad_new[0] | pad_new[1]) & BTN_DOWN && sel < 2) { ++sel; k_sfx(SFX_BLIP); }
        if ((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)) {
            r = sel;
            break;
        }
        if ((pad_new[0] | pad_new[1]) & BTN_B) { r = DURAK_DEVAM; break; }
    }
    k_sfx(SFX_PICKUP);
    ses_ses(15);
    rows(0);
    return r;
}
