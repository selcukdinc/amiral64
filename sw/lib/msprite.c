/* Metasprites, animations, pattern streaming: see msprite.h */
#include "konsol.h"
#include "msprite.h"

unsigned char msp_draw(unsigned char first, int x, int y, const msp_t *m, unsigned char flip, unsigned char pal) {
    unsigned char i, n = m->n, attr;
    const msp_part_t *p = m->parts;
    int dx;
    for (i = 0; i < n && first < 64; ++i, ++p) {
        dx = p->dx;
        attr = p->attr;
        if (flip) { dx = -dx - 16; attr ^= ATTR_FLIPX; }       /* a part [dx, dx+16) becomes [-dx-16, -dx) */
        if (pal != 0xFF) attr = (attr & 0xF0) | pal;
        k_sprite(first++, x + dx, y + p->dy, p->pattern, attr);
    }
    return first;
}

void anim_set(anim_state_t *st, const anim_t *a) {
    if (st->anim == a) return;
    st->anim = a; st->frame = 0; st->tick = 0;
}

const msp_t *anim_step(anim_state_t *st) {
    const anim_t *a = st->anim;
    if (++st->tick >= a->delay) {
        st->tick = 0;
        if (++st->frame >= a->n) st->frame = 0;
    }
    return a->frames[st->frame];
}

static const unsigned char *q_data[8];
static unsigned char q_slot[8], q_n;

void msp_pattern(unsigned char slot, const unsigned char *data) {
    unsigned char i;
    for (i = 0; i < q_n; ++i)                 /* a newer picture for the same slot replaces the queued one */
        if (q_slot[i] == slot) { q_data[i] = data; return; }
    if (q_n < 8) { q_slot[q_n] = slot; q_data[q_n++] = data; }
}

void msp_flush(void) {
    unsigned char n = q_n > MSP_PER_FRAME ? MSP_PER_FRAME : q_n, i;
    for (i = 0; i < n; ++i) k_vcopy(0x2000 + ((unsigned)q_slot[i] << 7), q_data[i], 128);
    for (i = n; i < q_n; ++i) { q_slot[i - n] = q_slot[i]; q_data[i - n] = q_data[i]; }
    q_n -= n;
}
