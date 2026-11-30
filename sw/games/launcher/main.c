/* AMIRAL 64 launcher: the cartridge's first entry (flagged in the directory), started by the boot ROM instead
 * of its text menu. Cold start: the opening scene (night sea, lighthouse beam, helm-and-anchor emblem, the five
 * channel fanfare). Then four tabs: OYUNLAR (the games as cards on a gliding strip: up to 15, read from the
 * directory), MUZIK KUTUSU (songs and effects with channel meters), KOL TESTI (the four pads and the keys, live)
 * and HAKKINDA. Select changes the tab. Left alone for 30 seconds the menu turns into the demo: the opening
 * again, then each game's card in turn. A or Start plays a game: the boot ROM's API at $FFF0 loads it.
 * Coming back from a game skips the opening and keeps the selection.
 *
 * Loaded at $0400 (game_c_ek.cfg): the art, icons and music are in the cartridge's extra data ($B000). */
#include "konsol.h"
#include "ses.h"
#include "bigtext.h"
#include "kamera.h"
#include "rekor.h"
#include "fade.h"
#pragma static-locals (on)
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#include "acilis.h"
#include "tabs.h"
#include "icons.h"
#include "muzik.h"
#pragma rodata-name (pop)

#define CART_ADDR_L REG(0x8710)
#define CART_ADDR_M REG(0x8711)
#define CART_ADDR_H REG(0x8712)
#define CART_DATA   REG(0x8713)
#define CART_STATUS REG(0x8714)
#define CART_SRC    REG(0x8715)
#define WARM ((unsigned char *)0x02FC)      /* 'K', 'W', last selection: survives a game */

/* palettes: 0-3 text (white, yellow, cyan, red), 4 backdrop bands, 5 card frames and sea, 6 the chosen card's
 * frame, 7 big title letters, 8-14 icons (tabs: meters and pads), 15 sprites */
#define PAL_BG 4
#define PAL_FRAME 5
#define PAL_SEL 6
#define PAL_TITLE 7
#define PAL_ICON 8
#define PAL_SPR 15

#define MAXG 15                 /* the directory holds 16 entries, one of them is this launcher */
#define HUD_ROWS 15             /* map rows 0-14 stay put; the strip below scrolls (split line 118) */
#define STRIP_ROW 17            /* top row of the cards */
#define CARD_W 7                /* tiles per card slot (6 card + 1 gap) */
#define MARGIN 18               /* empty columns before the first card and after the last: it centres */
#define WAVE_ROW 24             /* waves from this map row down (their own scroll band from line 190) */
#define ICON_SLOTS 7
#define ICON_BASE (TILE_BASE + TILE_COUNT)   /* 136: seven icon slots of 16 tiles, then the two bigtext slots */
#if TB_TILE_BASE != ICON_BASE
#error tabs.txt must be made with --tile-base = ICON_BASE (sw/Makefile)
#endif
#define TAB_GAMES 0
#define TAB_MUSIC 1
#define TAB_PAD 2
#define TAB_ABOUT 3
#define IDLE_DEMO 1800          /* frames without a key before the demo (30 s) */

/* the cartridge directory (games only, the launcher itself left out) */
unsigned char ngames, sel;
static char names[MAXG][21];
static unsigned char pmin[MAXG], pmax[MAXG], icon[MAXG], index[MAXG];
static unsigned char dir_raw[32];

static unsigned t;              /* frames since start */
unsigned char tab;                 /* (global: the tests read it) */
static unsigned char title_fade;
static unsigned char bright = 16;      /* 0..16: fades the backdrop bands */
static unsigned char icon_owner[ICON_SLOTS];

/* ---------------------------------------------------------------- text for each icon (the cartridge's picture number) */
static const char *const desc1[ICON_COUNT] = {
    "KARTUSTAKI BIR OYUN",
    "MADENI KAZ, KRISTALLERI TOPLA.",
    "UZAYDA KAYAN BIR NISANCI OYUNU.",
    "ARENAYA FITILLI BOMBALAR KOY,",
    "KOSU, UZUN ATLAMA VE REFLEKS:",
    "DUSEN BLOKLARI YERLESTIR,",
    "POKER ELLERI VE TILSIMLAR:",
    "USSUN KORIDORLARINDA GOLGE AVI.",
    "ZIPLA, MANTARLARI EZ, DUNYALARI GEC.",
    "SALLANAN KANCAYLA ALTIN AVLA,",
};
static const char *const desc2[ICON_COUNT] = {
    "",
    "DUSEN KAYALARA DIKKAT ET!",
    "DALGALARI ATLAT, SKORU KATLA.",
    "AYAKTA KALAN SON OYUNCU OL.",
    "MAHALLENIN SAMPIYONU KIM?",
    "SIRALARI TAMAMLA, HIZA DAYAN.",
    "HER TOHUMDA BASKA BIR KADER.",
    "BIRINCI SAHIS, GERCEK ZAMANLI 3B!",
    "DORUK'UN YOLU PRENSESE CIKAR.",
    "UZUNLUGU SEN AYARLA, KASAYI DOLDUR.",
};
static const char *const genre[ICON_COUNT] = {
    "OYUN", "MACERA", "AKSIYON", "PARTI", "PARTI", "BULMACA", "KART  ROGUELIKE", "3B NISANCI", "PLATFORM", "BECERI",
};
/* the shared high score slot of each game (sw/lib/rekor.h), 255 = none */
static const unsigned char rekor_slot[ICON_COUNT] = { 255, 0, 3, 4, 5, 1, 2, 6, 7, 8 };

/* ---------------------------------------------------------------- cartridge */
static unsigned char cart_byte(void) {
    while (!(CART_STATUS & 1)) ;
    return CART_DATA;
}

/* ---------------------------------------------------------------- the jukebox data (tools/jukebox.py)
 * Right after the launcher's extra data the cartridge holds the music of every game: a header, a table of blocks
 * and a table of songs, then the blocks (each is one game's songs and instruments, linked to run at JB_BUF).
 * k_ek_yukle leaves the cartridge port at its first byte: main() keeps that address. */
#define JB_BUF ((unsigned char *)0x9A00)          /* RAM the block of the chosen song is read into (4 KB at most) */
#define JB_NAME 20
static unsigned char jb_a[3];                      /* the cartridge address of the jukebox data */
unsigned char jb_n;                                /* songs in the jukebox data (a global: the tests read it) */
static unsigned char jb_nb, jb_loaded = 255;       /* blocks, the block now in JB_BUF */
static char jb_name[JB_NAME + 1];
static void cart_seek(unsigned long a) {
    CART_ADDR_L = (unsigned char)a; CART_ADDR_M = (unsigned char)(a >> 8); CART_ADDR_H = (unsigned char)(a >> 16);
}
static unsigned long jb_at(unsigned long off) {
    return ((unsigned long)jb_a[2] << 16 | (unsigned)jb_a[1] << 8 | jb_a[0]) + off;
}
static void jb_init(void) {
    jb_n = jb_nb = 0;
    cart_seek(jb_at(0));
    if (cart_byte() == 'J' && cart_byte() == 'B') { jb_nb = cart_byte(); jb_n = cart_byte(); }
}
/* song i of the jukebox: its name into jb_name; returns its block, *addr its address in the buffer */
static unsigned char jb_song(unsigned char i, unsigned *addr) {
    unsigned char k, b;
    cart_seek(jb_at(4 + 8UL * jb_nb + 24UL * i));
    for (k = 0; k < JB_NAME; ++k) jb_name[k] = cart_byte();
    jb_name[JB_NAME] = 0;
    b = cart_byte();
    *addr = cart_byte(); *addr |= (unsigned)cart_byte() << 8;
    return b;
}
static void jb_unpack(void) {                     /* boot ROM API $FFF3: read ek-block from cart port into JB_BUF ($9A00) */
    __asm__("lda #$00");
    __asm__("ldx #$9A");
    __asm__("jsr $FFF3");
}
static void jb_load(unsigned char b) {            /* the block into the buffer (the music must be stopped) */
    unsigned long off;
    if (b == jb_loaded) return;
    cart_seek(jb_at(4 + 8UL * b));
    off = cart_byte(); off |= (unsigned long)cart_byte() << 8; off |= (unsigned long)cart_byte() << 16;
    cart_seek(jb_at(off));
    jb_unpack();
    jb_loaded = b;
}

