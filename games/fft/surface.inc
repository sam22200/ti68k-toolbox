// THE BATTLE'S SURFACE EFFECTS: water and terrain (campaign/SURFACE_FX.md).
//
// The Studio's two menus (studio/effects.py: Eau, Météo) chose them per map; the chapter
// descriptor carries the choice (CD SURF_FX, tools/surface_fx.py), the DEBUG page can force
// any of them on any battle. They are drawn on the screen planes right after the scene's
// copy (screen_scene) and before the glints and the units, every frame, and charged to the
// frame's budget. Nothing is stored for them: the masks they draw through are rebuilt from
// the view's depth and the tile table (history/campaign/WATER_MASK_DEPTH.md):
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
#ifdef SURF_PROF                         // a measurement build only: zones 40-47 under ti-cycles
#include "../../tools/m68kbench/bench.h"
#define SZB(n) BENCH_BEGIN(n)
#define SZE(n) BENCH_END(n)
#else
#define SZB(n)
#define SZE(n)
#endif

#define SURF_MAX 8                       // effects on one battle
#define SURF_WANT (SURF_MAX + 7)         // parts a battle installs at most: an effect's each, six masks
#define SURF_CTN 6                       // tiles a particle is cut by while the camera moves (surface_fx.inc)
#ifdef SURF_DOOR_WANT                    // (the door writes surf_box: surface_door.inc)
typedef char surf_door_want[SURF_DOOR_WANT == SURF_WANT ? 1 : -1];
#endif
#define SURF_PB (RT_W / 8)               // a mask plane's row
#define SURF_PLANE (SURF_PB * RT_H)
#define SURF_COLS 21                     // the zone's window byte columns (168 px: 160 + a shift)
#define SURF_PTS 64                      // particle anchors kept (water tiles', zone tiles')
// What the mask work costs, in k cycles, measured under ti-cycles on Gariland (38 water tiles in
// view, check_capacity_render.py --surf N, 2026-12-12); W->left is charged these.
#define SURF_BEGIN_K 56                  // the block made (the height thirds)
#define SURF_TILE_K 17                   // a water tile's visible top made (its cover test)
#define SURF_CUT_K 75                    // the water plane cut for a new window
#define SURF_SLIDE_K 95                  // ...slid by a pan's step instead (surf_slide): Gariland's
                                         // diagonal glide, ti3ds-pc 2026-12-16 (check_fx_costs.py:
                                         // the rows and the two new strips' tiles; the rows ~46k);
                                         // a cut when cheaper (Surf.nvis): ~25k less there;
                                         // none when no draw reads it panning (SN_PWET)
#define SURF_EDGE_K 96                   // ...and its shore
#define SURF_ZPTS_K 150                  // the zones' anchors for a new orientation (Gariland 149k)
#ifndef SURF_DRAW_HOOK
#define SURF_DRAW_HOOK(i) ((void)0)        // a check counts each slot's draws (check_fx_pan.c)
#endif
#define SURF_NEAR_K 90                   // a step of the near-water plane (surf_near)
#define SURF_TAB_K 55                    // half a zone's table for the window (surf_ztab)
#define SURF_ZROWS 10                    // zone rows made in one go
#define SURF_ZONE_K 47                   // ...and what they cost
#define SURF_ZTAB ((SURF_COLS * (u16)(MAP_W + MAP_H) + 1) & ~1)   // the table, even
#define SURF_ZBUF 24                     // a zone row: 21 bytes + the shift's reads (six longs)

// The effects a build carries: MOD_SURF's image only the chapter map's (campaign/data/
// surface_set.h, tools/chapter_desc.py: four u32 masks over the catalogue numbers), so its RAM
// grows with what the Studio chose; every other build the whole catalogue.
#if defined(SURF_SET0)                   // a bench's own set (FFT_MODULE_CFLAGS)
#elif defined(FFT_MODULE)
#include "campaign/data/surface_set.h"
#else
#define SURF_SET0 0xFFFFFFFFUL
#define SURF_SET1 0xFFFFFFFFUL
#define SURF_SET2 0xFFFFFFFFUL
#define SURF_SET3 0xFFFFFFFFUL
#endif
#ifndef SURF_SET2                        // an older two-mask set: nothing past 63
#define SURF_SET2 0UL
#define SURF_SET3 0UL
#endif
// (no nested ?: -- tigcc's GCC 4.1 preprocessor evaluates `a ? b : c ? d : e` wrong in #if:
// SURF_USE(46) came out 0 and the image left the effect out, 2026-12-12)
#define SURF_USE(id) ((((SURF_SET0 * ((id) >> 5 == 0)) | (SURF_SET1 * ((id) >> 5 == 1)) \
                       | (SURF_SET2 * ((id) >> 5 == 2)) | (SURF_SET3 * ((id) >> 5 == 3))) >> ((id) & 31)) & 1)
// The masks only the set's effects read: an image without them leaves their code out (most maps
// pick water effects only, a terrain one rarely).
#ifndef SURF_HAS_EDGE
#define SURF_HAS_EDGE 0                  // no effect reads the shore since 7, 31 and 73 left (2026-12-17)
#endif
#ifndef SURF_HAS_NEAR
#define SURF_HAS_NEAR 0                  // ...nor the band near the water since 34 and 35 left
#endif
#ifndef SURF_HAS_ZONE
#define SURF_HAS_ZONE 0                  // ...nor a zone's plane since the mists, haze and gusts left (2026-12-18)
#endif
#ifndef SURF_HAS_ZPTS
#define SURF_HAS_ZPTS (SURF_HAS_ZONE || SURF_USE(SURF_49) || SURF_USE(SURF_60) || SURF_USE(SURF_71) \
                       || SURF_USE(SURF_66B))
#endif
#ifndef SURF_HAS_SPOT
#define SURF_HAS_SPOT (SURF_USE(SURF_68B) || SURF_USE(SURF_52B) || SURF_USE(SURF_60B) || SURF_USE(SURF_67) || SURF_USE(SURF_69) \
                       || SURF_USE(SURF_72))   // placed on tile cells
#endif
#ifndef SURF_HAS_SPR                     // the sprite rows' blitter (surface_fx.inc surf_spr_rows): a part
#define SURF_HAS_SPR 1                   // of its own in a parted build (the effects' parts call it
#endif                                   // through SurfHk.spr_rows), compiled in otherwise
#ifndef SURF_HAS_SHORE
#define SURF_HAS_SHORE (SURF_USE(SURF_55) || SURF_USE(SURF_55B) || SURF_USE(SURF_56))   // the anchors' bank bits
#endif
#define SURF_CORE(fx) SURF_PICK_CORE(fx)   // drawn on the wide water only (studio/effects.py CORE; surface_pick.h)
#ifndef SURF_HAS_FALLS
#define SURF_HAS_FALLS 0                 // the map's falls block (zone 4): 59c and 59e left (2026-12-18)
#endif
#define SURF_FALLS(fx) 0
// BASE AND PARTS (campaign/SURFACE_FX.md "Base and parts", 2026-12-13). A parted build splits the
// layer in images: MOD_SURF's is the base (SURF_PART 0: the block, the draw, the water tiles and
// their cut, the frame), every effect and every other mask a part (SURF_PART k > 0) in the
// archived bank ffsurf1 (tools/surface_parts.py), copied in by the resident's door only when the
// battle's draw needs it. The base reaches a part through what the part registers in the block
// (SurfHk); a part reaches the battle through the base's context (module.h: M a pointer there)
// and the block. Unparted builds (the PC, the checks, a bench's own set) compile all in one.
// In the base, SURF_HAS_* say what a part can bring (tools/surface_parts.py sets them) and
// SURF_USE nothing: its effects' code is the parts'.
#ifdef SURF_PART
#define SURF_BASE (SURF_PART == 0)
#else
#define SURF_BASE 0
#endif
#if SURF_BASE || defined(SURF_PICK_PART)   // (the draw's part: SURF_CARRIED)
#include "campaign/data/surface_parts.h"  // which part holds each effect and mask (surface_parts.py)
#define SURF_CARRIED(fx) (SURF_FX_PART[fx] != 0xFF)   // an effect a part (or nothing: baked) holds
#endif
#if SURF_BASE
#define SURF_CALL(f) (surf->hk.f)       // a mask a part brings (checked non-null before the call)
#else
#define SURF_CALL(f) surf_##f
#endif
#define SURF_HAVE(f) (!SURF_BASE || SURF_CALL(f))   // (the base: that part was installed)
#include "surface_data.h"                 // (after SURF_USE: a sprite group only if an effect draws it)

// what each effect reads
#define SN_WET 1                         // the water plane
#define SN_EDGE 2                        // the water's shore
#define SN_NEAR 4                        // within 8 px of the water (frozen while the camera moves)
#define SN_ZONE 8                        // its zone's plane
#define SN_WPTS 16                       // anchors on the water
#define SN_ZPTS 32                       // anchors on its zone
#define SN_TILE 64                       // its particles cut by their own tiles while the camera
                                         // moves, or when no effect wants the plane
#define SN_PAN 128                       // lightened while the camera moves (surf_pan: one row
                                         // in two, fewer particles), water through its tiles
#define SURF_NB 8                        // a tile's neighbours kept (SurfTile.nb)

typedef struct {                         // a water tile's top, where the view shows it
    s16 x, y;                            // scene: its marker's left x, top y
    u32 m[12];                           // row bits, bit 31 = pixel x
    u8 rows;                             // (62 bytes a tile: a byte after m, not before it)
    u8 nn, nb[SURF_NB];                  // the tiles a particle of its anchor can reach (wt indices)
} SurfTile;

#ifdef SURF_PART
struct SurfFalls_;
typedef struct {                         // what the parts registered (surf_link): 0, none
    void (*shore)(void);
    void (*near)(void);
    void (*zpts)(u8 rot, u8 z);
    void (*heights)(void);
    void (*ztab)(u8 rot, u8 zone, s16 b0, u8 second);
    void (*zfill)(u8 z, s16 cx, s16 cy, u8 r, u8 n);
    u8 (*falls_cut)(struct SurfFalls_ *f, u8 rot, s16 cx, s16 cy);
    void (*draw[SURF_MAX])(u8 fx, u8 z, u8 i);   // each effect's, by its index
    void (*spr_rows)(const u32 *d, s16 xx, s16 y, s16 r, const u8 *mask);   // the sprite part's
} SurfHk;
#endif
typedef struct {
    u8 n, fx[SURF_MAX], zone[SURF_MAX];  // effects: catalogue number, zone 0 all 1 low 2 high 3 tiles
    const u8 *cells[SURF_MAX];           // zone 3: count, pad, u16 cells (descriptor, in place)
    const u8 *zbits[3];                  // the low / high tile sets (descriptor), [0] unused (all)
    u8 need, zneed, zpneed;              // SN_ bits; zones (bit z) whose plane / anchors are wanted
    u8 rot, zrot;                        // orientation of the water tiles, of the zones (0xFF: none)
    u8 lo, hi;                           // forced zones: the dry tiles' height thirds
    u8 wet_ok, near_ok, zone_ok, edge_ok; // planes cut for (camx, camy) / (zx, zy); the shore made from it
    u8 zone_i, zrow, ztab_i, ztab_h;     // zone being made, its next row; the zone the table is for, its next half
    u16 draw_k;                          // the effects' draws a frame (k cycles: kept free of mask work)
    u8 wy0, wy1;                         // the water plane's rows holding bits
    u16 nwt, cap, wi;                    // water tiles kept, room, next node to look at
    u16 t;                               // the effects' clock (frames drawn)
    s16 camx, camy, zx, zy, lx, ly;      // planes' windows; last frame's camera
    u8 npts, nwide, core, pass, nzpts[3]; // water anchors (the wide ones first: nwide; a core in the set; surf_tiles' pass), zone anchors
    u8 nvis;                             // water tiles the last cut ORed in (surf_slide: a cut or a slide)
    u32 shore[SURF_PTS / 32];            // water anchors on a tile at the bank (a dry or no neighbour)
    u8 wide[32];                         // map tiles held by a 2x2 of water, a bit each (surf_wides)
    s16 pts[SURF_PTS][2];                // water anchors: the tiles' top centres (scene x, y)
    s16 (*zpts[3])[2];                   // zone anchors, spread over the zone: SURF_PTS each in the
                                         // block, only for the zones whose anchors are wanted (zpneed)
    SurfTile *wt;
    u8 *wet, *edge, *near, *zp[3];       // planes, SURF_PLANE each (0: not wanted)
    u8 *ztab;                            // the zone's (column, diagonal) bytes while it is made
    u8 *zbuf;                            // a row of the window's zone bytes
    u16 bytes;                           // the block's size
    struct SurfFalls_ *falls;            // 59c / 59e: the falls' window lists (surface_falls.inc)
    u8 rain, sky, night;                 // the draw: rain.inc on, its weather (0xFF none), by night (surface_pick.inc)
    u8 shown;                            // effect draws so far, wrapping (the checks read its steps: a pan keeps them)
    u8 lent, lmax;                       // pose cache entries holding the water tiles now, at most (surf_begin)
#ifdef SURF_PART
    SurfHk hk;
    u8 tc, pan, pm;                      // the frame's state for a draw (statics when unparted)
    u8 linked, forced;                   // the parts are bound (surf_link); the DEBUG page's set
    u8 asked;                            // effects the set named, before the RAM left some out (op 7)
    u8 nwant, want[SURF_WANT];           // the parts it needs (surface_parts.h numbers, from 1)
    u8 nd[SURF_MAX];                     // each kept effect's surf_needs (surf_link: the frame reads them)
    u8 kc[SURF_MAX], kp[SURF_MAX];       // ...its cost standing and panning (the tables stay cold)
    const SurfTile *ct[SURF_CTN];        // the tiles a particle is cut by, set by its part's draw,
    u8 cn;                               // read by the sprite part's (surface_fx.inc surf_ct)
    u8 pwet;                             // a kept effect reads the plane while the camera moves (SN_PWET)
#endif
} Surf;

