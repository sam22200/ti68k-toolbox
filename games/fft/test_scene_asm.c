// scene_asm.inc's 68000 routines against their C versions, on the TI binary under ti-cycles:
// fcopy against memcpy (every size up to 600, every alignment, the bytes around untouched) and
// bg_rows against bg_rows_c (random shifts, rows, widths, strides), cv_rows against cv_rows_c
// (every shift, both scene widths). `make scene-asm-test`
// builds it and fails unless it prints 0 diffs.
//   value 1: trials, value 2: bytes that differ (must be 0); zones: memcpy/fcopy, C/asm rows
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <tigcclib.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
#define RT_W 160
#define RT_PBYTES 30
#define RD16(p, i) (((const u16 *)(p))[i])
#define WR32(p, i, v) (*(u32 *)((u8 *)(p) + 2 * (i)) = (v))
#define RD32(p, i) (*(const u32 *)((const u8 *)(p) + 2 * (i)))
#define WR16(p, i, v) (((u16 *)(p))[i] = (v))
#define SCENE_TEST
#include "scene_asm.inc"

static u8 src[1400], da[1400], db[1400];
static u8 scene[2 * 48 * 60 + 64], ba[2 * 2000 + 64], bb[2 * 2000 + 64];
static u16 seed = 4321;
static u16 rnd(void) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return seed; }
static void fill(u8 *p, u16 n) { while (n--) *p++ = (u8)rnd(); }

void _main(void)
{
    u32 trials = 0, diffs = 0;
    u16 i, n, k;
    BENCH_NAME(1, "memcpy"); BENCH_NAME(2, "fcopy");
    BENCH_NAME(3, "rows C"); BENCH_NAME(4, "rows asm");
    BENCH_NAME(5, "view C"); BENCH_NAME(6, "view asm");
    fill(src, sizeof src);
    for (n = 0; n <= 600; n++)
        for (k = 0; k < 4; k++) {               // source and destination alignments
            u16 so = k & 1, doff = (k >> 1) & 1;
            fill(da, sizeof da);
            for (i = 0; i < sizeof da; i++) db[i] = da[i];
            BENCH_BEGIN(1); memcpy(da + 8 + doff, src + 8 + so, n); BENCH_END(1);
            BENCH_BEGIN(2); fcopy(db + 8 + doff, src + 8 + so, n); BENCH_END(2);
            for (i = 0; i < sizeof da; i++) diffs += da[i] != db[i];
            trials++;
        }
    for (n = 0; n < 2000; n++) {
        u16 sb = 2 * (20 + rnd() % 5), sh = rnd() & 15, words = 1 + rnd() % 10, rows = rnd() % 60;
        u16 splane = sb * 60, j0 = rnd() % (sb / 2 - words);
        if (n % 20 == 0) fill(scene, sizeof scene);
        fill(ba, sizeof ba);
        for (i = 0; i < sizeof ba; i++) bb[i] = ba[i];
        {
            u16 r0 = rows ? rnd() % (61 - rows) : 0, x0 = rnd() % (11 - words);
            const u8 *sl = scene + r0 * sb + 2 * j0;
            BENCH_BEGIN(3); bg_rows_c(sl, ba + 2 * x0, (s16)(rows > 100 - r0 ? 0 : rows), (s16)words, sh, sb, splane, 2000); BENCH_END(3);
            BENCH_BEGIN(4); bg_rows(sl, bb + 2 * x0, (s16)(rows > 100 - r0 ? 0 : rows), (s16)words, sh, sb, splane, 2000); BENCH_END(4);
        }
        for (i = 0; i < sizeof ba; i++) diffs += ba[i] != bb[i];
        trials++;
    }
    for (n = 0; n < 400; n++) {                // copy_view's rows: every shift, both strides
        u16 sb = (n & 1) ? 44 : 40, sh = n % 16, rows = 1 + rnd() % 40, w0 = rnd() % (sb / 2 - 10 - (sh != 0));
        fill(scene, sizeof scene); fill(ba, sizeof ba);
        for (i = 0; i < sizeof ba; i++) bb[i] = ba[i];
        BENCH_BEGIN(5); cv_rows_c(scene + 2 * w0, ba + 2, (s16)rows, sh, sb); BENCH_END(5);
        BENCH_BEGIN(6); cv_rows(scene + 2 * w0, bb + 2, (s16)rows, sh, sb); BENCH_END(6);
        for (i = 0; i < sizeof ba; i++) diffs += ba[i] != bb[i];
        trials++;
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
}