static void read_directory(void) {
    unsigned char i, k, n;
    CART_ADDR_L = 0; CART_ADDR_M = 0; CART_ADDR_H = 0;   /* CART_SRC stays where the launcher came from */
    for (k = 0; k < 16; ++k) dir_raw[k] = cart_byte();
    n = dir_raw[4];
    if (n > 16) n = 16;
    ngames = 0;
    for (i = 0; i < n; ++i) {
        for (k = 0; k < 32; ++k) dir_raw[k] = cart_byte();
        if (dir_raw[29] & 1) continue;               /* the launcher */
        if (ngames == MAXG) continue;
        for (k = 0; k < 20; ++k) names[ngames][k] = dir_raw[k];
        names[ngames][20] = 0;
        pmin[ngames] = dir_raw[27]; pmax[ngames] = dir_raw[28];
        icon[ngames] = dir_raw[30] < ICON_COUNT ? dir_raw[30] : 0;
        index[ngames] = i;
        ++ngames;
    }
}

/* ---------------------------------------------------------------- big letters (lib/bigtext.c)
 * glyph slots: tiles 0-31 and the last 8 tiles (after the icon area) */
/* (a constant table: cc65 2.18 -O miscompiled the loop that computed it, using the wrong stack offset) */
static const unsigned char slots[10] = { 0, 4, 8, 12, 16, 20, 24, 28, 248, 252 };
static unsigned char str_len(const char *s) { return big_len(s); }

/* a title with more than 10 different letters would run out of glyph slots: cut it at the last word that fits */
static unsigned char title_len(const char *s) {
    unsigned char seen[10], ns = 0, i, j, c, last = 0;
    for (i = 0; s[i]; ++i) {
        c = s[i];
        if (c == ' ') { last = i; continue; }
        for (j = 0; j < ns; ++j) if (seen[j] == c) break;
        if (j == ns) {
            if (ns == 10) return last ? last : i;
            seen[ns++] = c;
        }
    }
    return i;
}

/* ---------------------------------------------------------------- background */
static unsigned char plain;            /* 1 in the tabs: one flat colour above the sea, so text sits anywhere */
static unsigned char row_tile[WAVE_ROW];   /* the backdrop tile of each row above the sea (made once: no division in the loops) */

static void rows_init(void) {
    /* the top half is band 1 (the backdrop colour, so text sits on it cleanly); below, 8 bands glow
     * towards the bottom; the last row of a band is a dither into the next one */
    unsigned char row, b, nb;
    for (row = 0; row < WAVE_ROW; ++row) {
        if (row < 15) { row_tile[row] = T_bg1; continue; }
        b = ((row - 15) * 8) / 15; nb = ((row - 14) * 8) / 15;
        row_tile[row] = (nb != b && b < 7) ? T_bgd1 + b : T_bg1 + b;
    }
}

/* the tile and palette of a plain background cell: the bands, and the sea at the bottom */
static unsigned char bg_tile(unsigned char row, unsigned char col) {
    if (row == WAVE_ROW) return T_wc0 + (col & 7);
    if (row > WAVE_ROW) return T_wb0 + ((col + row) & 7);
    return plain ? T_bg1 : row_tile[row];
}
static unsigned char bg_attr(unsigned char row) { return row >= WAVE_ROW ? PAL_FRAME : PAL_BG; }

void clear_rows(unsigned char y, unsigned char h) {
    unsigned char i, tile, attr;
    for (; h; --h, ++y) {
        attr = bg_attr(y);
        k_vaddr(0x4000 + ((unsigned)y << 7));
        if (y < WAVE_ROW) {
            tile = plain ? T_bg1 : row_tile[y];
            for (i = 0; i < 64; ++i) { PPU_VDATA = tile; PPU_VDATA = attr; }
        } else {
            for (i = 0; i < 64; ++i) { PPU_VDATA = y == WAVE_ROW ? T_wc0 + (i & 7) : T_wb0 + ((i + y) & 7); PPU_VDATA = attr; }
        }
    }
}

static void text(unsigned char x, unsigned char y, const char *s, unsigned char pal) { k_print(x, y, s, pal); }
static void center(unsigned char y, const char *s, unsigned char pal) { k_print((40 - str_len(s)) / 2, y, s, pal); }

/* living gradient: each band drifts in red and blue with a slow wave */
static const unsigned char wave[32] = { 0,0,1,1,2,2,3,3,3,4,4,4,4,4,3,3,3,2,2,1,1,0,0,0,0,0,0,0,0,0,0,0 };
static const unsigned char base_r[9] = { 0, 0, 0, 0, 0, 1, 1, 2, 2 };
static const unsigned char base_g[9] = { 0, 0, 1, 2, 3, 4, 5, 6, 7 };
static const unsigned char base_b[9] = { 0, 3, 4, 5, 6, 7, 8, 9, 10 };

static unsigned scale(unsigned char r, unsigned char g, unsigned char b) {
    if (r > 15) r = 15;
    if (g > 15) g = 15;
    if (b > 15) b = 15;
    r = (r * bright) >> 4; g = (g * bright) >> 4; b = (b * bright) >> 4;
    return (unsigned)r << 8 | g << 4 | b;
}

static void animate_bg(void) {
    unsigned char k, ph;
    unsigned col;
    for (k = 1 + (t & 1); k <= 8; k += 2) {              /* half of the bands a frame: the gradient drifts slowly anyway */
        ph = (unsigned char)(t >> 2) + k * 3;
        col = scale(base_r[k], base_g[k] + (wave[ph & 31] >> 1), base_b[k] + wave[(ph + 11) & 31]);
        k_vaddr(0x5000 + PAL_BG * 32 + k * 2);
        PPU_VDATA = (unsigned char)col; PPU_VDATA = col >> 8;
    }
    /* colour 9: the twinkle of the star tiles' pixels is not used; backdrop (palette 0 colour 0) = the top
     * band, so text rows blend in */
    ph = (unsigned char)(t >> 2) + 3;
    col = scale(base_r[1], base_g[1] + (wave[ph & 31] >> 1), base_b[1] + wave[(ph + 11) & 31]);
    k_vaddr(0x5000);
    PPU_VDATA = (unsigned char)col; PPU_VDATA = col >> 8;
}

