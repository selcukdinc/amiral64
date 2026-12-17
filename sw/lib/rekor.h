/* High score tables kept in RAM while the board is on, and the name entry screen (lib/rekor.c).
 *
 * RAM: the tables use $0210-$02CD (10 slots of 19 bytes). $0200-$0203 are the boot ROM's vectors. Above the tables sit
 * the small saves of single games: Olimpiyat ($02CE-$02DC), Tilsim ($02E4), Kristal Ocak ($02E8), Doruk ($02F8-$02FB)
 * and the launcher ($02FC). Blok Yagmuru used $02E0 once, it keeps its score in slot 1 now. Nothing else in
 * $0204-$020F or $02DD-$02E3 is used by the boot ROM or any game, and the boot ROM does not clear RAM on a reset.
 * 10 slots of 19 bytes at $0210 + 19 * slot: [check][3 x (3 initials, score as 3 bytes little endian)].
 * check = XOR of the 18 bytes ^ $A5, so zeroed or never written RAM reads as invalid.
 *
 * Slot numbers (one per game; the launcher reads them for its cards):
 *   0 Kristal Ocak  1 Blok Yagmuru  2 Tilsim  3 Yildiz Muhafizi  4 Fitil Arenasi  5 Mahalle Olimpiyati
 *   6 Koridor 64    7 Doruk'un Yolculugu  8 Altin Kanca  9 spare
 *
 *   rekor_baslat(slot, ust)           call at start: a valid table is kept; otherwise it is filled with the
 *                                     defaults AMI, RAL, MUR at ust, ust/2, ust/4 points
 *   rekor_gecerli(slot)               1 if the slot holds a valid table (a game wrote it); the launcher uses it
 *                                     to show a record only when there is one
 *   rekor_puan(slot, i)               score of place i (0 = best, 0..2)
 *   rekor_isim(slot, i, out)          the 3 initials of place i to out[0..2]
 *   rekor_sira(slot, puan)            place 0..2 the score would take, or -1 (needs to beat the old one)
 *   rekor_ekle(slot, sira, isim, puan) insert at place sira (lower ones move down)
 *   rekor_isim_gir(isim, puan, sira, pal) the name entry screen: blocking, takes over the map (clear it first
 *                                     and redraw after). Up/Down go through the letters A..Z 0..9 . space (held: repeats), Right or A
 *                                     take it and go on, Left or B go back; after the third A it returns with
 *                                     isim[0..2] filled. A to start with in [A..Z 0..9 . space].
 *   rekor_goster(slot, x, y, pal)     draw the table: three lines "1 AMI 001000" at tile x, y..y+4 (12 wide, blank row between) */
#ifndef REKOR_H
#define REKOR_H
#define REKOR_SLOTS 10
unsigned char rekor_gecerli(unsigned char slot);
void rekor_baslat(unsigned char slot, unsigned long ust);
unsigned long rekor_puan(unsigned char slot, unsigned char i);
void rekor_isim(unsigned char slot, unsigned char i, char *out);
signed char rekor_sira(unsigned char slot, unsigned long puan);
void rekor_ekle(unsigned char slot, unsigned char sira, const char *isim, unsigned long puan);
void rekor_isim_gir(char *isim, unsigned long puan, unsigned char sira, unsigned char pal);
void rekor_goster(unsigned char slot, unsigned char x, unsigned char y, unsigned char pal);
#endif
