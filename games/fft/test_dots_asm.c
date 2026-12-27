// dots_blit.inc's 68000 against its C version, on the TI binary under ti-cycles: random
// lists of Move dots (every shift, plain and inverted, across every screen edge, off screen)
// over random planes; both planes compared after every call. `make dots-asm-test` builds it
// and fails unless it prints 0 diffs.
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
#define RT_W 160
#define RT_H 100
#define RT_PBYTES 30
#define DOTS_TEST                       // the C beside the asm
#include "dots_blit.inc"
typedef unsigned long u32;
typedef u32 PlaneWord;
typedef struct { const PlaneWord *l, *m; s16 x, y, rows; } Marker;
static struct { s16 camx, camy; } st;
static u8 *rt_light, *rt_dark;
#include "tile_blit.inc"

#define PLANE (RT_PBYTES * RT_H + 16)    // (a dot at x 152 writes byte 20 of its row: in the row)
#define MAXN 24
static u8 la[PLANE], da[PLANE], lb[PLANE], db[PLANE];
static s16 list[2 * MAXN];

static u16 seed = 4321;
static u16 rnd(void)
{
    seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8;
    return seed;
}

void _main(void)
{
    unsigned long trials = 0, diffs = 0;
    u16 t, i;
    BENCH_NAME(1, "dots C"); BENCH_NAME(2, "dots asm"); BENCH_NAME(3, "tile C"); BENCH_NAME(4, "tile asm");
    for (t = 0; t < 500; t++) {
        u8 n = (u8)(rnd() % MAXN + 1);
        s16 ox = (s16)(rnd() % 400) - 100, oy = (s16)(rnd() % 300) - 100;
        for (i = 0; i < PLANE; i++) { la[i] = lb[i] = (u8)rnd(); da[i] = db[i] = (u8)rnd(); }
        for (i = 0; i < n; i++) {       // mostly on screen, some across or past an edge
            s16 x = (s16)(ox + (s16)(rnd() % 176) - 8), y = (s16)(oy + (s16)(rnd() % 112) - 6);
            list[2 * i] = (s16)((x & ~1) | (rnd() & 1));
            list[2 * i + 1] = y;
        }
        BENCH_BEGIN(1); dots_blit_c(list, n, ox, oy, la, da); BENCH_END(1);
        BENCH_BEGIN(2); dots_blit(list, n, ox, oy, lb, db); BENCH_END(2);
        {                               // a tile's marker over the same planes (8 bytes of margin above)
            static u32 l[24], m[24];
            Marker mk = { l, m, 0, 0, 0 };
            u8 inv = (u8)(rnd() & 1);
            for (i = 0; i < 24; i++) {
                l[i] = (u32)rnd() << 16 | rnd(); m[i] = ((u32)rnd() << 16 | rnd()) & 0xFFFFFF00UL;
            }
            st.camx = ox; st.camy = oy; mk.rows = (s16)(rnd() % 25);
            mk.x = (s16)(ox + (s16)(rnd() % 200) - 30); mk.y = (s16)(oy + (s16)(rnd() % 140) - 25);
            rt_light = la + 8; rt_dark = da + 8;
            BENCH_BEGIN(3); tile_blit_c(&mk, m, inv); BENCH_END(3);
            rt_light = lb + 8; rt_dark = db + 8;
            BENCH_BEGIN(4); tile_blit(&mk, m, inv); BENCH_END(4);
        }
        for (i = 0; i < PLANE; i++) diffs += (la[i] != lb[i]) + (da[i] != db[i]);
        trials++;
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
}