/* selected card frame: pulses cyan -> white */
static const unsigned pulse[16] = { 0x0CF, 0x2DF, 0x4DF, 0x6EF, 0x8EF, 0xAFF, 0xCFF, 0xEFF,
                                    0xEFF, 0xCFF, 0xAFF, 0x8EF, 0x6EF, 0x4DF, 0x2DF, 0x0CF };
static void animate_sel(void) {
    unsigned c = pulse[(t >> 1) & 15];
    k_vaddr(0x5000 + PAL_SEL * 32 + 2);
    PPU_VDATA = (unsigned char)c; PPU_VDATA = c >> 8;          /* colour 1 border */
    k_vaddr(0x5000 + PAL_SEL * 32 + 8);
    PPU_VDATA = 0xFF; PPU_VDATA = 0x0F;                          /* colour 4 highlight: white */
}

#define title_palette big_palette

/* ---------------------------------------------------------------- loading the art sets */
static void load_menu_set(void) {
    k_vunpack(TILE_BASE * 32, tiles_data);
    k_vunpack(0x2000, sprites_data);
    k_palette(PAL_BG, pal_bg, 16);
    k_palette(PAL_FRAME, pal_frame, 16);
    k_palette(PAL_SEL, pal_frame, 16);
    k_palette(PAL_SPR, pal_spr, 16);
    icon_owner[0] = icon_owner[1] = icon_owner[2] = icon_owner[3] = icon_owner[4] = icon_owner[5] = icon_owner[6] = 255;
}

/* ---------------------------------------------------------------- stars (sprites in the gaps between the text rows) */
#define STARS 20
static unsigned char star_x[STARS], star_y[STARS];
static const unsigned char star_gap_y[5] = { 28, 52, 68, 84, 100 };    /* y between the text rows of the menu */
static void stars_init(void) {
    unsigned char i;
    for (i = 0; i < STARS; ++i) { star_x[i] = k_rand(); star_y[i] = star_gap_y[i % 5]; }
}
static void stars_step(unsigned char first) {
    unsigned char i, ph;
    for (i = (unsigned char)(t & 3); i < STARS; i += 4) {          /* a quarter of the stars a frame */
        ph = (unsigned char)(t >> 3) + i * 5;
        k_sprite(first + i, (int)star_x[i] + (star_x[i] > 160 ? 22 : 0) - 8, (int)star_y[i] - 8, (ph & 7) < 4 ? S_star0 : S_star1, PAL_SPR);
    }
}

/* ---------------------------------------------------------------- the strip of cards (lib/kamera.c streams its columns) */
static unsigned char slot_of(unsigned char g) { return g % ICON_SLOTS; }

static unsigned char card_tile(unsigned char g, unsigned char i, unsigned char j, unsigned char *pal) {
    unsigned char ix, iy;
    unsigned char fp = g == sel ? PAL_SEL : PAL_FRAME;
    *pal = fp;
    if (j == 0) return i == 0 ? T_frTL : i == 5 ? T_frTR : T_frT;
    if (j == 5) return i == 0 ? T_frBL : i == 5 ? T_frBR : T_frB;
    if (i == 0) return T_frL;
    if (i == 5) return T_frR;
    /* 32x32 icon = 4 bigs (TL TR BL BR), each 4 tiles (TL TR BL BR), in this game's slot of the icon area */
    ix = i - 1; iy = j - 1;
    *pal = PAL_ICON + slot_of(g);
    return ICON_BASE + slot_of(g) * 16 + ((iy >> 1) * 2 + (ix >> 1)) * 4 + (iy & 1) * 2 + (ix & 1);
}

static void fill_strip(unsigned col, unsigned char *tl, unsigned char *at) {
    unsigned char r, g, i;
    unsigned c = col;
    for (r = HUD_ROWS; r < WAVE_ROW; ++r) { tl[r] = row_tile[r]; at[r] = PAL_BG; }
    for (; r < 30; ++r) { tl[r] = bg_tile(r, (unsigned char)col); at[r] = PAL_FRAME; }
    if (c >= MARGIN && c < MARGIN + (unsigned)ngames * CARD_W) {
        c -= MARGIN;
        g = (unsigned char)(c / CARD_W);
        i = (unsigned char)(c - (unsigned)g * CARD_W);
        if (i < 6)
            for (r = 0; r < 6; ++r) tl[STRIP_ROW + r] = card_tile(g, i, r, &at[STRIP_ROW + r]);
    }
}

static void repaint_card(unsigned char g) {
    unsigned char i, j, tile, pal;
    unsigned a;
    for (i = 0; i < 6; ++i) {
        a = MARGIN + (unsigned)g * CARD_W + i;
        for (j = 0; j < 6; ++j) {
            if (i > 0 && i < 5 && j > 0 && j < 5) continue;       /* only the frame changes colour */
            tile = card_tile(g, i, j, &pal);
            k_vaddr(0x4000 + ((unsigned)(STRIP_ROW + j) << 7) + ((a & 63) << 1));
            PPU_VDATA = tile; PPU_VDATA = pal;
        }
    }
}

/* icons of the cards around g go into the icon slots (7 slots: g-3 .. g+3 never share one) */
static void load_icons(unsigned char g) {
    signed char d;
    signed char c;
    unsigned char s;
    for (d = -3; d <= 3; ++d) {
        c = (signed char)g + d;
        if (c < 0 || c >= (signed char)ngames) continue;
        s = slot_of(c);
        if (icon_owner[s] == (unsigned char)c) continue;
        icon_owner[s] = (unsigned char)c;
        k_vunpack((ICON_BASE + s * 16) * 32, icon_data[icon[c]]);
        k_palette(PAL_ICON + s, icon_pal[icon[c]], 16);
    }
}

static unsigned goal_x(void) { return MARGIN * 8 + (unsigned)sel * (CARD_W * 8) + 28; }

/* ---------------------------------------------------------------- the chosen game's text */
static unsigned char prep;                /* the title's glyphs are still being made, one a frame */
static char title_buf[21];
static unsigned char title_cols;

static void set_title(void) {
    unsigned char n = title_len(names[sel]), i;
    for (i = 0; i < n; ++i) title_buf[i] = names[sel][i];
    title_buf[n] = 0;
    title_cols = n;
}

static void draw_title(unsigned char off) {
    clear_rows(4, 2);
    big_text((40 - 2 * title_cols) / 2 + off, 4, title_buf);
}

static void print_long(unsigned char x, unsigned char y, unsigned long v, unsigned char digits, unsigned char pal) {
    char buf[9];
    unsigned char i = digits;
    buf[digits] = 0;
    while (i) { buf[--i] = '0' + (unsigned char)(v % 10); v /= 10; }
    k_print(x, y, buf, pal);
}

static void draw_counter(void) {
    k_print_num(34, 2, sel + 1, 2, 1);
}

static void draw_header(void) {
    clear_rows(2, 1);
    text(1, 2, "AMIRAL 64", 2);
    text(28, 2, (CART_SRC & 1) ? "FLASH" : "BRAM", 0);
    text(36, 2, "/", 0);
    k_print_num(37, 2, ngames, 2, 1);
    draw_counter();
}

