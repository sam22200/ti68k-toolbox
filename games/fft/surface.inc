// THE BATTLE'S SURFACE EFFECTS: water and terrain (campaign/SURFACE_FX.md).
//
// The Studio's two menus (studio/effects.py: Eau, Météo) chose them per map; the chapter
// descriptor carries the choice (CD SURF_FX, tools/surface_fx.py), the DEBUG page can force
// any of them on any battle. They are drawn on the screen planes right after the scene's
// copy (screen_scene) and before the glints and the units, every frame, and charged to the
// frame's budget. Nothing is stored for them: the masks they draw through are rebuilt from
// the view's depth and the tile table (campaign/WATER_MASK_DEPTH.md):
//   water  each water tile's top diamond where the depth shows it, kept per tile for the
//          orientation (made a few tiles a frame), cut into the window's plane when the
//          camera moves;
//   zone   the ground of a zone (all, low, high) for the window, from a byte per (byte
//          column, diagonal) and the depth's two pairs, the water tops taken out, made a
//          band of rows a frame once the camera stops (frozen while it moves).
// A spell stops them (W->fx_sel): the picture holds the plain view for the wash.
//
// The kernels are x/fxbench/opt2.inc's, measured under ti-cycles (RESULTS.md), on the
// game's planes: a mask plane of 20-byte rows (RT_W / 8) against the screen's 30-byte ones.
#include "surface_ids.h"
#include "surface_data.h"

#define SURF_MAX 8                       // effects on one battle
#define SURF_PB (RT_W / 8)               // a mask plane's row
#define SURF_PLANE (SURF_PB * RT_H)
#define SURF_COLS 21                     // the zone's window byte columns (168 px: 160 + a shift)
#define SURF_PTS 64                      // particle anchors kept (water tiles', zone tiles')
#define SURF_TILE_K 16                   // a water tile's visible top made (k cycles)
#define SURF_CUT_K 30                    // the water plane cut for a new window
#define SURF_ZROWS 25                    // zone rows made in one go
#define SURF_ZONE_K 55                   // ...and what they cost

// The effects a build carries: MOD_SURF's image only the chapter map's (campaign/data/
// surface_set.h, tools/chapter_desc.py: two u32 masks over the catalogue numbers), so its RAM
// grows with what the Studio chose; every other build the whole catalogue.
#if defined(FFT_MODULE)
#include "campaign/data/surface_set.h"
#else
#define SURF_SET0 0xFFFFFFFFUL
#define SURF_SET1 0xFFFFFFFFUL
#endif
#define SURF_USE(id) ((id) < 32 ? (SURF_SET0 >> (id)) & 1 : (SURF_SET1 >> ((id) - 32)) & 1)

// what each effect reads
#define SN_WET 1                         // the water plane
#define SN_EDGE 2                        // the water's shore
#define SN_NEAR 4                        // within 8 px of the water (frozen while the camera moves)
#define SN_ZONE 8                        // its zone's plane
#define SN_WPTS 16                       // anchors on the water
#define SN_ZPTS 32                       // anchors on its zone

typedef struct {                         // a water tile's top, where the view shows it
    s16 x, y;                            // scene: its marker's left x, top y
    u8 rows, full;                       // full: the whole diamond shows (an anchor)
    u32 m[12];                           // row bits, bit 31 = pixel x
} SurfTile;

typedef struct {
    u8 n, fx[SURF_MAX], zone[SURF_MAX];  // effects: catalogue number, zone 0 all 1 low 2 high 3 tiles
    const u8 *cells[SURF_MAX];           // zone 3: count, pad, u16 cells (descriptor, in place)
    const u8 *zbits[3];                  // the low / high tile sets (descriptor), [0] unused (all)
    u8 need, zneed, zpneed;              // SN_ bits; zones (bit z) whose plane / anchors are wanted
    u8 rot, zrot;                        // orientation of the water tiles, of the zones (0xFF: none)
    u8 lo, hi;                           // forced zones: the dry tiles' height thirds
    u8 wet_ok, near_ok, zone_ok;         // planes cut for (camx, camy) / (zx, zy)
    u8 zone_i, zrow;                     // zone being made, its next row
    u8 wy0, wy1;                         // the water plane's rows holding bits
    u16 nwt, cap, wi;                    // water tiles kept, room, next node to look at
    u16 t;                               // the effects' clock (frames drawn)
    s16 camx, camy, zx, zy, lx, ly;      // planes' windows; last frame's camera
    u8 npts, nzpts[3];
    s16 pts[SURF_PTS][2];                // water anchors: the tiles' top centres (scene x, y)
    s16 zpts[3][SURF_PTS][2];            // zone anchors, spread over the zone
    SurfTile *wt;
    u8 *wet, *edge, *near, *zp[3];       // planes, SURF_PLANE each (0: not wanted)
    u8 *ztab;                            // the zone's (column, diagonal) bytes while it is made
    u8 *zbuf;                            // a row of the window's zone bytes
    u16 bytes;                           // the block's size
} Surf;

