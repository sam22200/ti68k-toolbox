// The camera turning between two PLAYs on a battle map (a TURN step, scene.c): the battle's own low-poly
// rotation (../turn_map.inc), drawn live from the route's tiles, nothing stored but where it turns.
// The step: 1 the PLAY's beat of the first picture, 2 the tile it turns around, 3 the first picture's
// angle of 32 (+ 32: a second one, + 64: turning down), 4-7 that tile's x, y on each picture.
#include "../low_poly.h"
#include "../chapter.h"
#define SHADES 4
#define HU 6                            // fft.h's
#define FFT_SOURCE_CAMERA
#define FFT_TURN_LOWPOLY_NATIVE
#define FFT_REACH_CONTOUR               // (the tables of the archive tail)
#define FFT_ROT_IN_BG
#ifdef __m68k__
#define turn_pat CONTOUR_REF_turn_pat
#else
static const u16 turn_pat[SHADES][2][8] = {
#define ROW8(v) { v, v, v, v, v, v, v, v }
    { ROW8(0), ROW8(0) }, { ROW8(0xFFFF), ROW8(0) }, { ROW8(0), ROW8(0xFFFF) }, { ROW8(0xFFFF), ROW8(0xFFFF) } };
#undef ROW8
#endif
#define MAP_WMAX FFT_CORE_AXIS_MAX
#define MAP_HMAX FFT_CORE_AXIS_MAX
static struct { const Tile *tiles; const u8 *x, *z; u16 n; u8 w, h; } turn_tiles;
#define map_tiles turn_tiles.tiles
#define TILE_X turn_tiles.x
#define TILE_Z turn_tiles.z
#define MAP_W turn_tiles.w
#define MAP_H turn_tiles.h
#define MAP_N turn_tiles.n
// The scratch: the picture's depth planes, which a turn has none of (vbuf, past its two colour planes).
typedef struct {
    s16 span_l[RT_H + 8], span_r[RT_H + 8], gx[MAP_WMAX + 1][MAP_HMAX + 1], gy[MAP_WMAX + 1][MAP_HMAX + 1];
    u8 count[256], key[FFT_CORE_TILE_MAX], nbr[FFT_CORE_TILE_MAX][4], wall[FFT_CORE_TILE_MAX], order[FFT_CORE_TILE_MAX];
} TurnScratch;
#define TURN_PLANE (RT_W / 8 * RT_H)
#define ROTW ((TurnScratch *)(void *)(vbuf + 2 * TURN_PLANE))
typedef char TurnScratchFits[sizeof(TurnScratch) <= 4 * TURN_PLANE ? 1 : -1];
#define span_l ROTW->span_l
#define span_r ROTW->span_r
#define gx ROTW->gx
#define gy ROTW->gy
#define nbr ROTW->nbr
#define wall ROTW->wall
#define order ROTW->order
static Dst D;
// (the tiles in rows, one level: scene_stage.turn refuses another map)
static u16 node_at(s16 x, s16 z, u8 layer)
{
    (void)layer;
    return (u16)x < MAP_W && (u16)z < MAP_H ? (u16)((u8)z * MAP_W + (u8)x) : 65535U;
}
static void tile_order(void)            // fft.c's: a stable counting sort on the bytes
{
    u8 *cnt = ROTW->count, *key = ROTW->key;
    u16 i, total = 0;
    memset(cnt, 0, 256);
    for (i = 0; i < MAP_N; i++) cnt[key[i]]++;
    for (i = 0; i < 256; i++) { u16 n = cnt[i]; cnt[i] = (u8)total; total += n; }
    for (i = 0; i < MAP_N; i++) order[cnt[key[i]]++] = (u8)i;
}
#define key ROTW->key
#include "../poly_fill.inc"
#include "../turn_map.inc"
#undef key
#undef order
#undef wall
#undef nbr
#undef gy
#undef gx
#undef span_r
#undef span_l
#undef map_tiles
// Picture k of the turn, as the 160 x 100 picture of the scene, nothing in front of its people.
static u8 turn_draw(u8 k)
{
    const u8 *s = turn_step, *d, *t;
    u16 size, y;
    u8 *l = vbuf, *q = vbuf + TURN_PLANE;
    if (!(d = route_part((char)turn_view[3], 5, RT_NULL)) || !(t = route_part((char)turn_view[3], 6, &size))) return 0;
    turn_tiles.w = (u8)RD16(d, CD_MAP_W); turn_tiles.h = (u8)RD16(d, CD_MAP_H);
    MAP_N = (u16)(MAP_W * MAP_H);
    if (MAP_W > MAP_WMAX || MAP_H > MAP_HMAX || MAP_N > FFT_CORE_TILE_MAX || RD16(d, CD_TILES) + (u32)MAP_N * sizeof(Tile) > size) return 0;
    ZB(28);
    turn_tiles.tiles = (const Tile *)(t + RD16(d, CD_TILES));
    TILE_X = d + RD16(d, CD_NODE_XZ); TILE_Z = TILE_X + MAP_N;
    turn_map((s16)((s[3] + (k ? s[3] & 64 ? -4 : 4 : 0)) & 31), TILE_X[s[2]], TILE_Z[s[2]], s[4 + 2 * k], s[5 + 2 * k], 1);
    for (y = 0; y < RT_H; y++, l += RT_W / 8, q += RT_W / 8) {
        memcpy(l, (u8 *)rt_light + y * RT_PBYTES, RT_W / 8);
        memcpy(q, (u8 *)rt_dark + y * RT_PBYTES, RT_W / 8);
    }
    memset(vbuf + 2 * TURN_PLANE, 0, 4 * TURN_PLANE);
    ZE(28);
    return 1;
}