static Surf *surf;
#ifdef SURF_PART                         // the frame's state, read by the parts' draws
#define surf_tc (surf->tc)
#define surf_pan (surf->pan)
#define surf_pm (surf->pm)
#define surf_ct (surf->ct)
#define surf_cn (surf->cn)
#endif
#define surf_force st.dbg_surf            // DEBUG: catalogue number + 1 forced on the battle
#define surf_force_zone st.dbg_zone      // ...and its zone (0 all, 1 low, 2 high)
static const Work *surf_w;               // the battle the block was made for
static u32 surf_key;                     // ...and the forcing and the Settings' draw it was made with
#define SURF_KEY() ((u32)surf_force | (u32)surf_force_zone << 8 | (u32)st.fx_opt << 16 \
                    | (u32)(st.scenery & SCENERY_DESIGN) << 24)

static const u8 surf_costs[SURF_COUNT] = SURF_COSTS;
static const u8 surf_pcosts[SURF_COUNT] = SURF_PAN_COSTS;   // while the camera pans (check_fx_costs.py)
// (MOD_SURF: both past surf_cold, tools/module.py; surf_link copies the kept effects' to kc, kp)

// ---------------------------------------------------------------- what each effect needs
static u8 __attribute__((noinline)) surf_needs(u8 fx)
{
    switch (fx) {
    case SURF_2: case SURF_4: case SURF_8: case SURF_30: return 0;          // baked in the view
    // light enough for a pan (worst Gariland pan frame 325-352k, ti-cycles 2026-12-12) and
    // the plane's own pixels when cut by their tiles (check_surface_fx.c)
    case SURF_15: case SURF_15B: case SURF_19: case SURF_24D: case SURF_24E:
        return SN_TILE | SN_WPTS;
    // white through the tiles (no plane), one row in two while the camera moves
    case SURF_1: case SURF_11: case SURF_5: case SURF_5B: case SURF_32:
        return SN_TILE | SN_PAN;
    // particles: the plane when the camera stands, their tiles and fewer while it moves
    // (surf_pan_mul); 33 and 37 read no mask, only anchors. (Cut by their tiles while it
    // stands too: the same pixels and 2,000 bytes fewer, but +65-83k a still frame for 9, 23,
    // 25, 27b, +30k for 36b -- ti-cycles, capacity carrier, 2026-12-13, SURFACE_FX.md.)
    case SURF_9: case SURF_9B: case SURF_9C: case SURF_23: case SURF_25: case SURF_25B:
    case SURF_27: case SURF_27B: case SURF_36:
        return SN_WET | SN_WPTS | SN_PAN;
    case SURF_33: case SURF_37:
        return SN_WPTS | SN_PAN;
    case SURF_49: return SN_ZPTS;
    case SURF_48: case SURF_48B: case SURF_48C: return SN_PAN;
    case SURF_44: case SURF_52B: return 0;
    // the second wave's water life (surface_life.inc): sprites on the anchors, cut by their
    // tiles while the camera moves; the wisps no mask
    case SURF_55: case SURF_55B: case SURF_56: case SURF_56E: case SURF_58:
    case SURF_65:
        return SN_TILE | SN_WPTS;
    case SURF_33B: return SN_WPTS | SN_PAN;
    case SURF_36B: return SN_WET | SN_WPTS | SN_PAN;
    // the second wave's ground and sky (surface_sky.inc): no mask; the zone's anchors, or the
    // screen, or tile cells (zone 3: torches, windows, the roost)
    case SURF_60: case SURF_71: return SN_ZPTS;
    case SURF_66B: return SN_ZPTS | SN_PAN;
    case SURF_60B: case SURF_62: case SURF_62B: case SURF_63: case SURF_67: case SURF_69:
    case SURF_72: case SURF_65B: case SURF_68B:
        return 0;
    }
    return SN_WET;                       // the other water effects: the plane alone
}
// A draw that reads the water plane while the camera moves: not one cut by its tiles then
// (SN_TILE, or a lightened one with anchors: surf_frame). A set with none leaves the plane where
// it is on a pan (no surf_slide, ~63k on Gariland) and cuts it once the camera stands.
#define SN_PWET(k) ((u8)(((k) & SN_WET) && !((k) & SN_TILE) && ((k) & (SN_PAN | SN_WPTS)) != (SN_PAN | SN_WPTS)))
#if SURF_BASE
#define SURF_PWET(s) ((s)->pwet)         // (surf_link)
#else
static u8 surf_pwet(const Surf *s)
{
    u8 i, w = 0;
    for (i = 0; i < s->n; i++) w |= SN_PWET(surf_needs(s->fx[i]));
    return w;
}
#define SURF_PWET(s) surf_pwet(s)
#endif

// ---------------------------------------------------------------- the block
#if SURF_BASE                            // the parts the door copied in (surface_door.inc, op 5)
typedef u16 (*SurfPartFn)(u8 op, Surf *s, ModCtx *m);
static struct { u8 *blk[SURF_WANT]; SurfPartFn ent[SURF_WANT]; } surf_box;   // as Surf.want
static void __attribute__((noinline)) surf_want(Surf *s, u8 k)
{
    u8 j;
    if (!k) return;
    for (j = 0; j < s->nwant; j++) if (s->want[j] == k) return;
    if (s->nwant < SURF_WANT) s->want[s->nwant++] = k;
}
#endif
// THE POSE CACHE'S TAIL (2026-12-13, campaign/SURFACE_FX.md "RAM"). A shipped battle leaves
// ~9.8 KB in one free block, and a water effect wants the base, its block and its part in it:
// at Gariland 300-4,000 bytes short. The pose cache holds 32 entries for 13 actors, so when the
// door asks (op 1's argument: the first try left effects out) the water tiles -- 62 bytes each,
// 2,356 at Gariland -- go into its last entries instead of the block: those leave `ac_live`,
// which every scan stops at (actors.inc, fft.c, monster_ko.inc), their keys marked free, and
// come back when the block goes. No heap call: the lent bytes are where the cache already was
// (cutting the block with HeapRealloc left a hole between locked blocks, too far from the free
// one to hold the base or the block). Measured on whole AI battles (x/plug/accache.c): each
// entry lent shows ~1.5 % fewer pose changes at Gariland, ~2.2 % at Orbonne; the frame count
// does not move.
#ifndef SURF_AC_LEND
#define SURF_AC_LEND 12                  // entries at most (Gariland's 38 tiles: 12)
#endif
#define SURF_AC_BOTH 17                  // ...and with a part under the tiles (op 8): 15 stay live,
                                         // more than the 13 actors a frame draws
#if MOD_CORE
#define SURF_AC acache
#define SURF_AK ac_key
#define SURF_AL ac_live
#else
#define SURF_AC (*M.ctx_ko->acache)
#define SURF_AK (*M.ctx_ko->ac_key)
#define SURF_AL (*M.ctx_ko->ac_live)
#endif
static u8 surf_lend;                     // the door's op 1 argument: the tiles may be lent
#if SURF_BASE                            // ...and whether the setup code is there (bit 1: the image
static u8 surf_cold_ok;                  // runs in the zone, surface_door.inc; its heap copy has no
#define SURF_COLD surf_cold_ok           // surf_begin / surf_link, tools/module.py surf_cold)
#else
#define SURF_COLD 1
#endif
#define SURF_KEEP 256                    // free RAM the block must leave (surface_door.inc SURF_DOOR_KEEP)
static u8 surf_take(u8 e)                // the last e entries out of the cache: the first one's index
{
    u8 k = (u8)(AC_N - e), j;
    u16 *keys = SURF_AK;
    SURF_AL = k;
    for (j = k; j < AC_N; j++) keys[j] = 0xFFFF;
    return k;
}
#if SURF_BASE                            // ...or a part (surface_door.inc surf_part_in): given back here
static void surf_give(u8 *b)
{
    if (b == (u8 *)SURF_AC[SURF_AL]) SURF_AL = AC_N; else free(b);
}
#endif

static void surf_free(void)
{
    if (surf && surf->lent) SURF_AL = AC_N;   // (their keys stayed free: nothing writes past it)
#if SURF_BASE                            // each part lets go of what it made; the door frees them
    u8 k;
    if (surf && surf->linked) for (k = 0; k < SURF_WANT; k++) if (surf_box.ent[k]) surf_box.ent[k](1, surf, &M);
    for (k = 0; k < SURF_WANT; k++) {
        if (surf_box.blk[k]) surf_give(surf_box.blk[k]);
        surf_box.blk[k] = RT_NULL; surf_box.ent[k] = RT_NULL;
    }
#endif
    if (surf) free(surf);
    surf = RT_NULL; surf_w = RT_NULL;
}

// placed on tile cells (zone 3): the DEBUG page and the bench put them on surf_chimneys'
#define SURF_SPOT(fx) ((fx) == SURF_52B || (fx) == SURF_60B || (fx) == SURF_67 || (fx) == SURF_69 \
                       || (fx) == SURF_72 || (fx) == SURF_68B)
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

#ifndef SURF_CARRIED
#define SURF_CARRIED(fx) SURF_USE(fx)    // the draw takes only what this image holds
#endif
#include "surface_pick.inc"                // the battle-start draw (the Settings' three options)
#if SURF_BASE || defined(SURF_PICK_PART)
// The base draws through a part of its own (SURF_PART_PICK), copied in for the draw and given
// back before the block is made (op 6, surface_door.inc): 2 KB of cold code out of the RAM.
typedef struct {
    const u8 *b; u16 seed; u8 wopt, scroll, original, mopt; SurfPick o;
    u16 avail, nw, ztab; u8 lend;        // the RAM the set must install in (surface_pick.inc SurfPickRam)
} SurfPickJob;
#endif
#if SURF_BASE
static SurfPickJob surf_job;             // the draw asked (pk 1) and made (pk 2) for surf_begin
static u8 surf_pk;
#endif

#if SURF_HAS_FALLS && !SURF_BASE         // (surface_falls.inc)
struct SurfFalls_;
static const u8 *surf_falls_src(void);
static u16 surf_falls_bytes(const u8 *src, u8 sheet, u8 rope, u16 *cap);
static void surf_falls_init(struct SurfFalls_ *f, const u8 *src, const u16 *cap, u8 sheet, u8 rope);
#endif
// The battle's effects: the descriptor's block, or the DEBUG page's; the block allocated
// only when there is one (planes for what they read). 0: none, or no RAM (they stay off).
static void surf_heights(void);
// Wide water (user 2026-12-16, studio/effects.py wide): the map tiles held by a 2x2 of water,
// a bit each, made once when the set has a core (cold: setup code, no heap; surf_tiles reads the
// bits). Each 2x2 read from its corner tile, its four tiles marked when all are water. Made by
// surf_begin only: surf_link's set is a subset, its cores fewer (s->core then says so).
static void __attribute__((noinline)) surf_wides(Surf *s)
{
    u16 i, q[4];
    u8 j;
    if (!s->core) return;
    for (i = 0; i < MAP_N; i++) {
        q[0] = i;
        q[1] = node_at((s16)(TILE_X[i] + 1), TILE_Z[i], 0);
        q[2] = node_at(TILE_X[i], (s16)(TILE_Z[i] + 1), 0);
        q[3] = node_at((s16)(TILE_X[i] + 1), (s16)(TILE_Z[i] + 1), 0);
        for (j = 0; j < 4 && q[j] < MAP_N && map_tiles[q[j]].water; j++) ;
        if (j == 4) for (j = 0; j < 4; j++) s->wide[q[j] >> 3] |= (u8)(1 << (q[j] & 7));
    }
}

// The set shown, for the Settings' list (config.inc, Work surf_seen): what the draw kept, after
// the RAM and the parts left some out (surf_link writes it again). A baked set the layer then
// frees keeps its list: those effects are in the view.
static void __attribute__((noinline)) surf_note(const Surf *s)
{
#ifdef FFT_CHAPTER
    if (!W) return;
    W->surf_seen[0] = s->n; W->surf_seen[1] = s->sky;
    W->surf_seen[2] = (u8)(0x80 | s->rain | s->night << 1);   // bit 7: written
    memcpy(W->surf_seen + 3, s->fx, s->n);
#else
    (void)s;
#endif
}