static Surf *surf;
#define surf_force st.dbg_surf            // DEBUG: catalogue number + 1 forced on the battle
#define surf_force_zone st.dbg_zone      // ...and its zone (0 all, 1 low, 2 high)
static const Work *surf_w;               // the battle the block was made for
static u16 surf_key;                     // ...and the forcing it was made with

static const u8 surf_costs[SURF_COUNT] = SURF_COSTS;

// ---------------------------------------------------------------- what each effect needs
static u8 surf_needs(u8 fx)
{
    switch (fx) {
    case SURF_2: case SURF_4: case SURF_8: case SURF_30: return 0;          // baked in the view
    case SURF_7: case SURF_31: return SN_WET | SN_EDGE;
    case SURF_34: case SURF_35: return SN_WET | SN_NEAR;
    case SURF_12: case SURF_15: case SURF_15B: case SURF_17: case SURF_18: case SURF_19:
    case SURF_19B: case SURF_9: case SURF_9B: case SURF_9C: case SURF_23: case SURF_24D:
    case SURF_24E: case SURF_25: case SURF_25B: case SURF_27: case SURF_27B: case SURF_28C:
    case SURF_28D: case SURF_33: case SURF_36: case SURF_37: case SURF_10F:
        return SN_WET | SN_WPTS;
    case SURF_38: case SURF_39: case SURF_40: case SURF_42: case SURF_43: case SURF_45: case SURF_46:
        return SN_ZONE | SN_ZPTS;
    case SURF_47: case SURF_47B: case SURF_47C: case SURF_49: return SN_ZPTS;
    case SURF_44: case SURF_48: case SURF_52B: return 0;
    }
    return SN_WET;                       // the other water effects: the plane alone
}

// ---------------------------------------------------------------- the block
static void surf_free(void)
{
    if (surf) free(surf);
    surf = RT_NULL; surf_w = RT_NULL;
}

// The DEBUG page's chimneys: the three highest dry tiles on screen (count, pad, u16 cells).
static u8 surf_cells[8];
static const u8 *surf_chimneys(void)
{
    u16 i, c;
    u8 k, n = 0;
    for (k = 0; k < 3; k++) {
        u16 best = 0xFFFF;
        for (i = 0; i < MAP_N; i++) {
            u8 j, dup = 0;
            s16 u, v, x, y;
            if (map_tiles[i].water) continue;
            view_of(st.rot, TILE_X[i], TILE_Z[i], &u, &v);
            x = (s16)(scene_x(st.rot, u, v) - st.camx);
            y = (s16)(scene_y(u, v) - map_tiles[i].stand * (HU / 2) - st.camy);
            if (x < 16 || x >= RT_W - 16 || y < 24 || y >= RT_H) continue;   // where the player looks
            c = (u16)(TILE_Z[i] * MAP_W + TILE_X[i]);
            for (j = 0; j < n; j++) dup |= RD16(surf_cells, 1 + j) == c;
            if (!dup && (best == 0xFFFF || map_tiles[i].stand > map_tiles[best].stand)) best = i;
        }
        if (best == 0xFFFF) break;
        c = (u16)(TILE_Z[best] * MAP_W + TILE_X[best]);
        surf_cells[2 + 2 * n] = (u8)(c >> 8); surf_cells[3 + 2 * n] = (u8)c; n++;
    }
    surf_cells[0] = n;
    return surf_cells;
}

