/* Tilsim: a card roguelike. Every run has a seed (four letters): the same seed deals the same cards, shops
 * and guardians. Each of the 8 stops has three gates: small, big and a guardian with a curse. Reach the
 * gate's target with at most 4 played hands (up to 5 cards each) and 3 discards. A hand scores
 * CHIPS x MULT: the poker hand gives a base (raised by scrolls), every scoring card adds its chips, and
 * the charms (up to 5) add chips, add mult or multiply it. Gold from the gates buys charms and scrolls.
 * Before each gate a map shows the stop's three gates, their targets and the hand levels; the small and
 * the big gate can be skipped for a tag (gold, a scroll, cheaper shop, an extra hand, a charm). On the title
 * the deck is chosen (classic, ember, short, gold, twin) and the seed can be typed in.
 * Pad: Left/Right choose a card, A selects it, Start plays the selected cards, Select discards them (when
 * it is let go), B sorts by rank or suit, Up goes to the charms (read them; in the shop A sells). Hold A to
 * speed up the scoring. Esc, or Select + Start, goes back to the menu. */
#include "konsol.h"
#include "bigtext.h"
#include "ses.h"
#include "muzik.h"
#include "fade.h"
/* graphics, text tables and the shop / map / cash-out code live in the extra data (game_c_ekc.cfg) */
#pragma rodata-name (push, "EKDATA")
#include "art.h"
#pragma rodata-name (pop)

#define PAL_CRED 4          /* 4 red card, 5 black card; +2 selected; +4 glowing */
#define PAL_BACK 10
#define PAL_ICON 11
#define PAL_CHIPS 12
#define PAL_MULT 13
#define PAL_BIG 14          /* big title; also white floating numbers */
#define PAL_UI 15

#define SAVE ((unsigned char *)0x02E4)   /* 'T', best stop reached */

typedef unsigned char u8;
typedef unsigned long u32;

/* ---------------------------------------------------------------- tables */
#pragma rodata-name (push, "EKDATA")
enum { HIGH, PAIR, TWOPAIR, THREE, STRAIGHT, FLUSH, FULL, FOUR, SFLUSH };
static const char *const hand_name[9] = { "TEK KART", "CIFT", "IKI CIFT", "UCLU", "KENT", "RENK", "FUL", "KARE", "KENT RENK" };
static const u8 base_chips[9] = { 5, 12, 22, 30, 35, 40, 45, 70, 110 };
static const u8 base_mult[9]  = { 1, 2, 2, 3, 4, 4, 5, 7, 9 };
static const u8 lv_chips[9]   = { 10, 15, 20, 20, 30, 15, 25, 30, 40 };
static const u8 lv_mult[9]    = { 1, 1, 1, 2, 3, 2, 2, 3, 4 };
static const u32 stop_target[8] = { 300, 700, 1600, 3600, 8000, 15000, 26000, 42000UL };
static const char *const suit_name[4] = { "KUPA", "KARO", "SINEK", "MACA" };
static const char *const gate_name[3] = { "KUCUK KAPI", "BUYUK KAPI", "BEKCI" };
static const char seed_letters[17] = "BCDFGHKLMNPRSTVZ";

#define NDECK 5
enum { D_KLASIK, D_KOR, D_KISA, D_ALTIN, D_IKIZ };
static const char *const deck_name[NDECK] = { "KLASIK", "KOR", "KISA", "ALTIN", "IKIZ" };
static const char *const deck_d1[NDECK] = { "52 KART, EKSTRA YOK", "ATES JOKERIYLE BASLA", "2 3 4 YOK: 40 KART",
                                            "+6 ALTIN ILE BASLA", "YALNIZ KUPA VE MACA" };
static const unsigned deck_back[NDECK][3] = { { 0x339, 0x55C, 0x99F }, { 0x822, 0xC44, 0xF96 }, { 0x263, 0x494, 0x9E9 },
                                              { 0x850, 0xCA2, 0xFE8 }, { 0x528, 0x84B, 0xC9F } };

#define NTAG 6
static const char *const tag_d1[NTAG] = { "+10 ALTIN", "PARSOMEN", "3 BEDAVA", "PAZARDA", "SONRAKI", "HEDIYE" };
static const char *const tag_d2[NTAG] = { "", "", "YENILEME", "YARI FIYAT", "KAPI +1 EL", "JOKER" };

#define NCHARM 32
enum { C_ATES, C_KUPA, C_KARO, C_SINEK, C_MACA, C_IKIZ, C_UCLU, C_YOL, C_RENK, C_SARAY, C_AS, C_SABIR, C_FIDAN,
       C_ZAR, C_AYNA, C_SONSOZ, C_HAZINE, C_KESE, C_UCLEM, C_KARTAL, C_RUZGAR, C_CEP, C_YANKI, C_KOR,
       C_ILK, C_SON, C_BOL, C_ESKI, C_BANKA, C_YILDZ, C_KOPYA, C_FAIZ };
static const char *const ch_name[NCHARM] = { "ATES", "KUPA", "KARO", "SINEK", "MACA", "IKIZ", "UCLU", "YOL", "RENK",
    "SARAY", "AS", "SABIR", "FIDAN", "ZAR", "AYNA", "FINAL", "KASA", "KESE", "UCLEM", "EL+", "ATIS+", "CEP", "YANKI", "KOR", "ILK", "SON", "BOL", "ESKI", "BANKA", "YILDZ", "KOPYA", "FAIZ" };
static const char *const ch_d1[NCHARM] = { "+4 CARPAN", "KUPA KART", "KARO KART", "SINEK KART", "MACA KART",
    "CIFTLI EL", "UCLULU EL", "KENT", "RENK", "J Q K KART", "AS KART", "KALAN ATIS", "CIFTLI EL", "1/4 SANSLA",
    "TEK RENK EL", "SON ELDE", "ALTIN/2", "KAPI SONU", "3 KART EL", "+1 EL", "+1 ATIS", "+1 KART", "HER KAPI", "+20 CARPAN",
    "SIRADA ILK", "SIRADA SON", "DESTE", "DURAK ILERLER", "KAPI SONU", "EL SEVIYESI", "SAGDAKINI", "FAIZ" };
static const char *const ch_d2[NCHARM] = { "", "+3 CARPAN", "+3 CARPAN", "+3 CARPAN", "+3 CARPAN", "+8 CARPAN",
    "+12 CARPAN", "+12 CARPAN", "+10 CARPAN", "+30 CIP", "+20C +4X", "BASI +15C", "+1 KALICI", "X4 CARPAN", "X2 CARPAN",
    "X3 CARPAN", "+CARPAN", "+4 ALTIN", "X2 CARPAN", "HER KAPIDA", "HER KAPIDA", "ELDE", "+X0.5 BUYUR", "ATIS YOK",
    "X1.5 CARPAN", "X1.5 CARPAN", "10 KART = +1C", "DURAK X +2 C", "+3 ALTIN", "SV X +2 C", "KOPYALAR", "SINIR +5" };
static const u8 ch_cost[NCHARM] = { 4, 5, 5, 5, 5, 4, 5, 5, 5, 5, 5, 4, 6, 6, 7, 7, 6, 5, 6, 6, 4, 7, 8, 7, 6, 6, 4, 5, 5, 6, 8, 5 };
static const u8 ch_icon[NCHARM] = { T_i_flame, T_i_ih, T_i_id, T_i_ic, T_i_is, T_i_cards, T_i_cards, T_i_cards, T_i_cards,
    T_i_chip, T_i_chip, T_i_clock, T_i_sprout, T_i_dice, T_i_eye, T_i_eye, T_i_coin, T_i_coin, T_i_eye, T_i_cards,
    T_i_clock, T_i_cards, T_i_sprout, T_i_flame,
    T_i_flame, T_i_eye, T_i_cards, T_i_clock, T_i_coin, T_i_chip, T_i_eye, T_i_coin };

#define NBOSS 8
static const char *const boss_name[NBOSS] = { "DAR KAPI", "SESSIZ", "SOLUK", "YUZSUZ", "KISA EL", "TEKRARSIZ", "YARIM", "AGIR" };
static const char *const boss_desc[NBOSS] = { "EL SAYISI -1", "ATIS YOK", "CIP VERMEZ", "J Q K SAYILMAZ",
    "ELDE 2 KART AZ", "AYNI EL 0 PUAN", "CARPAN YARIYA", "HEDEF X2.5" };

#pragma rodata-name (pop)

/* ---------------------------------------------------------------- state */
unsigned seed;
static unsigned rs_deck, rs_shop, rs_luck;
u8 stop_, gate, boss[8], boss_suit;
u8 deck[64], deck_pos, deck_n, deck_kind;
u8 xcard[12], xn;                  /* the pack cards (gold, glass, stone, steel) added to the deck for the run */
u8 gate_state[3];                 /* 0 ahead, 1 opened, 2 skipped */
u8 tag_kind[2], tag_arg[2];       /* the skip tags of the small and the big gate */
static u8 free_rerolls, half_price, extra_hand;
u8 perm_hand, perm_disc, perm_gold;               /* coupons: lasting +1 hand, +1 discard, +2 gold a gate */
static const char *const cp_name[3] = { "+1 EL", "+1 ATIS", "+2 ALTIN" };
u8 hand[10], hand_n, hand_size, selmask;
u8 charm[5], charm_val[5], ncharm;
u8 hlevel[9], played_types;
u8 gold, hands_left, discards_left;
u32 score, target;
static u8 sort_suit, cursor, in_charms, t8;
static u32 chips, multq;          /* mult in quarters */
static u32 best_hand;
static u8 fast, flash_k = 255;

