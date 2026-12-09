/* High score tables and name entry: see rekor.h */
#include "konsol.h"
#include "rekor.h"

#define BASE ((volatile unsigned char *)0x0210)
#define SLOT_SIZE 19

static unsigned char sum(unsigned char slot) {
    volatile unsigned char *p = BASE + (unsigned)slot * SLOT_SIZE;
    unsigned char i, c = 0xA5;
    for (i = 1; i < SLOT_SIZE; ++i) c ^= p[i];
    return c;
}

static void seal(unsigned char slot) { BASE[(unsigned)slot * SLOT_SIZE] = sum(slot); }

static void put(unsigned char slot, unsigned char i, const char *name, unsigned long score) {
    volatile unsigned char *p = BASE + (unsigned)slot * SLOT_SIZE + 1 + i * 6;
    p[0] = name[0]; p[1] = name[1]; p[2] = name[2];
    p[3] = (unsigned char)score; p[4] = (unsigned char)(score >> 8); p[5] = (unsigned char)(score >> 16);
}

unsigned char rekor_gecerli(unsigned char slot) {
    return slot < REKOR_SLOTS && BASE[(unsigned)slot * SLOT_SIZE] == sum(slot);
}

void rekor_baslat(unsigned char slot, unsigned long ust) {
    if (slot >= REKOR_SLOTS) return;
    if (BASE[(unsigned)slot * SLOT_SIZE] == sum(slot)) return;
    put(slot, 0, "AMI", ust);
    put(slot, 1, "RAL", ust >> 1);
    put(slot, 2, "MUR", ust >> 2);
    seal(slot);
}

unsigned long rekor_puan(unsigned char slot, unsigned char i) {
    volatile unsigned char *p = BASE + (unsigned)slot * SLOT_SIZE + 1 + i * 6;
    return (unsigned long)p[3] | (unsigned long)p[4] << 8 | (unsigned long)p[5] << 16;
}

void rekor_isim(unsigned char slot, unsigned char i, char *out) {
    volatile unsigned char *p = BASE + (unsigned)slot * SLOT_SIZE + 1 + i * 6;
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
}

signed char rekor_sira(unsigned char slot, unsigned long puan) {
    unsigned char i;
    if (!puan) return -1;
    for (i = 0; i < 3; ++i) if (puan > rekor_puan(slot, i)) return i;
    return -1;
}

void rekor_ekle(unsigned char slot, unsigned char sira, const char *isim, unsigned long puan) {
    unsigned char i;
    char n[3];
    for (i = 2; i > sira; --i) {
        rekor_isim(slot, i - 1, n);
        put(slot, i, n, rekor_puan(slot, i - 1));
    }
    put(slot, sira, isim, puan);
    seal(slot);
}

static void num(unsigned char x, unsigned char y, unsigned long n, unsigned char digits, unsigned char pal) {
    char buf[9];
    unsigned char i = digits;
    buf[digits] = 0;
    while (i) { buf[--i] = '0' + (unsigned char)(n % 10); n /= 10; }
    k_print(x, y, buf, pal);
}

void rekor_goster(unsigned char slot, unsigned char x, unsigned char y, unsigned char pal) {
    unsigned char i, r;
    char n[4];
    n[3] = 0;
    for (i = 0; i < 3; ++i) {
        r = y + (i << 1);
        rekor_isim(slot, i, n);
        k_tile(x, r, '1' + i, pal);
        k_print(x + 2, r, n, pal);
        num(x + 6, r, rekor_puan(slot, i), 6, pal);
    }
}

static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789. ";
#define NLET 38

void rekor_isim_gir(char *isim, unsigned long puan, unsigned char sira, unsigned char pal) {
    unsigned char pos = 0, idx[3] = { 0, 0, 0 }, rep = 0, f = 0, i;
    k_print(14, 6, "YENI REKOR!", pal);
    k_print(15, 8, "SIRA", pal);
    k_tile(20, 8, '1' + sira, pal);
    num(14, 10, puan, 8, pal);
    k_print(8, 20, "YUKARI ASAGI HARF  A TAMAM", pal);
    for (;;) {
        k_wait_frame();
        ++f;
        for (i = 0; i < 3; ++i) {
            k_tile(18 + i * 2, 14, letters[idx[i]], pal);
            k_tile(18 + i * 2, 15, (i == pos && (f & 16)) ? '-' : ' ', pal);
        }
        if ((pad_new[0] & BTN_UP) || ((pad[0] & BTN_UP) && ++rep > 12 && !(rep & 3))) {
            idx[pos] = idx[pos] + 1 < NLET ? idx[pos] + 1 : 0;
            if (pad_new[0] & BTN_UP) rep = 0;
            k_sfx(SFX_BLIP);
        } else if ((pad_new[0] & BTN_DOWN) || ((pad[0] & BTN_DOWN) && ++rep > 12 && !(rep & 3))) {
            idx[pos] = idx[pos] ? idx[pos] - 1 : NLET - 1;
            if (pad_new[0] & BTN_DOWN) rep = 0;
            k_sfx(SFX_BLIP);
        } else if (!(pad[0] & (BTN_UP | BTN_DOWN))) rep = 0;
        if (pad_new[0] & (BTN_A | BTN_RIGHT)) {
            k_sfx(SFX_PICKUP);
            if (pos == 2 && (pad_new[0] & BTN_A)) break;
            if (pos < 2) { ++pos; idx[pos] = idx[pos - 1]; }
        }
        if ((pad_new[0] & (BTN_B | BTN_LEFT)) && pos) --pos;
    }
    for (i = 0; i < 3; ++i) isim[i] = letters[idx[i]];
}
