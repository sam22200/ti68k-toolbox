// number_land.h's 68000 (the landing digits merged, their rim) against its C version, on
// the TI binary under ti-cycles: random glyphs, every width, frame and direction.
//   value 1: trials, value 2: long words that differ (must be 0), zones 1/2: C / asm per call
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <default.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
#include "number_land.h"
#undef __m68k__                         // the same file again, its C this time
#define num_travel num_travel_c
#define number_rim number_rim_c
#define number_land number_land_c
#include "number_land.h"
#undef number_rim
#undef number_land

static u32 seed = 4321;
static u32 rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

void _main(void)
{
    static u32 a[3][NUM_TALL], b[3][NUM_TALL];
    unsigned long trials = 0, diffs = 0;
    u16 n;
    BENCH_NAME(1, "landing C"); BENCH_NAME(2, "landing asm");
    for (n = 0; n < 1200; n++) {
        u32 g[NUM_ROWS];
        u8 cells = (u8)(n % 5 + 1), t = (u8)(n % NUM_LANDED), crit = (u8)(n >> 3 & 1), h, k, r;
        s16 top, top_c;
        g[0] = g[NUM_ROWS - 1] = 0;
        for (r = 1; r < NUM_ROWS - 1; r++) g[r] = rnd();
        if (n & 4) { g[1] &= 0x07FFFFFFUL; g[2] |= 0x10000000UL; }     // a '+': from below
        BENCH_BEGIN(1); h = number_land_c(a[0], g, cells, t, crit, &top_c);
        number_rim_c(a[0] + NUM_FAR + top_c, a[1], a[2], h); BENCH_END(1);
        BENCH_BEGIN(2); k = number_land(b[0], g, cells, t, crit, &top);
        number_rim(b[0] + NUM_FAR + top, b[1], b[2], k); BENCH_END(2);
        diffs += (h != k) + (top != top_c);
        for (k = 0; k < 3; k++) for (r = 0; r < (k ? h : NUM_TALL); r++) diffs += a[k][r] != b[k][r];
        trials++;
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
}