static u8 __attribute__((noinline)) surf_begin(void)
{
    const u8 *b = RT_NULL, *ffsrc = RT_NULL;
    u8 n, i, need, z, nplanes, lend;
    u16 nw0 = 0, nw, bytes, fbytes = 0, fcap[4];
    u8 fsheet = 0, frope = 0;
    Surf s;
    surf_free();
    surf_w = W; surf_key = SURF_KEY();
    memset(&s, 0, sizeof s);
    s.sky = 0xFF;
#ifdef FFT_CHAPTER
    if (W) W->surf_seen[2] = 0;          // (a set refused whole shows none)
#endif
    if (surf_force) {
        if (surf_force - 1 == SURF_STRAIGHT_RAIN) s.rain = 1;   // rain.inc's: the core draws it
        else {
        if (!SURF_CARRIED(surf_force - 1)) return 0;   // not in this build (MOD_SURF: the map's own)
        s.n = 1; s.fx[0] = (u8)(surf_force - 1); s.zone[0] = surf_force_zone;
#ifdef SURF_FORCE_MORE                   // a check carrier only: a duo or trio forced (check_capacity_render --surf A,B)
        { static const u8 more[] = { SURF_FORCE_MORE }; u8 j; for (j = 0; j < sizeof more; j++) { s.fx[s.n] = more[j]; s.zone[s.n++] = 0; } }
#endif
#if SURF_BASE                            // (the spot and falls parts give their cells: surf_link)
        for (i = 0; i < s.n; i++) if (SURF_SPOT(s.fx[i])) s.zone[i] = 3; else if (SURF_FALLS(s.fx[i])) s.zone[i] = 4;
        s.forced = 1;
#else
        if (SURF_HAS_SPOT) for (i = 0; i < s.n; i++) if (SURF_SPOT(s.fx[i])) { s.zone[i] = 3; s.cells[i] = surf_chimneys(); }
#endif
#if SURF_HAS_FALLS && !SURF_BASE
        for (i = 0; i < s.n; i++) if (SURF_FALLS(s.fx[i])) { s.zone[i] = 4; s.cells[i] = surf_falls_src(); }   // the map's own
#endif
        }
    } else {
        u8 design = (u8)((st.scenery & SCENERY_DESIGN) >> SCENERY_DESIGN_SHIFT);
        if (!CD(SURF_FX)) return 0;
        b = cdesc + CD(SURF_FX);
        if (RD16(b, 1)) s.zbits[1] = b + RD16(b, 1);
        if (RD16(b, 2)) s.zbits[2] = b + RD16(b, 2);
        if ((b[1] & 0x80) && design != 1) {
            // The battle-start draw (surface_pick.inc): a fixed design is the Studio's same
            // seed for this map (fxpick.seed_of), else the battle's entropy, the calculator's
            // clock through rt_seed, read and not advanced (the rules' draws stay the same).
            SurfPick o;
            u16 m = (u16)(CD(SOURCE_MAP) & 0xFF), seed;
            seed = design >= 2 ? (u16)(design * 40503U ^ m * 2654U) : (u16)rt_seed;
#if SURF_BASE                            // the draw's part makes it (op 6), then this again
            if (surf_pk != 2) {
                surf_job.b = b; surf_job.seed = seed ? seed : 1; surf_job.original = (u8)(CD(SOURCE_MAP) >> 8);
                surf_job.wopt = FX_OPT_WEATHER(st.fx_opt); surf_job.scroll = FX_OPT_SCROLL(st.fx_opt);
                surf_job.mopt = FX_OPT_MOMENT(st.fx_opt);
                // the RAM the drawn set must install in: the free block now, before the draw's
                // part is copied in (given back before the block is made); the water tiles, and
                // whether they may go into the pose cache's tail (the door's second try)
                surf_job.avail = 0;
#if defined(__m68k__) && !defined(RT_CYCLES)
#ifndef HeapMax                          // (AMS's, alloc.h: a module image has no other way in)
#define HeapMax _rom_call(unsigned long,(void),9C)
#endif
                { unsigned long mx = HeapMax(); surf_job.avail = mx > 0xFFFFUL ? 0xFFFF : (u16)mx; }
#endif
                surf_job.nw = 0;
                for (i = 0; i < MAP_N; i++) surf_job.nw += map_tiles[i].water != 0;
                surf_job.ztab = (u16)(SURF_ZTAB + SURF_ZBUF);
                surf_job.lend = SURF_AC_LEND && SURF_AL == AC_N;
                surf_job.o.n = 0; surf_pk = 1; surf_w = RT_NULL;
                return 0;
            }
            surf_pk = 0; memcpy(&o, &surf_job.o, sizeof o);
#else
            surf_pick(b, FX_OPT_WEATHER(st.fx_opt), FX_OPT_SCROLL(st.fx_opt), seed ? seed : 1,
                      (u8)(CD(SOURCE_MAP) >> 8), FX_OPT_MOMENT(st.fx_opt), &o, RT_NULL);   // (the PC: no RAM rule)
#endif
            for (i = 0; i < o.n; i++) {
                s.fx[i] = o.fx[i]; s.zone[i] = o.zone[i];
                if (o.at[i]) s.cells[i] = b + o.at[i];
            }
            s.n = o.n; s.rain = o.rain; s.sky = o.w; s.night = o.night;
            // (the scenario's rain is the draw's now: its weather forced, rain.inc only when
            // no falling effect of its own came in, user 2026-12-14)
        } else {                         // the map's own set, as the Studio chose it (maybe none)
            u8 own = 0;
            n = b[0] > SURF_MAX ? SURF_MAX : b[0];
            for (i = 0; i < n; i++) {
                const u8 *e = b + 6 + 4 * i;
                if (e[0] == SURF_STRAIGHT_RAIN) { s.rain = 1; continue; }   // rain.inc's (the core draws it)
                if (SURF_OWN_RAIN(e[0])) own = 1;
                if (e[0] >= SURF_COUNT || !SURF_CARRIED(e[0])) continue;
                s.fx[s.n] = e[0]; s.zone[s.n] = e[1];
                if (e[1] >= 3 && RD16(e, 1)) s.cells[s.n] = b + RD16(e, 1);   // tile cells, the falls block
                s.n++;
            }
            // the scenario's rain, unless a falling effect of the set's own replaces it
            if ((u8)(CD(SOURCE_MAP) >> 8) >= 2 && !FX_OPT_WEATHER(st.fx_opt) && !own) s.rain = 1;
        }
    }
#if SURF_BASE
    s.asked = s.n;
#endif
    for (i = 0; i < MAP_N; i++) nw0 += map_tiles[i].water != 0;
    for (;;) {                           // a set the RAM cannot hold loses its last effect
        need = 0; nplanes = 0; nw = nw0; s.zneed = s.zpneed = 0;
        for (i = 0; i < s.n; i++) {
            u8 k = surf_needs(s.fx[i]);
            if (s.zone[i] >= 3) z = s.zone[i];
            else z = s.zone[i] && (s.zbits[s.zone[i]] || surf_force) ? s.zone[i] : 0;
            s.zone[i] = z;
            if (SURF_HAS_ZONE && z < 3 && (k & SN_ZONE)) s.zneed |= (u8)(1 << z);
            if (SURF_HAS_ZPTS && z < 3 && (k & SN_ZPTS)) s.zpneed |= (u8)(1 << z);
            need |= k;
        }
        if (!s.n && !s.rain) return 0;
        if (!SURF_HAS_EDGE) need &= (u8)~SN_EDGE;
        if (!SURF_HAS_NEAR) need &= (u8)~SN_NEAR;
        if (!nw) need &= (u8)~(SN_WET | SN_EDGE | SN_NEAR | SN_WPTS);
        for (z = 0; z < 3; z++) nplanes += (s.zneed >> z) & 1;
        nplanes += (need & SN_WET) != 0;
        nplanes += (need & SN_EDGE) != 0;
        nplanes += (need & SN_NEAR) != 0;
        if (!(need & (SN_WET | SN_WPTS | SN_TILE))) nw = 0;   // the tiles: the plane's, anchors, tops
        bytes = (u16)(sizeof(Surf) + (u16)nw * sizeof(SurfTile) + (u16)nplanes * SURF_PLANE
                      + (s.zneed ? SURF_ZTAB + SURF_ZBUF : 0));
        for (z = 0; z < 3; z++) if ((s.zpneed >> z) & 1) bytes = (u16)(bytes + SURF_PTS * 4);
        fbytes = 0; ffsrc = RT_NULL;
#if SURF_HAS_FALLS && !SURF_BASE         // (the base: the falls part makes its lists, surf_link)
        {                                // the falls' lists for the worst window of any view
            const u8 *fsrc = RT_NULL;
            u8 sheet = 0, rope = 0;
            for (i = 0; i < s.n; i++) if (SURF_FALLS(s.fx[i]) && s.cells[i]) {
                fsrc = s.cells[i]; sheet |= s.fx[i] == SURF_59C; rope |= s.fx[i] == SURF_59E;
            }
            if (fsrc) { fbytes = surf_falls_bytes(fsrc, sheet, rope, fcap); ffsrc = fsrc; fsheet = sheet; frope = rope; }
        }
#endif
        lend = 0;
        if (SURF_AC_LEND && surf_lend && nw && SURF_AL == AC_N) {   // the tiles in the cache's tail
            u16 tb = (u16)nw * sizeof(SurfTile);
            u8 e = (u8)((tb + UNIT_FB - 1) / UNIT_FB);
            lend = e > SURF_AC_LEND ? SURF_AC_LEND : e;   // (past it, the tiles beyond its room stay out)
            bytes = (u16)(bytes - tb);
        }
        surf = (Surf *)malloc((u16)(bytes + fbytes + SURF_KEEP));   // (the battle keeps some air,
        if (surf) { free(surf); surf = (Surf *)malloc((u16)(bytes + fbytes)); }   // as each part does)
        if (surf) break;
        if (!s.n) return 0;
        s.n--;
    }
    {
        u8 *p = (u8 *)(surf + 1);
        memcpy(surf, &s, sizeof s);     // (not `*surf = s`: an image cannot name memcpy)
        surf->need = need; surf->bytes = bytes;
        surf->rot = surf->zrot = 0xFF; surf->cap = nw;
        for (i = 0; i < surf->n; i++) surf->core |= SURF_CORE(surf->fx[i]);   // (surf_link: again)
        surf_wides(surf);
        if (lend) {
            surf->lent = surf->lmax = lend; surf->wt = (SurfTile *)SURF_AC[surf_take(lend)];
            if (nw > (u16)lend * UNIT_FB / sizeof(SurfTile)) surf->cap = (u16)lend * UNIT_FB / sizeof(SurfTile);
        }
        else { surf->wt = (SurfTile *)p; p += (u16)nw * sizeof(SurfTile); }
        for (z = 0; z < 3; z++) if ((s.zpneed >> z) & 1) { surf->zpts[z] = (s16 (*)[2])p; p += SURF_PTS * 4; }
        if (need & SN_WET) { surf->wet = p; p += SURF_PLANE; }
        if (need & SN_EDGE) { surf->edge = p; p += SURF_PLANE; }
        if (need & SN_NEAR) { surf->near = p; p += SURF_PLANE; }
        for (z = 0; z < 3; z++) if ((s.zneed >> z) & 1) { surf->zp[z] = p; p += SURF_PLANE; }
        if (s.zneed) { surf->ztab = p; p += SURF_ZTAB; surf->zbuf = p; }
        surf->camx = surf->zx = surf->lx = 0x7FFF;
        for (i = 0; i < s.n; i++) surf->draw_k = (u16)(surf->draw_k + surf_costs[s.fx[i]]);
#if SURF_HAS_FALLS && !SURF_BASE
        if (ffsrc) { surf->falls = (struct SurfFalls_ *)((u8 *)surf + bytes); surf_falls_init(surf->falls, ffsrc, fcap, fsheet, frope); }
#endif
    }
#if SURF_BASE                            // the parts the set needs (surface_parts.h)
    for (i = 0; i < s.n; i++) {
        surf_want(surf, SURF_FX_PART[s.fx[i]]);
        if (SURF_FX_SPR[s.fx[i]]) surf_want(surf, SURF_PART_SPR);   // its sprites' blitter
    }
    if (need & SN_EDGE) surf_want(surf, SURF_PART_EDGE);
    if (need & SN_NEAR) surf_want(surf, SURF_PART_NEAR);
    if (surf->zpneed) surf_want(surf, SURF_PART_ZPTS);
    if (surf->zneed) surf_want(surf, SURF_PART_ZONE);
    if (s.forced) for (i = 0; i < s.n; i++) if (SURF_SPOT(s.fx[i])) surf_want(surf, SURF_PART_SPOT);
    surf->pm = 1;
#else
    if (SURF_HAS_ZPTS && s.n) surf_heights();
#endif
    surf_note(surf);
    return 1;
}

