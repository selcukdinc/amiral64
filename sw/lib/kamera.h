/* Horizontal scrolling camera with column streaming (lib/kamera.c).
 *
 * The tile map is 64 columns wide and wraps; the screen shows 40 of them (320 px) plus one partly. The camera
 * keeps the columns around the view in the map: when it moves right a new column is written at the right edge
 * (outside the view), when it moves left at the left edge. A level can be any number of columns long; the
 * game only supplies a function that makes one column.
 *
 *   kam_init(fill, cols, hud_rows)  fill(col, tiles, attrs): write 30 tile numbers and 30 attributes (one per
 *                                   map row 0..29) of world column `col`. cols = level width in columns.
 *                                   hud_rows (0..4): the top rows stay put (the HUD, drawn by the game at map
 *                                   columns 0..39 of those rows); the world scrolls below them. Column streaming
 *                                   never writes the HUD rows, so the world's own rows 0..hud_rows-1 are not shown.
 *   kam_ayarla(x)                   jump the camera to pixel x and draw the whole view (do it with the screen
 *                                   off or between fades: ~41 columns, about 150k cycles).
 *   kam_takip(target, hiz)          move the camera towards the world pixel `target` x (the hero) by at most
 *                                   `hiz` px per call; the hero stays near the middle. Streams the new columns.
 *   kam_uygula()                    set the scroll registers for this frame (the HUD split when hud_rows > 0):
 *                                   call once a frame after kam_takip.
 *   kam_x                           the camera's world pixel x (0 .. cols * 8 - 320).
 * Cost: one column is about 4k cycles; at 4 px a frame that is a column every second frame. */
#ifndef KAMERA_H
#define KAMERA_H
typedef void (*kam_fill_fn)(unsigned col, unsigned char *tiles, unsigned char *attrs);
extern unsigned kam_x;
void kam_init(kam_fill_fn fill, unsigned cols, unsigned char hud_rows);
void kam_ayarla(unsigned x);
void kam_takip(unsigned target, unsigned char hiz);
void kam_uygula(void);
#endif
