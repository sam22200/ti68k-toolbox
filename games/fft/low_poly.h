#ifndef FFT_LOW_POLY_H
#define FFT_LOW_POLY_H
// What the low-poly turn draws from and into (poly_fill.inc, turn_map.inc): the battle (fft.h) and the
// scene player (campaign/scene.c) read the same tiles, a route's own (its part 6, at UI_TILES).
typedef struct { u8 c[4]; u8 look[5]; u8 walk, stand, water; } Tile;   // map.h, extract.py (walk 2:
                                                                    // crossed, not stopped on)
typedef struct { u8 *l, *d; s16 stride, ox, oy, x0, x1, y0, y1; } Dst;   // a drawing target
#endif