/* ---------------------------------------------------------------- rng (xorshift16, one state per stream) */
static u8 rnd(unsigned *s) {
    unsigned x = *s;
    x ^= x << 7; x ^= x >> 9; x ^= x << 8;
    *s = x ? x : 0x1234;
    return (u8)(x ^ (x >> 8));
}
static u8 rnd_n(unsigned *s, u8 n) { return rnd(s) % n; }

/* ---------------------------------------------------------------- screen helpers */
static void put(u8 x, u8 y, u8 tile, u8 attr) {
    k_vaddr(0x4000 + ((unsigned)y << 7) + ((unsigned)x << 1));
    PPU_VDATA = tile; PPU_VDATA = attr;
}
static void blank(u8 x, u8 y, u8 w, u8 h) { k_fill_tiles(x, y, w, h, ' ', 0); }
static void text(u8 x, u8 y, const char *s, u8 pal) { k_print(x, y, s, pal); }

static void num(u8 x, u8 y, u32 v, u8 pal) {       /* left aligned, two spaces after (erases a longer old value) */
    char b[11], o[13];
    u8 i = 10, k = 0;
    b[10] = 0;
    do { b[--i] = '0' + (u8)(v % 10); v /= 10; } while (v && i);
    while (b[i]) o[k++] = b[i++];
    o[k++] = ' '; o[k++] = ' '; o[k] = 0;
    k_print(x, y, o, pal);
}

/* a number right aligned in w columns, nothing after it */
static void numr(u8 x, u8 y, u32 v, u8 w, u8 pal) {
    char b[11];
    u8 i = 10;
    b[10] = 0;
    do { b[--i] = '0' + (u8)(v % 10); v /= 10; } while (v && i);
    while (i > 10 - w && i) b[--i] = ' ';
    k_print(x, y, b + i, pal);
}

static void panel(u8 x, u8 y, u8 w, u8 h) {
    u8 i, j, tile, wl = w - 1, hl = h - 1;     /* (see blok: cc65 compare bug with w - 1) */
    for (j = 0; j < h; ++j) {
        k_vaddr(0x4000 + ((unsigned)(y + j) << 7) + ((unsigned)x << 1));
        for (i = 0; i < w; ++i) {
            if (j == 0) tile = i == 0 ? T_frTL : i == wl ? T_frTR : T_frT;
            else if (j == hl) tile = i == 0 ? T_frBL : i == wl ? T_frBR : T_frB;
            else tile = i == 0 ? T_frL : i == wl ? T_frR : T_frC;
            PPU_VDATA = tile; PPU_VDATA = PAL_UI;
        }
    }
}

static void big_icon(u8 x, u8 y, u8 tile, u8 pal) {
    put(x, y, tile, pal); put(x + 1, y, tile + 1, pal);
    put(x, y + 1, tile + 2, pal); put(x + 1, y + 1, tile + 3, pal);
}