/* the chosen game's text in three pieces (each is some 40k cycles, so a choice spreads them over frames) */
static void info_a(void) {
    unsigned char g = sel, ic = icon[g], x;
    char pl[12];
    title_fade = 0;
    title_palette(0);
    big_reset();
    set_title();
    clear_rows(4, 2);
    clear_rows(7, 8);
    /* "1 OYUNCU" / "2-4 OYUNCU" . genre */
    x = 0;
    pl[x++] = '0' + pmin[g];
    if (pmax[g] != pmin[g]) { pl[x++] = '-'; pl[x++] = '0' + pmax[g]; }
    pl[x] = 0;
    x = (40 - (str_len(pl) + 10 + str_len(genre[ic]))) / 2;
    text(x, 7, pl, 1);
    text(x + str_len(pl), 7, " OYUNCU", 1);
    text(x + str_len(pl) + 8, 7, "/", 0);
    text(x + str_len(pl) + 10, 7, genre[ic], 2);
}

static void info_b(void) {
    unsigned char ic = icon[sel], slot;
    char nm[4];
    center(9, desc1[ic], 0);                           /* a blank row between the lines of text */
    center(11, desc2[ic], 0);
    /* the best score and who made it (the shared tables, sw/lib/rekor.h) */
    slot = rekor_slot[ic];
    if (slot != 255 && rekor_gecerli(slot)) {
        rekor_isim(slot, 0, nm);
        nm[3] = 0;
        text(12, 13, "REKOR", 2);
        text(18, 13, nm, 3);
        print_long(22, 13, rekor_puan(slot, 0), 6, 1);
    } else if (slot != 255) {
        text(12, 13, "REKOR", 2);
        text(18, 13, "--- ------", 0);
    }
    if (ic >= 8) text(32, 13, "YENI!", 3);
}

static void draw_info(void) {                    /* everything at once (entering the tab) */
    info_a();
    info_b();
    prep = 1;
}

static void hud_rows_clear(void) { clear_rows(3, 12); }

/* ---------------------------------------------------------------- tab bar */
static const char *const tab_name[4] = { "OYUNLAR", "MUZIK KUTUSU", "KOLLAR", "HAKKINDA" };
static const unsigned char tab_x[4] = { 1, 9, 22, 30 };       /* every text stays one tile in from the screen edges */
static void draw_tabbar(void) {
    unsigned char i, n, k;
    clear_rows(0, 2);
    for (i = 0; i < 4; ++i) {
        text(tab_x[i], 0, tab_name[i], i == tab ? 1 : 0);
        if (i == tab) {
            n = str_len(tab_name[i]);
            for (k = 0; k < n; ++k) k_tile(tab_x[i] + k, 1, '=', 1);
        }
    }
}

/* ---------------------------------------------------------------- sprites: the shooting star and the orbiting sparkles */
#define MOTES STARS
static unsigned char shoot_t;
static void shooting_star(void) {
    unsigned char ph;
    ph = (unsigned char)(t & 255);
    if ((t & 511) < 40) {
        ph = (unsigned char)(t & 511);
        k_sprite(STARS + 2, 300 - ph * 6, 10 + ph * 2, S_spark, PAL_SPR);
    } else k_sprite(STARS + 2, -32, 0, S_spark, PAL_SPR);
}

/* ---------------------------------------------------------------- start a game */
static unsigned char launch_idx;
static void launch(void) {
    unsigned char f;
    WARM[0] = 'K'; WARM[1] = 'W'; WARM[2] = sel;
    ses_dur();
    ses_efekt(sfx_basla);
    for (f = 0; f < 20; ++f) {
        k_wait_frame(); ++t;
        if (bright) --bright;
        if (bright) --bright;
        animate_bg();
        title_palette(bright >> 1);
    }
    k_hide_sprites(0);
    k_split(0, 0, 0); k_split2(0, 0, 0); k_scroll(0, 0);
    k_wait_frame();
    for (f = 0; f < 30; ++f) clear_rows(f, 1);
    k_palette(0, (const unsigned *)"\0\0", 1);
    k_print(15, 14, "YUKLENIYOR", 0);
    k_palette(0, (const unsigned *)"\0\0\xff\x0f", 2);
    k_wait_frame();
    launch_idx = index[sel];
    __asm__("lda %v", launch_idx);
    __asm__("jmp $FFF0");
}

/* ---------------------------------------------------------------- tab: MUZIK KUTUSU */
typedef struct { const char *name; const unsigned char *data; unsigned char kind; } mb_item_t;   /* 0 song, 1 effect, 2 k_sfx id */
static const mb_item_t mb[15] = {
    { "ACILIS FANFARI", mus_acilis, 0 }, { "MENU TEMASI", mus_menu, 0 }, { "DENIZ SARKISI", mus_deniz, 0 },
    { "ZAFER MARSI", mus_zafer, 0 },
    { "SECIM SESI", sfx_secim, 1 }, { "BASLAMA SESI", sfx_basla, 1 }, { "YAZI TIKI", sfx_yazi, 1 },
    { "BLIP", (const unsigned char *)SFX_BLIP, 2 }, { "ATES", (const unsigned char *)SFX_SHOOT, 2 },
    { "PATLAMA", (const unsigned char *)SFX_BOOM, 2 }, { "TOPLAMA", (const unsigned char *)SFX_PICKUP, 2 },
    { "DUSME", (const unsigned char *)SFX_FALL, 2 }, { "KAZANMA", (const unsigned char *)SFX_WIN, 2 },
    { "KAYBETME", (const unsigned char *)SFX_LOSE, 2 }, { "TIK", (const unsigned char *)SFX_TICK, 2 },
};
#define MB_OWN 15
#define MB_TOTAL (MB_OWN + jb_n)                  /* the launcher's own items, then every game's songs */
static unsigned char mb_sel, mb_now = 255;       /* cursor; the song playing (255 = none) */
static unsigned char meter[5], meter_shown[5];
#define METER_X 24
#define METER_BOTTOM 13

static unsigned char mb_top;                     /* first item shown: 8 are visible, every other row */
static void mb_draw_list(void) {
    unsigned char i, r;
    if (mb_sel < mb_top) mb_top = mb_sel;
    if (mb_sel > mb_top + 7) mb_top = mb_sel - 7;
    for (i = 6; i <= 20; i += 2) k_fill_tiles(1, i, 21, 1, T_bg1, PAL_BG);
    for (i = 0; i < 8; ++i) {
        r = 6 + 2 * i;
        k_tile(1, r, mb_top + i == mb_sel ? '>' : ' ', 1);
        if (mb_top + i < MB_OWN) text(3, r, mb[mb_top + i].name, mb_top + i == mb_now ? 1 : 0);
        else if (mb_top + i < MB_TOTAL) { unsigned a; jb_song(mb_top + i - MB_OWN, &a); jb_name[19] = 0; text(3, r, jb_name, mb_top + i == mb_now ? 1 : 0); }
    }
    k_tile(1, 4, mb_top ? '^' : T_bg1, mb_top ? 2 : PAL_BG);
    k_tile(1, 22, mb_top + 8 < MB_TOTAL ? 'V' : T_bg1, mb_top + 8 < MB_TOTAL ? 2 : PAL_BG);
}

