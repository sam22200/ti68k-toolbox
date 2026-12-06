// rain.inc's 68000 drops against its C version, on the TI binary under ti-cycles: every
// frame of the 256-frame clock on random planes, both planes compared after every call.
// `make rain-test` builds it and fails unless it prints 0 diffs.
//   value 1: frames, value 2: bytes that differ (must be 0), zones 1/2: C / asm per frame
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <default.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef unsigned short u16;
#define RT_PBYTES 30
#define PLANE (RT_PBYTES * 100)
static u8 la[PLANE], da[PLANE], lb[PLANE], db[PLANE];
static void *rt_light, *rt_dark;
#define RAIN_TEST                       // the C version beside the asm one
#include "rain.inc"

static u16 seed = 0x2468;
static u16 rnd(void) { seed = (u16)(seed * 25173u + 13849u); return seed; }

void _main(void)
{
    unsigned long frames = 0, diffs = 0;
    u16 t, i;
    BENCH_NAME(1, "rain C"); BENCH_NAME(2, "rain asm");
    for (t = 0; t < 256; t++) {
        for (i = 0; i < PLANE; i++) { la[i] = lb[i] = (u8)rnd(); da[i] = db[i] = (u8)(rnd() >> 8); }
        rt_light = la; rt_dark = da;
        BENCH_BEGIN(1); rain_draw_c(t); BENCH_END(1);
        rt_light = lb; rt_dark = db;
        BENCH_BEGIN(2); rain_draw(t); BENCH_END(2);
        for (i = 0; i < PLANE; i++) diffs += (la[i] != lb[i]) + (da[i] != db[i]);
        frames++;
    }
    BENCH_VALUE(frames);
    BENCH_VALUE(diffs);
}
