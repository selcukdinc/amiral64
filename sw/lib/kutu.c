/* Story text box: see kutu.h */
#include "konsol.h"
#include "kutu.h"

unsigned char kutu_tik = 1;
static unsigned char bx, by, bw, bh, bpal;
static unsigned char cx, cy;                       /* cursor inside the box */
static unsigned char state;                        /* 0 idle, 1 typing, 2 waiting for A */
static unsigned char timer, blink, word_start;
static const char *txt;
static const unsigned char *ftiles;
static const unsigned char default_frame[9] = { '+', '-', '+', ':', ':', '+', '-', '+', '>' };

void kutu_cerceve(const unsigned char *t) { ftiles = t; }

static void clear_inside(void) {
    k_fill_tiles(bx + 1, by + 1, bw - 2, bh - 2, ' ', bpal);
    cx = cy = 0; word_start = 1;
}

void kutu_ac(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char pal) {
    unsigned char i;
    const unsigned char *t = ftiles ? ftiles : default_frame;
    bx = x; by = y; bw = w; bh = h; bpal = pal; state = 0;
    k_tile(x, y, t[0], pal);
    k_tile(x + w - 1, y, t[2], pal);
    k_tile(x, y + h - 1, t[5], pal);
    k_tile(x + w - 1, y + h - 1, t[7], pal);
    for (i = 1; i < w - 1; ++i) { k_tile(x + i, y, t[1], pal); k_tile(x + i, y + h - 1, t[6], pal); }
    for (i = 1; i < h - 1; ++i) { k_tile(x, y + i, t[3], pal); k_tile(x + w - 1, y + i, t[4], pal); }
    clear_inside();
}

void kutu_kapat(void) {
    k_fill_tiles(bx, by, bw, bh, ' ', 0);
    state = 0;
}

void kutu_yaz(const char *text) {
    txt = text; state = 1; timer = 0;
    clear_inside();
}

static unsigned char word_len(const char *s) {
    unsigned char n = 0;
    while (s[n] && s[n] != ' ' && s[n] != '\n' && s[n] != '|') ++n;
    return n;
}

/* put the next character of the page; returns 0 when the page is over (end of text, '|' or the box is full) */
static unsigned char type_one(void) {
    unsigned char c = *txt, iw = bw - 2, ih = bh - 2;
    if (!c || c == '|') return 0;
    if (c == '\n') { cx = 0; ++cy; ++txt; word_start = 1; return cy < ih; }
    if (cx == 0 && c == ' ' && cy) { ++txt; return 1; }           /* no space at the start of a wrapped line */
    if (c == ' ') word_start = 1;
    else if (word_start) {
        if (cx && cx + word_len(txt) > iw) { cx = 0; ++cy; }
        word_start = 0;
    }
    if (cy >= ih) return 0;
    if (c >= 'a' && c <= 'z') c -= 32;
    k_tile(bx + 1 + cx, by + 1 + cy, c, bpal);
    ++txt;
    if (++cx >= iw) { cx = 0; ++cy; }
    if (kutu_tik && c != ' ' && !(cx & 1)) k_sfx(SFX_TICK);
    return 1;
}

unsigned char kutu_adim(void) {
    unsigned char a = pad_new[0] & BTN_A, held = pad[0] & BTN_A;
    if (state == 0) return 0;
    if (state == 2) {
        ++blink;
        k_tile(bx + bw - 2, by + bh - 1, (blink & 16) ? (ftiles ? ftiles : default_frame)[8] : (ftiles ? ftiles : default_frame)[6], bpal);
        if (a) {
            k_tile(bx + bw - 2, by + bh - 1, (ftiles ? ftiles : default_frame)[6], bpal);
            if (!*txt) { state = 0; return 0; }
            if (*txt == '|') ++txt;
            clear_inside();
            state = 1; timer = 0;
        }
        return 1;
    }
    if (a) {                                     /* the rest of the page at once */
        while (type_one()) ;
        state = 2; return 1;
    }
    if (held || ++timer >= 2) {
        timer = 0;
        if (!type_one()) state = 2;
    }
    return 1;
}

void kutu_oku(const char *text) {
    kutu_yaz(text);
    do k_wait_frame(); while (kutu_adim());
}