static void mb_play(void) {
    const mb_item_t *m = &mb[mb_sel < MB_OWN ? mb_sel : 0];
    if (mb_sel >= MB_OWN) {                       /* a game's song: its block is read from the cartridge first */
        unsigned a;
        unsigned char b = jb_song(mb_sel - MB_OWN, &a);
        ses_dur();
        jb_load(b);
        ses_muzik((const unsigned char *)a);
        mb_now = mb_sel;
    } else if (m->kind == 0) { ses_muzik(m->data); mb_now = mb_sel; }
    else {
        if (m->kind == 1) ses_efekt(m->data); else k_sfx((unsigned char)(unsigned)m->data);
    }
    mb_draw_list();
}

static void draw_meter(unsigned char ch) {
    unsigned char r, full = meter[ch] >> 3, rem = meter[ch] & 7, x = METER_X + ch * 3, tile;
    for (r = 0; r < 8; ++r) {
        if (r < full) tile = T_bar8;
        else if (r == full && rem) tile = T_bar1 + rem - 1;
        else tile = T_bg1;
        k_tile(x, METER_BOTTOM - r, tile, tile == T_bg1 ? PAL_BG : PAL_ICON + ch);
        k_tile(x + 1, METER_BOTTOM - r, tile, tile == T_bg1 ? PAL_BG : PAL_ICON + ch);
    }
    meter_shown[ch] = meter[ch];
}

static void music_step(void) {
    unsigned char ch, v, p = pad_new[0] | pad_new[1] | pad_new[2] | pad_new[3];
    for (ch = 0; ch < 5; ++ch) {
        v = ses_kanal_ses(ch) * 4;
        if (v > meter[ch]) meter[ch] = v;
        else meter[ch] = meter[ch] > 2 ? meter[ch] - 2 : 0;
        if (meter[ch] != meter_shown[ch]) draw_meter(ch);
    }
    if (p & BTN_UP) { mb_sel = mb_sel ? mb_sel - 1 : MB_TOTAL - 1; mb_draw_list(); ses_efekt(sfx_secim); }
    if (p & BTN_DOWN) { mb_sel = mb_sel + 1 < MB_TOTAL ? mb_sel + 1 : 0; mb_draw_list(); ses_efekt(sfx_secim); }
    if (p & (BTN_A | BTN_START)) mb_play();
    if (p & BTN_B) { ses_dur(); mb_now = 255; mb_draw_list(); }
}

static void music_draw(void) {
    static const char *const lab[5] = { "K1", "K2", "UC", "GU", "DA" };
    unsigned char ch;
    k_vunpack(ICON_BASE * 32, tb_tiles_data);
    k_palette(PAL_ICON, pal_bar1, 4); k_palette(PAL_ICON + 1, pal_bar2, 4); k_palette(PAL_ICON + 2, pal_bar3, 4);
    k_palette(PAL_ICON + 3, pal_bar4, 4); k_palette(PAL_ICON + 4, pal_bar5, 4);
    icon_owner[0] = icon_owner[1] = icon_owner[2] = icon_owner[3] = icon_owner[4] = icon_owner[5] = icon_owner[6] = 255;
    hud_rows_clear();
    clear_rows(15, 15);
    text(METER_X, 4, "KANALLAR", 2);
    for (ch = 0; ch < 5; ++ch) { text(METER_X + ch * 3, 14, lab[ch], 0); meter[ch] = 0; draw_meter(ch); }
    mb_draw_list();
    text(4, 22, "A CAL  B DUR  OKLAR SEC", 0);
}

/* ---------------------------------------------------------------- tab: KOL TESTI */
#define PAL_PAD 13
#define PAL_DIM 14
static unsigned char pad_shown[4];
typedef struct { const char *name; unsigned char code; } key_t;
static const key_t keys[16] = {
    { "W", 0x1D }, { "A", 0x1C }, { "S", 0x1B }, { "D", 0x23 }, { "YUK", 0xF5 }, { "ASA", 0xF2 }, { "SOL", 0xEB }, { "SAG", 0xF4 },
    { "LSH", 0x12 }, { "RSH", 0x59 }, { "LCT", 0x14 }, { "RCT", 0x94 }, { "SPC", 0x29 }, { "ENT", 0x5A }, { "TAB", 0x0D }, { "BSP", 0x66 },
};
static unsigned char key_shown[16];

static void pad_cell(unsigned char x, unsigned char y, unsigned char tile_off, unsigned char on) {
    k_tile(x, y, tile_off + on, PAL_PAD);
}

static void pad_panel(unsigned char n, unsigned char b) {
    unsigned char x = 1 + n * 10;
    pad_cell(x + 1, 6, T_pu0, (b & BTN_UP) != 0);
    pad_cell(x, 7, T_pl0, (b & BTN_LEFT) != 0);
    k_tile(x + 1, 7, T_pdc0, PAL_PAD);
    pad_cell(x + 2, 7, T_pr0, (b & BTN_RIGHT) != 0);
    pad_cell(x + 1, 8, T_pd0, (b & BTN_DOWN) != 0);
    pad_cell(x + 4, 7, T_pse0, (b & BTN_SELECT) != 0);
    pad_cell(x + 5, 7, T_pst0, (b & BTN_START) != 0);
    pad_cell(x + 6, 7, T_pb0, (b & BTN_B) != 0);
    pad_cell(x + 7, 6, T_pa0, (b & BTN_A) != 0);
    pad_shown[n] = b;
}

static void pad_step(void) {
    unsigned char i, d;
    for (i = 0; i < 4; ++i)
        if (pad[i] != pad_shown[i]) pad_panel(i, pad[i]);
    for (i = 0; i < 16; ++i) {
        d = k_key(keys[i].code) != 0;
        if (d != key_shown[i]) {
            key_shown[i] = d;
            text(1 + (i & 7) * 5, 12 + (i >> 3) * 2, keys[i].name, d ? 1 : PAL_DIM);
        }
    }
}

static void pad_draw(void) {
    unsigned char i;
    static const unsigned dim[2] = { 0x000, 0x889 };
    k_vunpack(ICON_BASE * 32, tb_tiles_data);
    k_palette(PAL_PAD, pal_pad, 16);
    k_palette(PAL_DIM, dim, 2);
    icon_owner[0] = icon_owner[1] = icon_owner[2] = icon_owner[3] = icon_owner[4] = icon_owner[5] = icon_owner[6] = 255;
    hud_rows_clear();
    clear_rows(15, 15);
    for (i = 0; i < 4; ++i) {
        k_tile(2 + i * 10, 4, 'K', 2); k_tile(3 + i * 10, 4, 'O', 2); k_tile(4 + i * 10, 4, 'L', 2); k_tile(6 + i * 10, 4, '1' + i, 2);
        pad_panel(i, pad[i]);
        key_shown[i] = key_shown[i + 4] = key_shown[i + 8] = key_shown[i + 12] = 2;
    }
    text(1, 10, "KLAVYE", 2);
    text(1, 17, "KOL 1: WASD, SOL SHIFT A, SOL CTRL B", 0);
    text(1, 19, "KOL 2: OKLAR, SAG SHIFT A, SAG CTRL B", 0);
    text(1, 21, "SPACE VE ENTER: START, TAB: SELECT", 0);
    text(1, 23, "KOL 3 VE 4: NES / SNES KOLLARI", 0);
}

