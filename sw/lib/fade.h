/* Screen effects: palette fades, white flash, screen shake (lib/fade.c).
 *
 * The fade works on a copy ("snapshot") of the 256 palette colours taken by k_fade_snap(); the colours on
 * the screen are then the snapshot scaled by a level 0 (black) .. 16 (as drawn). So the order for a scene
 * change is: k_fade_out(); build the new scene (palettes at full brightness); k_fade_in().
 *   k_fade_out(frames)  fade the screen to black over `frames` frames (blocks, one k_wait_frame per frame)
 *   k_fade_in(frames)   the new scene's palettes (just written with k_palette) fade up from black
 *   k_fade_snap()       take the snapshot now (level 16); needed only for hand-made fades
 *   k_fade_level(l)     show the snapshot at level 0..16 at once
 *   k_flash(frames)     the whole screen is white now and falls back to the real colours over `frames` frames
 * Cost of one fade step: about 22k cycles of the 104k in a frame (lib/fadeapply.s), so game logic can go on between steps.
 *
 * Shake: k_shake(amp, frames) starts a shake of up to `amp` pixels that dies down over `frames` frames.
 * Call k_shake_tick() once a frame (after k_wait_frame); add shake_dx / shake_dy (signed, -amp..amp) to the
 * scroll you give k_scroll / k_split (or use k_scroll_s / k_split_s which do that). */
#ifndef FADE_H
#define FADE_H
extern signed char shake_dx, shake_dy;
void k_fade_snap(void);
void k_fade_level(unsigned char level);
void k_fade_out(unsigned char frames);
void k_fade_in(unsigned char frames);
void k_flash(unsigned char frames);
void k_shake(unsigned char amp, unsigned char frames);
void k_shake_tick(void);
void k_scroll_s(unsigned x, unsigned char y);
void k_split_s(unsigned char line, unsigned x, unsigned char y);
#endif
