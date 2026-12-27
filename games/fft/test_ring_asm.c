// ring_scene.inc's 68000 rows against its C version, on the TI binary under ti-cycles:
// random markers (every shift, rows off the scene, words past its right edge, contour
// edges, aiming, over the scenery) on random scenes and depth spans; both planes compared
// after every call. `make ring-asm-test` builds it and fails unless it prints 0 diffs.
//   value 1: trials, value 2: bytes that differ (must be 0), zones 1/2: C / asm per call;
//   value 3: hidden-majority answers that differ (must be 0), zones 3/4: C / asm per Move dot
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <default.h>                    // (not tigcclib.h: its `off` would take DepthRow's field)
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef u32 PlaneWord;
#define RT_NULL ((void *)0)
#define RD16(p, i) (((const u16 *)(p))[i])
#define WR16(p, i, v) (((u16 *)(p))[i] = (v))
#define RD32(p, i) (*(const PlaneWord *)((const u8 *)(p) + 2 * (i)))

#define FFT_VIEW_SPLIT                  // the calculator's chapter build: the asm path
#define FFT_REACH_CONTOUR
#define RING_TEST                       // and the C one beside it
typedef struct {                        // fft.c's (ring_scene.inc checks the offsets)
    const PlaneWord *l, *d, *m; s16 x, y, rows; u8 depth;
    u8 edges, shape;
} Marker;
typedef struct { u16 off; u8 x0, w; } DepthRow;

static struct { u8 mode, over; } st;
static u8 ring_whole, ring_inv;         // fft.c: the Move's dots drawn whole behind the scenery, inverted
#define AIMING(m) ((m) == 1)
static const u8 hide_pat[2] = { 0xCC, 0x33 };
static u16 sc_bytes, sc_h, sc_plane, vplane;
#define SC_BYTES sc_bytes
#define SC_H sc_h
#define SC_PLANE sc_plane
#define DEPTH_STRIDE vplane
#define DEPTH_ROW(y, t_, x0_, w_) do { const DepthRow *r_ = (const DepthRow *)vbuf + (y); \
    t_ = vbuf + r_->off; x0_ = r_->x0; w_ = r_->w; } while (0)
static u8 *scene_l, *vbuf;
static const u8 *contour_gfx;
static const u16 contour_off[4] = { 0, 16 * 24, 2 * 16 * 24, 3 * 16 * 24 };

#include "ring_scene.inc"

#define MAXB 32
#define MAXH 48
#define ROWS 24
static u8 scene_a[2 * MAXB * MAXH], scene_b[2 * MAXB * MAXH];
static u8 depth[4 * MAXH + 4 * (MAXB * MAXH + 64)];
static u8 edges[4 * 16 * ROWS];
static PlaneWord mrows[ROWS], lrows[ROWS];

static u16 seed = 12345;
static u16 rnd(void)                    // xorshift: a 32-bit multiply per byte took 2G cycles
{
    seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8;
    return seed;
}
static u32 rnd32(void) { u32 h = rnd(); return h << 16 | rnd(); }
static void fill(u8 *p, u16 n) { while (n--) *p++ = (u8)rnd(); }

void _main(void)
{
    static const u8 sizes[2][2] = { { 32, 48 }, { 30, 40 } };
    u32 trials = 0, diffs = 0, hdiffs = 0;
    u8 hc, ha;
    u16 c, n, i;
    Marker mk;
    contour_gfx = edges;
    BENCH_NAME(1, "ring C"); BENCH_NAME(2, "ring asm"); BENCH_NAME(3, "dot hidden? C"); BENCH_NAME(4, "dot hidden? asm");
    for (c = 0; c < 2; c++) {
        sc_bytes = sizes[c][0]; sc_h = sizes[c][1]; sc_plane = sc_bytes * sc_h;
        vplane = sc_plane + 64;
        vbuf = depth;
        for (n = 0; n < 1500; n++) {
            u16 base = 4 * sc_h, y;
            if (n % 50 == 0) { fill(depth + base, 4 * vplane); fill(edges, sizeof edges); }
            for (y = 0; y < sc_h; y++) {                   // a span per row
                DepthRow *r = (DepthRow *)vbuf + y;
                r->x0 = (u8)(rnd() % sc_bytes);
                r->w = (u8)(rnd() % (sc_bytes - r->x0 + 1));
                if (rnd() % 8 == 0) r->w = 0;
                r->off = (u16)(base + y * sc_bytes);
            }
            fill(scene_a, 2 * sc_plane);
            for (i = 0; i < 2 * sc_plane; i++) scene_b[i] = scene_a[i];
            for (i = 0; i < ROWS; i++) {
                u16 k = rnd() % 8;
                mrows[i] = k == 0 ? 0 : k == 1 ? 0xFFFFFFFFUL : rnd32();
                lrows[i] = rnd32();
            }
            mk.l = lrows; mk.d = lrows; mk.m = mrows;
            mk.x = (s16)(rnd() % (sc_bytes * 8 + 48));
            mk.y = (s16)(rnd() % (sc_h + 10));   // never above the scene (ensure_scene)
            mk.rows = (s16)(rnd() % (ROWS + 1));
            mk.depth = (u8)rnd();
            mk.edges = rnd() % 3 ? 0 : (u8)(rnd() & 15);
            mk.shape = (u8)(rnd() & 3);
            st.mode = (u8)(rnd() & 1);
            st.over = rnd() % 5 == 0; ring_whole = rnd() % 5 == 0; ring_inv = rnd() % 4 == 0;
            scene_l = scene_a;
            BENCH_BEGIN(1); ring_scene_c(&mk); BENCH_END(1);
            scene_l = scene_b;
            BENCH_BEGIN(2); ring_into_scene(&mk); BENCH_END(2);
            for (i = 0; i < 2 * sc_plane; i++) diffs += scene_a[i] != scene_b[i];
            {   // the hidden-pixel majority: random markers, then a Move dot on the scene
                static const PlaneWord dm[4] = { 0x3C000000UL, 0xFF000000UL, 0xFF000000UL, 0x3C000000UL };
                Marker dk = mk;
                const PlaneWord *km = ring_tot_m; s16 kr = ring_tot_rows; u16 kt = ring_tot;
                ring_tot_m = RT_NULL;           // (its rows were rewritten in place)
                hdiffs += ring_most_hidden_c(&mk) != ring_most_hidden(&mk);
                ring_tot_m = km; ring_tot_rows = kr; ring_tot = kt;   // the dot's, as in the battle
                dk.m = dm; dk.rows = 4;
                dk.x = (s16)(rnd() % (sc_bytes * 8 - 16)); dk.y = (s16)(rnd() % (sc_h - 4));
                BENCH_BEGIN(3); hc = ring_most_hidden_c(&dk); BENCH_END(3);
                BENCH_BEGIN(4); ha = ring_most_hidden(&dk); BENCH_END(4);
                hdiffs += hc != ha;
            }
            trials++;
        }
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
    BENCH_VALUE(hdiffs);
}
