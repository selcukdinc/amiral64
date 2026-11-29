/* The shared pause menu (lib/durak.c): DEVAM / YENIDEN / MENU in the same look and sound in every game.
 *
 *   r = durak(pal)   blocking; draws a framed menu in the middle of the screen (it saves the 18 x 9 tiles
 *                    under it and puts them back), turns the music down, Up/Down choose, A or Start take,
 *                    B = DEVAM at once (Start on the first line also resumes). Returns DURAK_DEVAM, DURAK_YENIDEN or DURAK_MENU:
 *                    the game does the rest (DURAK_MENU: call k_menu()). Hide or park the sprites first if
 *                    they would cover the menu. pal: palette of the text (colour 1 should be readable). */
#ifndef DURAK_H
#define DURAK_H
#define DURAK_DEVAM   0
#define DURAK_YENIDEN 1
#define DURAK_MENU    2
unsigned char durak(unsigned char pal);
#endif
