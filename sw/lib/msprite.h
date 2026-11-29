/* Metasprites, animation tables and pattern streaming (lib/msprite.c).
 *
 * A metasprite is a list of 16x16 sprite parts around an origin. msp_draw puts them into the OAM shadow
 * (k_sprite, so off-screen parts hide themselves), optionally mirrored. An animation is a table of metasprite
 * frames with a delay; anim_step advances it. Patterns (the 128 byte 16x16 pictures) are only 64 in all, so
 * a game can keep more of them in ROM and copy the frame it needs into a fixed pattern slot as it goes
 * (msp_pattern + msp_flush, once a frame right after k_wait_frame, in the vblank).
 *
 *   msp_t:   { n, parts[] }       part: dx, dy (signed, pixels from the origin), pattern, attr
 *   msp_draw(first, x, y, m, flip, pal)   parts go to OAM slots first, first+1, ...; returns the next free slot.
 *                                          flip = 1 mirrors left-right about the origin (parts move and get ATTR_FLIPX).
 *                                          pal 0..15 replaces every part's palette bits; 0xFF keeps the parts' own.
 *   anim_t:  { n, delay, frames[] }  anim_state_t: { anim, frame, tick }
 *   anim_set(&st, &anim)   start (does nothing when it is already that animation)
 *   anim_step(&st)         call once a frame; returns the current frame's metasprite
 *   msp_pattern(slot, data)  queue 128 bytes of pattern data for pattern slot 0..63
 *   msp_flush()              copy the queued patterns (at most MSP_PER_FRAME per call, the rest next time).
 *                            About 1.5k cycles each; the vblank is about 8k cycles, so keep it to 4-5.  */
#ifndef MSPRITE_H
#define MSPRITE_H
typedef struct { signed char dx, dy; unsigned char pattern, attr; } msp_part_t;
typedef struct { unsigned char n; const msp_part_t *parts; } msp_t;
typedef struct { unsigned char n, delay; const msp_t *const *frames; } anim_t;
typedef struct { const anim_t *anim; unsigned char frame, tick; } anim_state_t;

#define MSP_PER_FRAME 5
unsigned char msp_draw(unsigned char first, int x, int y, const msp_t *m, unsigned char flip, unsigned char pal);
void anim_set(anim_state_t *st, const anim_t *a);
const msp_t *anim_step(anim_state_t *st);
void msp_pattern(unsigned char slot, const unsigned char *data);
void msp_flush(void);
#endif