// The battle's effects: the descriptor's block, or the DEBUG page's; the block allocated
// only when there is one (planes for what they read). 0: none, or no RAM (they stay off).
static void surf_heights(void);
static u8 surf_begin(void)
{
    const u8 *b = RT_NULL;
    u8 n, i, need = 0, z, nplanes = 0;
    u16 nw = 0, bytes;
    Surf s;
    surf_free();
    surf_w = W; surf_key = (u16)(surf_force | surf_force_zone << 8);
    memset(&s, 0, sizeof s);
    if (surf_force) {
        if (!SURF_USE(surf_force - 1)) return 0;   // not in this build (MOD_SURF: the map's own)
        s.n = 1; s.fx[0] = (u8)(surf_force - 1); s.zone[0] = surf_force_zone;
        if (s.fx[0] == SURF_52B) { s.zone[0] = 3; s.cells[0] = surf_chimneys(); }
    } else {
        if (!CD(SURF_FX)) return 0;
        b = cdesc + CD(SURF_FX);
        n = b[0] > SURF_MAX ? SURF_MAX : b[0];
        if (RD16(b, 1)) s.zbits[1] = b + RD16(b, 1);
        if (RD16(b, 2)) s.zbits[2] = b + RD16(b, 2);
        for (i = 0; i < n; i++) {
            const u8 *e = b + 6 + 4 * i;
            if (e[0] >= SURF_COUNT || !SURF_USE(e[0])) continue;
            s.fx[s.n] = e[0]; s.zone[s.n] = e[1];
            if (e[1] == 3 && RD16(e, 1)) s.cells[s.n] = b + RD16(e, 1);
            s.n++;
        }
    }
    for (i = 0; i < s.n; i++) {
        u8 k = surf_needs(s.fx[i]);
        if (s.zone[i] == 3) z = 3;
        else z = s.zone[i] && (s.zbits[s.zone[i]] || surf_force) ? s.zone[i] : 0;
        s.zone[i] = z;
        if (z < 3 && (k & SN_ZONE)) s.zneed |= (u8)(1 << z);
        if (z < 3 && (k & SN_ZPTS)) s.zpneed |= (u8)(1 << z);
        need |= k;
    }
    if (!s.n) return 0;
    for (i = 0; i < MAP_N; i++) nw += map_tiles[i].water != 0;
    if (s.zneed && nw) need |= SN_WET;   // the zones lose the water tops
    if (!nw) need &= (u8)~(SN_WET | SN_EDGE | SN_NEAR | SN_WPTS);
    for (z = 0; z < 3; z++) nplanes += (s.zneed >> z) & 1;
    nplanes += (need & SN_WET) != 0;
    nplanes += (need & SN_EDGE) != 0;
    nplanes += (need & SN_NEAR) != 0;
    if (!(need & SN_WET)) nw = 0;
    bytes = (u16)(sizeof(Surf) + (u16)nw * sizeof(SurfTile) + (u16)nplanes * SURF_PLANE
                  + (s.zneed ? SURF_COLS * (u16)(MAP_W + MAP_H) + SURF_COLS + 1 : 0));
    surf = (Surf *)malloc(bytes);
    if (!surf) return 0;
    {
        u8 *p = (u8 *)(surf + 1);
        memcpy(surf, &s, sizeof s);     // (not `*surf = s`: an image cannot name memcpy)
        surf->need = need; surf->bytes = bytes;
        surf->rot = surf->zrot = 0xFF; surf->cap = nw;
        surf->wt = (SurfTile *)p; p += (u16)nw * sizeof(SurfTile);
        if (need & SN_WET) { surf->wet = p; p += SURF_PLANE; }
        if (need & SN_EDGE) { surf->edge = p; p += SURF_PLANE; }
        if (need & SN_NEAR) { surf->near = p; p += SURF_PLANE; }
        for (z = 0; z < 3; z++) if ((s.zneed >> z) & 1) { surf->zp[z] = p; p += SURF_PLANE; }
        if (s.zneed) { surf->ztab = p; p += SURF_COLS * (u16)(MAP_W + MAP_H); surf->zbuf = p; }
        surf->camx = surf->zx = surf->lx = 0x7FFF;
    }
    surf_heights();
    return 1;
}

