/* ringstack.h: FFT's `update_ring_stack_mesh_state` as ONE TI routine for every
 * effect that carries it, the effect's own numbers as data (pack.py). A prototype:
 * nothing in the game includes it (P5 of the rip-tooling review, 2026-12-22). */
#ifndef RINGSTACK_H
#define RINGSTACK_H

typedef struct {
    unsigned short frm, to;          /* the timeline's window, in 30 fps frames */
    short p[16];                     /* radius, growth, height, row radius, growth step,
                                        height step, row radius step, spin: start, end */
    short spawn[6];                  /* spawn position start xyz, end xyz */
    unsigned char cur[6];            /* curve row per READ_CURVE (0xFF: reads 0) */
    unsigned char col[3];            /* colour rows r g b (0xFF: neutral 0x80) */
    unsigned char bright[9];         /* the lattice rows' brightness, 12-bit >> 4 */
    unsigned char gain;              /* the texture window's mean light, 255 white */
} RsActor;

typedef struct {
    unsigned short id, actors, frames;
    const RsActor *a;
    const unsigned char *const *curves;   /* [16], 160 bytes a row */
} RsEffect;

typedef struct {                     /* the work block the overlay keeps a frame to the next */
    unsigned short spin;
    long radius_offset, radius_speed;
} RsState;

/* The 72 lattice points of one frame, on screen in 1/16 px about the anchor. */
typedef struct { short x[9][8], y[9][8]; } RsLattice;

void rs_lattice(const RsActor *a, const unsigned char *const *curves, RsState *s,
                unsigned short step, RsLattice *out);
/* Lattice, then the 64 quads (8 bands of 8) filled: each band lightens the screen to the grey its
 * brighter row takes (four greys, additive light: min darkness, order-free). */
void rs_draw(const RsActor *a, const unsigned char *const *curves, RsState *s,
             unsigned short step, short ax, short ay, unsigned char *light, unsigned char *dark);

#define RS_STRIDE 30                 /* the runtime's plane row, 160 visible pixels */
#define RS_W 160
#define RS_H 100
#endif
