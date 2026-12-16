// surface_sparks.inc: the 68000 walk and the C reference draw the same planes. Random anchors,
// tiles, masks, cameras and walks (every 2 and 5, h near its wrap, tile cuts, mask cuts, no
// mask, off-screen anchors, crosses) set up as fx_sparkle does; the planes' checksum, printed
// on the PC and given by ti-cycles for the TI: they must be equal.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#include "../../../tools/m68kbench/bench.h"
#else
#include <stdio.h>
#endif
typedef signed char s8; typedef unsigned char u8; typedef short s16; typedef unsigned short u16;
#ifdef __m68k__
typedef unsigned long u32;
#else
typedef unsigned int u32;
#endif
#define RT_W 160
#define RT_H 100
#define RT_PBYTES 30
#define RT_NULL ((void *)0)
#define SURF_PB (RT_W / 8)
#define SURF_SC_ROW(y) ((u16)(y) * RT_PBYTES)
typedef struct { s16 x, y; u32 m[12]; u8 rows; u8 nn, nb[8]; } SurfTile;   // (surface.inc)
static u8 light[RT_PBYTES * RT_H], dark[RT_PBYTES * RT_H], mask[SURF_PB * RT_H];
#define rt_light light
#define rt_dark dark
#include "../surface_sparks.inc"

static u16 seed = 12345;
static u16 rnd(u16 n) { seed = (u16)(seed * 25173U + 13849U); return (u16)((u16)(seed >> 4) % n); }

#define NA 64
static s16 pts[NA][2];
static SurfTile tiles[NA];
// fx_sparkle's set-up (surface_fx.inc), the walk from anchor 0 of n
static void sparkle(u16 n, u16 h, u8 every, u8 star, u8 tc, s16 cx, s16 cy, const u8 *mk)
{
    u16 d = (u16)(7 * every), k = 0;
    SurfSpkFr fr;
    while (h % every) { h = (u16)(h + 7); k++; }
    fr.end = &pts[n]; fr.pstep = (u16)(every * 4); fr.d = d;
    fr.tstep1 = tc ? (u16)sizeof (SurfTile) : 0; fr.tstep = (u16)(every * fr.tstep1);
    fr.dm9 = (u16)(d % 9); fr.dq = (u16)(d >> 3); fr.dr = (u16)(d & 7);
    fr.star = star; fr.every = every; fr.pad = 0;
    surf_sparkle_walk((const s16 (*)[2])&pts[k], tc ? &tiles[k] : RT_NULL, &fr, h, (u16)(h % 9),
                      (u16)((h >> 3) % 5), (u16)(h & 7), cx, cy, mk);
}

#ifdef __m68k__
void _main(void)
#else
int main(void)
#endif
{
    u32 h = 2166136261UL, anchors = 0;
    u16 i, k, round;
    for (i = 0; i < sizeof mask; i++) mask[i] = (u8)rnd(256);
    for (k = 0; k < NA; k++)
        for (i = 0; i < 12; i++) tiles[k].m[i] = (u32)rnd(65535) << 16 | rnd(65535) | (u32)rnd(2) << 15, tiles[k].rows = 12;
    for (round = 0; round < 300; round++) {
        u16 n = (u16)(1 + rnd(NA)), mode = rnd(3), hh = rnd(4) ? rnd(65535) : (u16)(65535 - rnd(400));
        u8 every = rnd(2) ? 2 : 5;
        s16 cx = (s16)(rnd(200) - 40), cy = (s16)(rnd(150) - 30);
        for (i = 0; i < sizeof light; i++) light[i] = (u8)(i * 37 + round * 11), dark[i] = (u8)(i * 91 + round * 5);
        for (k = 0; k < n; k++) {        // anchors around the screen; a tile's corner near its anchor
            pts[k][0] = (s16)(cx + rnd(184) - 12); pts[k][1] = (s16)(cy + rnd(124) - 12);
            tiles[k].x = (s16)(pts[k][0] - 16 + rnd(9) - 4); tiles[k].y = (s16)(pts[k][1] - 6 + rnd(7) - 3);
        }
        anchors += n;
#ifdef __m68k__
        BENCH_BEGIN(1);
#endif
        sparkle(n, hh, every, (u8)rnd(2), mode == 0, cx, cy, mode == 2 ? RT_NULL : mask);
#ifdef __m68k__
        BENCH_END(1);
#endif
        for (i = 0; i < sizeof light; i++) { h = (h ^ light[i]) * 16777619UL; h = (h ^ dark[i]) * 16777619UL; }
    }
#ifdef __m68k__
    BENCH_VALUE(anchors); BENCH_VALUE(h);
#else
    printf("sparks: %lu anchors, checksum %08lX\n", (unsigned long)anchors, (unsigned long)h);
    return 0;
#endif
}