// The forced zones' thresholds: the thirds of the dry tiles' heights (as effects.heights).
static void surf_heights(void)
{
    u16 i, n = 0, k = 0;
    u8 h, lo = 0xFF, hi = 0xFF;
    for (i = 0; i < MAP_N; i++) n += !map_tiles[i].water;
    for (h = 0; h < 255 && hi == 0xFF; h++) {   // the first heights a third, two thirds reach
        for (i = 0; i < MAP_N; i++) k += !map_tiles[i].water && map_tiles[i].stand == h;
        if (lo == 0xFF && k * 3 >= n) lo = h;
        if (k * 3 >= 2 * n) hi = h;
    }
    surf->lo = lo; surf->hi = hi;
}

// ---------------------------------------------------------------- the water tiles
// Node i's flat top diamond (24 x 12 at its surface, a water depth above the standing height) where
// the view shows it (nothing nearer in front: the cursor's cover test), and whether all of it
// shows. (The reach rings' marker is an outline in the chapters: the diamond is filled here.)
// (the source's own top face: 2, 6 .. 22 pixels wide, measured on Gariland's open water tiles)
static const u32 SURF_DIAMOND[12] = { 0x00180000UL, 0x007E0000UL, 0x01FF8000UL, 0x07FFE000UL,
    0x1FFFF800UL, 0x7FFFFE00UL, 0x7FFFFE00UL, 0x1FFFF800UL, 0x07FFE000UL, 0x01FF8000UL,
    0x007E0000UL, 0x00180000UL };
static void surf_tile(u8 rot, u16 i, SurfTile *w)
{
    s16 u, v, r, b0, sh;
    u8 full = 1, depth;
    view_of(rot, TILE_X[i], TILE_Z[i], &u, &v);
    w->x = (s16)(scene_x(rot, u, v) - HW);       // the surface: `stand` is the wading floor,
    w->y = (s16)(scene_y(u, v) - map_tiles[i].stand * (HU / 2) - map_tiles[i].water * HU);  // (lower())
    w->rows = 12; depth = (u8)(u + v);
    b0 = (s16)(w->x >> 3); sh = (s16)(w->x & 7);
    for (r = 0; r < 12; r++) {
        u32 m = SURF_DIAMOND[r], cv = cover_bytes((s16)(w->y + r), b0, depth, 4, RT_NULL) << sh;
        w->m[r] = m & ~cv;
        if (m & cv) full = 0;
    }
    w->full = full;
}

// Up to `budget` tiles of the orientation's water made; 1 once they all are.
static u8 surf_tiles(u8 rot, s16 budget)
{
    Surf *s = surf;
    if (s->rot != rot) { s->rot = rot; s->wi = 0; s->nwt = 0; s->npts = 0; s->wet_ok = s->near_ok = 0; }
    while (s->wi < MAP_N) {
        u16 i = s->wi;
        if (map_tiles[i].water && s->nwt < s->cap) {
            if (budget <= 0) return 0;
            surf_tile(rot, i, &s->wt[s->nwt]);
            if (s->npts < SURF_PTS) {
                s->pts[s->npts][0] = (s16)(s->wt[s->nwt].x + HW);
                s->pts[s->npts][1] = (s16)(s->wt[s->nwt].y + 6);
                s->npts++;
            }
            s->nwt++; budget -= SURF_TILE_K; W->left -= SURF_TILE_K;
        }
        s->wi++;
    }
    return 1;
}

// The rows a plane holds bits on, for the kernels to skip the rest.
static void surf_rows(const u8 *p, u8 *y0, u8 *y1)
{
    u8 y, a = RT_H, z = 0;
    for (y = 0; y < RT_H; y++, p += SURF_PB) {
        const PlaneWord *q = (const PlaneWord *)p;
        if (q[0] | q[1] | q[2] | q[3] | q[4]) { if (a == RT_H) a = y; z = (u8)(y + 1); }
    }
    *y0 = a; *y1 = z;
}