// The forced zones' thresholds: the thirds of the dry tiles' heights (as effects.heights).
static void surf_heights(void)
{
    u16 i, n = 0, k = 0, hist[256];       // one pass (a pass per height cost 240k cycles)
    u8 h, lo = 0xFF, hi = 0xFF;
    memset(hist, 0, sizeof hist);
    for (i = 0; i < MAP_N; i++) if (!map_tiles[i].water) { n++; hist[map_tiles[i].stand]++; }
    for (h = 0; h < 255 && hi == 0xFF; h++) {   // the first heights a third, two thirds reach
        k += hist[h];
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
// A tile under SURF_TILE_MIN of its 144 top pixels shown is left out (user 2026-12-13: 10 %):
// at Gariland 7-15 of the 38 show nothing and a few a sliver, 0.2-0.8 % of the water seen;
// the tiles a view keeps are 22-28, the pose cache lends 9 entries at most instead of 12.
#ifndef SURF_TILE_MIN                  // (a bench may set it: FFT_MODULE_CFLAGS)
#define SURF_TILE_MIN 15
#endif
static u8 surf_tile(u8 rot, u16 i, SurfTile *w)   // its top pixels shown, counted to SURF_TILE_MIN
{
    s16 u, v, r, b0, sh;
    u8 depth, n = 0;
    view_of(rot, TILE_X[i], TILE_Z[i], &u, &v);
    w->x = (s16)(scene_x(rot, u, v) - HW);       // the surface: `stand` is the wading floor,
    w->y = (s16)(scene_y(u, v) - map_tiles[i].stand * (HU / 2) - map_tiles[i].water * HU);  // (lower())
    w->rows = 12; depth = (u8)(u + v);
    b0 = (s16)(w->x >> 3); sh = (s16)(w->x & 7);
    for (r = 0; r < 12; r++) {
        u32 m = SURF_DIAMOND[r], cv = cover_bytes((s16)(w->y + r), b0, depth, 4, RT_NULL) << sh;
        w->m[r] = m = m & ~cv;
        while (m && n < SURF_TILE_MIN) { m &= m - 1; n++; }
    }
    return n;
}

// Up to `budget` tiles of the orientation's water made; 1 once they all are. Two passes over
// the map when the set has a core (surf_link): the wide tiles first (surf_wides' bits), so
// anchors 0..nwide-1 are the wide water's and a core effect walks those only (surface_fx.inc
// WNC); one pass otherwise.
static u8 surf_tiles(u8 rot, s16 budget)
{
    Surf *s = surf;
    if (s->rot != rot) {
        s->rot = rot; s->wi = 0; s->pass = 0; s->nwt = 0; s->npts = 0; s->nwide = 0; s->wet_ok = s->near_ok = 0;
        if (s->lent < s->lmax) { s->wt = (SurfTile *)SURF_AC[surf_take(s->lmax)]; s->lent = s->lmax; }   // room for any view
    }
    for (;; s->pass = 1, s->nwide = s->npts, s->wi = 0) {   // (the wide pass done: the others)
    while (s->wi < MAP_N) {
        u16 i = s->wi;
        if (map_tiles[i].water && s->nwt < s->cap) {
            if (s->core && (s->wide[i >> 3] >> (i & 7) & 1) == s->pass) { s->wi++; continue; }   // not this pass's
            if (budget <= 0) return 0;
            if (surf_tile(rot, i, &s->wt[s->nwt]) < SURF_TILE_MIN) {   // hidden: out
                budget -= SURF_TILE_K; W->left -= SURF_TILE_K; s->wi++; continue;
            }
            {                            // neighbours both ways: tops within a particle's reach
                SurfTile *a = &s->wt[s->nwt], *b = s->wt;
                a->nn = 0;
                for (; b < a; b++) {
                    s16 dx = (s16)(b->x - a->x), dy = (s16)(b->y - a->y);
                    if (dx > -27 && dx < 27 && dy > -16 && dy < 16 && s->nwt < 256) {
                        if (a->nn < SURF_NB) a->nb[a->nn++] = (u8)(b - s->wt);
                        if (b->nn < SURF_NB) b->nb[b->nn++] = (u8)s->nwt;
                    }
                }
            }
            if (s->npts < SURF_PTS) {
                u8 d, bank = 0;
                s->pts[s->npts][0] = (s16)(s->wt[s->nwt].x + HW);
                s->pts[s->npts][1] = (s16)(s->wt[s->nwt].y + 6);
                if (SURF_HAS_SHORE) for (d = 0; d < 4; d++) {   // the bank: a neighbour dry or off the map
                    u16 q = node_at((s16)(TILE_X[i] + (d == 0) - (d == 1)), (s16)(TILE_Z[i] + (d == 2) - (d == 3)), 0);
                    bank |= q >= MAP_N || !map_tiles[q].water;
                }
                if (bank) s->shore[s->npts >> 5] |= 1UL << (s->npts & 31);
                else s->shore[s->npts >> 5] &= ~(1UL << (s->npts & 31));
                s->npts++;
            }
            s->nwt++; budget -= SURF_TILE_K; W->left -= SURF_TILE_K;
        }
        s->wi++;
    }
    if (s->pass || !s->core) break;
    }
    if (s->lent) {                       // the view's tiles made: the entries they leave go back
        u8 need = (u8)(((u16)s->nwt * sizeof(SurfTile) + UNIT_FB - 1) / UNIT_FB);
        if (need < s->lent) {            // (the tiles moved to the cache's end, ac_live raised)
            u8 *to = (u8 *)SURF_AC[AC_N - need];
            memmove(to, s->wt, (u16)s->nwt * sizeof(SurfTile));
            s->wt = (SurfTile *)to; s->lent = need; SURF_AL = (u8)(AC_N - need);
        }
    }
    return 1;
}

// The planes hold big-endian words (bit 31 of a long the leftmost pixel): native on the TI,
// bytes in that order on the PC. A mask and the screen compare as they are; a pattern, a
// shift or a shape is worked in the big-endian value and stored back through SURF_NAT.
#ifdef __m68k__
#define SURF_NAT(w) (w)
#else
static u32 SURF_NAT(u32 w) { return w >> 24 | (w >> 8 & 0xFF00UL) | (w << 8 & 0xFF0000UL) | w << 24; }
#endif

// The masks' three hot loops in 68000 (the PC runs the C beside them). Verified by the capacity
// carrier with a forced effect: the TI binary's screen equals the PC's (check_capacity_render.py
// --surf N), and surface-fx-test checks the C against the Studio.
#ifdef __m68k__
// rows tile rows ORed in, a long per row (q even), or a byte and a long (q odd)
static void __attribute__((noinline)) surf_or_rows(const u32 *m, u8 *q, u16 rows, u16 sh)
{
    register const u32 *a0 asm("%a0") = m;
    register u8 *a1 asm("%a1") = q;
    register u16 d0 asm("%d0") = (u16)(rows - 1);
    register u16 d2 asm("%d2") = sh;
    if ((u16)(u32)q & 1)
        asm volatile(
            "1:\tmove.l\t(%%a0)+,%%d1\n"
            "\tlsr.l\t%%d2,%%d1\n"
            "\trol.l\t#8,%%d1\n"                       /* the top byte, alone, at the odd byte */
            "\tor.b\t%%d1,(%%a1)\n"
            "\tclr.b\t%%d1\n"
            "\tor.l\t%%d1,1(%%a1)\n"
            "\tlea\t20(%%a1),%%a1\n"
            "\tdbra\t%%d0,1b\n"
            : "+a"(a0), "+a"(a1), "+d"(d0) : "d"(d2) : "d1", "memory", "cc");
    else
        asm volatile(
            "1:\tmove.l\t(%%a0)+,%%d1\n"
            "\tlsr.l\t%%d2,%%d1\n"
            "\tor.l\t%%d1,(%%a1)\n"
            "\tlea\t20(%%a1),%%a1\n"
            "\tdbra\t%%d0,1b\n"
            : "+a"(a0), "+a"(a1), "+d"(d0) : "d"(d2) : "d1", "memory", "cc");
}

// n columns of a zone row: per column, each depth pair's mask through its diagonal's table byte
// (a diagonal >= nd: none), the table a column (nd bytes) on
static void __attribute__((noinline)) surf_zcols(const u8 *e, const u8 *tab, u8 *q, u16 n,
                                                 u16 s1, u16 s2, u16 s3, u16 nd)
{
    register const u8 *a0 asm("%a0") = e;
    register const u8 *a1 asm("%a1") = tab;
    register u8 *a2 asm("%a2") = q;
    register u16 d0 asm("%d0") = (u16)(n - 1);
    register u32 d1 asm("%d1") = s1;
    register u32 d2 asm("%d2") = s2;
    register u32 d3 asm("%d3") = s3;
    register u16 d6 asm("%d6") = nd;
    asm volatile(
        "\tmoveq\t#0,%%d5\n"                           /* the diagonal: its high bytes stay 0 */
        "1:\tmoveq\t#0,%%d7\n"
        "\tmove.b\t(%%a0,%%d1.l),%%d4\n"
        "\tjbeq\t2f\n"
        "\tmove.b\t(%%a0),%%d5\n"
        "\tcmp.w\t%%d6,%%d5\n"
        "\tjbcc\t2f\n"
        "\tand.b\t(%%a1,%%d5.w),%%d4\n"
        "\tmove.b\t%%d4,%%d7\n"
        "2:\tmove.b\t(%%a0,%%d3.l),%%d4\n"
        "\tjbeq\t3f\n"
        "\tmove.b\t(%%a0,%%d2.l),%%d5\n"
        "\tcmp.w\t%%d6,%%d5\n"
        "\tjbcc\t3f\n"
        "\tand.b\t(%%a1,%%d5.w),%%d4\n"
        "\tor.b\t%%d4,%%d7\n"
        "3:\tmove.b\t%%d7,(%%a2)+\n"
        "\taddq.l\t#1,%%a0\n"
        "\tadda.w\t%%d6,%%a1\n"
        "\tdbra\t%%d0,1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d0)
        : "d"(d1), "d"(d2), "d"(d3), "d"(d6)
        : "d4", "d5", "d7", "memory", "cc");
}

// A shore row: o = c & ~(c with its four neighbours), five longs, the left and right bits carried
// across the longs by addx / roxr; up and dn the rows above and below (all ones at the screen's
// edges: no constraint there). o was cleared: a long of no water is skipped.
static const u32 surf_ones[5] = { 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL };
static void __attribute__((noinline)) surf_edge_row(const u32 *c, const u32 *up, const u32 *dn, u32 *o)
{
    register const u32 *a0 asm("%a0") = c;
    register const u32 *a1 asm("%a1") = up;
    register const u32 *a2 asm("%a2") = dn;
    register u32 *a3 asm("%a3") = o;
    asm volatile(
        "\tmoveq\t#0,%%d0\n"                           /* the long before */
        "\tmove.l\t(%%a0)+,%%d1\n"                     /* this one */
        "\tmoveq\t#4,%%d7\n"
        "1:\tmoveq\t#0,%%d2\n"                         /* the long after (none after the fifth) */
        "\ttst.w\t%%d7\n"
        "\tjbeq\t2f\n"
        "\tmove.l\t(%%a0)+,%%d2\n"
        "2:\ttst.l\t%%d1\n"
        "\tjbeq\t3f\n"
        "\tmove.l\t%%d1,%%d3\n"
        "\tmove.l\t%%d2,%%d4\n"
        "\tadd.l\t%%d4,%%d4\n"                         /* X: the next long's first pixel */
        "\taddx.l\t%%d3,%%d3\n"                        /* the right neighbours */
        "\tmove.l\t%%d0,%%d4\n"
        "\tlsr.l\t#1,%%d4\n"                           /* X: the long before's last pixel */
        "\tmove.l\t%%d1,%%d5\n"
        "\troxr.l\t#1,%%d5\n"                          /* the left neighbours */
        "\tand.l\t%%d5,%%d3\n"
        "\tand.l\t%%d1,%%d3\n"
        "\tand.l\t(%%a1),%%d3\n"
        "\tand.l\t(%%a2),%%d3\n"
        "\tnot.l\t%%d3\n"
        "\tand.l\t%%d1,%%d3\n"
        "\tmove.l\t%%d3,(%%a3)\n"
        "3:\taddq.l\t#4,%%a1\n"
        "\taddq.l\t#4,%%a2\n"
        "\taddq.l\t#4,%%a3\n"
        "\tmove.l\t%%d1,%%d0\n"
        "\tmove.l\t%%d2,%%d1\n"
        "\tdbra\t%%d7,1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3)
        :
        : "d0", "d1", "d2", "d3", "d4", "d5", "d7", "memory", "cc");
}

// A near row: each byte ORed with its two neighbours, five longs
static void __attribute__((noinline)) surf_near_row(const u32 *c, u32 *o)
{
    register const u32 *a0 asm("%a0") = c;
    register u32 *a1 asm("%a1") = o;
    asm volatile(
        "\tmoveq\t#0,%%d0\n"
        "\tmove.l\t(%%a0)+,%%d1\n"
        "\tmoveq\t#4,%%d7\n"
        "1:\tmoveq\t#0,%%d2\n"
        "\ttst.w\t%%d7\n"
        "\tjbeq\t2f\n"
        "\tmove.l\t(%%a0)+,%%d2\n"
        "2:\tmove.l\t%%d1,%%d3\n"
        "\tmove.l\t%%d1,%%d4\n"
        "\tlsr.l\t#8,%%d4\n"
        "\tor.l\t%%d4,%%d3\n"
        "\tmove.l\t%%d1,%%d4\n"
        "\tlsl.l\t#8,%%d4\n"
        "\tor.l\t%%d4,%%d3\n"
        "\tmoveq\t#0,%%d4\n"
        "\tmove.b\t%%d0,%%d4\n"
        "\tror.l\t#8,%%d4\n"                           /* the long before's last byte, first */
        "\tor.l\t%%d4,%%d3\n"
        "\tmove.l\t%%d2,%%d4\n"
        "\trol.l\t#8,%%d4\n"
        "\tand.l\t#255,%%d4\n"                         /* the long after's first byte, last */
        "\tor.l\t%%d4,%%d3\n"
        "\tmove.l\t%%d3,(%%a1)+\n"
        "\tmove.l\t%%d1,%%d0\n"
        "\tmove.l\t%%d2,%%d1\n"
        "\tdbra\t%%d7,1b\n"
        : "+a"(a0), "+a"(a1)
        :
        : "d0", "d1", "d2", "d3", "d4", "d7", "memory", "cc");
}

// rows rows of a plane ORed with the rows d below (up: ascending, from a) or above (down:
// descending, a the end of the rows written): five longs a row
#define SN_OR5(m) m m m m m
static void __attribute__((noinline)) surf_or_sweep(PlaneWord *a, const PlaneWord *b, u16 rows, u8 down)
{
    register PlaneWord *a0 asm("%a0") = a;
    register const PlaneWord *a1 asm("%a1") = b;
    register u16 d1 asm("%d1") = (u16)(rows - 1);
    if (down)
        asm volatile("1:\n" SN_OR5("\tmove.l\t-(%%a1),%%d0\n\tor.l\t%%d0,-(%%a0)\n") "\tdbra\t%%d1,1b\n"
                     : "+a"(a0), "+a"(a1), "+d"(d1) : : "d0", "memory", "cc");
    else
        asm volatile("1:\n" SN_OR5("\tmove.l\t(%%a1)+,%%d0\n\tor.l\t%%d0,(%%a0)+\n") "\tdbra\t%%d1,1b\n"
                     : "+a"(a0), "+a"(a1), "+d"(d1) : : "d0", "memory", "cc");
}
#undef SN_OR5

// A zone row to the screen: zb (24 bytes, even) shifted left by sh, the water w taken out, into
// o -- five longs, each the long rotated by sh merged with the next under -1 << sh (cv_rows)
static const u32 surf_dry[5];
#define SZ_LONG "\tmove.l\t(%%a0)+,%%d7\n\trol.l\t%%d2,%%d7\n\teor.l\t%%d7,%%d6\n\tand.l\t%%d5,%%d6\n" \
    "\teor.l\t%%d7,%%d6\n\tmove.l\t(%%a2)+,%%d4\n\tnot.l\t%%d4\n\tand.l\t%%d4,%%d6\n" \
    "\tmove.l\t%%d6,(%%a1)+\n\tmove.l\t%%d7,%%d6\n"
static void __attribute__((noinline)) surf_zrow(const u8 *zb, u8 *o, const u8 *w, u16 sh)
{
    register const u8 *a0 asm("%a0") = zb;
    register u8 *a1 asm("%a1") = o;
    register const u8 *a2 asm("%a2") = w;
    register u16 d2 asm("%d2") = sh;
    register u32 d5 asm("%d5") = 0xFFFFFFFFUL << sh;
    asm volatile(
        "\tmove.l\t(%%a0)+,%%d6\n"
        "\trol.l\t%%d2,%%d6\n"
        SZ_LONG SZ_LONG SZ_LONG SZ_LONG SZ_LONG
        : "+a"(a0), "+a"(a1), "+a"(a2)
        : "d"(d2), "d"(d5)
        : "d4", "d6", "d7", "memory", "cc");
}
#undef SZ_LONG
#endif

// The rows of [a, z) a plane holds bits on, for the kernels to skip the rest.
static void surf_rows(const u8 *p, u8 a, u8 z, u8 *y0, u8 *y1)
{
    const PlaneWord *q;
    for (q = (const PlaneWord *)(p + (u16)a * SURF_PB); a < z && !(q[0] | q[1] | q[2] | q[3] | q[4]);
         a++, q = (const PlaneWord *)((const u8 *)q + SURF_PB)) ;
    for (q = (const PlaneWord *)(p + (u16)(z - 1) * SURF_PB); z > a && !(q[0] | q[1] | q[2] | q[3] | q[4]);
         z--, q = (const PlaneWord *)((const u8 *)q - SURF_PB)) ;
    *y0 = a < z ? a : RT_H; *y1 = a < z ? z : 0;
}

// The water plane for the window at (cx, cy): every kept tile's rows ORed in at their
// screen place, then its shore when an effect reads it. A diamond's row is 23 px at most and
// its low byte always empty (SURF_DIAMOND): a long per row (a byte and a long at an odd byte),
// unclipped away from the sides.
// The tiles of the window at (cx, cy) that reach the columns [ax, az) or the rows [ay, az2)
// ORed in whole (a whole window: ax 0, az RT_W); *y0, *y1 widened to the rows written.
// Returns the tiles ORed in.
static u16 surf_or_tiles(s16 cx, s16 cy, s16 ax, s16 az, s16 ay, s16 az2, s16 *y0, s16 *y1)
{
    Surf *s = surf;
    u8 *p = s->wet;
    u16 i, n = 0;
    for (i = 0; i < s->nwt; i++) {
        const SurfTile *w = &s->wt[i];
        s16 x = (s16)(w->x - cx), y = (s16)(w->y - cy), r = 0, re = w->rows, j0 = (s16)(x >> 3);
        u8 sh = (u8)(x & 7), *q;
        const u32 *m;
        if (x <= -32 || x >= RT_W || y <= -12 || y >= RT_H) continue;
        if (!((x + 32 > ax && x < az) || (y + re > ay && y < az2))) continue;
        if (y < 0) r = (s16)-y;
        if (y + re > RT_H) re = (s16)(RT_H - y);
        if (y + r < *y0) *y0 = (s16)(y + r);
        if (y + re > *y1) *y1 = (s16)(y + re);
        m = w->m + r;
        q = p + (u16)(y + r) * SURF_PB + j0;
        if (r >= re) continue;
        n++;
        if (j0 >= 0 && j0 <= SURF_PB - 4 - (j0 & 1)) {           // unclipped
#ifdef __m68k__
            surf_or_rows(m, q, (u16)(re - r), sh);
#else
            if (!(j0 & 1))                                       // even: one long (the plane's even)
                for (; r < re; r++, m++, q += SURF_PB) *(PlaneWord *)q |= SURF_NAT(*m >> sh);
            else                                                 // odd: a byte, then a long
                for (; r < re; r++, m++, q += SURF_PB) {
                    u32 h = *m >> sh;
                    q[0] |= (u8)(h >> 24); *(PlaneWord *)(q + 1) |= SURF_NAT(h << 8);
                }
#endif
        } else {
            for (; r < re; r++, m++, q += SURF_PB) {
                u32 h = *m >> sh;
                s16 j;
                for (j = 0; j < 4; j++, h <<= 8)
                    if ((u16)(j0 + j) < SURF_PB) q[j] |= (u8)(h >> 24);
            }
        }
    }
    return n;
}
static void __attribute__((noinline)) surf_cut(s16 cx, s16 cy)
{
    Surf *s = surf;
    s16 y0 = RT_H, y1 = 0;
    SZB(48); memset(s->wet, 0, SURF_PLANE); SZE(48);
    SZB(49); s->nvis = (u8)surf_or_tiles(cx, cy, 0, RT_W, 0, 0, &y0, &y1); SZE(49);
    surf_rows(s->wet, (u8)y0, (u8)(y1 > y0 ? y1 : y0), &s->wy0, &s->wy1);
    s->camx = cx; s->camy = cy; s->wet_ok = 1; s->near_ok = 0; s->edge_ok = 0;
}

// The plane slid by the camera's step (user 2026-12-15: an effect that vanishes while the
// camera scrolls is worse than a frozen one): the plane moves with the scene instead of being
// cut again (SURF_CUT_K), so the water effects draw on a pan frame. Each row is taken from
// its source row (dy) through a row with zeros either side, shifted by dx bits; the strips the
// step uncovers then get the tiles that reach them, ORed in whole (ORing a tile already there
// changes nothing). Only the source rows holding water are shifted, the others cleared. A step
// past the window is a cut. The shore and the near-water plane are made again once the camera
// stands (edge_ok, near_ok); their effects hold meanwhile.
static u16 surf_srow[(SURF_PB * 3 + 4) / 2];   // zeros, a row, zeros (u16: word aligned)
// n rows from src to d, each through surf_srow shifted by dx bits, both pointers then moved by
// `step` bytes (+-SURF_PB: the order that reads a source before its row is written)
static void __attribute__((noinline)) surf_slide_rows(u8 *d, const u8 *src, u16 n, s16 step, s16 dx)
{
    u8 *row = (u8 *)surf_srow + SURF_PB;
#ifdef __m68k__
    // per row: the source's five longs into surf_srow, then five longs out, each the long
    // rotated by sh merged with the next under -1 << sh (surf_zrow): ~550 cycles a row
    register u8 *a1 asm("%a1") = d;
    register const u8 *a2 asm("%a2") = src;
    register u8 *a3 asm("%a3") = row;
    register s16 d0 asm("%d0") = (s16)(2 * (dx >> 4));
    register u16 d1 asm("%d1") = (u16)(n - 1);
    register u16 d2 asm("%d2") = (u16)(dx & 15);
    register s16 d3 asm("%d3") = (s16)(step - SURF_PB);
    register u32 d5 asm("%d5") = 0xFFFFFFFFUL << (dx & 15);
#define SL_COPY "\tmove.l\t(%%a2)+,(%%a4)+\n"
#define SL_LONG "\tmove.l\t(%%a0)+,%%d7\n\trol.l\t%%d2,%%d7\n\teor.l\t%%d7,%%d6\n\tand.l\t%%d5,%%d6\n" \
    "\teor.l\t%%d7,%%d6\n\tmove.l\t%%d6,(%%a1)+\n\tmove.l\t%%d7,%%d6\n"
    asm volatile("1:\tmove.l\t%%a3,%%a4\n" SL_COPY SL_COPY SL_COPY SL_COPY SL_COPY
                 "\tlea\t0(%%a3,%%d0.w),%%a0\n"
                 "\tmove.l\t(%%a0)+,%%d6\n\trol.l\t%%d2,%%d6\n" SL_LONG SL_LONG SL_LONG SL_LONG SL_LONG
                 "\tadda.w\t%%d3,%%a1\n\tadda.w\t%%d3,%%a2\n\tdbra\t%%d1,1b\n"
                 : "+a"(a1), "+a"(a2), "+d"(d1)
                 : "a"(a3), "d"(d0), "d"(d2), "d"(d3), "d"(d5)
                 : "a0", "a4", "d6", "d7", "memory", "cc");
#undef SL_COPY
#undef SL_LONG
#else
    const u8 *b = row + 2 * (dx >> 4);   // even; then dx & 15 bits
    u16 sh = (u16)(dx & 15), j;
    for (; n; n--, d += step, src += step) {
        memcpy(row, src, SURF_PB);
        for (j = 0; j < SURF_PB; j++) {
            u32 w = (u32)b[j] << 16 | (u32)b[j + 1] << 8 | b[j + 2];
            d[j] = (u8)(w >> (16 - sh));
        }
    }
#endif
}
// A row is five longs: one movem of five zero registers (66 cycles a row with its lea and
// dbra) against a clr.l loop (~170); ~10k a pan frame at Orbonne's moat before.
typedef char SurfClearRow[SURF_PB == 20 ? 1 : -1];
static void surf_clear_rows(u8 *d, u16 n)
{
#ifdef __m68k__
    register u8 *a0 asm("%a0") = d;
    register u16 d0 asm("%d0") = (u16)(n - 1);
    if (!n) return;
    asm volatile("\tmoveq\t#0,%%d1\n\tmoveq\t#0,%%d2\n\tmoveq\t#0,%%d3\n\tmoveq\t#0,%%d4\n\tmove.l\t%%d1,%%a1\n"
        "1:\tmovem.l\t%%d1-%%d4/%%a1,(%%a0)\n\tlea\t20(%%a0),%%a0\n\tdbra\t%%d0,1b"
        : "+a"(a0), "+d"(d0) : : "d1", "d2", "d3", "d4", "a1", "memory", "cc");
#else
    PlaneWord *q = (PlaneWord *)d;
    for (n = (u16)(n * (SURF_PB / 4)); n; n--) *q++ = 0;
#endif
}
static void __attribute__((noinline)) surf_slide(s16 cx, s16 cy)
{
    Surf *s = surf;
    u8 *p = s->wet;
    s16 dx = (s16)(cx - s->camx), dy = (s16)(cy - s->camy), a, z, y0, y1;
    // A step past the window is a cut; so is one where the cut costs less: a slid row ~550
    // cycles, a cut ~1,300 a visible tile (its ~12 rows ORed in, surf_or_rows) and ~6k more
    // (the plane cleared): Gariland's canal, 18 tiles over 86 rows, pans ~23k cheaper by cuts
    if (dx <= -RT_W || dx >= RT_W || dy <= -RT_H || dy >= RT_H
        || s->nvis * 12 + 56 < (s->wy1 - s->wy0) * 5) { surf_cut(cx, cy); return; }
    // the rows [a, z) take the source rows holding water, the others are cleared; ascending
    // when the sources lie below, else descending: a source is read before its row is written
    a = (s16)(s->wy0 - dy); z = (s16)(s->wy1 - dy);
    if (s->wy0 >= s->wy1) a = z = 0;
    if (a < 0) a = 0;
    if (z > RT_H) z = RT_H;
    if (a >= z) a = z = 0;
    if (a < z) {
        if (dy > 0) surf_slide_rows(p + (u16)a * SURF_PB, p + (u16)(a + dy) * SURF_PB, (u16)(z - a), SURF_PB, dx);
        else surf_slide_rows(p + (u16)(z - 1) * SURF_PB, p + (u16)(z - 1 + dy) * SURF_PB, (u16)(z - a), -SURF_PB, dx);
    }
    surf_clear_rows(p, (u16)a);          // (after: the rows cleared were sources)
    surf_clear_rows(p + (u16)z * SURF_PB, (u16)(RT_H - z));
    y0 = a < z ? a : RT_H; y1 = a < z ? z : 0;
    surf_or_tiles(cx, cy, dx > 0 ? (s16)(RT_W - dx) : 0, dx < 0 ? (s16)-dx : dx > 0 ? RT_W : 0,
                  dy > 0 ? (s16)(RT_H - dy) : 0, dy < 0 ? (s16)-dy : dy > 0 ? RT_H : 0, &y0, &y1);
    surf_rows(p, (u8)(y0 < y1 ? y0 : 0), (u8)(y0 < y1 ? y1 : 0), &s->wy0, &s->wy1);
    s->camx = cx; s->camy = cy; s->wet_ok = 1; s->near_ok = 0; s->edge_ok = 0;
}

// The shore: water with a 4-neighbour that is not, from the plane just cut. A frame of its own
// after the cut's (the two together took the stop frame to 403-440k, 2026-12-12).
static void __attribute__((noinline)) surf_shore(void)
{
    Surf *s = surf;
    SZB(50);
    if (SURF_HAS_EDGE && s->edge) {
        PlaneWord *e = (PlaneWord *)s->edge;
        const PlaneWord *c = (const PlaneWord *)s->wet;
        u8 y, k;
        memset(e, 0, SURF_PLANE);
        for (y = s->wy0; y < s->wy1; y++) {
            const PlaneWord *row = c + (u16)y * (SURF_PB / 4);
            PlaneWord *o = e + (u16)y * (SURF_PB / 4);
#ifdef __m68k__
            surf_edge_row(row, y ? row - SURF_PB / 4 : surf_ones, y + 1 < RT_H ? row + SURF_PB / 4 : surf_ones, o);
#else
            u32 pv = 0, v = SURF_NAT(row[0]);  // a long a step (big-endian values), its neighbours'
            for (k = 0; k < SURF_PB / 4; k++) {    // edge bits carried across
                u32 nx = k + 1 < SURF_PB / 4 ? SURF_NAT(row[k + 1]) : 0, in;
                if (v) {
                    in = SURF_NAT((v << 1 | nx >> 31) & (v >> 1 | pv << 31)) & row[k];
                    if (y) in &= row[k - SURF_PB / 4];
                    if (y + 1 < RT_H) in &= row[k + SURF_PB / 4];
                    o[k] = row[k] & ~in;
                }
                pv = v; v = nx;
            }
#endif
#ifdef __m68k__
            (void)k;
#endif
        }
    }
    SZE(50);
    s->edge_ok = 1;
}

// Within 8 px of the water (mist and mirage over the water and its banks): the plane spread a
// byte sideways, then 1, 2 and 4 rows up and down (7 in all). Made once the camera stops, a
// step a frame (near_ok: the steps done, SURF_NEAR_DONE all): ~90k sideways, ~50k a pass.
#define SURF_NEAR_DONE 4
static void surf_near(void)
{
    Surf *s = surf;
    PlaneWord *n = (PlaneWord *)s->near;
    u8 y, d, lo, hi;
    if (!s->near_ok) {
        const PlaneWord *w = (const PlaneWord *)s->wet;
        memset(n, 0, SURF_PLANE);
        s->near_ok = s->wy0 < s->wy1 ? 1 : SURF_NEAR_DONE;
        for (y = s->wy0; y < s->wy1; y++) {   // sideways: a byte and its neighbours, 8 px
            const PlaneWord *c = w + (u16)y * (SURF_PB / 4);
            PlaneWord *o = n + (u16)y * (SURF_PB / 4);
#ifdef __m68k__
            surf_near_row(c, o);
#else
            u8 k;
            u32 pv = 0, v = SURF_NAT(c[0]);
            for (k = 0; k < SURF_PB / 4; k++) {
                u32 nx = k + 1 < SURF_PB / 4 ? SURF_NAT(c[k + 1]) : 0;
                o[k] = SURF_NAT(v | v >> 8 | pv << 24 | v << 8 | nx >> 24);
                pv = v; v = nx;
            }
#endif
        }
        return;
    }
    lo = (u8)(s->wy0 > 7 ? s->wy0 - 7 : 0);   // the rows the spread can reach
    hi = (u8)(s->wy1 + 7 < RT_H ? s->wy1 + 7 : RT_H);
    d = (u8)(1 << (s->near_ok - 1));          // up then down by d rows: a dilation, not a smear
    s->near_ok++;
    if (hi - lo > d) {
        u16 dw = (u16)d * (SURF_PB / 4), e = (u16)(hi - lo - d) * (SURF_PB / 4);
        PlaneWord *a = n + (u16)lo * (SURF_PB / 4);
#ifdef __m68k__
        surf_or_sweep(a, a + dw, (u16)(hi - lo - d), 0);
        surf_or_sweep(a + e + dw, a + e, (u16)(hi - lo - d), 1);
#else
        u16 i;
        for (i = 0; i < e; i++) a[i] |= a[i + dw];
        for (i = e; i; ) { i--; a[i + dw] |= a[i]; }
#endif
    }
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

// The window's table: per byte column c (scene byte b0 + c) and diagonal d, the byte whose
// pixels are the zone's when that diagonal's tile there is (two tiles at most in a byte).
// Each tile of a diagonal owns 2 HW pixels (surf_tile_at's q / (2 HW)): its span is set at
// once, a tile of the zone at a time (per pixel and diagonal it cost 1.2M cycles a window).
// In two halves (the diagonals' first then second half), a frame each.
static void surf_ztab(u8 rot, u8 zone, s16 b0, u8 second)
{
    u8 nd = (u8)(MAP_W + MAP_H), vw = (u8)(rot & 1 ? MAP_H : MAP_W), vh = (u8)(rot & 1 ? MAP_W : MAP_H);
    s16 d = second ? nd / 2 : 0, de = second ? nd : nd / 2, xw = (s16)(b0 << 3);
    if (!second) memset(surf->ztab, 0, (u16)SURF_COLS * nd);
    for (; d < de; d++) {
        s16 x0 = scene_x(rot, 0, d), a = (s16)(scene_x(rot, 1, (s16)(d - 1)) - x0), u, ue, lo;
        u = (s16)(d - vh + 1); if (u < 0) u = 0;
        ue = d < vw - 1 ? d : (s16)(vw - 1);
        lo = a > 0 ? (s16)(x0 - HW + 2 * HW * u - xw) : (s16)(x0 + HW - 2 * HW - 2 * HW * u - xw);
        for (; u <= ue; u++, lo = (s16)(a > 0 ? lo + 2 * HW : lo - 2 * HW)) {
            s16 p = lo, e = (s16)(lo + 2 * HW - 1), tx, tz;
            u8 c, ce, *t;
            if (e < 0 || p >= SURF_COLS * 8) continue;
            world_of(rot, u, (s16)(d - u), &tx, &tz);
            if (!surf_in_zone(zone, tx, tz)) continue;
            {                            // the water tops stay clear of a zone (2026-12-14: was the
                const Tile *wt = tile_at(tx, tz);   // wet plane's job, 2,000 bytes and the tiles)
                if (!wt || wt->water) continue;
            }
            if (p < 0) p = 0;
            if (e > SURF_COLS * 8 - 1) e = SURF_COLS * 8 - 1;
            c = (u8)(p >> 3); ce = (u8)(e >> 3);
            t = surf->ztab + (u16)c * nd + d;
            if (c == ce) { *t |= (u8)((0xFF >> (p & 7)) & (0xFF << (7 - (e & 7)))); continue; }
            *t |= (u8)(0xFF >> (p & 7));
            for (c++, t += nd; c < ce; c++, t += nd) *t = 0xFF;
            *t |= (u8)(0xFF << (7 - (e & 7)));
        }
    }
}

// Rows [r, r + n) of zone plane z for the window at (cx, cy): the depth's two pairs through
// the table (no water tile in it), shifted to the screen. Only the columns the depth row
// holds are read; the table walked a column (nd bytes) at a time.
static void __attribute__((noinline)) surf_zfill(u8 z, s16 cx, s16 cy, u8 r, u8 n)
{
    Surf *s = surf;
    u8 nd = (u8)(MAP_W + MAP_H), sh = (u8)(cx & 7);
    s16 b0 = cx >> 3, y = (s16)(cy + r);
    u16 s1 = DEPTH_STRIDE, s2 = (u16)(s1 + s1), s3 = (u16)(s2 + s1);
    u8 *o = s->zp[z] + (u16)r * SURF_PB, *zb = s->zbuf;
    const u8 *w2 = s->wet ? s->wet + (u16)r * SURF_PB : RT_NULL;
    for (; n; n--, y++, o += SURF_PB) {
        const u8 *t;
        u16 x0 = 0, w = 0;
        s16 c, c1;
        SZB(51); memset(zb, 0, SURF_ZBUF); SZE(51);
        SZB(52);
        if ((u16)y < SC_H) {
            DEPTH_ROW(y, t, x0, w);
            c = (s16)(x0 - b0); if (c < 0) c = 0;
            c1 = (s16)(x0 + w - b0); if (c1 > SURF_COLS) c1 = SURF_COLS;
            if (c < c1) {
                const u8 *e = t + b0 + c, *tab = s->ztab + (u16)c * nd;
                u8 *q = zb + c;
                u16 k = (u16)(c1 - c);
#ifdef __m68k__
                surf_zcols(e, tab, q, k, s1, s2, s3, nd);
#else
                do {
                    u8 v = 0, m, d;
                    if ((m = e[s1]) && (d = *e) < nd) v = (u8)(tab[d] & m);
                    if ((m = e[s3]) && (d = e[s2]) < nd) v |= (u8)(tab[d] & m);
                    *q++ = v; e++; tab += nd;
                } while (--k);
#endif
            }
        }
        SZE(52); SZB(53);
#ifdef __m68k__
        surf_zrow(zb, o, w2 ? w2 : (const u8 *)surf_dry, sh);
        if (w2) w2 += SURF_PB;
#else
        if (sh) { u8 rs = (u8)(8 - sh); for (c = 0; c < SURF_PB; c++) o[c] = (u8)(zb[c] << sh | zb[c + 1] >> rs); }
        else memcpy(o, zb, SURF_PB);
        if (w2) { for (c = 0; c < SURF_PB; c++) o[c] &= (u8)~w2[c]; w2 += SURF_PB; }
#endif
        SZE(53);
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
        if (n) { n--; continue; }
        n = (u16)(step - 1);
        view_of(rot, TILE_X[i], TILE_Z[i], &u, &v);
        s->zpts[z][s->nzpts[z]][0] = scene_x(rot, u, v);
        s->zpts[z][s->nzpts[z]][1] = (s16)(scene_y(u, v) - map_tiles[i].stand * (HU / 2) + 6);
        s->nzpts[z]++;
    }
}

// a SN_PAN particle effect's particles while the camera moves: one in so many (worst Gariland
// pan frame 342-358k, ti-cycles 2026-12-12)
#define SURF_PM3 (1u << (SURF_9 - SURF_9) | 1u << (SURF_9B - SURF_9) | 1u << (SURF_23 - SURF_9) \
                  | 1u << (SURF_25 - SURF_9) | 1u << (SURF_25B - SURF_9) | 1u << (SURF_27 - SURF_9) \
                  | 1u << (SURF_27B - SURF_9))   // one in three: 9 9b 23 25 25b 27 27b (a mask: the
                                                 // switch's cases cost 34 bytes more, 2026-12-17)
static u8 surf_pan_mul(u8 fx)
{
    u8 d = (u8)(fx - SURF_9);
    if (d < 16 && ((SURF_PM3 >> d) & 1)) return 3;
    switch (fx) {
    case SURF_9C: case SURF_37: case SURF_48: case SURF_66B: case SURF_36B: return 2;
    case SURF_33: return 4;
    case SURF_36: return 6;
    }
    return 1;
}

#include "surface_fx.inc"                 // the kernels and the effects

// ---------------------------------------------------------------- a frame
// After the scene's copy: the masks brought up to date within the budget, then the effects.
// `still`: the camera stands (the zones and the near-water plane are made only then).
static void surf_frame(void)
{
    Surf *s;
    u8 i, rot = st.rot, still, busy = 0, cut = 0, drawn = 0;   // busy: a mask step ran this frame (one a frame)
    u8 soft;
    if (surf_w != W || !W || surf_key != SURF_KEY()) { u8 ok; if (!SURF_COLD) return; SZB(40); ok = surf_begin(); SZE(40); if (!ok) return; W->left -= SURF_BEGIN_K; }
    s = surf;
    if (!s) return;
#if SURF_BASE
    if (!s->linked) return;              // its parts come in first (the door, surf_link)
#endif
#ifdef FFT_COMBAT_FX
    if (W->fx_sel) return;               // a spell: the plain view holds for the wash
#endif
    // THE GAME FIRST, THE EFFECTS WHENEVER THEY FIT (user 2026-12-14). Held -- no draw, no mask
    // step, the clock stopped -- only while a plate or menu is still being made or the view
    // turns. Through a key held (the cursor, a menu), an AI turn, a walk, the tile or target
    // choice and an action, the layer draws only what the frame's estimate still has room
    // for, the first effect included: it animates when the frame has the room and skips
    // otherwise (holding off through all of those cost the effects their animation; drawing
    // the first effect regardless cost the cursor over four enemies 19 dropped frames, the
    // AI's reach and glide 9 frames, the menu after a walk 5 frames, check_fluidity.py).
    // An AI turn is not one of them (user 2026-12-16: "c'est la même chose" as the cursor's
    // scroll): its effects draw on every frame, still or not, as when nobody plays.
    soft = (u8)(!st.ai && (rt_keys || st.mode == M_WALK || st.mode == M_TARGET
                || st.mode == M_AIM || st.mode == M_ACT));
    if (st.turn || !W->hud_ok) return;
    still = st.camx == s->lx && st.camy == s->ly;
    // A pan redraws the whole scene: a skipped effect vanishes until the camera stands (user
    // 2026-12-15: never hidden while scrolling, frozen beats hidden). So on a pan the first
    // effect draws whatever the estimate; the others still wait for their room.
    if (soft && still && W->left < (s16)s->draw_k) return;
    s->lx = st.camx; s->ly = st.camy;
    if (s->cap) {                        // the water tiles
        if (s->rot != rot || s->wi < MAP_N) {
            u8 ok;
            if (vbuf_rot != rot) return;
            SZB(41); ok = surf_tiles(rot, W->left > SURF_TILE_K ? W->left : SURF_TILE_K); SZE(41);
            s->wet_ok = 0;
            return;                      // the last tiles took this frame: the cut is the next one's
        }
        // A scroll: a pan frame is ~300k without effects (the scene's shift and the units, both
        // in asm) and a cut took the worst pans to 370k, so the plane is not cut while the
        // camera moves but slid with the scene (surf_slide): the plane's water effects keep
        // drawing. A plane never cut (wet_ok 0) waits for the camera to stand. Effects cut by
        // their tiles (SN_TILE, SN_PAN) need no plane, the SN_PAN ones lightened (surf_pan).
        if (!s->wet) ;
        else if (!still) {               // a pan: the plane slides with the scene (surf_slide)...
            if (s->wet_ok && SURF_PWET(s) && (s->camx != st.camx || s->camy != st.camy)) {
                SZB(42); surf_slide(st.camx, st.camy); SZE(42); W->left -= SURF_SLIDE_K;
            }
        }
        else if (!s->wet_ok || s->camx != st.camx || s->camy != st.camy) {
            SZB(42); surf_cut(st.camx, st.camy); SZE(42); W->left -= SURF_CUT_K; busy = cut = 1;
            s->zx = 0x7FFF;              // the zones take the water tops out of the new window
        } else if (SURF_HAS_EDGE && s->edge && !s->edge_ok && SURF_HAVE(shore)) { SURF_CALL(shore)(); W->left -= SURF_EDGE_K; busy = cut = 1; }   // the next frame
        if (SURF_HAS_NEAR && s->near && s->near_ok < SURF_NEAR_DONE && still && !busy && SURF_HAVE(near)) { SZB(43); SURF_CALL(near)(); SZE(43); W->left -= SURF_NEAR_K; busy = 1; }
    }
    if (SURF_HAS_ZPTS && s->zrot != rot && !busy && SURF_HAVE(zpts)) {
        s->zrot = rot; s->zx = 0x7FFF; busy = cut = (u8)(s->zpneed != 0);   // a cut's frame for the draws below
        SZB(44); for (i = 0; i < 3; i++) if ((s->zpneed >> i) & 1) SURF_CALL(zpts)(rot, i); SZE(44);
        if (busy) W->left -= SURF_ZPTS_K;
    }
    if (SURF_HAS_ZONE && s->zneed && SURF_HAVE(ztab)) {
        if (s->zx != st.camx || s->zy != st.camy) {
            s->zone_ok = 0; s->zone_i = 0; s->zrow = 0; s->ztab_i = 0xFF; s->ztab_h = 0; s->zx = st.camx; s->zy = st.camy;
        } else if (!s->zone_ok && still && vbuf_rot == rot && !busy && s->zrot == rot) {
            s16 budget = (s16)(W->left - (s16)s->draw_k);   // the draws below kept their room;
            if (budget < 1) budget = 1;                      // ...a step a frame all the same
            SZB(45);
            while (!s->zone_ok && budget > 0) {
                while (s->zone_i < 3 && !((s->zneed >> s->zone_i) & 1)) s->zone_i++;
                if (s->zone_i >= 3) { s->zone_ok = 1; break; }
                if (s->ztab_i != s->zone_i) {    // the table: two steps of their own
                    SZB(47); SURF_CALL(ztab)(rot, s->zone_i, st.camx >> 3, s->ztab_h); SZE(47);
                    if (s->ztab_h) { s->ztab_h = 0; s->ztab_i = s->zone_i; } else s->ztab_h = 1;
                    budget -= SURF_TAB_K; W->left -= SURF_TAB_K;
                    continue;
                }
                SURF_CALL(zfill)(s->zone_i, st.camx, st.camy, s->zrow,
                           (u8)(RT_H - s->zrow < SURF_ZROWS ? RT_H - s->zrow : SURF_ZROWS));
                budget -= SURF_ZONE_K; W->left -= SURF_ZONE_K;
                s->zrow = (u8)(s->zrow + SURF_ZROWS);
                if (s->zrow >= RT_H) { s->zrow = 0; s->zone_i++; }
            }
            SZE(45);
        }
    }
#if SURF_HAS_FALLS
    if (s->falls && SURF_HAVE(falls_cut)) {   // the falls: their window's lists once the camera stands
        struct SurfFalls_ *f = s->falls;
        f->fresh = 0;
        if (!still) f->ok = 0;
        else if ((!f->ok || f->rot != rot || f->cx != st.camx || f->cy != st.camy) && !busy && vbuf_rot == rot) {
            if (SURF_CALL(falls_cut)(f, rot, st.camx, st.camy)) f->fresh = 1; W->left -= SURF_FALLS_K; busy = cut = 1;
        }
    }
#endif
    for (i = 0; i < s->n; i++) {
#if SURF_BASE
        u8 fx = s->fx[i], k = s->nd[i], z = s->zone[i], tc = 0, ks = s->kc[i], kc = still ? ks : s->kp[i], pan = (u8)(!still && (k & SN_PAN));
#else
        u8 fx = s->fx[i], k = surf_needs(fx), z = s->zone[i], tc = 0, ks = surf_costs[fx], kc = still ? ks : surf_pcosts[fx], pan = (u8)(!still && (k & SN_PAN));
#endif
#if SURF_HAS_FALLS
        if (SURF_FALLS(fx) && !(s->falls && s->falls->ok && !s->falls->fresh)) continue;   // held while it moves
#endif
        if (!still && ((k & SN_TILE) || (pan && (k & SN_WPTS)))) { tc = 1; k &= (u8)~SN_WET; }   // a pan: its tiles
        else if (k & SN_TILE) { if (s->wet) k |= SN_WET; else tc = 1; }   // the plane, or its tiles
        if ((k & SN_WET) && !(s->wet && s->wet_ok && !cut)) continue;   // the cut's frame: the draw is the next one's
        if ((k & SN_EDGE) && !s->edge_ok) continue;   // a slid plane's shore waits for the camera to stand
        if ((k & SN_WPTS) && !s->npts) continue;
        if (SURF_HAS_ZPTS && (k & SN_ZPTS) && s->zrot != rot) continue;   // its anchors wait for a free frame
        if ((k & SN_NEAR) && !(s->near_ok == SURF_NEAR_DONE && still)) continue;
        if ((k & SN_ZONE) && !(s->zone_ok && still && s->zp[z])) continue;
        // A duo or trio, the camera standing: the first effect that goes on (catalogue order)
        // always draws; each alone stays under 360k (worst Gariland pan 352k, 24d). The others
        // draw only if the frame's estimate still has their room, a skipped one keeping its last
        // picture; the cut's frame counts as a first effect (a weather effect beside it took the
        // frame to 412-484k). While the camera moves the whole scene is redrawn, so a skipped
        // effect would vanish until it stands (user 2026-12-18, "dépop, repop"): every effect
        // draws, the battle-start draw keeping the set within SURF_PICK_PAN_LIMIT at its pan
        // prices (surface_pick.inc). Baked ones (0k) draw nothing. campaign/SURFACE_FX.md.
        if (ks) {
            if (still && (drawn || cut || soft) && W->left < (s16)kc) continue;
            drawn = 1;
        }
        surf_tc = tc; surf_pan = pan;    // ...lightened
        surf_pm = pan ? surf_pan_mul(fx) : 1;
#if SURF_BASE
        if (!s->hk.draw[i]) continue;    // (surf_link keeps only the effects a part draws)
        SZB(46); s->hk.draw[i](fx, z, i); SZE(46);
#else
        SZB(46); surf_draw(fx, z, i); SZE(46);
#endif
        surf_tc = surf_pan = 0; surf_pm = 1;
        s->shown++; SURF_DRAW_HOOK(i);
        W->left -= kc;
    }
    s->t++;
}
#define SURF_RESET() (surf = RT_NULL, surf_w = RT_NULL)
#define SURF_RAINING() (surf && surf->rain)   // the draw makes it rain (rain.inc, fft.c)
#define SURF_ACTIVE() (surf != RT_NULL)   // the layer runs: its draw decides the rain
// The map's white glints are left out of the frame (fft.c) when the set holds an effect drawn
// on plain water (SURF_NOGLINT, effects.GLINTLESS, user 2026-12-18: rings, rain, sparkles,
// steam, the caustics, the marsh... "c'est mieux si c'est uni"); the others, the bottoms
// included, keep them under (the water mock-ups' bases, x/studio-review/water10).
static u8 surf_dark(const Surf *s) __attribute__((unused));
static u8 surf_dark(const Surf *s)
{
    u8 i;
    for (i = 0; i < s->n; i++) if (SURF_NOGLINT(s->fx[i])) return 1;
    return 0;
}
#define SURF_DARK_WATER() (surf && surf_dark(surf))

#if !MOD_CORE && SURF_BASE
// THE BASE OF A PARTED BUILD. The door (surface_door.inc) copies in the parts the draw asked
// for (op 3: the a-th one's number), writes each block and entry in surf_box at the same index
// (op 5: where it is, from M),
// then op 4 binds them: each registers its masks and draws (surf_part), the effects whose part
// or mask did not come in (no RAM, no bank) are left out, and what a mask part makes at the
// start (the zones' height thirds, a forced spot's cells) is made.

static void __attribute__((noinline)) surf_link(void)
{
    Surf *s = surf;
    u8 k, i, j;
    for (k = 0; k < SURF_WANT; k++)
        if (surf_box.ent[k] && !surf_box.ent[k](0, s, &M)) surf_box.ent[k] = RT_NULL;   // (its own RAM: none)
    for (i = j = 0; i < s->n; i++) {     // an effect whose code or masks did not come stays out
        u8 fx = s->fx[i], k2 = surf_needs(fx), ok = !SURF_FX_PART[fx] || s->hk.draw[i];
        if ((k2 & SN_EDGE) && !s->hk.shore) ok = 0;
        if ((k2 & SN_NEAR) && !s->hk.near) ok = 0;
        if ((k2 & SN_ZPTS) && !s->hk.zpts) ok = 0;
        if ((k2 & SN_ZONE) && !s->hk.ztab) ok = 0;
        if (SURF_FALLS(fx) && !s->falls) ok = 0;
        if (SURF_FX_SPR[fx] && !s->hk.spr_rows) ok = 0;
        if (s->forced && SURF_SPOT(fx) && !s->cells[i]) ok = 0;
        if (!ok) continue;
        s->fx[j] = fx; s->zone[j] = s->zone[i]; s->cells[j] = s->cells[i]; s->hk.draw[j] = s->hk.draw[i]; j++;
    }
    s->n = j;
    surf_note(s);
    s->linked = 1;
    s->core = 0;
    s->pwet = 0;
    for (i = 0; i < j; i++) { s->nd[i] = surf_needs(s->fx[i]); s->kc[i] = surf_costs[s->fx[i]]; s->kp[i] = surf_pcosts[s->fx[i]]; s->core |= SURF_CORE(s->fx[i]); s->pwet |= SN_PWET(s->nd[i]); }
    // a part only the left-out effects needed gives its RAM back (and its hooks: op 1); a
    // layer left with nothing to draw gives everything back (the door frees the image)
    for (k = 0; k < SURF_WANT; k++) if (surf_box.blk[k]) {
        u8 p = s->want[k], used = 0;
        for (i = 0; i < j; i++) {
            u8 fx = s->fx[i], k2 = surf_needs(fx);
            if (SURF_FX_PART[fx] == p || (p == SURF_PART_EDGE && (k2 & SN_EDGE))
                || (p == SURF_PART_NEAR && (k2 & SN_NEAR)) || (p == SURF_PART_ZPTS && (k2 & SN_ZPTS))
                || (p == SURF_PART_ZONE && (k2 & SN_ZONE)) || (p == SURF_PART_SPOT && s->forced && SURF_SPOT(fx))
                || (p == SURF_PART_SPR && SURF_FX_SPR[fx]))
                used = 1;
        }
        if (used) continue;
        if ((u8 *)s->wt > surf_box.blk[k] && (u8 *)s->wt < surf_box.blk[k] + AC_N * UNIT_FB
            && surf_box.blk[k] == (u8 *)SURF_AC[SURF_AL]) continue;   // under the tiles (op 8): it stays
        if (surf_box.ent[k]) surf_box.ent[k](1, s, &M);
        surf_give(surf_box.blk[k]);
        surf_box.blk[k] = RT_NULL; surf_box.ent[k] = RT_NULL;
    }
    s->draw_k = 0;
    for (i = 0; i < j; i++) s->draw_k = (u16)(s->draw_k + surf_costs[s->fx[i]]);
    // ...and so does one left with baked effects alone (0k: already in the view): at Gariland
    // the draw's 4 kept its image, block and plane, 9.5 KB, for nothing drawn (2026-12-13)
    if (!s->draw_k && !s->rain) { surf_free(); return; }
    if (s->hk.heights) s->hk.heights();
}

// THE DOOR'S SETUP OPS (3, 5 to 8: surface_door.inc surf_load, surf_part_in and its loop), all
// run in the zone after op 1 with bit 1, before the heap copy: past surf_cold they cost the
// battle no heap (tools/module.py SURF_COLD; Gariland's battle-start draw missed 4 bytes when
// the VAT's folder grew by ten entries, 2026-12-20). Op 10 stays: it runs before op 1.
static u16 surf_setup_op(u8 op, u8 a) __attribute__((noinline));
static u16 surf_setup_op(u8 op, u8 a)
{
    switch (op) {
    case 3: return surf && !surf->linked && a < surf->nwant ? surf->want[a] : 0;   // the a-th part wanted
    case 7: return surf ? (u16)((u16)surf->asked << 8 | surf->n) : 0;   // named, kept (the door lends)
    case 8:                              // a part's a pose entries in the cache's tail: its first entry;
        // bit 7: the battle-start draw's part, given back within its frame (op 6), so it may
        // take any of the cache but one entry, tiles lent or not (2026-12-21: band 2's 4,784-
        // byte draw part no longer needs a heap block of its own)
        if (surf_lend && surf && surf->lent && SURF_AL == AC_N - surf->lent && a + surf->lent <= SURF_AC_BOTH) {
            // under the tiles (Dorter's 29c + 9c, 408 bytes short, 2026-12-27). They stay where
            // they are for good (lent 0: no view gives entries back), so the part is the tail's
            // first entry and surf_give, unchanged, returns the whole of it
            a += surf->lent; surf->lent = surf->lmax = 0;
            return surf_take(a);
        }
        return SURF_AL == AC_N && (a & 128 ? (u8)(a & 127) < AC_N
                                           : surf_lend && a <= SURF_AC_LEND) ? surf_take(a & 127) : 0;
    case 5:                              // (the layout the checks read in RAM: module.py)
        asm volatile("| SURF_LAYOUT n %0 fx %1 linked %2 nwant %3 want %4 slots %5 surf_size %6 tile_size %7 plane %8 zbuf %9 zpts %10 job_avail %11 wet %12 wet_ok %13 wy0 %14 camx %15 wt %16 nwt %17 t %18 shown %19" ::
                     "i"(__builtin_offsetof(Surf, n)), "i"(__builtin_offsetof(Surf, fx)),
                     "i"(__builtin_offsetof(Surf, linked)), "i"(__builtin_offsetof(Surf, nwant)),
                     "i"(__builtin_offsetof(Surf, want)), "i"(SURF_WANT), "i"(sizeof(Surf)),
                     "i"(sizeof(SurfTile)), "i"(SURF_PLANE), "i"(SURF_ZBUF), "i"(SURF_PTS * 4),
                     "i"(__builtin_offsetof(SurfPickJob, avail)), "i"(__builtin_offsetof(Surf, wet)),
                     "i"(__builtin_offsetof(Surf, wet_ok)), "i"(__builtin_offsetof(Surf, wy0)),
                     "i"(__builtin_offsetof(Surf, camx)), "i"(__builtin_offsetof(Surf, wt)),
                     "i"(__builtin_offsetof(Surf, nwt)), "i"(__builtin_offsetof(Surf, t)),
                     "i"(__builtin_offsetof(Surf, shown)));
        return (u16)((u8 *)&surf_box - (u8 *)&M);
    case 6:                              // the draw, by the part in surf_box.ent[0] (none: nothing)
        if (surf_pk == 1) { if (surf_box.ent[0]) surf_box.ent[0](0, (Surf *)&surf_job, &M); surf_pk = 2; }
        if (surf_box.blk[0]) surf_give(surf_box.blk[0]);   // (given back before the block is made)
        surf_box.blk[0] = RT_NULL; surf_box.ent[0] = RT_NULL;
        return 0;
    }
    return 0;
}

u16 mod_entry(u8 op, u8 a)
{
    switch (op) {
    case 1: surf_lend = a & 1; surf_cold_ok = a >> 1; surf_frame(); break;
    case 2: surf_free(); return 0;
    case 4: if (surf && !surf->linked) surf_link(); break;
    case 3: case 5: case 6: case 7: case 8:   // the door's setup ops: past surf_cold (no heap)
        return SURF_COLD ? surf_setup_op(op, a) : 0;
    case 9:                              // the image moved (zone -> its heap copy): the parts' M
        for (a = 0; a < SURF_WANT; a++) if (surf_box.ent[a]) surf_box.ent[a](2, surf, &M);
        return 0;
    case 10: {                           // the heap copy's size past M: the setup code is after it
        extern const char surf_cold[];   // (tools/module.py moves it there and checks no frame
        return (u16)(surf_cold - (const char *)&M);   // path reaches it but those guarded)
    }
    }
    if (surf_pk == 1) return 8;          // bit 3: the draw's part wanted (op 6), then op 1 again
    return surf ? (u16)(1 | surf->rain << 1 | (!surf->linked) << 2 | surf_dark(surf) << 4) : 0;   // bit 2: parts wanted, 4: no glints
}
#elif !MOD_CORE && defined(SURF_PICK_PART)
// THE DRAW'S PART: surface_pick.inc alone, on the job the base hands it (op 6).
u16 surf_part(u8 op, Surf *s, ModCtx *m) __attribute__((externally_visible));
u16 surf_part(u8 op, Surf *s, ModCtx *m)
{
    SurfPickJob *j = (SurfPickJob *)s;
    mod_mp = m;
    if (!op) {
        // the RAM rule's model (surface_pick.inc SurfPickRam): each effect's needs, its parts,
        // their sizes read from the banks' headers (surface_door.inc surf_part_in reads them so)
        static u8 needs[SURF_COUNT];
        static u16 psize[SURF_PARTS + 1];
        static const char bank[2][8] = { "ffsurf1", "ffsurf2" };
        SurfPickRam r;
        u8 k, f;
        for (k = 0; k < SURF_COUNT; k++) needs[k] = surf_needs(k);
        for (f = 0; f < 2; f++) {
            const u8 *h = rt_file(bank[f], RT_NULL);
            if (h) for (k = 0; k < RD16(h, 3); k++) {
                u16 n = (u16)(RD16(h, 2) + k);
                if (n <= SURF_PARTS) psize[n] = RD16(h + RD16(h, 5 + k), 1);
            }
        }
        r.avail = j->avail; r.nw = j->nw; r.surf = sizeof(Surf); r.tile = sizeof(SurfTile);
        r.plane = SURF_PLANE; r.ztab = j->ztab; r.zpts = SURF_PTS * 4; r.lend = j->lend;
        r.p_spr = SURF_PART_SPR; r.p_edge = SURF_PART_EDGE; r.p_near = SURF_PART_NEAR;
        r.p_zpts = SURF_PART_ZPTS; r.p_zone = SURF_PART_ZONE;
        r.needs = needs; r.part = SURF_FX_PART; r.spr = SURF_FX_SPR; r.psize = psize;
        surf_pick(j->b, j->wopt, j->scroll, j->seed, j->original, j->mopt, &j->o, &r);
    }
    return 1;
}
#elif !MOD_CORE && defined(SURF_PART)
// A PART: op 0 binds it to the battle (the base's context, the block) and registers its masks
// and the draws of the battle's effects it holds; op 1 gives back what it made.
u16 surf_part(u8 op, Surf *s, ModCtx *m) __attribute__((externally_visible));
u16 surf_part(u8 op, Surf *s, ModCtx *m)
{
    u8 i;
    if (op == 1) {                       // let go: what it made, the hooks it gave
#if SURF_HAS_FALLS
        if (s->falls) { free(s->falls); s->falls = RT_NULL; }
        s->hk.falls_cut = RT_NULL;
#endif
#if SURF_HAS_EDGE
        s->hk.shore = RT_NULL;
#endif
#if SURF_HAS_NEAR
        s->hk.near = RT_NULL;
#endif
#if SURF_HAS_ZPTS
        s->hk.zpts = RT_NULL; s->hk.heights = RT_NULL;
#endif
#if SURF_HAS_ZONE
        s->hk.ztab = RT_NULL; s->hk.zfill = RT_NULL;
#endif
#if SURF_HAS_SPR
        s->hk.spr_rows = RT_NULL;
#endif
        return 0;
    }
    if (op == 2) { mod_mp = m; return 1; }   // the base moved (surface_door.inc): its context
    mod_mp = m; surf = s;
#if SURF_DAT_EXT                          // the tables, archived after the parts (surface_parts.py)
    if (!(surf_dat = rt_file("ffsurf1", RT_NULL))) return 0;
    surf_dat += RD16(surf_dat, 4);
#endif
#if SURF_HAS_EDGE
    s->hk.shore = surf_shore;
#endif
#if SURF_HAS_NEAR
    s->hk.near = surf_near;
#endif
#if SURF_HAS_ZPTS
    s->hk.zpts = surf_zpts; s->hk.heights = surf_heights;
#endif
#if SURF_HAS_ZONE
    s->hk.ztab = surf_ztab; s->hk.zfill = surf_zfill;
#endif
#if SURF_HAS_SPR
    s->hk.spr_rows = surf_spr_rows;
#endif
#if SURF_HAS_SPOT
    if (s->forced) for (i = 0; i < s->n; i++) if (SURF_SPOT(s->fx[i])) s->cells[i] = surf_chimneys();
#endif
#if SURF_HAS_FALLS                       // the falls' lists for the worst window of any view
    {
        const u8 *src = RT_NULL;
        u8 sheet = 0, rope = 0;
        u16 cap[4], n;
        for (i = 0; i < s->n; i++) if (SURF_FALLS(s->fx[i])) {
            if (s->forced) s->cells[i] = surf_falls_src();
            if (s->cells[i]) { src = s->cells[i]; sheet |= s->fx[i] == SURF_59C; rope |= s->fx[i] == SURF_59E; }
        }
        if (src && (n = surf_falls_bytes(src, sheet, rope, cap)) && (s->falls = malloc(n)))
            surf_falls_init(s->falls, src, cap, sheet, rope);
        if (s->falls) s->hk.falls_cut = surf_falls_cut;
    }
#endif
    for (i = 0; i < s->n; i++) if (SURF_USE(s->fx[i])) s->hk.draw[i] = surf_draw;
    return 1;
}
#elif !MOD_CORE
// MOD_SURF's door (surface_door.inc): op 1 this frame's layer, 2 the block given back; it
// answers whether a block stands, so the resident gives the image back when none could be made,
// and (bit 1) whether the draw makes it rain.
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
    if (op == 1) surf_frame(); else surf_free();
    return surf ? (u16)(1 | surf->rain << 1 | surf_dark(surf) << 4) : 0;   // bit 1: rain.inc falls (the draw's rain), 4: no glints
}
#endif
