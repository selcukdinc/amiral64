/* Story text box: a frame with text typed into it letter by letter (lib/kutu.c).
 *
 *   kutu_ac(x, y, w, h, pal)   draw the frame (w x h tiles, in map tiles) and clear its inside
 *   kutu_cerceve(t)            frame tiles: t[0..7] = top-left, top, top-right, left, right, bottom-left, bottom,
 *                              bottom-right; t[8] = the arrow shown when the page is waiting for A.
 *                              Default: the font's + - : and > (the library has no frame art of its own).
 *   kutu_yaz(text)             start typing `text`: '\n' new line, '|' ends a page (wait for A, then clear),
 *                              words wrap at the box edge. Capital letters (the font has no lower case).
 *   kutu_adim()                call once a frame (after k_wait_frame): types a letter every 2nd frame with a tick
 *                              sound (kutu_tik = 0 turns it off). A: while typing the page appears at once;
 *                              waiting at a page end it turns the page (or ends). Holding A types a letter a frame.
 *                              Returns 1 while busy, 0 when the last page was dismissed.
 *   kutu_oku(text)             blocking: kutu_yaz and kutu_adim until done
 *   kutu_kapat()               clear frame and inside (spaces, palette 0)
 * The box does not save what was under it: draw it on a scene that is redrawn afterwards. */
#ifndef KUTU_H
#define KUTU_H
extern unsigned char kutu_tik;
void kutu_ac(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char pal);
void kutu_cerceve(const unsigned char *tiles);
void kutu_yaz(const char *text);
unsigned char kutu_adim(void);
void kutu_oku(const char *text);
void kutu_kapat(void);
#endif