// The water plane for the window at (cx, cy): every kept tile's rows ORed in at their
// screen place (~1.2k a tile), then its shore when an effect reads it.
static void surf_cut(s16 cx, s16 cy)
{
    Surf *s = surf;
    u8 *p = s->wet;
    u16 i;
    memset(p, 0, SURF_PLANE);
    for (i = 0; i < s->nwt; i++) {
        const SurfTile *w = &s->wt[i];
        s16 x = (s16)(w->x - cx), y = (s16)(w->y - cy), r, j0 = (s16)(x >> 3), sh = (s16)(x & 7);
        if (x <= -32 || x >= RT_W || y <= -12 || y >= RT_H) continue;
        for (r = 0; r < w->rows; r++, y++) {
            u32 m = w->m[r];
            u8 *q, b[5];
            s16 j;
            if ((u16)y >= RT_H || !m) continue;
            b[0] = (u8)(m >> (24 + sh)); b[1] = (u8)(m >> (16 + sh)); b[2] = (u8)(m >> (8 + sh));
            b[3] = (u8)(m >> sh); b[4] = (u8)(sh ? m << (8 - sh) : 0);
            q = p + (u16)y * SURF_PB;
            for (j = 0; j < 5; j++)
                if ((u16)(j0 + j) < SURF_PB) q[j0 + j] |= b[j];
        }
    }
    surf_rows(p, &s->wy0, &s->wy1);
    if (s->edge) {                       // the shore: water with a 4-neighbour that is not
        u8 *e = s->edge, y;
        memset(e, 0, SURF_PLANE);
        for (y = s->wy0; y < s->wy1; y++) {
            const u8 *c = p + (u16)y * SURF_PB;
            u8 *o = e + (u16)y * SURF_PB, j;
            for (j = 0; j < SURF_PB; j++) {
                u8 v = c[j], in;
                if (!v) continue;
                in = (u8)(v & (u8)(v << 1 | (j + 1 < SURF_PB ? c[j + 1] >> 7 : 0))
                           & (u8)(v >> 1 | (j ? c[j - 1] << 7 : 0)));
                if (y) in &= c[j - SURF_PB];
                if (y + 1 < RT_H) in &= c[j + SURF_PB];
                o[j] = (u8)(v & ~in);
            }
        }
    }
    s->camx = cx; s->camy = cy; s->wet_ok = 1; s->near_ok = 0;
}

// Within 8 px of the water (mist and mirage over the water and its banks): the plane spread
// 8 px sideways then 8 rows up and down. Made once the camera stops.
static void surf_near(void)
{
    Surf *s = surf;
    u8 *n = s->near, y, j, k;
    const u8 *w = s->wet;
    memset(n, 0, SURF_PLANE);
    for (y = 0; y < RT_H; y++) {          // sideways: a byte and its neighbours, 8 px
        const u8 *c = w + (u16)y * SURF_PB;
        u8 *o = n + (u16)y * SURF_PB;
        for (j = 0; j < SURF_PB; j++) o[j] = (u8)(c[j] | (j ? c[j - 1] : 0) | (j + 1 < SURF_PB ? c[j + 1] : 0));
    }
    for (k = 0; k < 3; k++) {            // up and down: 1, 2 then 4 rows (8 in all)
        u8 d = (u8)(1 << k);
        for (y = 0; y + d < RT_H; y++) {
            u8 *a = n + (u16)y * SURF_PB, *b = a + (u16)d * SURF_PB;
            for (j = 0; j < SURF_PB; j++) { u8 v = (u8)(a[j] | b[j]); a[j] = v; b[j] |= v; }
        }
    }
    s->near_ok = 1;
}

// ---------------------------------------------------------------- the zones
// Is cell (x, z) in zone z (0: all the ground)?
static u8 surf_in_zone(u8 zone, s16 x, s16 z)
{
    u16 c;
    if (!zone) return 1;
    if (!surf->zbits[zone]) {            // forced from the DEBUG page: the tile heights' thirds
        const Tile *t = tile_at(x, z);
        return t && !t->water && (zone == 1 ? t->stand <= surf->lo : t->stand >= surf->hi);
    }
    c = (u16)(z * MAP_W + x);
    return (u8)((surf->zbits[zone][c >> 3] >> (7 - (c & 7))) & 1);
}

