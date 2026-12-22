// forecast_rows.inc's 68000 (the prediction box and the target's reaction tag, drawn each
// frame) against its C version, on the TI binary under ti-cycles: random forecast buffers
// and screen planes, without a tag and with one at every even byte it can take; both screen
// planes compared after every call. `make forecast-asm-test` fails unless it prints 0 diffs.
//   value 1: trials, value 2: bytes that differ (must be 0), zones 1/2: C / asm per call
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <default.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef long s32;
#define RT_PBYTES 30
#define FC_ROWS 9
#define FC_TAG 16
#define RD16(p,i) (((const u16 *)(p))[i])
#define WR16(p,i,v) (((u16 *)(p))[i] = (v))
#define FORECAST_ROWS_TEST              // the C beside the asm
#include "forecast_rows.inc"
#define RD32(p,i) (*(const unsigned long *)((const u16 *)(p) + (i)))
#define WR32(p,i,v) (*(unsigned long *)((u16 *)(p) + (i)) = (v))
static void box_before(const u8 *l, u8 *p, u8 *q)   // the box's C loop before 2026-12-22 (zone 3)
{
    const u8 *d = l + FC_PLANE, *m = l + 2 * FC_PLANE;
    u8 r, k;
    for (r = 0; r < FC_ROWS; r++, l += RT_PBYTES, d += RT_PBYTES, m += RT_PBYTES, p += RT_PBYTES, q += RT_PBYTES)
        for (k = 2; k < 8; k += 2) {
            unsigned long a = ~RD32(m, k);
            WR32(p, k, (RD32(p, k) & a) | RD32(l, k)); WR32(q, k, (RD32(q, k) & a) | RD32(d, k));
        }
}

#define PLANE (RT_PBYTES * 24)          // a screen band: the box rows, the tag rows, a margin
static u16 la[PLANE / 2], da[PLANE / 2], lb[PLANE / 2], db[PLANE / 2], fc[3 * FC_PLANE / 2];

static u16 seed = 1234;
static u16 rnd(void)
{
    seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8;
    return seed;
}

void _main(void)
{
    unsigned long trials = 0, diffs = 0;
    u16 t, i;
    const u16 at = RT_PBYTES * 12;       // the rows above the plates, inside the band
    BENCH_NAME(1, "forecast C"); BENCH_NAME(2, "forecast asm"); BENCH_NAME(3, "box C before");
    for (t = 0; t < 300; t++) {
        for (i = 0; i < PLANE / 2; i++) { la[i] = lb[i] = rnd(); da[i] = db[i] = rnd(); }
        for (i = 0; i < 3 * FC_PLANE / 2; i++) fc[i] = rnd();
        ((u8 *)fc)[FC_PLANE] = (u8)(t % 3 ? (rnd() % 6) * 2 + 1 : 0);   // a tag (byte 0..10) or none
        BENCH_BEGIN(1); forecast_draw_c((const u8 *)fc, (u8 *)la + at, (u8 *)da + at); BENCH_END(1);
        BENCH_BEGIN(2); forecast_draw((const u8 *)fc, (u8 *)lb + at, (u8 *)db + at); BENCH_END(2);
        if (!((u8 *)fc)[FC_PLANE]) {      // no tag: the old loop draws the same box
            for (i = 0; i < PLANE / 2; i++) { la[i] = lb[i]; da[i] = db[i]; }
            BENCH_BEGIN(3); box_before((const u8 *)fc, (u8 *)la + at, (u8 *)da + at); BENCH_END(3);
        }
        for (i = 0; i < PLANE / 2; i++) diffs += (la[i] != lb[i]) + (da[i] != db[i]);
        trials++;
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
}