/* ---------------------------------------------------------------- tab: HAKKINDA */
static unsigned marquee_x;
static const char marquee[65] = "AMIRAL 64 * UC KANAL AZDI, BES KANAL! * TESEKKURLER *           ";   /* exactly 64 columns: the loop is seamless */
static void about_draw(void) {
    hud_rows_clear();
    clear_rows(15, 15);
    big_reset();
    big_center(3, "AMIRAL 64");
    center(6, "AMIRAL OYUN EVI", 1);
    text(1, 8, "ISLEMCI", 2);  text(10, 8, "6502, 6,25 MHZ", 0);
    text(1, 10, "BELLEK", 2);  text(10, 10, "64 KB RAM, 256 KB KARTUS", 0);
    text(1, 12, "EKRAN", 2);   text(10, 12, "320X240, 4096 RENK, 64 SPRITE", 0);
    text(1, 14, "SES", 2);     text(10, 14, "5 KANAL + DALGA BELLEGI", 0);
    text(1, 16, "KOLLAR", 2);  text(10, 16, "4 KOL VE KLAVYE", 0);
    text(1, 18, "KARTUS", 2);  text(10, 18, "SIKISTIRILMIS, 15 OYUN", 0);
    center(20, "TASARIM, YAZILIM, SANAT, MUZIK", 0);
    center(22, "AMIRAL OYUN EVI EKIBI", 1);
    /* the marquee runs on row 27 (its own scroll band) */
    k_vaddr(0x4000 + (27 << 7));
    {
        unsigned char i, c;
        for (i = 0; i < 64; ++i) {
            c = marquee[i];
            PPU_VDATA = c; PPU_VDATA = 2;
        }
    }
    marquee_x = 0;
}

/* ---------------------------------------------------------------- the opening scene */
#define SKY 0x012
#define PAL_SEA_FAR 4
#define PAL_SEA_NEAR 5
#define PAL_EMBLEM 6
#define PAL_LIGHT 8
#define PAL_ROCK 9
#define PAL_LIT 11              /* the letters that are lit: gradient with a moving shine */
#define LH_COL 33
#define LH_ROW 6
#define EM_COL 17
#define EM_ROW 2
#define TT_ROW 9                /* the big AMIRAL 64 */
#define SPLASH_BAR3 262         /* frame of the third bar of the fanfare: the letters */