// Which tile of diagonal d holds scene pixel x: its view (u, v), 0 when none.
static u8 surf_tile_at(u8 rot, s16 d, s16 x, s16 *u)
{
    s16 x0 = scene_x(rot, 0, d), a = (s16)(scene_x(rot, 1, (s16)(d - 1)) - x0), q;
    if (a > 0) q = (s16)(x - x0 + HW);   // the tiles of a diagonal 2 HW apart, centred on x0 + a u
    else q = (s16)(x0 - x + HW - 1);
    if (q < 0) return 0;
    *u = (s16)(q / (2 * HW));
    return *u < (rot & 1 ? MAP_H : MAP_W) && d - *u >= 0 && d - *u < (rot & 1 ? MAP_W : MAP_H);   // (view_w, view_h)
}

static u8 surf_zone_bit(u8 rot, u8 zone, s16 d, s16 x)
{
    s16 u, tx, tz;
    if (!surf_tile_at(rot, d, x, &u)) return 0;
    world_of(rot, u, (s16)(d - u), &tx, &tz);
    return surf_in_zone(zone, tx, tz);
}

// The window's table: per byte column c (scene byte b0 + c) and diagonal d, the byte whose
// pixels are the zone's when that diagonal's tile there is (two tiles at most in a byte).
static void surf_ztab(u8 rot, u8 zone, s16 b0)
{
    u8 *t = surf->ztab, nd = (u8)(MAP_W + MAP_H), c;
    s16 d;
    for (c = 0; c < SURF_COLS; c++, t += nd)
        for (d = 0; d < nd; d++) {
            s16 x = (s16)((b0 + c) << 3), k;
            u8 a = surf_zone_bit(rot, zone, d, x), z = surf_zone_bit(rot, zone, d, (s16)(x + 7)), v = 0;
            if (a == z) v = a ? 0xFF : 0;
            else for (k = 0; k < 8; k++) v = (u8)(v << 1 | surf_zone_bit(rot, zone, d, (s16)(x + k)));
            t[d] = v;
        }
}

// Rows [r, r + n) of zone plane z for the window at (cx, cy): the depth's two pairs through
// the table, shifted to the screen, the water tops taken out.
static void surf_zfill(u8 z, s16 cx, s16 cy, u8 r, u8 n)
{
    Surf *s = surf;
    u8 nd = (u8)(MAP_W + MAP_H), sh = (u8)(cx & 7);
    s16 b0 = cx >> 3;
    for (; n; n--, r++) {
        u8 *o = s->zp[z] + (u16)r * SURF_PB, *zb = s->zbuf, c;
        s16 y = (s16)(cy + r);
        const u8 *t;
        u16 x0 = 0, w = 0, st_ = DEPTH_STRIDE;
        memset(zb, 0, SURF_COLS + 1);
        if ((u16)y < SC_H) {
            DEPTH_ROW(y, t, x0, w);
            for (c = 0; c < SURF_COLS; c++) {
                u16 b = (u16)(b0 + c);
                const u8 *e, *tab = s->ztab + (u16)c * nd;
                u8 v = 0;
                if ((u16)(b - x0) >= w) continue;
                e = t + b;
                if (e[st_] && e[0] < nd) v = (u8)(tab[e[0]] & e[st_]);
                if (e[3 * st_] && e[2 * st_] < nd) v |= (u8)(tab[e[2 * st_]] & e[3 * st_]);
                zb[c] = v;
            }
        }
        for (c = 0; c < SURF_PB; c++) o[c] = (u8)(zb[c] << sh | (sh ? zb[c + 1] >> (8 - sh) : 0));
        if (s->wet) { const u8 *w2 = s->wet + (u16)r * SURF_PB; for (c = 0; c < SURF_PB; c++) o[c] &= (u8)~w2[c]; }
    }
}

// Zone anchors: up to SURF_PTS tile tops of the zone, spread over the map (orientation rot).
static void surf_zpts(u8 rot, u8 z)
{
    Surf *s = surf;
    u16 i, n = 0, step;
    for (i = 0; i < MAP_N; i++) n += !map_tiles[i].water && surf_in_zone(z, TILE_X[i], TILE_Z[i]);
    s->nzpts[z] = 0;
    if (!n) return;
    step = (u16)((n + SURF_PTS - 1) / SURF_PTS);
    for (i = 0, n = 0; i < MAP_N && s->nzpts[z] < SURF_PTS; i++) {
        s16 u, v;
        if (map_tiles[i].water || !surf_in_zone(z, TILE_X[i], TILE_Z[i])) continue;
        if (n++ % step) continue;
        view_of(rot, TILE_X[i], TILE_Z[i], &u, &v);
        s->zpts[z][s->nzpts[z]][0] = scene_x(rot, u, v);
        s->zpts[z][s->nzpts[z]][1] = (s16)(scene_y(u, v) - map_tiles[i].stand * (HU / 2) + 6);
        s->nzpts[z]++;
    }
}

