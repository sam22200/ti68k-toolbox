// view_columns.inc on its own: check_view_columns.py's banks (cases.h) unpacked and turned back,
// on the PC under the address sanitizer and on the 68000 under ti-cycles. Each case: the depth,
// the colours band by band, then spans of rows inside a band, hashed against the packer's source.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef off
#include "../../../tools/m68kbench/bench.h"
#include "../../../lib/unpack68k.h"
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef long s32;
#ifndef __m68k__
#include "lzsa1.h"                         // base.inc's decoder, copied by the check
#endif
static u16 RD16(const void *p, u16 i) { const u8 *b = (const u8 *)p + 2 * i; return (u16)((u16)b[0] << 8 | b[1]); }
typedef struct { u16 off; u8 x0, w; } DepthRow;
static u8 *scene_l, *vbuf, *band;
static const u8 *views[1];
static u16 vplane, sc_bytes;
static s16 sc_h;
#define SC_H sc_h
#define SC_BYTES sc_bytes
#define SC_PLANE ((u16)(sc_bytes * (u16)sc_h))
#include "../view_columns.inc"
#include "cases.h"

static u16 hash(u16 h, const u8 *p, u16 n) { for (; n; n--) h = (u16)((h << 1 | h >> 15) ^ *p++); return h; }
static u16 run(const u8 *v, u16 depth, u16 cols)
{
    u16 h = 0, y, bands;
    s16 r;
    const u8 *index = v + 12;
    views[0] = v; sc_bytes = cols; sc_h = (s16)(RD16(v, 1) / (2 * cols));
    scene_l = malloc(2 * SC_PLANE); vbuf = malloc(depth); band = malloc(64 * cols);
    if (!scene_l || !vbuf || !band) return 0;
    depth_columns(0);
    for (r = 0; r < SC_H; r++) { const DepthRow *d = (const DepthRow *)vbuf + r; h = hash(h, &d->x0, 2); }
    h = hash(h, vbuf + 4 * SC_H, (u16)(depth - 4 * SC_H));
    bands = (u16)((SC_H + 31) >> 5);
    for (y = 0; y < bands; y++) {
        u16 n = (u16)(SC_H - 32 * y), f, k;
        if (n > 32) n = 32;
        lzsa1_asm(index + 2 * (bands + 1) + RD16(index, y), band);
        for (f = 0; f < n; f += k) {         // in pieces of 1, 2, 3... rows
            k = (u16)(1 + f); if (k > n - f) k = (u16)(n - f);
            band_turn(band + f, scene_l + (u16)((32 * y + f) * cols), n, k);
        }
    }
    h = hash(h, scene_l, 2 * SC_PLANE);
    free(band); free(vbuf); free(scene_l);
    return h;
}
#ifdef __m68k__
void _main(void)
#else
int main(void)
#endif
{
    u16 i, bad = 0;
    for (i = 0; i < NCASE; i++) if (run(cases[i].bank, cases[i].depth, cases[i].cols) != cases[i].hash) bad++;
#ifdef __m68k__
    BENCH_VALUE(NCASE); BENCH_VALUE(bad);
#else
    printf("view columns: %u banks, %u wrong\n", (unsigned)NCASE, bad);
    return bad != 0;
#endif
}