static const unsigned hidden[16] = { SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY, SKY };
static const unsigned splash_p0[2] = { SKY, 0xFFF };
static const unsigned yel_hidden[2] = { 0, SKY };
static const unsigned yel_full[16] = { 0, 0xFC0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const unsigned yel_from[16] = { 0, SKY, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const unsigned dim_title[16] = { 0, 0x001, 0x234, 0x345, 0x356, 0x467, 0x467, 0x578, 0x578, 0x689, 0, 0, 0, 0, 0, 0 };
static const unsigned char s_star_x[16] = { 12, 76, 112, 205, 232, 300, 260, 16, 70, 250, 300, 20, 30, 90, 150, 210 };
static const unsigned char s_star_y[16] = { 8, 30, 12, 10, 34, 20, 6, 66, 60, 62, 96, 100, 140, 148, 142, 150 };

/* colour a + (b - a) * n / d, each of the three channels */
static unsigned mixc(unsigned a, unsigned b, unsigned char n, unsigned char d) {
    unsigned char i, ca, cb;
    unsigned r = 0;
    for (i = 0; i < 12; i += 4) {
        ca = (a >> i) & 15; cb = (b >> i) & 15;
        r |= (unsigned)(cb >= ca ? ca + (unsigned)(cb - ca) * n / d : ca - (unsigned)(ca - cb) * n / d) << i;
    }
    return r;
}

static void pal_mix(unsigned char pal, const unsigned *from, const unsigned *to, unsigned char n, unsigned char d) {
    unsigned char k;
    unsigned c;
    k_vaddr(0x5000 + ((unsigned)pal << 5) + 2);
    for (k = 1; k < 16; ++k) {
        c = mixc(from[k], to[k], n, d);
        PPU_VDATA = (unsigned char)c; PPU_VDATA = c >> 8;
    }
}

/* the letters' metal: a gradient down the letter with a bright band that runs down it */
static const unsigned metal_base[8] = { 0xFFF, 0xEFF, 0xDFF, 0xBEF, 0x9DF, 0x7BF, 0x59E, 0x37C };
static void metal(unsigned char phase) {
    unsigned char k, d, r, g, b, add;
    unsigned c;
    k_vaddr(0x5000 + PAL_LIT * 32 + 2);
    PPU_VDATA = 0x01; PPU_VDATA = 0x00;
    for (k = 0; k < 8; ++k) {
        c = metal_base[k];
        d = (unsigned char)(k * 3 > phase ? k * 3 - phase : phase - k * 3);
        add = d < 4 ? (4 - d) * 3 : 0;
        r = (c >> 8) + add; g = ((c >> 4) & 15) + add; b = (c & 15) + add;
        if (r > 15) r = 15;
        if (g > 15) g = 15;
        if (b > 15) b = 15;
        c = (unsigned)r << 8 | g << 4 | b;
        PPU_VDATA = (unsigned char)c; PPU_VDATA = c >> 8;
    }
}

static unsigned char skip_pressed(void) {
    return (pad_new[0] | pad_new[1] | pad_new[2] | pad_new[3]) & (BTN_A | BTN_START);
}

static void draw_tiles(unsigned char col, unsigned char row, unsigned char tile, unsigned char w, unsigned char h, unsigned char pal) {
    unsigned char i, j;
    for (j = 0; j < h; ++j) {
        k_vaddr(0x4000 + ((unsigned)(row + j) << 7) + ((unsigned)col << 1));
        for (i = 0; i < w; ++i) { PPU_VDATA = tile + j * w + i; PPU_VDATA = pal; }
    }
}

static void splash_scene(void) {
    unsigned char i, r;
    PPU_CTRL = CTRL_NMI;                               /* picture off while the scene is built */
    k_vunpack(TILE_BASE * 32, ac_tiles_data);
    k_vunpack(0x2000, ac_sprites_data);
    k_palette(0, splash_p0, 2);                        /* backdrop: the night sky; text colour 1 white */
    k_palette(1, yel_hidden, 2);                       /* the company line: yellow, coming up later */
    k_palette(PAL_SEA_FAR, pal_sea, 16);
    k_palette(PAL_SEA_NEAR, pal_seanear, 16);
    k_palette(PAL_EMBLEM, hidden, 16);
    k_palette(PAL_TITLE, hidden, 16);
    k_palette(PAL_LIGHT, pal_lighthouse, 16);
    k_palette(PAL_ROCK, pal_rock, 16);
    k_palette(PAL_LIT, hidden, 16);
    k_palette(PAL_SPR, pal_aspr, 16);
    for (r = 0; r < 30; ++r) k_fill_tiles(0, r, 64, 1, ' ', 0);
    for (i = 0; i < 8; ++i) {                           /* far waves rows 21-23, near waves rows 24-29 */
        k_tile(i, 21, T_awc0 + i, PAL_SEA_FAR);
    }
    for (r = 21; r < 30; ++r) {
        k_vaddr(0x4000 + ((unsigned)r << 7));
        for (i = 0; i < 64; ++i) {
            PPU_VDATA = (r == 21 || r == 24) ? T_awc0 + (i & 7) : T_awb0 + ((i + r) & 7);
            PPU_VDATA = r < 24 ? PAL_SEA_FAR : PAL_SEA_NEAR;
        }
    }
    draw_tiles(LH_COL - 1, 19, T_rk_0, 5, 2, PAL_ROCK);
    draw_tiles(LH_COL, LH_ROW, T_lh_0, 3, 13, PAL_LIGHT);
    draw_tiles(EM_COL, EM_ROW, T_em_0, 6, 6, PAL_EMBLEM);
    big_init(slots, 10, PAL_TITLE);
    big_reset();
    big_text(11, TT_ROW, "AMIRAL 64");
    for (i = 0; i < 4; ++i) k_sprite(i, 24 + (i & 1) * 16, 14 + (i >> 1) * 16, S_amoon0 + i, PAL_SPR);
    for (i = 0; i < 16; ++i) k_sprite(4 + i, s_star_x[i] - 8, s_star_y[i] - 8, S_astar0, PAL_SPR | SPR_BEHIND);
}

/* the beam: sixteen glow sprites from the lantern towards (40, yend); they sit behind the picture, so the
 * sky shows them and the tower, letters and emblem hide the parts they cover */
static void beam(int yend) {
    unsigned char i;
    int x, y;
    for (i = 0; i < 16; ++i) {
        x = 276 - (int)(((i + 1) * 59) >> 2);
        y = 67 + ((yend - 67) * (int)(i + 1)) / 16;
        k_sprite(20 + i, x - 8, y - 8, i < 5 ? S_abeam0 : i < 10 ? S_abeam1 : S_abeam2, PAL_SPR | SPR_BEHIND);
    }
}

static void splash_frame(unsigned f) {
    unsigned char i, ph;
    k_wait_frame(); ++t;
    k_split(166, (t >> 2) & 511, 0);
    k_split2(190, t & 511, 0);
    for (i = 0; i < 16; ++i) {                          /* the stars twinkle */
        ph = (unsigned char)(f >> 3) + i * 5;
        k_sprite(4 + i, s_star_x[i] - 8, s_star_y[i] - 8, (ph & 7) < 4 ? S_astar0 : S_astar1, PAL_SPR | SPR_BEHIND);
    }
    if (!(f & 3)) {                                     /* the lantern pulses */
        static const unsigned glow[4] = { 0xFB4, 0xFC6, 0xFD8, 0xFC6 };
        k_vaddr(0x5000 + PAL_LIGHT * 32 + 16);
        PPU_VDATA = (unsigned char)glow[(f >> 2) & 3]; PPU_VDATA = glow[(f >> 2) & 3] >> 8;
    }
}

/* runs the scene; returns when it ends or a key skips it */
static unsigned char splash(void) {
    unsigned f = 0, lit = 0, typed = 0;
    unsigned char skipped = 0;
    unsigned char i, n, flashed = 0;
    static const char slogan[] = "UC KANAL AZDI, BES KANAL!";
    static const char word[] = "AMIRAL 64";
    int yend;
    splash_scene();
    k_fade_snap();
    k_fade_level(0);
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR;
    ses_muzik(mus_acilis);
    for (;;) {
        splash_frame(f);
        if (skip_pressed()) { skipped = 1; break; }
        if (f < 30) k_fade_level((unsigned char)((f + 1) * 16 / 30));
        /* the beam sweeps up from the sea to the sky, 1.4 pixels of its far end a frame */
        if (f >= 45 && f < 180) { yend = 175 - (int)(((f - 45) * 7) / 5); beam(yend); }
        else if (f == 180) for (i = 0; i < 16; ++i) k_sprite(20 + i, -32, 0, S_abeam0, PAL_SPR);
        /* where the light has passed, the letters and the emblem come up out of the dark */
        if (f >= 97 && f < 109) pal_mix(PAL_TITLE, hidden, dim_title, f - 96, 12);
        if (f >= 149 && f < 165) pal_mix(PAL_EMBLEM, hidden, pal_emblem, f - 148, 16);
        /* the letters light one by one with the run of notes, a glint on each */
        if (f >= SPLASH_BAR3 && lit < 9) {
            n = (unsigned char)((f - SPLASH_BAR3) / 8);
            while (lit <= n && lit < 9) {
                if (word[lit] != ' ') {
                    big_setpal(PAL_LIT);
                    { char one[2]; one[0] = word[lit]; one[1] = 0; big_text(11 + lit * 2, TT_ROW, one); }
                    k_sprite(36 + (lit & 1), 11 * 8 + lit * 16 - 4, TT_ROW * 8 - 4, S_aglint, PAL_SPR);
                }
                ++lit;
            }
        }
        if (f >= SPLASH_BAR3 && f < 340) metal((unsigned char)(f * 2));
        if (f >= 340 && f < 400) metal((unsigned char)(f * 2));
        if (f >= SPLASH_BAR3 + 12) { k_sprite(36, -32, 0, S_aglint, PAL_SPR); k_sprite(37, -32, 0, S_aglint, PAL_SPR); }
        /* the crash of the last chord: white flash */
        if (f == 327 && !flashed) { flashed = 1; k_flash(10); f += 10; t += 10; }
        /* the company, then the slogan typed out */
        if (f >= 340 && f < 352) pal_mix(1, yel_from, yel_full, f - 339, 12);
        if (f == 340) center(12, "AMIRAL OYUN EVI", 1);
        if (f >= 352 && typed < sizeof(slogan) - 1 && !(f & 1)) {
            char one[2];
            one[0] = slogan[typed]; one[1] = 0;
            k_print((40 - (sizeof(slogan) - 1)) / 2 + typed, 14, one, 2);       /* 25 letters, centred: ends before the lighthouse */
            if (one[0] != ' ') ses_efekt(sfx_yazi);
            ++typed;
        }
        if (f >= 470) break;
        ++f;
    }
    k_hide_sprites(0);
    k_fade_out(24);
    return skipped;
}

/* ---------------------------------------------------------------- the OYUNLAR tab, frame by frame */
static unsigned char slide;               /* the title sliding in: tiles still to go */
unsigned char demo_on;
unsigned loops;                           /* main loop passes (the tests check that it runs every frame) */
unsigned idle;                            /* frames since a key */
static unsigned char music_on;

static unsigned char any_press(void) { return pad_new[0] | pad_new[1] | pad_new[2] | pad_new[3]; }

static void banner(unsigned char on) {            /* demo mode: the header row says so, blinking */
    if (on) { clear_rows(2, 1); center(2, "GOSTERI KIPI - BIR TUSA BAS", 1); }
    else draw_header();
}

static void show_game(void) {
    draw_header();
    draw_info();
}

static unsigned char pend;                /* work spread over the next frames after a choice: 1 icons, 2-3 text, 4 hint */

static void choose_game(unsigned char g) {
    unsigned char old = sel;
    if (g == old) return;
    sel = g;
    repaint_card(old);
    repaint_card(sel);
    prep = 0; slide = 0;
    draw_counter();
    ses_efekt(sfx_secim);
    pend = 1;
}

static unsigned want_x(void) { unsigned g = goal_x(); return g < 160 ? 0 : g - 160; }

/* animation, no input; returns the new presses of every pad */
static unsigned char games_frame(void) {
    unsigned char hiz, i, p;
    unsigned want, d;
    k_wait_frame(); ++t; ++idle; ++loops;
    p = any_press();
    if (p) idle = 0;
    if (pend) {                                  /* one piece of the work after a choice a frame */
        if (pend == 1) load_icons(sel);
        else if (pend == 2) info_a();
        else if (pend == 3) info_b();
        else prep = 1;
        pend = pend == 4 ? 0 : pend + 1;
    }
    if (bright < 16) ++bright;
    animate_bg();
    animate_sel();
    if (prep) { if (!big_prep(title_buf)) { prep = 0; draw_title(0); } }
    else if (title_fade < 8) title_palette(++title_fade);
    /* the strip glides to the selection: the camera follows a quarter of the distance each frame */
    want = want_x();
    d = want > kam_x ? want - kam_x : kam_x - want;
    hiz = (unsigned char)(d >> 3);
    if (hiz > 4) hiz = 4;                        /* a new column every other frame at most (a column is some 20k cycles of the ~60k a frame leaves) */
    if (!hiz) hiz = 1;
    kam_takip(goal_x(), hiz);
    kam_uygula();
    k_split2(190, (t >> 1) & 511, 0);
    stars_step(0);
    /* two sparkles orbit the chosen card */
    i = (t >> 2) & 15;
    {
        static const signed char ring_x[16] = { 0, 49, 90, 117, 127, 117, 90, 49, 0, -49, -90, -117, -127, -117, -90, -49 };
        static const signed char ring_y[16] = { -127, -117, -90, -49, 0, 49, 90, 117, 127, 117, 90, 49, 0, -49, -90, -117 };
        int cx = (int)goal_x() - (int)kam_x - 8, cy = 152;
        k_sprite(STARS, cx + ((ring_x[i] * 30) >> 7), cy + ((ring_y[i] * 30) >> 7), (t & 8) ? S_spark : S_dot, PAL_SPR);
        k_sprite(STARS + 1, cx - ((ring_x[i] * 30) >> 7), cy - ((ring_y[i] * 30) >> 7), (t & 8) ? S_dot : S_spark, PAL_SPR);
    }
    shooting_star();
    return p;
}

static void reset_text_palettes(void) {
    static const unsigned p0[2] = { 0x113, 0xFFF }, p1[2] = { 0, 0xFC0 }, p2[2] = { 0, 0x0FF }, p3[2] = { 0, 0xF33 };
    k_palette(0, p0, 2); k_palette(1, p1, 2); k_palette(2, p2, 2); k_palette(3, p3, 2);
}

/* ---------------------------------------------------------------- the tabs */
static void enter_tab(unsigned char n) {
    unsigned char old = tab;
    tab = n;
    k_hide_sprites(0);
    k_split(0, 0, 0); k_split2(0, 0, 0); k_scroll(0, 0);
    plain = n != TAB_GAMES;
    if (old == TAB_MUSIC && n != TAB_MUSIC) { ses_dur(); music_on = 0; mb_now = 255; }
    clear_rows(0, 30);
    draw_tabbar();
    if (n == TAB_GAMES) {
        load_menu_set();
        reset_text_palettes();
        title_palette(0);
        k_palette(PAL_SPR, pal_spr, 16);
        load_icons(sel);
        kam_init(fill_strip, MARGIN * 2 + (unsigned)ngames * CARD_W, HUD_ROWS);
        kam_ayarla(want_x());
        stars_init();
        show_game();
        if (!music_on) { ses_muzik(mus_menu); music_on = 1; }
    } else {
        reset_text_palettes();
        if (n == TAB_MUSIC) { ses_dur(); music_on = 0; music_draw(); }
        else if (n == TAB_PAD) pad_draw();
        else about_draw();
        if (n == TAB_ABOUT && !music_on) { ses_muzik(mus_menu); music_on = 1; }
    }
    ses_efekt(sfx_secim);
}

static void other_tab_frame(void) {
    k_wait_frame(); ++t; ++idle; ++loops;
    animate_bg();
    if (tab == TAB_ABOUT) { ++marquee_x; k_split(214, marquee_x & 511, 0); k_split2(0, 0, 0); }
    else { k_split(190, (t >> 1) & 511, 0); }
    if (any_press()) idle = 0;
}

/* ---------------------------------------------------------------- the demo: the opening, then each card in turn */
static void demo(void) {
    unsigned char saved = sel, g, f;
    demo_on = 1;
    for (;;) {
        if (splash()) break;
        enter_tab(TAB_GAMES);
        bright = 0;
        for (g = 0; g < ngames; ++g) {
            choose_game(g);
            for (f = 0; f < 255; ++f) {
                if (games_frame()) goto out;
                if (!(t & 31)) banner(!(t & 32));
            }
        }
    }
out:
    demo_on = 0;
    sel = saved;
    idle = 0;
    enter_tab(TAB_GAMES);
}

/* ---------------------------------------------------------------- main */
static void next_game(signed char d) {
    unsigned char g = sel;
    if (d < 0) g = g ? g - 1 : ngames - 1;
    else g = g + 1 < ngames ? g + 1 : 0;
    choose_game(g);
}

void main(void) {
    unsigned char p, warm, i;
    k_ek_yukle();                  /* the art, icons and music come from the cartridge's extra data */
    jb_a[0] = CART_ADDR_L; jb_a[1] = CART_ADDR_M; jb_a[2] = CART_ADDR_H;     /* where the jukebox data starts */
    rows_init();
    k_init();
    k_esc_menu = 0;                /* Esc here would only restart the launcher */
    PPU_CTRL = 0;
    big_init(slots, 10, PAL_TITLE);
    k_seed(0xC0DE);
    read_directory();
    jb_init();
    warm = WARM[0] == 'K' && WARM[1] == 'W';
    sel = warm && WARM[2] < ngames ? WARM[2] : 0;
    WARM[0] = 0;                   /* a reset button press from here on is a cold start again */
    SYS_TEST = 0xD0;               /* simulation: the launcher runs */
    if (!ngames) {
        PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR;
        k_print(10, 14, "KARTUSTA OYUN YOK", 3);
        for (;;) k_wait_frame();
    }
    if (!warm) { splash(); reset_text_palettes(); }
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR;
    bright = 0;
    tab = 255;
    enter_tab(TAB_GAMES);
    SYS_TEST = 0xD1;               /* home screen drawn */
    idle = 0;
    for (;;) {
        if (tab == TAB_GAMES) {
            p = games_frame();
            if (p & (BTN_LEFT | BTN_UP)) next_game(-1);
            if (p & (BTN_RIGHT | BTN_DOWN)) next_game(1);
            if (p & (BTN_A | BTN_START)) launch();
            if (idle >= IDLE_DEMO) demo();
        } else {
            other_tab_frame();
            p = any_press();
            if (tab == TAB_MUSIC) music_step();
            else if (tab == TAB_PAD) pad_step();
        }
        if (p & BTN_SELECT) enter_tab(tab == TAB_ABOUT ? TAB_GAMES : tab + 1);
        else if ((p & BTN_B) && tab != TAB_GAMES && tab != TAB_MUSIC) enter_tab(TAB_GAMES);
    }
}