#include "surface_fx.inc"                 // the kernels and the effects

// ---------------------------------------------------------------- a frame
// After the scene's copy: the masks brought up to date within the budget, then the effects.
// `still`: the camera stands (the zones and the near-water plane are made only then).
static void surf_frame(void)
{
    Surf *s;
    u8 i, rot = st.rot, still;
    if (surf_w != W || !W || surf_key != (u16)(surf_force | surf_force_zone << 8)) { if (!surf_begin()) return; }
    s = surf;
    if (!s) return;
#ifdef FFT_COMBAT_FX
    if (W->fx_sel) return;               // a spell: the plain view holds for the wash
#endif
    still = st.camx == s->lx && st.camy == s->ly;
    s->lx = st.camx; s->ly = st.camy;
    if (s->wet) {
        if (s->rot != rot || s->wi < MAP_N) {
            if (vbuf_rot != rot || !surf_tiles(rot, W->left > SURF_TILE_K ? W->left : SURF_TILE_K)) return;
            s->wet_ok = 0;
        }
        if (!s->wet_ok || s->camx != st.camx || s->camy != st.camy) {
            surf_cut(st.camx, st.camy); W->left -= SURF_CUT_K;
            s->zx = 0x7FFF;              // the zones take the water tops out of the new window
        }
        if (s->near && !s->near_ok && still) { surf_near(); W->left -= SURF_CUT_K; }
    }
    if (s->zrot != rot) {
        s->zrot = rot; s->zx = 0x7FFF;
        for (i = 0; i < 3; i++) if ((s->zpneed >> i) & 1) surf_zpts(rot, i);
    }
    if (s->zneed) {
        if (s->zx != st.camx || s->zy != st.camy) {
            s->zone_ok = 0; s->zone_i = 0; s->zrow = 0; s->zx = st.camx; s->zy = st.camy;
        } else if (!s->zone_ok && still && vbuf_rot == rot) {
            s16 budget = W->left > SURF_ZONE_K ? W->left : SURF_ZONE_K;
            while (!s->zone_ok && budget > 0) {
                while (s->zone_i < 3 && !((s->zneed >> s->zone_i) & 1)) s->zone_i++;
                if (s->zone_i >= 3) { s->zone_ok = 1; break; }
                if (!s->zrow) { surf_ztab(rot, s->zone_i, st.camx >> 3); budget -= 40; W->left -= 40; }
                surf_zfill(s->zone_i, st.camx, st.camy, s->zrow,
                           (u8)(RT_H - s->zrow < SURF_ZROWS ? RT_H - s->zrow : SURF_ZROWS));
                budget -= SURF_ZONE_K; W->left -= SURF_ZONE_K;
                s->zrow = (u8)(s->zrow + SURF_ZROWS);
                if (s->zrow >= RT_H) { s->zrow = 0; s->zone_i++; }
            }
        }
    }
    for (i = 0; i < s->n; i++) {
        u8 fx = s->fx[i], k = surf_needs(fx), z = s->zone[i];
        if ((k & SN_WET) && !(s->wet && s->wet_ok)) continue;
        if ((k & SN_WPTS) && !s->npts) continue;
        if ((k & SN_NEAR) && !(s->near_ok && still)) continue;
        if ((k & SN_ZONE) && !(s->zone_ok && still && s->zp[z])) continue;
        surf_draw(fx, z, i);
        W->left -= surf_costs[fx];
    }
    s->t++;
}
#define SURF_RESET() (surf = RT_NULL, surf_w = RT_NULL)

#if !MOD_CORE
// MOD_SURF's door (surface_door.inc): op 1 this frame's layer, 2 the block given back; it
// answers whether a block stands, so the resident gives the image back when none could be made.
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
    if (op == 1) surf_frame(); else surf_free();
    return surf != RT_NULL;
}
#endif