/* a card: 3x4 tiles. look 0 normal, 1 selected, 2 glowing */
#define RANK(c) ((c) & 15)
#define SUIT(c) (((c) >> 4) & 3)
#define ENH(c) ((c) >> 6)            /* 0 plain, 1 gold, 2 glass, 3 steel (made by the card packs) */
#define STONE 15                     /* rank 15: a stone card has no rank or suit, gives 50 chips and always scores */
static void draw_card(u8 x, u8 y, u8 c, u8 look) {
    u8 s = SUIT(c), r = RANK(c), p = PAL_CRED + (s >= 2) + look * 2, f;
    u8 a1 = T_eC, a2 = T_eR, b1 = T_pbh + s, b2 = T_eR;
    if (r == STONE) {
        k_vaddr(0x4000 + ((unsigned)y << 7) + ((unsigned)x << 1));
        PPU_VDATA = T_eTL; PPU_VDATA = p; PPU_VDATA = T_eT; PPU_VDATA = p; PPU_VDATA = T_eTR; PPU_VDATA = p;
        k_vaddr(0x4000 + ((unsigned)(y + 1) << 7) + ((unsigned)x << 1));
        PPU_VDATA = T_eL; PPU_VDATA = p; PPU_VDATA = T_stn; PPU_VDATA = p; PPU_VDATA = T_eR; PPU_VDATA = p;
        k_vaddr(0x4000 + ((unsigned)(y + 2) << 7) + ((unsigned)x << 1));
        PPU_VDATA = T_eL; PPU_VDATA = p; PPU_VDATA = T_stn; PPU_VDATA = p; PPU_VDATA = T_eR; PPU_VDATA = p;
        k_vaddr(0x4000 + ((unsigned)(y + 3) << 7) + ((unsigned)x << 1));
        PPU_VDATA = T_eBL; PPU_VDATA = p; PPU_VDATA = T_eB; PPU_VDATA = p; PPU_VDATA = T_eBR; PPU_VDATA = p;
        return;
    }
    if (r >= 9 && r <= 11) {             /* J Q K: a portrait over the centre and right columns */
        f = T_fJ0 + (r - 9) * 4;
        a1 = f; a2 = f + 1; b1 = f + 2; b2 = f + 3;
    }
    k_vaddr(0x4000 + ((unsigned)y << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_r2 + r; PPU_VDATA = p; PPU_VDATA = ENH(c) ? T_mG + ENH(c) - 1 : T_eT; PPU_VDATA = p; PPU_VDATA = T_eTR; PPU_VDATA = p;
    k_vaddr(0x4000 + ((unsigned)(y + 1) << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_psh + s; PPU_VDATA = p; PPU_VDATA = a1; PPU_VDATA = p; PPU_VDATA = a2; PPU_VDATA = p;
    k_vaddr(0x4000 + ((unsigned)(y + 2) << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_eL; PPU_VDATA = p; PPU_VDATA = b1; PPU_VDATA = p; PPU_VDATA = b2; PPU_VDATA = p;
    k_vaddr(0x4000 + ((unsigned)(y + 3) << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_eBL; PPU_VDATA = p; PPU_VDATA = T_eB; PPU_VDATA = p; PPU_VDATA = T_eBR; PPU_VDATA = p;
}

static void draw_back(u8 x, u8 y) {
    u8 i, j;
    for (j = 0; j < 4; ++j) for (i = 0; i < 3; ++i) put(x + i, y + j, T_back, PAL_BACK);
}

static void set_back(u8 kind) {           /* card back colours of a deck (palette entries 1, 2, 5) */
    k_vaddr(0x5000 + PAL_BACK * 32 + 2);
    PPU_VDATA = (u8)deck_back[kind][0]; PPU_VDATA = deck_back[kind][0] >> 8;
    PPU_VDATA = (u8)deck_back[kind][1]; PPU_VDATA = deck_back[kind][1] >> 8;
    k_vaddr(0x5000 + PAL_BACK * 32 + 10);
    PPU_VDATA = (u8)deck_back[kind][2]; PPU_VDATA = deck_back[kind][2] >> 8;
}

/* ---------------------------------------------------------------- sound */
/* sound (games/tilsim/muzik.ses, in the cartridge's extra data) */
static void blip(u8 step) { ses_perde(step); ses_efekt(sfx_say); }   /* one step higher each time */
#define clink() ses_efekt(sfx_sikke)
#define thud()  ses_efekt(sfx_tok)

/* ---------------------------------------------------------------- floating numbers (sprites) */
static void charm_name(u8 k, u8 hot);
static void shake_joker(u8 k, signed char dx);
static void float_num(int x, int y, char prefix, u32 v, u8 pal) {
    static const signed char sway[6] = { 1, -1, 1, -1, 1, 0 };
    u8 n = 0, i, f, frames = fast ? 8 : 16;
    u8 d[7];
    if (flash_k != 255) charm_name(flash_k, 1);          /* the charm doing it lights up */
    do { d[n++] = (u8)(v % 10); v /= 10; } while (v && n < 6);
    for (f = 0; f < frames; ++f) {
        u8 sp = 40;
        int yy = y - f;
        if (flash_k != 255 && f % 3 == 0) shake_joker(flash_k, f + 3 >= frames ? 0 : sway[f / 3]);   /* the card rocks one tile left and right */
        if (prefix) k_sprite(sp++, x, yy, prefix == '+' ? S_dplus : prefix == 'x' ? S_dx : S_dgold, pal);
        for (i = n; i; --i) k_sprite(sp++, x + (prefix ? 9 : 0) + (n - i) * 9, yy, S_d0 + d[i - 1], pal);
        k_hide_sprites(sp);
        k_wait_frame();
        if (pad[0] & BTN_A) fast = 1;
    }
    k_hide_sprites(40);
    if (flash_k != 255) charm_name(flash_k, 0);
}

/* ---------------------------------------------------------------- deck and hand */
static void shuffle(void) {
    u8 i, j, x, r, s;
    deck_n = 0;
    for (i = 0; i < 52; ++i) {
        r = i % 13; s = i / 13;
        if (deck_kind == D_KISA && r < 3) continue;          /* no 2 3 4 */
        if (deck_kind == D_IKIZ) s = (s & 1) ? 3 : 0;        /* hearts and spades, twice each */
        deck[deck_n++] = r | s << 4;
    }
    for (i = 0; i < xn; ++i) deck[deck_n++] = xcard[i];
    rs_deck = seed ^ ((unsigned)(stop_ * 3 + gate + 1) * 0x9E37u);
    for (i = deck_n - 1; i; --i) { j = rnd_n(&rs_deck, i + 1); x = deck[i]; deck[i] = deck[j]; deck[j] = x; }
    deck_pos = 0;
}

static void sort_hand(void) {
    u8 i, j, a, b, ka, kb, sa, sb;
    for (i = 1; i < hand_n; ++i)
        for (j = i; j; --j) {
            a = hand[j - 1]; b = hand[j];
            ka = sort_suit ? SUIT(a) * 16 + RANK(a) : RANK(a) * 4 + SUIT(a);
            kb = sort_suit ? SUIT(b) * 16 + RANK(b) : RANK(b) * 4 + SUIT(b);
            if (ka >= kb) break;
            hand[j - 1] = b; hand[j] = a;
            sa = (selmask >> (j - 1)) & 1; sb = (selmask >> j) & 1;
            selmask &= ~(3 << (j - 1));
            selmask |= sb << (j - 1) | sa << j;
        }
}

static void draw_hand(void);
static void refill(void) {
    while (hand_n < hand_size && deck_pos < deck_n) hand[hand_n++] = deck[deck_pos++];
    sort_hand();
}

static u8 count_sel(void) {
    u8 i, n = 0;
    for (i = 0; i < hand_n; ++i) if (selmask >> i & 1) ++n;
    return n;
}

static void remove_selected(void) {
    u8 i, k = 0;
    for (i = 0; i < hand_n; ++i) if (!(selmask >> i & 1)) hand[k++] = hand[i];
    hand_n = k; selmask = 0;
}

/* ---------------------------------------------------------------- charms */
static u8 has(u8 id) {
    u8 i;
    for (i = 0; i < ncharm; ++i) if (charm[i] == id) return 1;
    return 0;
}

/* ---------------------------------------------------------------- hand evaluation */
static u8 play_cards[5], play_n, scoring;      /* scoring: bitmask over play_cards */

static u8 evaluate(void) {
    u8 cnt[13], sc[4], i, r, pairs = 0, three = 0, four = 0, flush = 0, straight = 0, distinct = 0, lo = 13, hi = 0, type;
    for (i = 0; i < 13; ++i) cnt[i] = 0;
    for (i = 0; i < 4; ++i) sc[i] = 0;
    for (i = 0; i < play_n; ++i) { if (RANK(play_cards[i]) == STONE) continue; ++cnt[RANK(play_cards[i])]; ++sc[SUIT(play_cards[i])]; }
    for (r = 0; r < 13; ++r) {
        if (!cnt[r]) continue;
        ++distinct;
        if (r < lo) lo = r;
        if (r > hi) hi = r;
        if (cnt[r] == 2) ++pairs;
        if (cnt[r] == 3) three = 1;
        if (cnt[r] == 4) four = 1;
    }
    if (play_n == 5) {
        for (i = 0; i < 4; ++i) if (sc[i] == 5) flush = 1;
        if (distinct == 5 && (hi - lo == 4 || (cnt[12] && cnt[0] && cnt[1] && cnt[2] && cnt[3]))) straight = 1;
    }
    if (straight && flush) type = SFLUSH;
    else if (four) type = FOUR;
    else if (three && pairs) type = FULL;
    else if (flush) type = FLUSH;
    else if (straight) type = STRAIGHT;
    else if (three) type = THREE;
    else if (pairs == 2) type = TWOPAIR;
    else if (pairs) type = PAIR;
    else type = HIGH;
    scoring = 0;
    for (i = 0; i < play_n; ++i) {
        r = RANK(play_cards[i]);
        if (r == STONE) continue;
        if (type == SFLUSH || type == FLUSH || type == STRAIGHT || type == FULL) scoring |= 1 << i;
        else if (type != HIGH && cnt[r] >= 2) scoring |= 1 << i;
        else if (type == HIGH && r == hi) { scoring = 1 << i; }
    }
    if (type == HIGH) {            /* only one card: the first of the highest rank */
        for (i = 0; i < play_n; ++i) if (scoring >> i & 1) { scoring = 1 << i; break; }
    }
    for (i = 0; i < play_n; ++i) if (RANK(play_cards[i]) == STONE) scoring |= 1 << i;     /* stones always score */
    return type;
}

static void collect_selected(void) {
    u8 i;
    play_n = 0;
    for (i = 0; i < hand_n && play_n < 5; ++i) if (selmask >> i & 1) play_cards[play_n++] = hand[i];
}

static u8 card_chips(u8 c) {
    u8 r = RANK(c);
    if (r == STONE) return 50;
    return r < 9 ? r + 2 : r == 12 ? 11 : 10;
}

/* ---------------------------------------------------------------- panels */
static u8 top_row = 1;
static void draw_top(void) {
    char sd[5];
    u8 xo = top_row ? 2 : 1;
    blank(0, 0, 40, 2);
    text(xo, top_row, "DURAK", 1);
    k_print_num(xo + 6, top_row, stop_ + 1, 1, 0);
    text(xo + 7, top_row, "/8", 0);
    text(xo + 11, top_row, gate_name[gate], gate == 2 ? 3 : 2);
    sd[0] = seed_letters[seed >> 12]; sd[1] = seed_letters[(seed >> 8) & 15];
    sd[2] = seed_letters[(seed >> 4) & 15]; sd[3] = seed_letters[seed & 15]; sd[4] = 0;
    text(xo + 26, top_row, "TOHUM", 0); text(xo + 32, top_row, sd, 1);
}

/* a charm is a big card (3 x 4 tiles) in the strip on the right: black = common, gold = rare, glowing when it is the one in use */
#define JX(i) (14 + 5 * (i))      /* 5 cards of 4 tiles, one tile apart: columns 14 .. 37 */
static u8 desc_row = 17;
static void draw_joker(u8 x, u8 y, u8 id, u8 hot, u8 n) {
    u8 p = PAL_CRED + (hot ? 5 : ch_cost[id] >= 7 ? 3 : 1), j;
    k_vaddr(0x4000 + ((unsigned)y << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_jkTL; PPU_VDATA = p; PPU_VDATA = T_jkT; PPU_VDATA = p; PPU_VDATA = T_jkT; PPU_VDATA = p; PPU_VDATA = T_jkTR; PPU_VDATA = p;
    for (j = 1; j < 3; ++j) {
        k_vaddr(0x4000 + ((unsigned)(y + j) << 7) + ((unsigned)x << 1));
        PPU_VDATA = T_jkL; PPU_VDATA = p; PPU_VDATA = T_jkC; PPU_VDATA = p; PPU_VDATA = T_jkC; PPU_VDATA = p; PPU_VDATA = T_jkR; PPU_VDATA = p;
    }
    k_vaddr(0x4000 + ((unsigned)(y + 3) << 7) + ((unsigned)x << 1));
    PPU_VDATA = T_jkBL; PPU_VDATA = p; PPU_VDATA = T_jkB; PPU_VDATA = p; PPU_VDATA = T_jkB; PPU_VDATA = p; PPU_VDATA = T_jkBR; PPU_VDATA = p;
    big_icon(x + 1, y + 1, ch_icon[id], PAL_ICON);
    k_tile(x + 1, y, '1' + n, p);                     /* the place in the row: the order the charms fire in */
}

static void joker_label(u8 i, u8 pal) {
    char b[6];
    u8 k = 0;
    const char *n = ch_name[charm[i]];
    while (n[k] && k < 5) { b[k] = n[k]; ++k; }
    while (k < 5) b[k++] = ' ';
    b[5] = 0;
    text(JX(i), 8, b, pal);
}

static void draw_charms(void) {
    u8 i, x;
    panel(13, 2, 26, 9);
    text(15, 3, "JOKERLER", 1); k_print_num(24, 3, ncharm, 1, 2); text(25, 3, "/5", 1);
    for (i = 0; i < 5; ++i) {
        x = JX(i);
        if (i < ncharm) {
            draw_joker(x, 4, charm[i], in_charms && cursor == i, i);
            joker_label(i, in_charms && cursor == i ? 1 : 0);
            if (charm[i] == C_FIDAN || charm[i] == C_YANKI) { put(x + 1, 7, '+', PAL_UI); k_print_num(x + 2, 7, charm_val[i], 1, 2); }
        } else { blank(x, 4, 4, 5); panel(x, 4, 4, 4); }
    }
}

static void charm_name(u8 k, u8 hot) {
    draw_joker(JX(k), 4, charm[k], hot, k);
    joker_label(k, hot);
}

/* the charm that fires rocks one tile left and right (the end cards only inwards); its label stays under it */
static void shake_joker(u8 k, signed char dx) {
    u8 x0 = k ? JX(k) - 1 : JX(k), x1 = k < 4 ? JX(k) + 4 : JX(k) + 3;
    if (!k && dx < 0) dx = 1;
    if (k == 4 && dx > 0) dx = -1;
    blank(x0, 4, x1 - x0 + 1, 4);
    draw_joker(JX(k) + dx, 4, charm[k], 1, k);
}

static void charm_desc(void) {
    u8 id;
    blank(0, desc_row, 40, 1);
    if (desc_row == 17 && !in_charms && gate == 2) {          /* the guardian's curse */
        u8 b = boss[stop_ & 7];
        text(2, 17, boss_name[b], 3); text(3 + big_len(boss_name[b]), 17, boss_desc[b], 0);
        return;
    }
    if (!in_charms || cursor >= ncharm) return;
    id = charm[cursor];
    text(2, desc_row, ch_d1[id], 2);
    text(3 + big_len(ch_d1[id]), desc_row, ch_d2[id], 1);
}

static void draw_info(void) {
    panel(0, 2, 13, 9);
    text(1, 3, "HEDEF", 0); num(7, 3, target, 3);
    text(1, 5, "SKOR", 0); num(7, 5, score, 1);
    text(1, 7, "EL", 2); k_print_num(4, 7, hands_left, 1, 0);
    text(6, 7, "ATIS", 3); k_print_num(11, 7, discards_left, 1, 0);
    text(1, 9, "ALTIN", 1); num(7, 9, gold, 0);
}

static void nums(void);
static void calc_boxes(void) {
    panel(14, 12, 11, 5); panel(28, 12, 11, 5);
    text(15, 13, "CIP", 2); text(29, 13, "CARPAN", 3);
    text(26, 14, "X", 1);
}
static void nums(void);
static void show_calc(u8 type, u8 lv) {
    blank(14, 11, 26, 1);
    if (type == 255) { text(15, 11, "KART SEC: EN COK 5", 0); chips = 0; multq = 0; nums(); return; }
    text(15, 11, hand_name[type], 1);
    text(31, 11, "SEVIYE", 0); k_print_num(38, 11, lv, 1, 0);
    nums();
}

static void nums(void) {
    num(15, 15, chips, 2);
    num(29, 15, multq >> 2, 3);
}

static void preview(void) {
    u8 type;
    collect_selected();
    if (!play_n) { show_calc(255, 0); return; }
    type = evaluate();
    chips = base_chips[type] + (unsigned)(hlevel[type] - 1) * lv_chips[type];
    multq = (u32)(base_mult[type] + (hlevel[type] - 1) * lv_mult[type]) << 2;
    show_calc(type, hlevel[type]);
}

static void draw_hand(void) {
    u8 i, x, up;
    blank(2, 18, 36, 6);
    for (i = 0; i < hand_n; ++i) {
        x = 3 + i * 4 + (hand_n < 8 ? (8 - hand_n) * 2 : 0);
        up = selmask >> i & 1;
        draw_card(x, up ? 18 : 19, hand[i], up);
    }
    put(34, 24, T_back, PAL_BACK); put(35, 24, T_back, PAL_BACK); k_print_num(37, 24, deck_n - deck_pos, 2, 0);
}

static int card_x(u8 i) { return (3 + i * 4 + (hand_n < 8 ? (8 - hand_n) * 2 : 0)) * 8; }

static void hints(void) {
    blank(0, 25, 40, 3);
    text(2, 26, "SHIFT SEC  SPACE OYNA  TAB AT", 0);
    text(2, 28, "CTRL SIRALA  YUKARI JOKER", 0);
    text(2, 24, "ASAGI DESTE", 0);
}

static void draw_all(void) {
    draw_top(); draw_charms(); charm_desc(); draw_info(); calc_boxes(); preview(); draw_hand(); hints();
}

/* ---------------------------------------------------------------- scoring */
/* the charm that fires says what it does under its card: +4 CARPAN, X2 CARPAN, +30 CIP */
static void joker_say(char pre, u32 n, u8 mult) {
    char b[14];
    u8 k = 0, x, d[4], m = 0;
    if (flash_k == 255) return;
    b[k++] = pre;
    do { d[m++] = (u8)(n % 10); n /= 10; } while (n && m < 4);
    while (m) b[k++] = '0' + d[--m];
    b[k++] = ' ';
    if (mult) { b[k++] = 'C'; b[k++] = 'A'; b[k++] = 'R'; b[k++] = 'P'; b[k++] = 'A'; b[k++] = 'N'; }
    else { b[k++] = 'C'; b[k++] = 'I'; b[k++] = 'P'; }
    b[k] = 0;
    x = JX(flash_k); if (x + k > 38) x = 38 - k;
    blank(14, 9, 24, 1);
    text(x, 9, b, mult ? 3 : 2);
}
static void add_mult(u8 n, int x, int y) { joker_say('+', n, 1); multq += (u32)n << 2; nums(); float_num(x, y, '+', n, PAL_MULT); }
static void times_mult(u8 num4, int x, int y) {      /* multiply by num4/4 */
    joker_say('X', num4 >> 2, 1);
    multq = multq * num4 >> 2;
    nums();
    float_num(x, y, 'x', num4 >> 2, PAL_MULT);
}
static void add_chips(unsigned n, int x, int y) { joker_say('+', n, 0); chips += n; nums(); float_num(x, y, '+', n, PAL_CHIPS); }

/* a played card hops up while it is counted */
static void lift(u8 i, u8 up) {
    blank(10 + i * 4, 18, 3, 5);
    draw_card(10 + i * 4, up ? 18 : 19, play_cards[i], 2);
}

/* the charm in place k does what its own id says, a KOPYA copies the one to its right */
static u8 eff(u8 k) {
    u8 id = charm[k];
    if (id == C_KOPYA) return k + 1 < ncharm && charm[k + 1] != C_KOPYA ? charm[k + 1] : 255;
    return id;
}

static u32 score_hand(void) {
    u8 type, i, c, r, s, b = gate == 2 ? boss[stop_ & 7] : 255, step = 0, k, id, red = 0, black = 0, e, broken = 0;
    int cx, cy = 18 * 8 - 14, chx;
    u32 total;
    type = evaluate();
    chips = base_chips[type] + (unsigned)(hlevel[type] - 1) * lv_chips[type];
    multq = (u32)(base_mult[type] + (hlevel[type] - 1) * lv_mult[type]) << 2;
    show_calc(type, hlevel[type]);
    /* the played cards go to the middle row, face up */
    blank(2, 18, 36, 6);
    for (i = 0; i < play_n; ++i) draw_card(10 + i * 4, 19, play_cards[i], scoring >> i & 1 ? 2 : 0);
    for (i = 0; i < 20; ++i) k_wait_frame();
    for (i = 0; i < play_n; ++i) {
        c = play_cards[i]; r = RANK(c); s = SUIT(c);
        if (r == STONE) s = 4;
        else if (s < 2) ++red; else ++black;
        if (!(scoring >> i & 1)) continue;
        cx = (10 + i * 4) * 8 + 2;
        if (b == 2 && s == boss_suit) { thud(); continue; }
        if (b == 3 && r >= 9 && r <= 11) { thud(); continue; }
        blip(step++);
        lift(i, 1);
        add_chips(card_chips(c), cx, cy);
        e = ENH(c);
        if (e == 1) { add_chips(30, cx, cy); if (gold < 250) ++gold; draw_info(); clink(); }       /* gold card: +30 chips and a coin */
        if (e == 2) { times_mult(8, cx, cy); if (rnd_n(&rs_luck, 4) == 0) broken |= 1 << i; }      /* glass card: X2, may break */
        for (k = 0; k < ncharm; ++k) {
            id = eff(k); flash_k = k;
            if (id >= C_KUPA && id <= C_MACA && s == id - C_KUPA) { blip(step++); add_mult(3, cx, cy); }
            if (id == C_SARAY && r >= 9 && r <= 11) { blip(step++); add_chips(30, cx, cy); }
            if (id == C_AS && r == 12) { blip(step++); add_chips(20, cx, cy); add_mult(4, cx, cy); }
        }
        flash_k = 255;
        lift(i, 0);
    }
    for (i = 0; i < 5; ++i) if (broken >> i & 1) {          /* a glass card that broke leaves the deck for good */
        for (k = 0; k < xn; ++k) if (xcard[k] == play_cards[i]) { xcard[k] = xcard[--xn]; break; }
        thud();
    }
    for (i = 0; i < hand_n; ++i)                            /* steel cards held in the hand: X1.5 each */
        if (!(selmask >> i & 1) && ENH(hand[i]) == 3 && RANK(hand[i]) != STONE) times_mult(6, 40 + i * 24, cy);
    /* charms that look at the whole hand, left to right */
    for (k = 0; k < ncharm; ++k) {
        id = eff(k); flash_k = k;
        chx = JX(k) * 8 + 8; cy = 5 * 8;
        switch (id) {
        case C_ATES: add_mult(4, chx, cy); break;
        case C_KOR: add_mult(20, chx, cy); break;
        case C_IKIZ: if (type == PAIR || type == TWOPAIR || type == THREE || type == FULL || type == FOUR) add_mult(8, chx, cy); break;
        case C_UCLU: if (type == THREE || type == FULL || type == FOUR) add_mult(12, chx, cy); break;
        case C_YOL: if (type == STRAIGHT || type == SFLUSH) add_mult(12, chx, cy); break;
        case C_RENK: if (type == FLUSH || type == SFLUSH) add_mult(10, chx, cy); break;
        case C_SABIR: if (discards_left) add_chips((unsigned)discards_left * 15, chx, cy); break;
        case C_FIDAN:
            if (type == PAIR || type == TWOPAIR || type == THREE || type == FULL || type == FOUR) { ++charm_val[k]; draw_charms(); }
            if (charm_val[k]) add_mult(charm_val[k], chx, cy);
            break;
        case C_ZAR: if (rnd_n(&rs_luck, 4) == 0) times_mult(16, chx, cy); break;
        case C_AYNA: if (!red || !black) times_mult(8, chx, cy); break;
        case C_SONSOZ: if (hands_left == 1) times_mult(12, chx, cy); break;
        case C_HAZINE: if (gold >= 2) add_mult(gold >> 1, chx, cy); break;
        case C_UCLEM: if (play_n == 3) times_mult(8, chx, cy); break;
        case C_YANKI: if (charm_val[k]) times_mult(4 + charm_val[k] * 2, chx, cy); break;
        case C_ILK: if (k == 0) times_mult(6, chx, cy); break;
        case C_SON: if (k + 1 == ncharm) times_mult(6, chx, cy); break;
        case C_BOL: if (deck_n - deck_pos >= 10) add_mult((deck_n - deck_pos) / 10, chx, cy); break;
        case C_ESKI: add_mult((stop_ + 1) * 2, chx, cy); break;
        case C_YILDZ: if (hlevel[type] > 1) add_mult((hlevel[type] - 1) * 2, chx, cy); break;
        }
    }
    flash_k = 255;
    if (b == 6) { multq >>= 1; thud(); nums(); }
    if (b == 5 && (played_types >> type & 1)) { chips = 0; thud(); nums(); }
    played_types |= 1 << type;
    if (multq < 4) multq = 4;
    total = chips * multq >> 2;
    if (total > best_hand) best_hand = total;
    blank(14, 9, 24, 1);
    blank(0, 17, 40, 1);
    text(15, 17, "PUAN =", 1); num(22, 17, total, 1);
    ses_efekt(sfx_carpan);
    for (i = 0; i < (fast ? 15 : 40); ++i) k_wait_frame();
    return total;
}

/* score counts up to its new value */
static void count_up(u32 add) {
    u32 goal = score + add, step = add / 24 + 1;
    while (score < goal) {
        score = score + step > goal ? goal : score + step;
        num(7, 5, score, 1);
        if ((score & 3) == 0) clink();
        k_wait_frame();
    }
    k_seg_number(score > 9999 ? 9999 : (unsigned)score);
}

/* ---------------------------------------------------------------- gate */
static void sparks(u8 frames) {
    u8 i, f;
    for (f = 0; f < frames; ++f) {
        for (i = 0; i < 16; ++i) k_sprite(i, 40 + rnd_n(&rs_luck, 240), 40 + rnd_n(&rs_luck, 150), f & 2 ? S_spark : S_dplus, PAL_BIG);
        k_wait_frame();
    }
    k_hide_sprites(0);
}

/* returns 1 when the gate is opened */
static u32 gate_target(u8 g) {
    u32 v = stop_target[stop_ & 7];
    if (stop_ >= 8) v <<= (stop_ - 7);
    if (g == 1) v = v * 3 / 2;
    if (g == 2) v = boss[stop_ & 7] == 7 ? v * 5 / 2 : v * 2;
    return v;
}

static void deck_view(void);
static void draw_all(void);
static u8 play_gate(void) {
    u8 p, held, b = gate == 2 ? boss[stop_ & 7] : 255, i, sel_armed = 0;
    target = gate_target(gate);
    hands_left = 4 + has(C_KARTAL) - (b == 0) + extra_hand + perm_hand;
    extra_hand = 0;
    discards_left = (b == 1 || has(C_KOR)) ? 0 : 3 + has(C_RUZGAR) + perm_disc;
    hand_size = 8 + has(C_CEP) - (b == 4 ? 2 : 0);
    if (hand_size > 10) hand_size = 10;
    score = 0; selmask = 0; hand_n = 0; played_types = 0; cursor = 0; in_charms = 0; desc_row = 17; top_row = 1;
    shuffle();
    refill();
    k_fade_out(6);
    k_clear_map();
    ses_muzik(b != 255 ? mus_bekci : mus_kapi);
    draw_all();
    k_fade_level(16);
    k_fade_in(6);
    /* deal: the deck slides in */
    for (i = 0; i < 8; ++i) { blip(i); k_wait_frame(); k_wait_frame(); }
    for (;;) {
        k_wait_frame(); ++t8;
        p = pad_new[0] | pad_new[1];
        held = pad[0] | pad[1];
        fast = 0;
        /* cursor sprite */
        if (in_charms) k_sprite(0, -32, 0, 0, 0);
        else k_sprite(0, card_x(cursor) + 4, 23 * 8 + 2 + (t8 >> 3 & 1), S_arrow, PAL_BIG);
        if (p & BTN_LEFT && cursor) { --cursor; blip(0); if (in_charms) { draw_charms(); charm_desc(); } }
        if (p & BTN_RIGHT) {
            if (cursor + 1 < (in_charms ? ncharm : hand_n)) { ++cursor; blip(0); if (in_charms) { draw_charms(); charm_desc(); } }
        }
        if (p & BTN_UP && !in_charms && ncharm) { in_charms = 1; cursor = 0; draw_charms(); charm_desc(); }
        if (p & BTN_DOWN && in_charms) { in_charms = 0; cursor = 0; draw_charms(); charm_desc(); continue; }
        if (in_charms) continue;
        if (p & BTN_DOWN) { deck_view(); continue; }
        if (p & BTN_B) { sort_suit ^= 1; sort_hand(); draw_hand(); }
        if (p & BTN_A && cursor < hand_n) {
            if (selmask >> cursor & 1) selmask &= ~(1 << cursor);
            else if (count_sel() < 5) selmask |= 1 << cursor;
            blip(count_sel());
            draw_hand(); preview();
        }
        /* Select discards when it is let go, so Select + Start can mean "menu" */
        if (p & BTN_SELECT) sel_armed = 1;
        if ((held & BTN_SELECT) && (p & BTN_START)) k_menu();
        if (sel_armed && !(held & BTN_SELECT)) {
            sel_armed = 0;
            if (!selmask || !discards_left) { thud(); continue; }
            --discards_left;
            thud();
            remove_selected(); refill();
            draw_hand(); draw_info(); preview();
            if (cursor >= hand_n) cursor = hand_n - 1;
        }
        if (p & BTN_START && selmask && !(held & BTN_SELECT)) {
            u32 got;
            k_hide_sprites(0);
            collect_selected();
            got = score_hand();
            count_up(got);
            --hands_left;
            remove_selected(); refill();
            draw_info();
            if (score >= target) return 1;
            if (!hands_left || !hand_n) return 0;
            draw_hand(); preview();
            if (cursor >= hand_n) cursor = hand_n - 1;
        }
    }
}

/* ---------------------------------------------------------------- shop */
#pragma code-name (push, "EKCODE")
#pragma rodata-name (push, "EKDATA")
/* the deck: what is still to be drawn, a grid with a row for each suit and a column for each rank (a dot = gone) */
static void deck_view(void) {
    u8 left[52], i, r, s, y;
    for (i = 0; i < 52; ++i) left[i] = 0;
    for (i = deck_pos; i < deck_n; ++i) if (RANK(deck[i]) != STONE) ++left[SUIT(deck[i]) * 13 + RANK(deck[i])];
    k_hide_sprites(0);
    k_fade_out(4);
    k_clear_map();
    panel(2, 3, 36, 18);
    text(4, 3, " DESTE ", 1);
    for (s = 0; s < 4; ++s) {
        y = 6 + s * 2;
        put(4, y, T_psh + s, PAL_CRED + (s >= 2));
        for (r = 0; r < 13; ++r)
            if (left[s * 13 + r]) put(7 + r * 2, y, T_r2 + r, PAL_CRED + (s >= 2));
            else put(7 + r * 2, y, '.', PAL_UI);
    }
    text(4, 15, "KALAN", 0); k_print_num(10, 15, deck_n - deck_pos, 2, 1); text(12, 15, "/", 0); k_print_num(13, 15, deck_n, 2, 0);
    text(4, 17, "OZEL KART", 0); k_print_num(14, 17, xn, 2, 1);
    text(4, 19, "BIR TUSA BAS", 0);
    k_fade_level(16);
    k_fade_in(4);
    do k_wait_frame(); while (!((pad_new[0] | pad_new[1]) & (BTN_A | BTN_B | BTN_START | BTN_SELECT | BTN_DOWN | BTN_UP)));
    k_fade_out(4);
    k_clear_map();
    draw_all();
    k_fade_level(16);
    k_fade_in(4);
}

u8 offer[3], offer_type[3], sold[3];      /* type 0 charm, 1 scroll pack, 2 coupon (offer = which), 3 card pack */
static void roll_offers(void) {
    u8 i, id, tries;
    for (i = 0; i < 3; ++i) {
        sold[i] = 0;
        if (i == 2) {                                   /* the third place: a pack or (one time in three) a coupon */
            offer[i] = 0;
            if (rnd_n(&rs_shop, 3) == 0) { offer_type[i] = 2; offer[i] = rnd_n(&rs_shop, 3); }
            else offer_type[i] = rnd_n(&rs_shop, 2) ? 3 : 1;
            continue;
        }
        offer_type[i] = 0;
        for (tries = 0; tries < 20; ++tries) {
            id = rnd_n(&rs_shop, NCHARM);
            if (!has(id) && (i == 0 || offer[0] != id)) break;
        }
        offer[i] = id;
    }
}
static u8 price(u8 i) {
    static const u8 tp[4] = { 0, 4, 6, 5 };
    u8 v = offer_type[i] ? tp[offer_type[i]] : ch_cost[offer[i]];
    return half_price ? (v + 1) >> 1 : v;
}

/* the top line of the map and the shop: a title, the stop and the seed, on row 1 */
static void top_line(const char *title) {
    char sd[5];
    blank(0, 0, 40, 3);
    text(2, 1, title, 1);
    text(17, 1, "DURAK", 1); k_print_num(23, 1, stop_ + 1, 1, 1); text(24, 1, "/8", 0);
    sd[0] = seed_letters[seed >> 12]; sd[1] = seed_letters[(seed >> 8) & 15];
    sd[2] = seed_letters[(seed >> 4) & 15]; sd[3] = seed_letters[seed & 15]; sd[4] = 0;
    text(28, 1, "TOHUM", 0); text(34, 1, sd, 1);
}

static void draw_offer(u8 i, u8 hi) {
    u8 x = 1 + i * 13, t = offer_type[i];
    panel(x, 11, 12, 12);
    if (sold[i]) { text(x + 3, 17, "SATILDI", 0); return; }
    if (t == 2) {
        big_icon(x + 5, 12, T_i_coin, PAL_ICON);
        text(x + 1, 15, "KUPON", 2);
        text(x + 1, 17, cp_name[offer[i]], 1);
        text(x + 1, 19, "HER KAPIDA", 0);
    } else if (t) {
        big_icon(x + 5, 12, T_i_cards, PAL_ICON);
        text(x + 1, 15, "PAKET", 2);
        text(x + 1, 17, t == 1 ? "PARSOMEN" : "KART", 1);
        text(x + 1, 19, "1 / 3 SEC", 0);
    } else {
        big_icon(x + 5, 12, ch_icon[offer[i]], PAL_ICON);
        text(x + 1, 15, ch_name[offer[i]], 1);
        text(x + 1, 17, ch_d1[offer[i]], 2);
        text(x + 1, 19, ch_d2[offer[i]], 0);
    }
    text(x + 4, 21, "$", 1); k_print_num(x + 5, 21, price(i), 1, hi ? 1 : 0);
}

static void draw_shop(void) {
    u8 i;
    k_hide_sprites(0);
    k_fade_out(6);
    k_clear_map();
    desc_row = 23;
    top_line("PAZAR");
    draw_charms();
    for (i = 0; i < 3; ++i) draw_offer(i, 0);
    blank(28, 1, 12, 1); text(28, 1, "ALTIN", 1);
    text(1, 26, "SHIFT AL TAB YENILE $", 0);
    text(1, 28, "YUKARI SAT  SPACE DEVAM", 0);
    k_fade_level(16);
    k_fade_in(6);
}

/* ---------------------------------------------------------------- packs: take one of three */
static const char *const enh_name[4] = { "ALTIN", "CAM", "TAS", "CELIK" };
static const char *const enh_d1[4] = { "+30 CIP", "X2 CARPAN", "+50 CIP", "ELDE: X1.5" };
static const char *const enh_d2[4] = { "+1 ALTIN", "1/4 KIRIR", "HEP SAYAR", "CARPAN" };
static void open_pack(u8 kind) {
    u8 opt[3], i, j, sel = 0, p, e, dup;
    k_hide_sprites(0);
    k_fade_out(6);
    k_clear_map();
    for (i = 0; i < 3; ++i) {
        do {
            dup = 0;
            if (kind == 1) opt[i] = rnd_n(&rs_shop, 9);
            else {
                e = rnd_n(&rs_shop, 4);              /* 0 gold, 1 glass, 2 stone, 3 steel */
                j = rnd_n(&rs_shop, 13);
                opt[i] = rnd_n(&rs_shop, 4) << 4 | j;
                if (e == 2) opt[i] = STONE; else opt[i] |= (e == 3 ? 3 : e + 1) << 6;
            }
            for (j = 0; j < i; ++j) if (opt[j] == opt[i]) dup = 1;
        } while (dup);
    }
    big_reset();
    big_center(1, "PAKET");
    text(8, 5, kind == 1 ? "PARSOMEN: BIR EL SEVIYESI" : "KART: DESTEYE EKLENIR", 2);
    ses_muzik(mus_pazar);
    for (i = 0; i < 3; ++i) {
        panel(1 + i * 13, 8, 12, 13);
        if (kind == 1) {
            big_icon(6 + i * 13, 9, T_i_cards, PAL_ICON);
            text(2 + i * 13, 14, hand_name[opt[i]], 1);
            text(2 + i * 13, 16, "SEVIYE", 0); k_print_num(9 + i * 13, 16, hlevel[opt[i]], 1, 0);
            text(10 + i * 13, 16, ">", 2); k_print_num(11 + i * 13, 16, hlevel[opt[i]] + 1, 1, 1);
        } else {
            e = opt[i] == STONE ? 2 : ENH(opt[i]) == 1 ? 0 : ENH(opt[i]) == 2 ? 1 : 3;
            text(2 + i * 13, 14, enh_name[e], 1);
            text(2 + i * 13, 16, enh_d1[e], 2);
            text(2 + i * 13, 18, enh_d2[e], 0);
        }
    }
    text(3, 24, "SOL SAG GEZ  SHIFT AL  CTRL GEC", 0);
    k_fade_level(16);
    k_fade_in(6);
    for (;;) {
        for (i = 0; i < 3; ++i) if (kind == 3) draw_card(5 + i * 13, 9, opt[i], i == sel ? 1 : 0);
        k_wait_frame(); ++t8;
        k_sprite(0, (1 + sel * 13) * 8 + 44, 20 * 8 + 1 + (t8 >> 3 & 1), S_arrow, PAL_BIG);
        p = pad_new[0] | pad_new[1];
        if (p & BTN_LEFT && sel) { --sel; blip(0); }
        if (p & BTN_RIGHT && sel < 2) { ++sel; blip(0); }
        if (p & BTN_SELECT) break;
        if (p & (BTN_A | BTN_START)) {
            if (kind == 1) ++hlevel[opt[sel]];
            else xcard[xn++] = opt[sel];
            ses_efekt(sfx_al);
            break;
        }
    }
    k_hide_sprites(0);
}

static void shop(void) {
    u8 p, i, sel = 0, mode = 0, reroll = 2;      /* mode 0 offers, 1 my charms (sell) */
    if (free_rerolls) reroll = 0;
    roll_offers();
    ses_muzik(mus_pazar);
    in_charms = 0;
    draw_shop();
    for (;;) {
        num(34, 1, gold, 0);
        k_print_num(22, 26, reroll, 1, 1);
        k_wait_frame(); ++t8;
        if (mode) k_sprite(0, -32, 0, 0, 0);
        else k_sprite(0, (1 + sel * 13) * 8 + 44, 22 * 8 + 1 + (t8 >> 3 & 1), S_arrow, PAL_BIG);
        p = pad_new[0] | pad_new[1];
        if (p & BTN_LEFT && sel) { --sel; blip(0); }
        if (p & BTN_RIGHT && sel + 1 < (mode ? ncharm : 3)) { ++sel; blip(0); }
        if (p & BTN_UP && ncharm && !mode) { mode = 1; sel = 0; }
        if (p & BTN_DOWN && mode) { mode = 0; sel = 0; in_charms = 0; draw_charms(); charm_desc(); }
        if (mode) { in_charms = 1; cursor = sel; if (p & (BTN_LEFT | BTN_RIGHT | BTN_UP)) { draw_charms(); charm_desc(); } }
        if (p & BTN_A) {
            if (mode && sel < ncharm) {          /* sell */
                u8 v = ch_cost[charm[sel]] >> 1;
                gold += v ? v : 1;
                for (i = sel; i + 1 < ncharm; ++i) { charm[i] = charm[i + 1]; charm_val[i] = charm_val[i + 1]; }
                --ncharm;
                if (sel && sel >= ncharm) --sel;
                if (!ncharm) mode = 0;
                clink(); draw_charms(); charm_desc();
            } else if (!mode && !sold[sel] && gold >= price(sel) && (offer_type[sel] ? offer_type[sel] != 3 || xn < 12 : ncharm < 5)) {
                gold -= price(sel);
                if (offer_type[sel] == 2) { if (offer[sel] == 0) ++perm_hand; else if (offer[sel] == 1) ++perm_disc; else ++perm_gold; }
                else if (offer_type[sel] == 0) { charm[ncharm] = offer[sel]; charm_val[ncharm] = 0; ++ncharm; }
                sold[sel] = 1;
                ses_efekt(sfx_al);
                if (offer_type[sel] & 1) { open_pack(offer_type[sel]); draw_shop(); }      /* a pack opens its own screen */
                else { draw_charms(); draw_offer(sel, 0); }
            } else thud();
        }
        if (p & BTN_SELECT && gold >= reroll) {
            gold -= reroll;
            if (free_rerolls) { if (--free_rerolls == 0) reroll = 2; } else ++reroll;
            roll_offers();
            for (i = 0; i < 3; ++i) draw_offer(i, 0);
            clink();
        }
        if (p & BTN_START) break;
    }
    k_hide_sprites(0);
    in_charms = 0;
    half_price = 0; free_rerolls = 0;
}

/* ---------------------------------------------------------------- the stop's map: play or skip a gate */
static void roll_tags(void) {
    unsigned r = seed ^ ((unsigned)(stop_ + 1) * 0x7F4Bu);
    u8 g;
    for (g = 0; g < 2; ++g) { tag_kind[g] = rnd_n(&r, NTAG); tag_arg[g] = rnd_n(&r, 9); }
}

static void apply_tag(u8 g) {
    u8 k = tag_kind[g], a = tag_arg[g];
    switch (k) {
    case 0: gold += 10; break;
    case 1: ++hlevel[a]; break;
    case 2: free_rerolls = 3; break;
    case 3: half_price = 1; break;
    case 4: ++extra_hand; break;
    case 5:
        if (ncharm < 5) {
            unsigned r = seed ^ ((unsigned)stop_ * 0x3D1u + g);
            u8 id, tries;
            for (tries = 0; tries < 30; ++tries) { id = rnd_n(&r, NCHARM); if (!has(id)) break; }
            charm[ncharm] = id; charm_val[ncharm] = 0; ++ncharm;
        } else gold += 6;
        break;
    }
}

/* a sentence in a narrow panel: broken at a space after at most 10 letters, one row for each piece */
static void text_wrap(u8 x, u8 y, const char *s, u8 pal) {   /* two rows apart */
    char b[11];
    u8 n = 0, cut = 0;
    while (s[n]) ++n;
    if (n > 10) {
        for (cut = 10; cut && s[cut] != ' '; --cut) ;
        if (!cut) cut = 10;
        for (n = 0; n < cut; ++n) b[n] = s[n];
        b[n] = 0;
        text(x, y, b, pal);
        text_wrap(x, y + 2, s + cut + (s[cut] == ' '), pal);
        return;
    }
    text(x, y, s, pal);
}

static void hand_table(void) {
    u8 i, x, y;
    text(2, 17, "EL SEVIYELERI   SV  CIP X CARPAN", 2);
    panel(0, 18, 40, 11);
    for (i = 0; i < 9; ++i) {                 /* two columns, a blank row between the lines, clear of the right edge */
        x = i < 5 ? 2 : 21;
        y = 19 + (i < 5 ? i : i - 5) * 2;
        text(x, y, hand_name[i], 0);
        k_print_num(x + 10, y, hlevel[i], 1, hlevel[i] > 1 ? 1 : 0);
        numr(x + 12, y, base_chips[i] + (unsigned)(hlevel[i] - 1) * lv_chips[i], 3, 2);
        text(x + 15, y, "X", 0);
        numr(x + 16, y, base_mult[i] + (hlevel[i] - 1) * lv_mult[i], 1, 3);
    }
}

/* returns 1 to play the gate, 0 when it was skipped */
static void short_num(u8 x, u8 y, u32 v, u8 pal) {          /* 300, 7000, 42K: always fits next to HEDEF */
    if (v >= 10000) { numr(x, y, v / 1000, 3, pal); text(x + 3, y, "K", pal); }
    else numr(x, y, v, 4, pal);
}

static u8 gate_map(void) {
    u8 g, x, p, b = boss[stop_ & 7];
    k_hide_sprites(0);
    k_fade_out(6);
    k_clear_map();
    ses_muzik(mus_harita);
    top_line("SIRADAKI KAPI");
    text(2, 3, "SHIFT GIR", 1);
    if (gate < 2) text(12, 3, "CTRL ATLA+ETIKET", 0);
    text(31, 3, "ALTIN", 1); num(36, 3, gold, 0);
    for (g = 0; g < 3; ++g) {
        x = 1 + g * 13;
        panel(x, 4, 12, 13);
        text(x + 1, 5, g == 2 ? "BEKCI" : g ? "BUYUK" : "KUCUK", g == 2 ? 3 : g == gate ? 1 : 0);
        text(x + 1, 7, "HEDEF", 0); short_num(x + 7, 7, gate_target(g), g == gate ? 1 : 0);
        text(x + 1, 9, "ODUL", 0); text(x + 6, 9, "$", 1); k_print_num(x + 7, 9, 3 + g, 1, 1);
        if (gate_state[g] == 1) text(x + 1, 11, "GECILDI", 2);
        else if (gate_state[g] == 2) text(x + 1, 11, "ATLANDI", 0);
        else if (g == 2) {
            text(x + 1, 11, boss_name[b], 3);
            text_wrap(x + 1, 13, boss_desc[b], 0);
            if (b == 2) text(x + 1, 15, suit_name[boss_suit], 3);
        } else {
            text(x + 1, 11, "ATLARSAN:", 0);
            text(x + 1, 13, tag_d1[tag_kind[g]], 2);
            if (tag_kind[g] == 1) text(x + 1, 15, hand_name[tag_arg[g]], 2);
            else text(x + 1, 15, tag_d2[tag_kind[g]], 2);
        }
    }
    hand_table();
    k_fade_level(16);
    k_fade_in(6);
    for (;;) {
        k_wait_frame(); ++t8;
        p = pad_new[0] | pad_new[1];
        if ((pad[0] | pad[1]) & BTN_SELECT && p & BTN_START) k_menu();
        if (p & (BTN_A | BTN_START)) { k_hide_sprites(0); return 1; }
        if (p & BTN_B && gate < 2) {
            apply_tag(gate);
            ses_efekt(sfx_al);
            k_hide_sprites(0);
            return 0;
        }
    }
}

/* ---------------------------------------------------------------- run */
static void wait_frames(u8 n) { while (n--) k_wait_frame(); }
u8 pay_base, pay_hands, pay_int, pay_charm;       /* the parts of the payout, for the tally screen */
static u8 cash_out(void) {
    u8 g, interest = gold / 5, i;
    u8 cap = (deck_kind == D_ALTIN ? 10 : 5) + (has(C_FAIZ) ? 5 : 0);
    if (interest > cap) interest = cap;
    pay_base = 3 + gate; pay_hands = hands_left; pay_int = interest; pay_charm = (has(C_KESE) ? 4 : 0) + (has(C_BANKA) ? 3 : 0) + perm_gold * 2;
    g = pay_base + pay_hands + pay_int + pay_charm;
    gold += g;
    for (i = 0; i < ncharm; ++i) if (charm[i] == C_YANKI) ++charm_val[i];
    return g;
}

/* the payout, line by line with a tick for each */
static void tally(void) {
    static const char *const nm[4] = { "KAPI ODULU", "KALAN EL", "FAIZ", "JOKER" };
    u8 v[4], i, tot = 0;
    v[0] = pay_base; v[1] = pay_hands; v[2] = pay_int; v[3] = pay_charm;
    k_hide_sprites(0);
    k_fade_out(6);
    k_clear_map();
    big_reset();
    big_center(1, "KAZANC");
    panel(8, 7, 24, 15);
    for (i = 0; i < 4; ++i) {
        text(11, 9 + i * 2, nm[i], 0);
        if (!i) { k_fade_level(16); k_fade_in(6); }
        wait_frames(18);
        text(25, 9 + i * 2, "$", 1); k_print_num(26, 9 + i * 2, v[i], 2, 1);
        tot += v[i];
        blip(i);
    }
    wait_frames(12);
    text(11, 18, "TOPLAM", 2); text(25, 18, "$", 1); k_print_num(26, 18, tot, 2, 1);
    clink();
    text(11, 20, "ALTIN", 0); text(25, 20, "$", 1); k_print_num(26, 20, gold, 3, 1);
    wait_frames(30);
    do k_wait_frame(); while (!((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)));
}

static void banner(const char *s, u8 pal) {
    panel(6, 11, 28, 6);
    text((40 - big_len(s)) / 2, 13, s, pal);
}

/* before the first gate: a free charm, one of three, so the strip is never empty */
static void pick_start(void) {
    u8 opt[3], i, j, sel = 0, p, dup;
    unsigned sd = seed * 17u + 3;
    k_clear_map(); k_hide_sprites(0);
    for (i = 0; i < 3; ++i) {
        do {
            opt[i] = rnd_n(&sd, NCHARM);
            dup = ch_cost[opt[i]] > 5;
            for (j = 0; j < i; ++j) if (opt[j] == opt[i]) dup = 1;
        } while (dup);
    }
    big_reset();
    big_center(1, "JOKER SEC");
    text(8, 5, "BIR BASLANGIC JOKERI SEC", 2);
    text(8, 22, "SOL SAG GEZ   SHIFT AL", 0);
    ses_muzik(mus_pazar);
    for (;;) {
        for (i = 0; i < 3; ++i) { draw_joker(5 + i * 12, 8, opt[i], i == sel, i); text(5 + i * 12, 12, ch_name[opt[i]], i == sel ? 1 : 0); }
        blank(0, 15, 40, 4);
        text(4, 15, ch_d1[opt[sel]], 2); text(4, 17, ch_d2[opt[sel]], 1);
        k_wait_frame();
        p = pad_new[0] | pad_new[1];
        if (p & BTN_LEFT && sel) { --sel; blip(0); }
        if (p & BTN_RIGHT && sel < 2) { ++sel; blip(0); }
        if (p & (BTN_A | BTN_START)) break;
    }
    charm[0] = opt[sel]; charm_val[0] = 0; ncharm = 1;
    ses_efekt(sfx_sikke);
}

#pragma rodata-name (pop)
#pragma code-name (pop)

static u8 best_stop;
static void run(void) {
    u8 i, g;
    rs_shop = seed * 31u + 7; rs_luck = seed ^ 0x5A5Au;
    for (i = 0; i < 8; ++i) boss[i] = rnd_n(&rs_shop, NBOSS);
    boss_suit = rnd_n(&rs_shop, 4);
    for (i = 0; i < 9; ++i) hlevel[i] = 1;
    ncharm = 0; gold = 4; stop_ = 0; gate = 0; best_hand = 0;
    xn = 0;
    free_rerolls = 0; half_price = 0; extra_hand = 0; perm_hand = perm_disc = perm_gold = 0;
    gate_state[0] = gate_state[1] = gate_state[2] = 0;
    if (deck_kind == D_KOR) { charm[0] = C_ATES; charm_val[0] = 0; ncharm = 1; }
    if (deck_kind == D_ALTIN) gold += 6;
    set_back(deck_kind);
    roll_tags();
    if (!ncharm) pick_start();
    for (;;) {
        SYS_TEST = 0xE3;
        if (!gate_map()) {               /* skipped: on to the next gate, no gold, no shop */
            gate_state[gate] = 2;
            ++gate;
            continue;
        }
        SYS_TEST = 0xE1;
        if (!play_gate()) {
            k_hide_sprites(0);
            if (stop_ + 1 > best_stop) { best_stop = stop_ + 1; SAVE[0] = 'T'; SAVE[1] = best_stop; }
            banner("TILSIM BOZULDU", 3);
            text(8, 14, "DURAK", 0); k_print_num(14, 14, stop_ + 1, 1, 1);
            text(17, 14, "EN IYI EL", 0); num(27, 14, best_hand, 1);
            text(13, 15, "SHIFT: BASLIGA", 0);
            ses_muzik(mus_bozuldu);
            do k_wait_frame(); while (!((pad_new[0] | pad_new[1]) & (BTN_A | BTN_START)));
            return;
        }
        SYS_TEST = 0xE2;
        k_hide_sprites(0);
        banner("KAPI ACILDI!", 1);
        ses_muzik(mus_zafer);
        g = cash_out();
        sparks(40);
        tally();
        if (gate == 2 && stop_ == 7) {
            banner("TILSIM KIRILDI!", 1);
            text(9, 15, "SONSUZ KIPE DEVAM", 0);
            sparks(90);
        }
        shop();
        gate_state[gate] = 1;
        if (++gate == 3) {
            gate = 0; ++stop_;
            gate_state[0] = gate_state[1] = gate_state[2] = 0;
            roll_tags();
            if (stop_ + 1 > best_stop) { best_stop = stop_ + 1; SAVE[0] = 'T'; SAVE[1] = best_stop; }
        }
    }
}

#pragma code-name (push, "EKCODE")
#pragma rodata-name (push, "EKDATA")
/* ---------------------------------------------------------------- title: deck, seed, start */
static void title(void) {
    u8 p, row = 0, pos = 0, i, f = 0, redraw = 1;
    static const u8 fan[5] = { 0x3C, 0x0B, 0x1A, 0x29, 0x38 };   /* A spades, K hearts, Q diamonds, J clubs, 10 spades */
    static const u8 row_y[4] = { 13, 17, 19, 21 };
    char sd[2];
    k_clear_map();
    k_hide_sprites(0);
    ses_muzik(mus_baslik);
    big_reset();
    big_center(1, "TILSIM");
    text(12, 4, "KADERIN KARTLARI", 2);
    for (i = 0; i < 5; ++i) draw_card(10 + i * 4, 6, fan[i], 0);
    panel(2, 11, 36, 14);
    text(5, 13, "DESTE", 0);
    text(5, 17, "TOHUM", 0);
    text(5, 19, "BASLA", 1);
    text(5, 21, "YENI TOHUMLA BASLA", 1);
    text(5, 23, "EN IYI DURAK", 0); k_print_num(18, 23, best_stop, 1, 1);
    text(2, 26, "YUKARI ASAGI SATIR  SOL SAG DEGISTIR", 0);
    text(2, 28, "SHIFT/SPACE SEC   ESC: MENU", 0);
    for (;;) {
        if (redraw) {
            redraw = 0;
            blank(11, 13, 16, 1);
            text(11, 13, "<", 2); text(13, 13, deck_name[deck_kind], 1); text(20, 13, ">", 2);
            blank(5, 15, 26, 1);
            text(5, 15, deck_d1[deck_kind], 0);
            set_back(deck_kind);
            draw_back(32, 12);
        }
        k_wait_frame(); ++f;
        for (i = 0; i < 4; ++i) {
            sd[0] = seed_letters[(seed >> (12 - i * 4)) & 15]; sd[1] = 0;
            text(12 + i * 2, 17, sd, row == 1 && i == pos && (f & 16) ? 0 : 1);
        }
        k_sprite(0, 2 * 8 + 4 + (f >> 3 & 1), row_y[row] * 8 - 4, S_arrow, PAL_BIG);
        p = pad_new[0] | pad_new[1];
        if ((pad[0] | pad[1]) & BTN_SELECT && p & BTN_START) k_menu();
        if (p & BTN_UP && row) { --row; blip(0); }
        if (p & BTN_DOWN && row < 3) { ++row; blip(0); }
        if (row == 0 && p & (BTN_LEFT | BTN_RIGHT)) {
            deck_kind = p & BTN_LEFT ? (deck_kind ? deck_kind - 1 : NDECK - 1) : (deck_kind + 1 < NDECK ? deck_kind + 1 : 0);
            redraw = 1; blip(deck_kind);
        }
        if (row == 1) {
            if (p & BTN_LEFT && pos) --pos;
            if (p & BTN_RIGHT && pos < 3) ++pos;
            if (p & (BTN_A | BTN_B)) {
                u8 sh = 12 - pos * 4, v = (seed >> sh) & 15;
                v = (v + (p & BTN_A ? 1 : 15)) & 15;
                seed = (seed & ~(15u << sh)) | (unsigned)v << sh;
                blip(v);
            }
        }
        if (row == 3 && p & (BTN_A | BTN_START)) {
            seed ^= (unsigned)f * 40503u + frame_count * 257u;
            if (!seed) seed = 1;
            break;
        }
        if (row != 1 && row != 3 && p & (BTN_A | BTN_START)) break;
        if (row == 1 && p & BTN_START) break;
    }
    k_hide_sprites(0);
    ses_efekt(sfx_al);
}

#pragma rodata-name (pop)
#pragma code-name (pop)

void main(void) {
    static const u8 slots[8] = { 0, 4, 8, 12, 16, 20, 24, 28 };
    k_ek_yukle();                          /* the music, from the cartridge (before anything else uses its port) */
    k_init();
    PPU_CTRL = 0;
    k_vunpack(TILE_BASE * 32, tiles_data);
    k_vunpack(0x2000, sprites_data);
    k_palette(PAL_CRED, pal_cred, 16); k_palette(PAL_CRED + 1, pal_cblack, 16);
    k_palette(PAL_CRED + 2, pal_cred_s, 16); k_palette(PAL_CRED + 3, pal_cblk_s, 16);
    k_palette(PAL_CRED + 4, pal_cred_g, 16); k_palette(PAL_CRED + 5, pal_cblk_g, 16);
    k_palette(PAL_BACK, pal_back, 16); k_palette(PAL_ICON, pal_icons, 16);
    k_palette(PAL_CHIPS, pal_chips, 16); k_palette(PAL_MULT, pal_mult, 16);
    k_palette(PAL_UI, pal_ui, 16);
    k_palette(0, pal_ui + 3, 1);           /* backdrop: the panel colour (deep purple felt) */
    big_init(slots, 8, PAL_BIG);
    big_palette(8);
    PPU_CTRL = CTRL_NMI | CTRL_BG | CTRL_SPR;
    if (SAVE[0] == 'T') best_stop = SAVE[1];
    seed = 0x4B2D;
    SYS_TEST = 0xE0;
    for (;;) {
        title();
        run();
    }
}
