// f2f_copy.inc (face to face: two cameras, one screen) on the TI binary under ti-cycles, against
// two plain copies merged at the line (cv_rows_c), random cameras and shifts; and today's
// single view copy (cv_rows, the asm of copy_view) for its price. `make f2f-test` fails unless
// it prints 0 diffs.
//   value 1: trials, value 2: pixels that differ, asm and C (must be 0); zones: 1 view asm,
//   2 split asm, 3 split C, 4 unit cut asm, 5 unit cut C (26 rows)
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <tigcclib.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef long s32;
#define RT_W 160
#define RT_PBYTES 30
#define RT_H 100
#define RD16(p, i) (((const u16 *)(p))[i])
#define WR32(p, i, v) (*(u32 *)((u8 *)(p) + 2 * (i)) = (v))
#define RD32(p, i) (*(const u32 *)((const u8 *)(p) + 2 * (i)))
#define WR16(p, i, v) (((u16 *)(p))[i] = (v))
#define SCENE_TEST
#include "scene_asm.inc"
#include "f2f_copy.inc"

#define STRIDE 40                       // Orbonne's scene rows (320 px), 140 of them
#define ROWS 140
static u16 seed = 4321;
static u16 rnd(void) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return seed; }
#define f2f_rows f2f_rows_c
#define f2f_copy f2f_copy_c
#include "f2f_copy.inc"
#undef f2f_rows
#undef f2f_copy
static u8 px(const u8 *p, s16 x, s16 y) { return p[y * RT_PBYTES + (x >> 3)] >> (7 - (x & 7)) & 1; }

void _main(void)
{
    u8 *sl = malloc(2 * STRIDE * ROWS + 8), *out = malloc(4 * RT_PBYTES * RT_H), *ref = malloc(4 * RT_PBYTES * RT_H);
    u32 trials = 0, diffs = 0, dasm = 0;
    u16 i, n, p;
    s16 x, y;
    BENCH_NAME(1, "view asm"); BENCH_NAME(2, "split asm"); BENCH_NAME(3, "split C"); BENCH_NAME(4, "cut asm"); BENCH_NAME(5, "cut C");
    if (!sl || !out || !ref) { BENCH_VALUE(0); BENCH_VALUE(99999); return; }
    for (i = 0; i < 2 * STRIDE * ROWS + 8; i++) sl[i] = (u8)rnd();
    for (n = 0; n < 24; n++) {
        s16 cam[4];
        u8 *ol = out, *od = out + RT_PBYTES * RT_H, *rl = ref, *rd = ref + RT_PBYTES * RT_H;
        cam[0] = rnd() % 160; cam[1] = rnd() % (ROWS - RT_H);
        cam[2] = rnd() % 160; cam[3] = rnd() % (ROWS - RT_H);
        if (!(n & 3)) cam[0] &= ~15, cam[2] &= ~15;   // settled: both on word columns
        {   // today's copy at the left camera: both planes
            const u8 *s = sl + cam[1] * STRIDE + ((cam[0] >> 4) << 1);
            BENCH_BEGIN(1);
            cv_rows(s, rl, RT_H, cam[0] & 15, STRIDE, RT_PBYTES);
            cv_rows(s + STRIDE * ROWS, rd, RT_H, cam[0] & 15, STRIDE, RT_PBYTES);
            BENCH_END(1);
        }
        BENCH_BEGIN(3);
        f2f_copy_c(sl, sl + STRIDE * ROWS, STRIDE, cam, rl, rd);
        BENCH_END(3);
        BENCH_BEGIN(2);
        f2f_copy(sl, sl + STRIDE * ROWS, STRIDE, cam, ol, od);
        BENCH_END(2);
        for (i = 0; i < 2 * RT_PBYTES * RT_H; i++) dasm += out[i] != ref[i];   // asm = C
        for (p = 0; p < 2; p++) {           // the reference: the right copy, then the left's
            u8 *r = ref + 2 * RT_PBYTES * RT_H, *o = p ? rd : rl;
            const u8 *s = sl + p * STRIDE * ROWS;
            cv_rows_c(s + cam[3] * STRIDE + ((cam[2] >> 4) << 1), r, RT_H, cam[2] & 15, STRIDE, RT_PBYTES);
            cv_rows_c(s + cam[1] * STRIDE + ((cam[0] >> 4) << 1), r + RT_PBYTES * RT_H, RT_H, cam[0] & 15, STRIDE, RT_PBYTES);
            for (y = 0; y < RT_H; y++) {
                s16 lx = 87 - 14 * y / 99;
                for (x = 0; x < RT_W; x++) {
                    u8 want = x < lx - 1 ? px(r + RT_PBYTES * RT_H, x, y) : x > lx + 1 ? px(r, x, y) : x == lx;
                    diffs += want != px(o, x, y);
                }
            }
        }
        trials++;
    }
    for (n = 0; n < 200; n++) {           // the units' cut: random sprites, sides, rows above
        u16 a[3][26], c[3][26], side = rnd() & 1, inv = side ? 0xFFFF : 0;
        s16 k = (s16)(rnd() % 40) - 12, acc = (s16)(rnd() % 99), hold = (s16)(rnd() % 30) - 10;
        if (hold < 0) hold = 0;
        for (i = 0; i < 3 * 26; i++) ((u16 *)a)[i] = ((u16 *)c)[i] = rnd();
        BENCH_BEGIN(4); f2f_clip(a[0], a[1], a[2], 26, k, acc, hold, inv); BENCH_END(4);
        BENCH_BEGIN(5); f2f_clip_c(c[0], c[1], c[2], 26, k, acc, hold, inv); BENCH_END(5);
        for (i = 0; i < 3 * 26; i++) dasm += ((u16 *)a)[i] != ((u16 *)c)[i];
        trials++;
    }
    BENCH_VALUE(trials); BENCH_VALUE(diffs + dasm); BENCH_VALUE(diffs); BENCH_VALUE(dasm);
}
