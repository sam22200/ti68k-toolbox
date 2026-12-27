// Final Fantasy Tactics, Magic City Gariland: isometric tech demo (README.md for the design).
// World tiles (x, z) are rotated into view tiles (u, v) for each of the four orientations; the
// scene of each orientation is the game's own textured map drawn on the PC (tools/extract.py)
// with the depth of its pixels, four ZX0-packed data files read in place. The current one is
// unpacked (during the turn that reaches it) and copied into a buffer larger than the screen
// (the reach rings are drawn there); every frame copies the camera's window and draws the
// units through a cover mask made from that depth.
// The rotation itself is animated with polygons projected at intermediate angles, each face in
// the mean grey of its pixels in the views (map.h).
#include "fft.h"
#include "tactical_grid.h"
#include "action_effect.h"
#include "surface_geometry.h"
#include "knockback_geometry.h"
#include "step_geometry.h"
#include "unit_card.h"
#include "choice_menu.h"
#include "weapon_panel.h"
#include "movement_rules.h"
#include "ct_recip.h"
#include "raw_stats.h"
#include <stdlib.h>
#include <string.h>
#ifdef FFT_REACH_CONTOUR
#include "contour.h"
#if MOD_CORE
static const u8 *contour_gfx;            // masks appended to the existing first view bank
#endif
#endif
#if defined(__m68k__) && defined(FFT_CONFIG) && !defined(RT_CYCLES)
#include <alloc.h>
#endif

#include "base.inc"
#ifdef FFT_CHAPTER
#include "identity_pool.h"
#if MOD_CORE || MOD_PART(MOD_BODY) || MOD_PART(MOD_SCENARIO)
#include "monster_ko.h"                 // MOD_BODY draws the KO poses (companion.inc)
#endif
#if MOD_CORE || MOD_PART(MOD_BODY) || MOD_PART(MOD_PARTY) || MOD_PART(MOD_SCENARIO)
#include "monster_body.h"               // MOD_BODY draws the wide bodies (companion.inc)
#endif
#endif

#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#include "contour_art.inc"
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
// The chapter executable is at TTPack's size limit, so the status pictograms and
// the two creatures are read in place from the same archive tail as the tables
// above instead of being compiled in. fft.h still declares the arrays; unused,
// they are dropped. The PC build keeps them, where size is free.
#ifdef FFT_STATUS_PICTO
#define picto_blob CONTOUR_REF_picto_blob
#define picto_of_sid CONTOUR_REF_picto_of_sid
#define charge_cycle CONTOUR_REF_charge_cycle
#endif
#ifdef FFT_CREATURE_BODY
#define chicken_gfx CONTOUR_REF_chicken_gfx
#define frog_gfx CONTOUR_REF_frog_gfx
#endif
#endif
#define ct_recip CONTOUR_REF_ct_recip           // archived; the headers' copies go unused
#define weapon_x CONTOUR_REF_weapon_x
#endif

#ifdef RT_CYCLES                        // zones under ti-cycles: 3 view copy, 4 units, 5 cursor
#include "../../tools/m68kbench/bench.h" // and HUD, 6 scene, 7 rotation frame, 8 view unpacking,
                                         // 9 an AI unit's thinking (a frame's step), 10 the new reach rings,
                                         // 11 a menu part, 12 a panel part, 13 the prediction,
                                         // 14 a banner's glyph
#ifndef FFT_CHECK_NO_ZONES               // a size-bound check keeps only its own zones
#define ZB(n) BENCH_BEGIN(n)
#define ZE(n) BENCH_END(n)
#else
#define ZB(n)
#define ZE(n)
#endif
#else
#define ZB(n)
#define ZE(n)
#endif

#if defined(FFT_MEASURE) && defined(RT_CYCLES)
static u32 frame_begin;
static u8 frame_stall;
#ifdef FFT_CINEMA
#define FRAME_SHOT() BENCH_SHOT(rt_dark)
#else
#define FRAME_SHOT()
#endif
#ifdef FFT_CHAPTER
#define FRAME_MODE() (st.open_stage ? st.open_stage + 32 : st.mode)
#else
#define FRAME_MODE() st.mode
#endif
#define FRAME_BEGIN() (frame_begin = BENCH_CYCLES, frame_stall = st.turn != 0)
// Keep profiling below the AMS 64K variable ceiling. All render exits share
// the marker code instead of inlining it repeatedly; production is unaffected.
static void __attribute__((noinline)) frame_end(void)
{
    BENCH_VALUE(((u32)frame_stall << 31) | ((u32)FRAME_MODE() << 24) | ((u32)st.act_t << 16) | (u16)rt_frame);
    BENCH_VALUE(BENCH_CYCLES-frame_begin);FRAME_SHOT();
}
#define FRAME_END() frame_end()
#else
#define FRAME_BEGIN()
#define FRAME_END()
#endif

#ifdef FFT_CHAPTER
#define AB_JP(b) RD16((const u8 *)(b)+8,0)
#else
#define AB_JP(b) ((b)->jp)
#endif

#if MOD_CORE                            // a module reaches them through its context (module.h)
#ifdef FFT_CHAPTER
u8 map_w, map_h, encounter_units;
u16 map_n; // validated chapter sizes and actor count
s16 sc_h, sc_top;
u16 sc_bytes=40,sc_plane;
#endif
#ifdef FFT_CHAPTER
State *battle_state;                    // State lives in RAM, not the near-limit packed image
#else
State st;
#endif
u8 *scene_l, *scene_d;
u8 scene_rot;
#endif
// the four views (fftv0..3, ZX0, read in place), unpacked one at a time into vbuf: light and
// dark planes, then twice (the frontmost pixels of each byte, then the next ones) their view
// diagonal and their mask (SC_PLANE each)
// DEPTH_ROW(y, t, x0, w): the depth row y: for x0 <= b < x0 + w, t[b] its depth, then the same
// byte of the mask, second depth and second mask DEPTH_STRIDE bytes apart; masks are 0 elsewhere.
#ifdef FFT_VIEW_SPLIT                   // the colours live in the scene buffer only
// Chapters: ragged depth (extract.ragged_depth): a DepthRow per scene row, then each plane as
// its rows' spans (the bytes holding mask bits, about half a row): ~18 KB, not 32 KB
typedef struct { u16 off; u8 x0, w; } DepthRow;   // off: the row's span start - x0
#define VIEW_BYTES FFT_CORE_DEPTH_MAX
#define DEPTH_ROW(y, t_, x0_, w_) do { const DepthRow *r_ = (const DepthRow *)vbuf + (y); \
    t_ = vbuf + r_->off; x0_ = r_->x0; w_ = r_->w; } while (0)
#define DEPTH_STRIDE vplane
#else
#define VDEPTH (vbuf + 2 * SC_PLANE)
#define VIEW_BYTES (6UL * SC_PLANE)          // 52,320 (Gariland 48,480): above a 16-bit int
#define DEPTH_ROW(y, t, x0, w) do { t = VDEPTH + (u16)((y) * SC_BYTES); x0 = 0; w = SC_BYTES; } while (0)
#define DEPTH_STRIDE SC_PLANE
#endif
#if MOD_CORE
static const u8 *views[4];
static const u8 *ugfx;                  // the units' frames (fftu, units.h), read in place
static const u8 *igfx;                  // portraits, names, marker and text (ffti)
#endif
#ifdef FFT_ACTOR_BANK
#define ACTOR_SLOTS (UNIT_CAPACITY + 2)  // bounded storage: units, an object, a blade
#define ACTOR_UNITS NUNIT
#define ACTOR_KEY(logical) RD16(ugfx, logical)   // ffoa/ffga: logical frame -> bank frame
#include "actors.h"
#endif
#ifdef FFT_CHAPTER
#if MOD_CORE
static const u8 *cdesc;                 // the chapter's descriptor (ffod, ffgd: chapter.h)
static const u8 *ko_gfx;                // optional chapter-owned fixed Dead poses, raw archive rows
static const u8 *body_gfx[MB_FILES];    // optional wide monster bodies, their gestures (monster_body.h)
static const u8 *flow_bank,*flow_ui;      // optional source-backed sequencing/results; reused ffmg icons
static const u8 *opening_story,*pgfx;
static void map_start(u8 after);
const Job *jobs; const Item *items; const Ability *abilities;   // shared archived tables
#ifdef FFT_CHAPTER
const u8 *common, *charge_ticks;
const char *job_names; const u8 *job_sets;                       // ffcj, every chapter's
#endif
const UnitDef *unit_defs;
static const u8 *cgfx;                  // the interface both chapters share (ffcu, ui_common.h)
#endif
#define UI_SHARED(s) (cgfx + UIC_##s)
#else
#define UI_SHARED(s) (igfx + UI_##s)
#endif
#if MOD_CORE
const Tile *map_tiles;                  // in ffti too: the map's tiles (extract.py) and the sloped
static const PlaneWord *sl_l, *sl_m, *sc_l, *sc_m;   // markers' planes (art.py), out of the program
#endif
#define sl_d sl_l                       // black and white: one plane for both
#define sc_d sc_l
#ifndef __m68k__
static u32 slope_pc[4 * SLOPE_ROWS];    // the PC's native copy (ffti is big-endian)
#endif
#if MOD_CORE
static const u8 *wgfx;                  // armed body poses and blades (fftw), read in place
static u8 *vbuf, vbuf_rot;
#ifdef FFT_COMBAT_FX
static u8 fx_act_end(void);             // fx_play.inc: the ordinary end, the wash is a hold
static u8 fx_tall(void);                // ...and the picture gets out of a tall effect's way
static u8 fx_sky_only(void);            // ...and whether it is sky, not a flat field
static u8 fx_wash_hold(void);           // ...which the action's clock waits out (fx_play.inc)
static u8 fx_washing(void);             // ...and whether the effect is on screen right now
static u8 fx_washes(void);              // ...and whether this ability holds the picture at all
static s16 fx_cam_rise(void);           // ...and how far the camera has climbed (Meteor)
#if defined(FFT_CHAPTER) && defined(FFT_FX_BAKED)
static void fx_parade_arm(void);        // ...an area cast presents its victims ONE AT A TIME
static u8 fx_parade_next(void);         // ...the clock rewound for the next of them
#else
#define fx_parade_arm() ((void)0)
#define fx_parade_next() 0
#endif
// The victim's pain, as ONE byte a frame: 0, or the tick of the wash it is on.
// It is read by `unit_pose` and `hit_flash`, which run once a UNIT a frame, and
// a function call there is not free -- computing it per unit cost 7,000 cycles a
// frame on a 13-actor board, measured, because it is enough to stop `unit_pose`
// being inlined into the unit pass. `fx_wash_hold` sets it once a tick instead.
static u8 fx_pain_on;
#endif
// Who keeps the white outline while an effect plays. The rule is the victim and
// nobody else: a unit's outline is what lifts it off the scenery, and when every
// unit wears one the eye cannot tell which of them the effect is landing on.
// Off by default; the draw is unchanged unless the build asks for it.
#if defined(FFT_COMBAT_FX) && defined(FFT_FX_PLAIN)
#define FX_PLAIN_UNIT(i) ((u8)(st.mode == M_ACT && (i) != st.tgt))
#else
#define FX_PLAIN_UNIT(i) ((void)(i), (u8)0)
#endif
#ifdef FFT_VIEW_SPLIT
static u16 vplane;                      // bytes of one plane of the unpacked ragged depth
#endif
#endif

#if defined(FFT_CHAPTER) && !defined(FFT_COMPACT_UI)
#define FFT_PACKED_PANELS
#endif
#if defined(FFT_CHAPTER) && defined(FFT_VIEW_SPLIT)
#define FFT_SHARED_ROTATION_WORK
#ifndef FFT_LEGACY_REACH_BACKUPS       // explicitly selected historical PC reference only
#define FFT_ARCHIVE_COLOURS
// The colour planes are banded and compressed (tools/band_views.py). FFT_RAW_VIEWS
// keeps the raw R4 control; the width-mask review has no banded form and keeps it too.
#if !defined(FFT_RAW_VIEWS) && !defined(FFT_EDGE_WIDTH_REVIEW)
#define FFT_BANDED_VIEWS
#define FFT_BAND_LZSA1                 // LZSA1, by columns (RC/RD: view_columns.inc)
#define BAND_SHIFT 5                   // 32 rows, one buffer of 2,816 bytes (view_format.h)
#define BAND_ROWS (1 << BAND_SHIFT)
#define BAND_BYTES ((u16)(2 * BAND_ROWS * SC_BYTES_MAX))
#endif
#endif
#endif
#ifdef FFT_REFERENCE_BK_ROWS
#if !defined(FFT_LEGACY_REACH_BACKUPS) || defined(__m68k__)
#error Expanded row pool is a historical PC oracle only
#endif
#define BK_N FFT_REFERENCE_BK_ROWS
#else
#define BK_N 128                        // historical row-pool limit
#endif
#if !defined(FFT_ARCHIVE_COLOURS) || !defined(FFT_TURN_LOWPOLY_NATIVE) || defined(FFT_CONFIG) || defined(FFT_FIXED) || defined(FFT_TEXTURE_PREVIEW) || defined(FFT_TURN_TEXTURE) || defined(FFT_EXPLORATION)
#define FFT_HALF_BUFFER
#endif
// Work memory, allocated with the scene (globals and statics are stored in the program file
// on the TI: -mno-bss, and the TI-89 refuses programs above 24 KB)
#define TW (RT_W / 2)                   // the rotation frames: half resolution
#define TH (RT_H / 2)
#define COVER_H UNIT_SH                // the shadow lies inside the sprite's box
#ifndef DOV_N
#define DOV_N 22                       // the Move's dots drawn again over the units, at most (20 on
                                       // Orbonne and Gariland; move-dots-test fails on a full list)
#endif
#define GLINTS 250                      // glints per phase at most (chapters: FFT_WATER_BANK)
#define HUD_ROWS 14                     // scratch rows for outlined action numbers (8-13)
#define PANEL_ROWS 29                   // portrait sets the height; level overlays its lower corner
#define PANEL_Y (RT_H - PANEL_ROWS)
#define FC_ROWS 9                       // the prediction: a white box, black frame, small font
#define FC_TAG 16                       // the target's reaction tag: bytes 16..25 of the same rows
                                        // (forecast_panel.inc), the box keeping bytes 4..15
#define PANEL_GAUGE_W 40                // MP + gap + 999/999 in the existing small font
#define TARGET_STATS_X (61 - PANEL_GAUGE_W - 2) // rounded gauge ends against the target portrait
#define WIN_ROWS 47                     // bottom-right menu / preview: tab plus six lines
// The window cache's two planes share each 30-byte row (a window is ORDER_WIDE = 112 px at
// most, 14 bytes): light in bytes 0-13, dark in 16-29. Whatever is drawn into it stays inside
// the window (make_window's limits), or one plane would spill into the other.
#define WIN_PLANE(p) ((u16 *)((u8 *)W->win + 16 * (p)))
#define SKILL_ROWS ((WIN_ROWS - 15) / 6) // framed action lists fit five rows, then scroll
#define SKILL_TOP (st.skill < SKILL_ROWS ? 0 : st.skill - SKILL_ROWS + 1)
#ifdef FFT_CHAPTER
#include "mime_state.h"
#endif
// Part of Work's layout, so a module and the core must agree on them whether or not
// monster_body.h is compiled in: the covered box rows a unit remembers, and the widest
// box row it keeps (64 columns plus the shift byte).
#define MB_CACHE_ROWS 32
#define MB_CACHE_BYTES 8
#ifdef FFT_CHAPTER
#include "body_blit.h"
// A body already shifted to its sub-word x is blitted on word boundaries instead of
// shifted again every frame: 7,299 cycles against 15,189 for a 32x28 body
// (ti68k-performance.md section 7). Eight slots at most, not one per unit, and only as
// many as the encounter places monsters: they sit past Work in the scene block
// (scene_replace), so a battle without monsters keeps their 4,992 bytes. A slot belongs
// to the first unit that claims it and keeps it, so those eight
// hit every frame; thirteen units sharing eight slots under any eviction would evict
// each one before its next use and hit nothing, and indexing the slots by unit number
// instead measured 58,000 cycles a frame worse. The rest take the ExtGraph path.
#define MB_SHIFT_ROWS 34                // every picture of every family fits (tallest 33)
#define MB_SHIFT_N 8
typedef struct {
    const u8 *g;                        // the picture these rows were composed from
    s16 x, y;                           // and where: the scenery in front follows from it
    u8 d, rot, flags, owner;            // depth, view, mirror/flash/wet, the unit + 1
    BodyRow row[MB_SHIFT_ROWS];
} BodyShift;
#endif
typedef struct {                        // a unit's cover mask, and its covered rows r0..r1
    s16 x, y;                           // among 2 .. UNIT_SH - 3 (r0 > r1: none)
    u8 depth, rot, r0, r1, wet;
    u16 cm[COVER_H];
#ifdef FFT_CHAPTER                      // what stands in front of a wide monster body's family
    s16 bx, by;                         // box, remembered per place: the box holds every pose,
    u8 bd, brot, b0, b1, bvalid;        // so a new picture reads nothing (monster_body.inc).
    u8 bc[MB_CACHE_ROWS][MB_CACHE_BYTES];   // rows b0..b1 of the box, when they fit
#endif
} Cover;
typedef struct { s16 x, y; u8 depth; } Feet;   // a unit's feet (unit_feet)
typedef struct { u8 *l, *d; s16 stride, ox, oy, x0, x1, y0, y1; } Dst;   // a drawing target
#ifdef FFT_SHARED_ROTATION_WORK
// The native rotation's scratch: polygon spans, the painter's sort, the projected grid.
#ifdef FFT_TURN_LOWPOLY_NATIVE
#define ROT_SPANS s16 span_l[RT_H + 8], span_r[RT_H + 8];
#else
#define ROT_SPANS s16 span_l[TH + 8], span_r[TH + 8];
#endif
#ifdef FFT_HALF_BUFFER
#define ROT_HALF u8 half[2][TW / 8 * TH];
#else
#define ROT_HALF
#endif
#ifdef FFT_ARCHIVE_COLOURS
#define ROT_SORT u8 count[256],key[MAP_NMAX];   // sort buckets/positions modulo256; all keys are clamped
#else
#define ROT_SORT u16 count[256];s16 key[MAP_NMAX];
#endif
#if defined(FFT_ARCHIVE_COLOURS) && !defined(FFT_TURN_TEXTURE) && !defined(FFT_EXPLORATION)
#define ROT_NBR u8 nbr[MAP_NMAX][4], wall[MAP_NMAX];  // each tile's +x -x +z -z neighbour (itself:
#else          // none) and the faces with a wall, made once a turn (turn_neighbours): 1,280 bytes of W->bg
#define ROT_NBR
#endif
#define ROT_FIELDS ROT_SPANS ROT_HALF ROT_SORT ROT_NBR \
    s16 gx[MAP_WMAX + 1][MAP_HMAX + 1], gy[MAP_WMAX + 1][MAP_HMAX + 1];
// Shipping chapters keep it in W->bg, the kept copy of the screen (3,668 of its 4,000
// bytes): a turn redraws every frame from the views, so the copy is invalid then anyway
// and is remade once the view stands (render: bg_ok and the effect's kept picture dropped
// when a turn is drawn). The textured and perspective turns use W->bg for their own points.
#if defined(FFT_ARCHIVE_COLOURS) && !defined(FFT_TURN_TEXTURE) && !defined(FFT_EXPLORATION)
#define FFT_ROT_IN_BG
typedef struct { ROT_FIELDS } RotScratch;
#endif
#endif
typedef struct {
#ifdef FFT_ACTOR_BANK
    ACTOR_FIELDS
#endif
#ifdef FFT_CHAPTER                      // the beats on the map (mapbeats.inc)
    char dialog[6][48];
    u8 dialog_n, dialog_w, dialog_h, dialog_next;
    u16 dialog_total, dialog_key, dialog_drawn;
    u8 dialog_white, dialog_part, dialog_face;
    s16 f2f[4], f2f_to[4];              // face to face (mapbeats.inc): each half's camera, left
    u8 f2f_on, f2f_beat;                // (x, y) then right, and where each glides; on: split;
                                        // the beat they were aimed for
#endif
    Cover cover[UNIT_CAPACITY];         // per unit, for its feet, its depth and the view
#ifdef FFT_CHAPTER
    BodyShift *bshift;                  // the shifted bodies kept between frames: bshift_n
    u8 bshift_n;                        // slots past Work, one per monster (scene_replace)
#endif
    u32 wcover[WEAPON_SH];              // the blade's cover, kept while its anchor stands
    s16 wx, wy;
    u8 wrot, wdepth;
#ifndef FFT_COMPACT_UI
    u8 blade_k[3];                      // one unique frame + 1 per swing phase; zero invalid
#ifndef FFT_PACKED_PANELS               // packed: with ai_reflect below, reset at each swing
    u32 blade[3][3][WEAPON_SH];         // three decoded blades, big-endian bytes on both hosts
#endif
#endif
    Feet feet[UNIT_CAPACITY];           // its feet (unit_feet) for its tile and the
    u16 feet_k[UNIT_CAPACITY];           // view (cell | rot << 8 | 0x8000; 0: none)
#ifndef FFT_SHARED_ROTATION_WORK
#ifdef FFT_TURN_LOWPOLY_NATIVE
    s16 span_l[RT_H + 8], span_r[RT_H + 8];
#else
    s16 span_l[TH + 8], span_r[TH + 8];
#endif
#ifdef FFT_HALF_BUFFER
    u8 half[2][TW / 8 * TH];
#endif
#endif
    u8 from[MAP_NMAX];
#ifndef FFT_TABLES_ARCHIVED
    u16 dbl[256];                       // byte -> its bits doubled
#endif
    u8 order[MAP_NMAX];
#ifndef FFT_SHARED_ROTATION_WORK
    u16 count[256];
#endif
#ifdef FFT_WATER_BANK
    const u8 *puddle[4];                // archived even-x/2,y pairs; no decoded glint arrays
#else
    struct { s16 x, y; } glint[4][GLINTS];  // the water's glints of each phase (scene pixels)
#endif
    u8 glints[4];
#ifndef FFT_SHARED_ROTATION_WORK
    s16 key[MAP_NMAX], gx[MAP_WMAX + 1][MAP_HMAX + 1], gy[MAP_WMAX + 1][MAP_HMAX + 1];
#endif
#ifdef FFT_COMPACT_UI
    // No backing tactical panels in the bounded camera renderer. Its full-UI render
    // entry point is excluded below; legacy panel helpers are never called.
    u16 (*hud)[HUD_ROWS * RT_PBYTES / 2];
    u16 *win;
#else
#ifdef FFT_PACKED_PANELS
    u16 hud[1][HUD_ROWS * RT_PBYTES / 2]; // black text scratch needs one plane
#else
    u16 hud[2][HUD_ROWS * RT_PBYTES / 2];   // outlined panel text (0-6) / action numbers (7-13)
#endif
    u16 win[WIN_ROWS * RT_PBYTES / 2];   // bottom-right menu / preview cache, both planes (WIN_PLANE)
#endif
    u16 win_k[3]; u8 win_w, win_h, win_n, win_m;   // win_w: pixel width; mode, moved | acted << 1 (M_ACTS: no ability
                                        // known; M_ACT: the ability), unit;
                                        // its width in words, its rows; its part to draw next
                                        // its parts (the box, a line each; win_n == win_m: drawn)
#ifdef FFT_COMPACT_UI
    u16 (*forecast)[FC_ROWS * RT_PBYTES / 2];
#else
    u16 forecast[3][FC_ROWS * RT_PBYTES / 2]; // the prediction's box, 160 wide, above the arrow
#endif
    u16 pan_k[2][6], pan_fk[2][6];      // unit, HP, MP, level, maxima: being made, shown
    u16 fc_key;                         // target (four bits), then ability+1 (zero: Attack)
    u8 pan_n[2], pan_f[2], pan_ok[2];   // parts made (cutout portrait, name, HP, MP, level), the
                                        // buffer shown, one shown
    u8 tag_w[2], tag_ok;                // the tags' widths, made
    u8 hud_ok;                          // every panel and menu due this frame drawn (tests)
    u8 arrow[4][2][8];
#ifdef FFT_CHAPTER
    // Status/dialogue storage aliases the idle tactical portrait cache below.
#elif defined(FFT_COMPACT_UI)
    u16 status[2][800];                 // fixed inspection FWork only; no full-screen Status
#else
    u16 status[2][RT_PSIZE / 2];        // full-screen Status, assembled a line per frame
#endif
    u8 status_i, status_page, status_n;
    u8 status_col, status_row, status_info;
    s16 ring_y0, ring_y1;               // the scene rows the reach rings are on
    s16 drop_y0, drop_y1;               // the rows still to put back (rings going)
    u8 from_who;                        // whose reach W->from holds the steps of (+ 1; 0: none)
    u16 ring_i;                          // next reach tile; MAP_N: all drawn
    s16 ring_x0, ring_x1;               // the union the finished pass patches (rings spread)
    u8 ring_patch;                      // the union is composed and waits for its own frame
    u8 reach_wait;                      // whose Move reach is still spreading (+ 1; 0: none)
    u8 reach_go;                        // 0: not started yet, 1: spreading, 2: done, rings next
    u8 reach_pre, pre_idle, pre_seq;    // whose Move reach st.reach holds (+ 1) and hl_seq then
                                        // (any other reach bumps it), made while the turn menu
                                        // waited; that menu's idle frames (reach_prepare)
    u8 ring_bits[(MAP_NMAX + 7) / 8], ring_style; // last completed visual reach, not its costs
#ifdef FFT_REACH_CONTOUR
    // The Move's dots a unit's box overlaps, farthest first, drawn again over the units
    // (dots_over_units): scene x | 1 when inverted (a dot's x is even: scene_x's multiples of
    // HW, less HW), y
    struct { s16 x, y; } dov[DOV_N];
    u8 dov_n;
#endif
    u32 cur_m[24];                      // the cursor's mask, dashed where the view is in front
    u16 cur_k;                          // of it, for this tile | rot << 8 | 0x8000 (0: none)
    u32 num[3][2][7];                   // an attack's number (or Miss), the EXP and the JP its user
    u8 num_w[3], num_ok;                // earned: black, its white outline; their widths; drawn (bits)
    u8 end_n;                           // M_END: the results' next line to draw
    u8 bn_end, bn_t0[2];                // banner end and each line's first reveal frame
    u16 morph_g[4][UNIT_SH];           // one animated KO/object frame, shared across draws
    u8 dcg[4][2][7];                    // the death counter's digits: black, mask (8 wide)
    // the movement spread (spread_start, spread_go): its tiles to go on from by cost & 3, where it
    // stands; the mover's enemies' tiles; each tile's x, z, standing height, height out of it
    // (water: its surface), 1 walkable | 2 water; the moves out of each tile (edges()), for Jump ej
    CoreNavSearch nav;
    u8 blk[MAP_NMAX];
#ifdef FFT_CHAPTER
    u8 grid_row[MAP_HMAX];
    const u8 *surface;                 // archived source columns, independent of compact nodes
    const CoreGrid *grid;               // NULL: current dense lower-floor descriptor
    const u8 *node_x,*node_z;           // map-owned coordinate planes; source indices stay separate
#endif
#if !defined(FFT_TABLES_ARCHIVED) && !defined(FFT_CHAPTER)   // chapters: the descriptor's NODE_XZ
    u8 tx[MAP_NMAX], tz[MAP_NMAX];
#endif
    u8 hs[MAP_NMAX], hl[MAP_NMAX], hw[MAP_NMAX];
    #ifdef FFT_CHAPTER
    u8 *eg, (*via)[4], edge_shift;      // two bytes/link plus four cached first neighbors
#else
    u8 eg[MAP_NMAX][32], evia[MAP_NMAX][16];
#endif
    u8 en[MAP_NMAX], ej, surface_flags;
#ifdef FFT_CHAPTER
    u16 top[MAP_NMAX];             // map-56 towers exceed 255 source height units
#else
    u8 top[MAP_N];              // a tile's column for a projectile (FFT: its height x 12);
#endif
#if !defined(FFT_TABLES_ARCHIVED)
    u8 col[MAP_WMAX * 28], row[MAP_HMAX * 28];    // world x, z -> the tile's column, z * MAP_W
#endif
    // the AI (fft.c § the AI): per tile the sets (1: can stop there, 2: to act from), the danger,
    // the steps from the focus, what stepping there gives; the tiles to act from
    // in map order and safest first; the ranking; the usable abilities, the unit's thinking step
#ifdef FFT_PACKED_PANELS
    // Status/equipment rendering and AI planning never own this storage together.
    // Keep the equipment draft/list and all movement/deferred state outside it.
    union {
        u16 status[2][RT_H * RT_PBYTES / 2];
        struct {
            u8 ai_m[MAP_NMAX],ai_prox[MAP_NMAX];
            u16 ai_turn_ticks[UNIT_CAPACITY];
            u16 ai_weapon_value[9][UNIT_CAPACITY];
            s16 ai_weapon_bonus[9][UNIT_CAPACITY];
            u8 ai_weapon_kind[UNIT_CAPACITY],ai_weapon_at;
            union {u16 ai_melee_mask[MAP_NMAX];u8 edge_ceiling_other[2][MAP_NMAX];};
            u16 ai_melee_at,ai_weapon_left;
            union {u8 ai_dist[MAP_NMAX];AreaAi area_ai;AreaUi area_ui;};
            AbId ab;u16 ab_k;u8 ab_n,ab_all,ai_traj;u16 ab_done;AiAct ab_best;
            union {s16 ai_gain[MAP_NMAX];AreaImpact area_impact;};
            union {s16 ai_key[MAP_NMAX];u8 edge_ceiling[2][MAP_NMAX];};
            u8 ai_ord[MAP_NMAX];AiAct ai_rank[8];
            AbId ai_list[1+SET_N];
            u8 ai_n,ai_nab,ai_k,ai_a,ai_self,ai_focus,ai_c0,ai_c1,ai_retreat;
            u8 ai_er,ai_ar,ai_ranged,ai_weapon;u16 ai_use;s16 ai_base;
            s16 ai_panel_bonus[9][UNIT_CAPACITY];
            u16 ai_panel_left;u8 ai_panel_at,ai_reflect_hands;
            // The blades of the swing being drawn (weapon_frame): only AI weapon planning
            // writes ai_reflect and Status/equipment/beats the panels, none of them during
            // a swing, and action_pose_start empties blade_k (1,296 bytes of Work).
            union {u8 ai_reflect[MAP_NMAX][7];u32 blade[3][3][WEAPON_SH];};
            s16 ai_proc_gain[2][UNIT_CAPACITY];
            u8 ab_j,ab_self,ab_walk;
        };
    };
    u16 nature_units,nature_pending,rebuild;
    u8 move_kind,move_who,move_status,move_weather,move_code,move_job;
    u8 ai_tt[UNIT_CAPACITY],ai_tu[UNIT_CAPACITY];
    u8 ai_grid[MAP_NMAX];u16 ai_no; // equipment picker survives full-screen painting
#else
    u8 ai_m[MAP_NMAX], ai_prox[MAP_NMAX];
#ifdef FFT_CHAPTER
    u16 nature_units;                   // source monster actor mask, rebuilt at cold boundaries
    u16 ai_turn_ticks[UNIT_CAPACITY];        // next-turn clock estimates, fixed during one plan
    u16 ai_weapon_value[9][UNIT_CAPACITY]; // actor/target scalar cache; origin-independent
    s16 ai_weapon_bonus[9][UNIT_CAPACITY]; // drain and conditional utility, prepared with the scalars
    u8 ai_weapon_kind[UNIT_CAPACITY],ai_weapon_at;
    union {u16 ai_melee_mask[MAP_NMAX];u8 edge_ceiling_other[2][MAP_NMAX];};
    u16 ai_melee_at; // weapon obstruction at each origin; projectile cursor also carries a slot
    u16 ai_weapon_left;                 // ordinary plus learned Charge rows to prepare
    u16 nature_pending;                 // scalar post-impact request, drained after the owner returns
    u16 rebuild;                        // deferred derived stats; drained after overlay returns
    u8 move_kind,move_who,move_status,move_weather,move_code,move_job; // prepared graph capability/cache key
#endif
#ifdef FFT_CHAPTER
    // Focus search is finished before candidates; reclaim only its idle storage.
    union {u8 ai_dist[MAP_NMAX];AreaAi area_ai;AreaUi area_ui;};
#else
    u8 ai_dist[MAP_NMAX];
#endif
    u8 ai_tt[UNIT_CAPACITY], ai_tu[UNIT_CAPACITY]; // targets: tiles, units
    AbId ab; u16 ab_k; u8 ab_n, ab_all, ai_traj; // the ability being tried: its next origin, its targets,
    u16 ab_done;                        // no target used up, a trajectory just checked; the
    AiAct ab_best;                      // targets used up, its best so far
#ifdef FFT_CHAPTER
    union {s16 ai_gain[MAP_NMAX];AreaImpact area_impact;};
#else
    s16 ai_gain[MAP_NMAX];
#endif
    union {s16 ai_key[MAP_NMAX];u8 edge_ceiling[2][MAP_NMAX];}; // graph scratch is idle during planning
    u8 ai_grid[MAP_NMAX], ai_ord[MAP_NMAX]; u16 ai_no;
    AiAct ai_rank[8];
    AbId ai_list[1 + SET_N]; u8 ai_n, ai_nab, ai_k, ai_a, ai_self, ai_focus, ai_c0, ai_c1, ai_retreat;
    u8 ai_er, ai_ar, ai_ranged;         // its shortest reach on an enemy, an ally; a ranged ability
    u8 ai_weapon;                       // its weapon's reach (WEAPON_REACH: 1, a bow farther)
    u16 ai_use;                         // the units the ability is worth using on (bits)
    s16 ai_base;                        // the fallback tile's score: to beat
#endif
    u8 frz, frz_n, hold;                // a unit thinking: the camera has settled (it thinks
    u8 help;                            // ([MODE]'s menu help, CHOICE_MENU.md rule 10: the padding
                                        // byte before frz_h, so sizeof(Work) does not move)
    u32 frz_h;                          // then), its frames so far, one more frame not drawn,
    u32 bg[2][RT_H * RT_W / 32];        // the scene as the screen shows it (copy_view's), from
    s16 bg_x, bg_y;                     // this camera and scene version (bg_ok): copied to the
    u16 bg_ver;                         // screen without shifts while the camera stands still;
    u8 bg_ok, bg_part, bg_drawn;        // valid cache, next quarter, actually used this frame
#ifdef FFT_COMBAT_FX
    u8 fx_sel;                          // combat-effect focus, packed into the padding byte
                                        // this struct already had: sizeof(Work) must not move,
                                        // MOD_SIG is derived from it and the built module
                                        // images would be refused (module.h)
#endif
    u8 drop_wait, hud_wait, bg_wait;    // frames the rings going, a HUD part, the copy, the cursor's
    u8 cur_wait;                        // dashes waited for room
    u16 fh_k, fhh_k; s16 fhh_r; u8 fh_r; // fx_baked_has's and fxb_headroom's last ability + 1 and
                                        // answer: each a VAT search of the effect index
    AbId ak_ab; u16 ak_f; u8 ak_t, ak_r; // aim_ok's last answer (ability, frame, target + 1): the
                                        // HUD asks it every frame of an aim, and MOD_TURN, its
                                        // module, then evicted MOD_SCREENS (the AI's pace) and back
    u8 ord[UNIT_CAPACITY], ord_n;       // game_render's draw order of the last frame and its count
    s16 left, upd_k;                    // the frame's budget left for optional work, the update's
                                        // heavy work this frame (k cycles)
                                        // the last one's checksum
#ifdef FFT_CHAPTER
    CastBatch cast;                     // one owned packet through root impact/response drain
#endif
    // last: the big HUD caches (the fields above keep 16-bit offsets)
#ifdef FFT_COMPACT_UI
    u16 (*pan)[2][3][PANEL_ROWS * RT_PBYTES / 2];
    u16 (*tag)[3][7 * RT_PBYTES / 2];
#else
#ifdef FFT_PACKED_PANELS
    u16 pan[2][2][PANEL_ROWS * RT_PBYTES / 2]; // ten-byte L/D/mask slots,30-byte pitch
#elif defined(FFT_CHAPTER)
    union {
        u16 status[2][RT_H * RT_PBYTES / 2];
        u16 pan[2][2][3][PANEL_ROWS * RT_PBYTES / 2];
    };
#else
    u16 pan[2][2][3][PANEL_ROWS * RT_PBYTES / 2]; // per side, two 80-wide planes and opacity masks:
                                        // the one shown, the one being made (scene shows through)
#endif
#ifdef FFT_PACKED_PANELS
    u16 tag[2][7 * RT_PBYTES / 2];
#else
    u16 tag[2][3][7 * RT_PBYTES / 2];   // "Enemy" / "Guest" above a portrait, made once
#endif
#endif
#ifdef FFT_VIEW_SPLIT
    // The view's colours of the scene rows the reach rings were drawn on, kept before a ring
    // changes them (the colours are no longer kept whole: VIEW_BYTES)
    #ifndef FFT_ARCHIVE_COLOURS
    u8 bk_of[SC_HMAX];                     // a row's slot (0xFF: the row is still the view's)
    u8 bk_row[BK_N], bk_n, bk_over;     // each slot's row; slots used; rings past the backup
    #else
    u8 bk_n,bk_over;                   // diagnostic cold-reload control; no row capacity limit
    #endif
#ifdef FFT_SHARED_ROTATION_WORK
    // Native rotation scratch; the historical control aliases its row pool here.
    #ifndef FFT_ARCHIVE_COLOURS
    union {
    u8 bk[BK_N][2][SC_BYTES_MAX] __attribute__((aligned(2)));
    #endif
    #ifndef FFT_ROT_IN_BG
        struct { ROT_FIELDS };
    #endif
    #ifndef FFT_ARCHIVE_COLOURS
    };
    #endif
#else
    u8 bk[BK_N][2][SC_BYTES_MAX] __attribute__((aligned(2)));
#endif
#endif
#ifdef FFT_CHAPTER
    MimeState mime;                      // cold imitation queue; no separate allocation
    WeaponPanel weapon_panel;           // frozen occupants of one selected weapon panel
    u8 preview_target,preview_count;     // pure recipient/card output; no unit-state cache
    u8 direct_from,direct_to,direct_hit;  // a direct-targeting cast's or action's recipient (255: terrain)
#ifndef FFT_PACKED_PANELS
    s16 ai_panel_bonus[9][UNIT_CAPACITY];
    u16 ai_panel_left;u8 ai_panel_at,ai_reflect_hands;
    u8 ai_reflect[MAP_NMAX][7];           // two receiver+1 nibbles per origin row
    s16 ai_proc_gain[2][UNIT_CAPACITY];   // expected spell utility after a reflected weapon hit
#endif
    u16 edge_at;u8 edge_phase,edge_jump; // resumable graph construction before AI search
    u32 edge_sig;                      // what the built graph was built from (edge_signature)
#ifndef FFT_PACKED_PANELS
    u8 ab_j,ab_self,ab_walk;           // resumable scalar origin/target cursor
#endif
    MoveConfig move_config;            // survives an overlay replacement between graph slices
    // Cold persistence belongs last: preserve measured renderer/cache field offsets.
    u8 permanent_base[UNIT_CAPACITY][2]; // initial Brave/Faith, retained through battle effects
    u8 move_post,move_owner,trap_message; // committed movement's resumable cold settlement
    const u8 *goal;                     // cold FGO1 route entry, borrowed from archive
    u16 guest_key[FFT_CORE_UNIT_MAX];    // stable IDs; encounter slots are transient
    // The surface effects shown (written by MOD_SURF when its set installs, surface.inc
    // surf_note; read by the Settings' list, config.inc): count, weather (0xFF none), bit 7
    // written | bit 1 night | bit 0 rain.inc, then the catalogue numbers (SURF_MAX 8)
    u8 surf_seen[3 + 8];
    // each walking step's profile, made with its path (path_menu.inc, step_profile.h): bits 7-6
    // walk / hop / direct move, bits 5-0 the hop's peak; the walk reads it every frame
    u8 path_step[PATH_MAX];
    // a monster attacker's gesture (monster_body.inc): its unit + 1, its own clock from
    // ACT_WIND, the tick the action waits for, its ticks front and back
    u8 body_who,body_t,body_need,body_ticks[2];
    u8 gest[5],gest_wrap,gest_blow;     // a human attacker's gesture on that clock (gesture_start.inc)
#else
    u8 ab_j,ab_self,ab_walk;
#endif
} Work;
#if defined(__m68k__) && defined(FFT_CHAPTER) && MOD_CORE
// malloc's hidden handle also belongs to the maximum AMS heap block.
typedef char SceneWorkFitsAmsBlock[(SC_BUFFER_BYTES+sizeof(Work)+MB_SHIFT_N*sizeof(BodyShift)+2UL<=65520UL)?1:-1];
#endif
#ifdef FFT_ROT_IN_BG
typedef char RotScratchFitsBg[sizeof(RotScratch) <= sizeof(((Work *)0)->bg) ? 1 : -1];
#endif
#ifdef FFT_CHAPTER
// What nav_reserve(MAP_N, 2) takes for the map that is loaded: 16 + 4 bytes a node. It is
// not reserved at the worst case any more (bootstrap_files.inc), so the guard counts the
// same thing the battle allocates; MAP_NMAX is only the ceiling the buffer may grow to.
// ...and never less than a combat effect's SECOND PART, which is unpacked into
// this very buffer (fx_baked.inc, pool block 1). Its size is a contract with
// the exporter -- campaign/Makefile's FX_POOL quotes it -- and not whatever the
// loaded map happens to need: Orbonne's 140 nodes give 2,800 bytes, Stasis
// Sword's second part is 2,841, the bank stood down at `raw > cap` and the wash
// ran empty, so the map darkened and nothing was ever drawn on it. Gariland's
// 150 nodes give exactly the 3,000 the banks were exported against, which is
// why the same build played the same effect there (campaign/QA.md B10).
// UNCONDITIONAL, NOT UNDER FFT_FX_BANKS: nav_reserve() runs in MOD_SCENARIO since
// the cold load left the resident, and that image is built without the effect
// flags (tools/module.py PER_MODULE), so the floor was 0 there and B10 came back
// on Orbonne: Stasis Sword's wash with no ice (QA.md B10b). The check refuses a
// conditional definition (tools/effect_pool_check.py).
#define NAV_FLOOR 3000U
#define NAV_ENVELOPE ((u32)MAP_N * 20U < NAV_FLOOR ? (u32)NAV_FLOOR : (u32)MAP_N * 20U)
// The band buffer (band_reserve). The guard used to count nothing for it, which is how a
// battle reaching its first reach drop with 2.5 KB free passed the guard and then
// faulted on a cache that was never there (campaign/QA.md B09).
#ifdef FFT_BANDED_VIEWS
#define BAND_RAM ((u32)BAND_BYTES + 4U)
#else
#define BAND_RAM 0UL
#endif
// What a battle allocates beyond its program (game_init, bootstrap_files.inc): State and Save,
// the depth envelope, the scene and Work, the actor cache, the map envelope, AMS's headers
#define BATTLE_RAM_BYTES (BATTLE_STORAGE_BYTES + FFT_CORE_DEPTH_MAX + SC_BUFFER_BYTES \
    + sizeof(Work) + AC_N * (UNIT_FB + 4UL) + NAV_ENVELOPE + COMPANION_RAM + BAND_RAM + 5 * 4)
#define COMPANION_RAM (FFT_CORE_COMPANION_MAX + 4U)  // its block and AMS's header (preloaded)
#endif
#if MOD_CORE
static Work *W;
static u8 hl_seq;
static u8 hud_busy;                     // draw_hud: a HUD part still to come
#ifdef FFT_ACTOR_BANK
#ifndef POSE_RING
#define POSE_RING 40                    // the middle ring's reach from the action, scene pixels
#endif
#define POSE_NOW(i) ((i)==st.act||(st.mode==M_ACT&&((i)==st.atk||(i)==st.tgt)))   // never wait
static u16 pose_go;                     // units whose new pose may be composed this frame
static u8 pose_cc;                      // the cursor's cell when the rings were last reckoned
static u16 render_poses;               // only live between actor_animate and the last unit blit
#endif
#ifdef FFT_MODULES
static u8 mod_id;                       // invalidate whenever a tactical binding changes
static u16 mod_call(u8 id,u8 op,u8 a);
#endif
#endif
#if defined(FFT_CHAPTER) && MOD_CORE
#define NAV_BYTES(n) ((u16)(((u16)(n)<<6)+((u16)(n)<<2))) // two-floor rows plus neighbors
#define NAV_SINGLE_BYTES(n) ((u16)(((u16)(n)<<5)+((u16)(n)<<2)))
static u8 *navbuf;
static u16 nav_capacity;
#include "nav_reserve.inc"
#ifdef FFT_MODULES
static void grid_tables(void)
{
    // Cold map/rebinding setup. Refresh context even if PARTY was last resident.
    mod_id=0;mod_call(MOD_RESOURCES,19,0);
}
#else
#include "grid_tables.inc"
#endif

#endif
// Both halves of the effect layer need these whether or not this build has
// modules: `FX_DRAW_HALF` decides which half every file below compiles, and the
// PC has no `module.h` to carry them in.
#include "fx_args.h"
#include "fx_keep.h"
#if defined(FFT_MODULES) || defined(FFT_MODULE)
#include "module.h"
#ifdef FFT_MODULES
static ModCtx *mod_context(u8 id);
#endif
#endif
#ifdef FFT_CHAPTER
#include "resource_file.h"
#include "campaign/flow.h"
#define STAGED (flow_bank&&CD(PARTY)&4)   // the player deploys, beats around the battle (flow.h Q_STAGED)
#define ROAD_BATTLE (CD(PARTY)&8)               // a random battle of the world map (field_battle.inc field_draw)
enum { FIELD_SLOTS = 6, FIELD_RECORD = 30 };
#include "funds.inc"
#endif
#if defined(FFT_CHAPTER) && MOD_CORE
#ifdef FFT_MODULES
static void equipment_control(u8 op){mod_call(MOD_EQUIPMENT,op,st.act);}
static void movement_settle(u8 who)
{
    mod_call(MOD_EQUIPMENT,4,who);
    if(W->move_post==3){W->move_post=0;mod_call(MOD_NATURE,4,who);}
}
#else
static void equipment_control(u8 op);
static void movement_settle(u8 who);
#endif
#endif
static u8 bg_usable(void);
#if defined(FFT_FX_KEEP) && MOD_CORE
// MOD_CORE, BECAUSE module.h ALREADY DEFINED THESE NAMES FOR AN IMAGE.
// Without the guard the image redefined all six onto statics of its own
// (six "redefined" warnings, swallowed by `tools/module.py`'s capture), so
// `x->fx_keep=&fx_keep_s` bound a struct the image never read and the two
// halves kept the picture's state apart. Fixed 2026-12-02 with the same
// boundary the preparation below uses.
// Three bytes, and NOT in `Work`: sizeof(Work) feeds MOD_SIG, so a core built with
// this flag and modules built without it refuse each other and the battle never
// starts (measured: the native run came back with identity 0xff0000). Statics cost
// the same three bytes and leave the signature alone. They need no reset -- a stale
// `fx_keep` is cleared the first time `bg_usable()` says the copy is not current,
// which a new battle guarantees.
// ONE STRUCT AND NOT SIX STATICS, because MOD_FX reads and writes them too
// (fx_keep.h): the keep's work moved there with the shapes and an image has no
// statics of the resident's. The names below are unchanged everywhere else.
static FxKeep fx_keep_s;
#define fx_keep_on    fx_keep_s.on       // W->bg holds the FINISHED picture, not the scene
#define fx_keep_what  fx_keep_s.what     // what it is a picture of (fx_keep.inc)
#define fx_keep_slice fx_keep_s.slice    // rows kept so far, a slice a frame
// ...and when the camera MOVES, the rows the picture travels this frame. The pan is
// purely vertical, so the kept picture is still the right picture -- just at the
// wrong offset -- and following it costs a memmove instead of a rebuild (fx_keep.inc).
#define fx_slide_d  fx_keep_s.slide_d   // rows the camera moved (0: no slide this frame)
#define fx_slide_y0 fx_keep_s.slide_y0  // the band that came in, which holds nothing yet
#define fx_slide_n  fx_keep_s.slide_n
static void fx_slide_bg(void);      // fx_keep.inc, called from screen_scene
#endif
#if defined(FFT_COMBAT_FX) && MOD_CORE
// ...and the wash's resolved entry, on the same footing (fx_baked.h): the
// resident owns the instance, `fx_zone_call` hands the image its address.
// (included here too: module.h is only read by a build that HAS modules, and
// the PC checks build the layer without them.)
#include "fx_baked.h"
static FxBaked fxb_s;
#define FXB fxb_s
#endif

#ifdef FFT_CHAPTER
// The three ability slots the sheet's Abil. page names below Secondary, as source ability
// ids (0: none). Movement is kept 1..24 for the source ids 486..509. It lives here, after
// module.h, so a module image reaches `st` through the ABI and carries no relocation.
static u16 status_set_id(u8 i, u8 row)
{
    if (row == 1) return st.reaction[i];
    if (row == 2) return st.support[i];
    return st.movement[i] ? (u16)(485 + st.movement[i]) : 0;
}
#endif

// A frame's budget, in thousands of cycles (ti-cycles): what a frame costs without its optional
// work is reckoned before drawing (the units on screen, their cover masks to make, the copy of
// the scene); the optional work (new rings, a part of the HUD, the screen's copy kept) waits for
// a frame with room for it: it shows a frame or two later, the frame stays within the budget
#define FRAME_K 332
#define BASE_K 65                       // glints, HUD copies, cursor, the units' sort
#ifdef FFT_CHAPTER
#define UNIT_K CD(UNIT_K)               // the chapter's (Orbonne's dry shader 16, Gariland 20)
#else
#define UNIT_K 20                       // a unit on screen, including its water check / surface edge
#endif
#define COVER_K 16                      // its cover mask made again
#define BG_K 25                         // the screen's copy of the scene put back
#define VIEW_K 105                      // the view copied (the camera moved)
#define RELOAD_K 800                    // FFT_VIEW_SPLIT: the colours decoded again (16 KB ZX0)
#define RING_K 25                       // a new flat ring (12 rows; a sloped one by its rows): ~25k
                                        // measured with ring_scene.inc's asm, marker included; taken
                                        // from the budget, the other optional work waits
#define RING_MIN 4                      // markers composed per frame whatever the budget says
#define PATCH_K 150                     // the union put on the screen's copy: 148k measured,
                                        // so the reach is never more than six frames coming
#define ROW_K 2                         // a scene row put back (rings going), and on the screen's copy
#define HUD_K 60                        // a part of the HUD made
#define HUMAN_CACHE_K 5                 // conservative warm-human saving versus UNIT_K
#define HUMAN_MISS_K 16                 // composing new rows: charged before optional HUD work
#define ACTOR_MISS_K 19                 // an actor pose decoded: 17.7k of ZX0 plus the cache scan
#define ACTOR_FLIP_K 8                  // and ~6.5k more when actor_flip has to mirror it
#define FX_DARK_K 55                    // the picture dimmed and the focus redrawn: 55,053 measured
                                        // end to end, of which 46,638 is the dimming loop itself
#define DK_K 80                         // a banner's shade (ti-cycles: up to 80k, its edge rows)
#define DK_SPEED 8                     // the shade's diagonal edge (x + y), pixels a frame
#define DK_N ((RT_W + RT_H) / DK_SPEED + 1)   // its frames, coming then leaving
#define BN_SPEED 12                     // white banner reveal, pixels per frame
#define BN_HOLD 40                      // hold the complete message before shading out
#define SAVE_K 13                       // a quarter of the screen's copy kept (halves, 26k,
                                        // went over the budget once forced)
#define SLIDE_K 30                      // the kept picture moved with the camera: one memmove of
                                        // both planes plus the scene rows that came in
#define SAVE_WAIT 2                     // frames the copy waits at most once the camera stops,
#define WAIT_MAX 8                      // the rings going or a HUD part (then done anyway)
#define CUR_K 15                        // the cursor's dashes made again (8-19k)
#define TURN_K 45                       // the update's own heavy work: a turn's start (the clock,
#define AIM_K 35                        // the AT list), an aim (the reach, the preview), a Move's
#define REACH_START_K 60                // the spread's preparation alone: the module installed,
                                        // the graph made ready, the frontier seeded: measured
#define REACH_K 183                     // reach, an AI unit's facing (W->upd_k): measured
                                        // 183,052 -- 51,134 the MOD_MOVEMENT call, 94,838
                                        // the spread, 37,080 the unit and tree exclusions
#define FACE_K 50
#ifdef FFT_ROT_IN_BG
#define ROTW ((RotScratch *)(void *)W->bg)   // the rotation's scratch (RotScratch)
#else
#define ROTW W
#endif
#define span_l (ROTW->span_l)
#define span_r (ROTW->span_r)
#define bfs_from (W->from)
#define half (ROTW->half)
#ifdef FFT_TABLES_ARCHIVED                 // in the archive tail (tools/contour_assets.py)
#define dbl CONTOUR_REF_dbl
#define TILE_COL CONTOUR_REF_tile_col
#ifdef FFT_CHAPTER                          // the row through the map's own z * MAP_W (1,008 B of Work)
#define TILE_AT(px, pz) (TILE_COL[px] + W->grid_row[TILE_COL[pz]])
#else
#define TILE_ROW CONTOUR_REF_tile_row
#endif
#else
#define dbl (W->dbl)
#define TILE_COL (W->col)
#define TILE_ROW (W->row)
#endif
#ifndef TILE_AT                             // world x, z -> the tile's index
#define TILE_AT(px, pz) (TILE_COL[px] + TILE_ROW[pz])
#endif
#ifdef FFT_CHAPTER
#define TILE_X (W->node_x)
#define TILE_Z (W->node_z)
#else
#define TILE_X (W->tx)
#define TILE_Z (W->tz)
#endif
#define order (W->order)
#define key (ROTW->key)
// Stable counting sort. At <=256 nodes, byte starts/increments wrap only at
// the end (or for a sole256-node bucket whose start is correctly zero).
static void tile_order(void)
{
    u16 i,total=0;
#ifdef FFT_ARCHIVE_COLOURS
    u8 *cnt=ROTW->count;
#else
    u16 *cnt=ROTW->count;
#endif
    memset(cnt,0,sizeof ROTW->count);
    for(i=0;i<MAP_N;i++)cnt[key[i]]++;
    for(i=0;i<256;i++){u16 n=cnt[i];cnt[i]=total;total+=n;}
    for(i=0;i<MAP_N;i++)order[cnt[key[i]]++]=(u8)i;
}


#define gx (ROTW->gx)
#define nbr (ROTW->nbr)
#define wall (ROTW->wall)
#define gy (ROTW->gy)
#define HUD_L ((u8 *)W->hud[0])
#ifdef FFT_PACKED_PANELS
#define HUD_D HUD_L
#else
#define HUD_D ((u8 *)W->hud[1])
#endif

static u8 node_layer(u8 cell)
{
#ifdef FFT_CHAPTER
    return W->grid&&W->grid->position?(u8)(W->grid->position[cell].z_layer>>5):0;
#else
    (void)cell;return 0;
#endif
}

#ifdef FFT_CHAPTER
#define DEF_LEARN(d) RD16((const u8 *)(d) + 24, 0)
#define DEF_DRAW(d) RD16((const u8 *)(d) + 26, 0)
#define DRAW_LEARNED 0xFFFF
#define HAS_ABILITY(a) ((a) != 0)
#else
#define DEF_LEARN(d) ((d)->learned)
#define DEF_DRAW(d) 0x3F
#define DRAW_BASIC 0x3F
#define DRAW_LEARNED 0xFF
#define HAS_ABILITY(a) ((a) != NO_ABIL)
#endif
#ifdef FFT_CHAPTER
#include "allegiance.h"
#include "throw_rules.h"
#endif
#include "status_unit.h"
#ifdef FFT_CHAPTER
#if MOD_CORE
u8 magic_target(u8 t);
#endif
#define MIME_ACTIVE(i) (W->mime.active&&W->mime.who==(i))
#include "math_rules.h"
#endif
#ifdef FFT_CHAPTER
#include "hands.inc"
#ifdef FFT_CHAPTER
#include "weapon_math.h"
#endif
static u16 weapon_total(u8 a,u8 t,AbId ab);
static u16 weapon_forecast(u8 a,u8 t,AbId ab,u8 hand,u8 awake);
static u8 weapon_kind(u8 a,u8 t,AbId ab);
#if !MOD_CORE
#include "weapon_roll.inc"
#else
static void attack_roll(u8 a,u8 t);
static void weapon_prepare(u8 a,u8 t);
static u8 ai_clear(u8 a,u8 t);
static u8 weapon_commit(void);
static u8 weapon_proc_commit(void);
static u16 weapon_total(u8 a,u8 t,AbId ab);
static u16 weapon_forecast(u8 a,u8 t,AbId ab,u8 hand,u8 awake);
static u8 weapon_kind(u8 a,u8 t,AbId ab);
static u16 weapon_amount(u8 a,u8 t,u8 weapon,u8 crit,u16 r,u8 awake,u8 charge,u16 base_roll);
#endif

#include "equipment_rules.h"
#endif
#if MOD_CORE
static u16 rand15(void);
static u8 roll_hit(u8 a,u8 t);
#ifdef FFT_CHAPTER
u8 magic_target(u8 t);
u8 magic_hit(u8 a,u8 t,AbId ab,u8 execute);
#endif
static void knockback(u8 a,u8 t);
static s16 zodiac_xa(const Unit *a, const Unit *t, s16 xa);
#ifndef FFT_MODULES
#include "stats.inc"
#else
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
void unit_stats(Unit *u)
{
    ModCtx *c;mod_call(MOD_PARTY,255,0);c=mod_context(MOD_PARTY);
    c->stats_unit=u;mod_call(MOD_PARTY,9,0);
}
#endif
#endif
#elif MOD_PART(MOD_PARTY) || MOD_PART(MOD_EQUIPMENT)
#undef unit_stats
#include "stats.inc"
#elif MOD_PART(MOD_ACTION) || MOD_PART(MOD_RESPONSE) || MOD_PART(MOD_WEAPON)
// Rebuild after returning to resident code; never evict an executing image.
#undef unit_stats
void unit_stats(Unit *u){u8 i;for(i=0;i<NUNIT;i++)if(u==&st.unit[i])W->rebuild|=(u16)1<<i;}
#endif
#if MOD_PART(MOD_PARTY)
#include "unit_setup.inc"
#include "banner_setup.inc"
#endif
#if !MOD_CORE && MOD_PART(MOD_RESOURCES)
#include "grid_tables.inc"
#include "setup_glyphs.inc"
#endif
#ifdef FFT_CHAPTER
static u16 magic_status_value(u8 t,AbId ab,u8 choice);
#include "companion.h"
#if MOD_CORE
static u16 special(u8 a,u8 t,AbId ab,u8 query);
#endif
#include "magic_quantity.inc"
#include "cast_rules.h"
#include "jump_rules.h"
#endif
#ifndef FFT_CHAPTER
// The demo has no weapon abilities and no Jump order: their rules live in
// headers only the chapter includes, while the AI below asks about them in five
// places. Answer "no such ability", which is what the demo offers, rather than
// guarding each call.
#define weapon_order(ab)    0
#define weapon_kind(a,t,ab) 0
#define jump_ability(ab)    0
#endif
#if MOD_PART(MOD_AI) || MOD_PART(MOD_AI_SETUP) || MOD_PART(MOD_AREA_AI) || MOD_PART(MOD_AI_PREP)
#if MOD_CORE
static u8 ranged_reach(u8 a,u8 o,u8 c);
#endif
#include "ai_evaluation.inc"
#ifdef FFT_CHAPTER
#include "status_ai.h"
#include "restoration_ai.h"
#endif
#endif
#include "status_rules.h"
#ifdef FFT_CHAPTER
#include "dash_amount.inc"
#include "weapon_skill_amount.h"
#endif
#ifdef FFT_CHAPTER
#include "reflect_rules.h"
#include "item_restore.h"
#if MOD_CORE
#include "status_spell.h"
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_AI)
#include "weapon_ai.inc"
#endif
#if !MOD_CORE && (MOD_PART(MOD_FORMULA)||MOD_PART(MOD_NUMBERS)||MOD_PART(MOD_WEAPON)||MOD_PART(MOD_PLANNER)||MOD_PART(MOD_COMMAND)||MOD_PART(MOD_COMBAT))
#include "weapon_effects.inc"
#endif
#if defined(FFT_CHAPTER) && ((MOD_CORE && !defined(FFT_MODULES)) || (!MOD_CORE && MOD_PART(MOD_ORDER)))
#include "incapacity.inc"
#endif
#if !MOD_CORE && MOD_PART(MOD_ORDER)
#include "turn_order.inc"
#endif
#ifdef FFT_CHAPTER
#include "area_impact_rules.inc"
#else
#define fx_victim() (st.tgt)
#endif
#if defined(FFT_CHAPTER) && (MOD_CORE || MOD_PART(MOD_COMMAND) || MOD_PART(MOD_COMBAT) || MOD_PART(MOD_TARGETS) || MOD_PART(MOD_AREA_UI) || MOD_PART(MOD_PERFORMANCE) || MOD_PART(MOD_RESPONSE))
static u8 hamedo_begin(u8 a,u8 t,AbId ab);
static u8 action_available(u8 a,u8 t)
{
    return a<NUNIT&&t<NUNIT&&st.action.phase==CTX_IDLE&&st.unit[a].hp&&unit_can_act(&st.unit[a])&&!unit_airborne(&st.unit[t]);
}
#include "cast_target.h"
#include "mime_record.inc"
#endif
#if defined(FFT_CHAPTER) && (MOD_PART(MOD_FORMULA) || MOD_PART(MOD_ACTION) || MOD_PART(MOD_COMMAND) || MOD_PART(MOD_COMBAT) || MOD_PART(MOD_RESPONSE) || MOD_PART(MOD_EQUIPMENT) || MOD_PART(MOD_NATURE) || MOD_PART(MOD_SAVE) || MOD_PART(MOD_PERFORMANCE) || MOD_PART(MOD_ORDER) || MOD_PART(MOD_WEAPON) || MOD_PART(MOD_STATUS))
#include "status_policy.inc"
#include "status_runtime.inc"
#if !MOD_CORE
#if MOD_PART(MOD_ACTION) || MOD_PART(MOD_FORMULA) || MOD_PART(MOD_COMMAND) || MOD_PART(MOD_COMBAT) || MOD_PART(MOD_RESPONSE) || MOD_PART(MOD_EQUIPMENT)
#include "action_start.inc"
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_STATUS)
#include "reaction_policy_runtime.inc"
#endif
#if !MOD_CORE && MOD_PART(MOD_WEAPON)
#include "reaction_policy_runtime.inc"
#endif
#if MOD_PART(MOD_STATUS)
static u16 status_apply_request(void)
{
    u8 t=st.formula.target;u16 result;Unit *u;
    if(t>=NUNIT||st.formula.roll>1||!unit_status_request_supported(&st.status_delta,(u8)st.formula.roll))return STATUS_REJECTED;
    u=&st.unit[t];
    if(!u->hp||u->x>=MAP_W||u->z>=MAP_H||UNIT_CELL(u)>=MAP_N)return STATUS_REJECTED;
    result=core_status_apply(&u->statuses,&st.status_delta,u->status_flags,(u8)st.formula.roll,cj_status_rules(common),u->status_ct);
    if(st.pending[t].state==DEFER_PERFORMING&&!(core_status_current(&u->statuses,0)&1))st.pending[t].state=DEFER_NONE;
    if((st.pending[t].state==DEFER_CHARGING||st.pending[t].state>=DEFER_CAST_TILE)&&!(core_status_current(&u->statuses,0)&8))
        st.pending[t].state=DEFER_NONE;
    unit_status_refresh(u);
    status_clock_update(t);
    if(result){
        status_changed();
        if(t==st.act&&((st.mode==M_TARGET&&!unit_can_move(u))||
            ((st.mode==M_AIM||st.mode==M_CAST_RANGE||st.mode==M_AREA||st.mode==M_ACTS||st.mode==M_SKILLS)&&!unit_can_act(u)))){
            st.mode=M_MENU;cursor_place(UNIT_CELL(u));
        }
        if(t==st.act&&st.ai&&st.mode!=M_ACT&&st.mode!=M_WALK&&st.mode!=M_PICK&&st.mode!=M_END){
            st.ai=AI_THINK;st.mode=M_BROWSE;if(W)W->ai_k=0;
        }
    }
    return result;
}
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_ORDER)
#include "pending_next.inc"
#include "ct_next.inc"
#include "facing_arrows.inc"
#include "banners.inc"            // turn/objective banners: moved from NUMBERS (never with numbers)
// Turn-end status runtime (moved from FORMULA: the turn order follows it anyway).
u16 mod_entry(u8 op,u8 a)
{
    if(op==17)return ct_next();
    if(op==18)return pending_next();
    if(op==1)return battle_outcome();
    if(op==2){draw_arrows();return 0;}
    if(op==6){bn_shade();return 0;}
    if(op==7){bn_draw();return 0;}
    if(op==16){
        u8 end;if(a==U_RAMZA)st.rounds++;st.pick_t=0;if(!map_cue(a)){end=battle_outcome();if(end)return end;}
        status_turn_start(a);if(W){W->ai_k=0;W->frz=W->frz_n=0;W->frz_h=0;}
        st.menu=MN_MOVE;st.moved=st.acted=0;return 0;
    }
    if(op==14)return status_dead_turn(a);
    if(op==15){Unit *u=&st.unit[a];u->ct=core_status_end_ct(&u->statuses,u->ct,st.formula.roll&1,st.formula.roll&2);if(st.formula.roll&2)status_turn_action(a);return status_upkeep(a);}
    if(op==3)return turn_page(a);
    if(op==20)return order_open(a);
    if(op==21)return order_keys();
    if(op==19)return unit_cycle(a);
    if(op==4){status_tick();return 0;}
    if(op==5)return status_upkeep(a);
    turn_order();return 0;
}
#endif
#if MOD_PART(MOD_AI) || MOD_PART(MOD_FORMULA) || MOD_PART(MOD_COMMAND) || MOD_PART(MOD_COMBAT) || MOD_PART(MOD_NUMBERS)
#if defined(FFT_CHAPTER) && !MOD_CORE && MOD_PART(MOD_FORMULA)
#include "weapon_freeze.inc"
#endif
#include "formula.inc"
#endif
#if defined(FFT_CHAPTER) && (MOD_PART(MOD_TARGETS) || MOD_PART(MOD_AREA_AI) || MOD_PART(MOD_AI_PREP))
static void act_start(u8 a,u8 t);
static void action_pose_start(u8 a,u8 t);
#include "area_geometry.h"
#include "area_targets.inc"
#if !MOD_CORE

#if MOD_PART(MOD_TARGETS)
#include "action_start.inc"
#endif
#endif
#include "magic_forecast.inc"
#if MOD_PART(MOD_TARGETS)
#include "magic_prepare.inc"
#include "batch_prepare.inc"
#include "reaction_flood.inc"
#include "batch_forecast.inc"
#include "area_preview.inc"
// An AI area cast aims at a tile, often an empty one: its rings become what the cast will
// hit, drawn as the player's own footprint is, for the whole aim (3DS bugs 49726c77, 0076c2d7).
// Every AI aim calls it and it decides here: the battle's resident has no bytes to spare
// (ti3ds_baseline.json heap_min_block), a module install per AI action costs far less.
// The Turn window's [diamond] (turn_order.inc) rings a deferred cast's area the same way: it
// names the caster + 1 (`who`; 0: the active unit, the AI's aim).
static void ai_area_reach(u8 who)
{
    const u8 *r;u16 c;u8 a=who?(u8)(who-1):st.act;
    if(st.ai_ab>=512||(abilities[st.ai_ab].flags&(AF_CAST|AF_AREA))!=(AF_CAST|AF_AREA)
       ||st.unit[a].set==21)return;                                    // Math binds to units
    r=cj_range(common,st.ai_ab);
    for(c=0;c<MAP_N;c++)st.reach[c]=area_cell(a,st.ai_tgt,r,(u8)c)?1:255;
    hl_seq++;
}
#if !MOD_CORE

u16 mod_entry(u8 op,u8 a)
{
    if(op==13){ai_area_reach(a);return 0;}
    if(op==11||op==12){reaction_area_launch(op==12);return 0;}
    if(op==1)return batch_prepare(M.cast_batch_out,0);
    if(op==2)return batch_owned_prepare();
    if(op==3)return batch_forecast(M.cast_batch_out);
    if(op==4)return area_preview();
    return (u16)cast_targets(M.cast_actor,M.cast_ref,M.cast_ability,a);
}
#endif
#endif
#if MOD_PART(MOD_AI_PREP)
#include "area_ai_prepare.inc"
#include "weapon_panel_ai.inc"
#if !MOD_CORE
u16 mod_entry(u8 op,u8 a){(void)a;return op==2?weapon_panel_ai():area_ai_prepare();}
#endif
#endif
#if MOD_PART(MOD_AREA_AI)
#include "area_ai.inc"
#if !MOD_CORE
u16 mod_entry(u8 op,u8 a){(void)op;(void)a;return area_ai_step();}
#endif
#endif
#endif
#if defined(FFT_CHAPTER) && MOD_PART(MOD_AREA_UI)
#if MOD_CORE
static void ui_text(s16 x,s16 y,const char *s,u8 color,s16 limit);
static u8 ui_width(const char *s);
static u8 put_s(char *s,u8 n,const char *t);
static u8 put_n(char *s,u8 n,u16 v);
static void text_into(u16 *l,u16 *d,s16 x,s16 y,const char *s,u8 color);
static u8 area_paint(u8 who);
static void choice_frame(const ChoiceLayout *p,const char *title);
static void choice_row(const ChoiceLayout *p,u8 row,const char *label,u8 color);
static void choice_cursor_animated(const ChoiceLayout *p,u8 row,u16 frame);
static void choice_list(const ChoiceLayout *p,const char *const *labels,u8 count,u8 selected,u8 color,u8 other,u16 frame);
static void menu_help(void);             // the menus' [MODE] help: MOD_TURN's with modules
static u8 help_key(void);
#endif
#if !MOD_CORE
#define st_names CONTOUR_REF_st_names
u8 act_kind(void)
{
    if(st.abil==NO_ABIL||(st.abil<512&&(abilities[st.abil].flags&AF_CHARGE)))return st.effect_kind&EFFECT_KIND_MASK;
    if(st.abil>=512&&st.abil<NABIL)return st.effect_kind&EFFECT_KIND_MASK;
    if(st.effect_kind==AB_CATCH||st.effect_kind==AB_MP_DAMAGE)return st.effect_kind;
    if(st.effect_kind==AB_GOLEM)return AB_GOLEM;   // a Golem cast or guard
    if(st.abil<512&&((abilities[st.abil].flags&AF_CAST)||restore_ability(st.abil)||reaction_typed(st.abil)))return st.effect_kind&EFFECT_KIND_MASK;
    return st.abil==NO_ABIL?AB_DAMAGE:st.abil==ABIL_DEFEND?AB_DEFEND:abilities[st.abil].kind;
}
#include "numbers.inc"
#endif
#include "area_ui.inc"
#endif
#if !MOD_CORE && MOD_PART(MOD_PERFORMANCE)

#include "reward_value.h"
#include "reaction_policy_runtime.inc"
#include "allegiance.inc"
#include "status_commit.inc"
#include "performance_commit.inc"
#include "magic_commit.inc"
#include "batch_commit.inc"
#include "performance_lifecycle.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==3)return performance_order(M.cast_actor,M.cast_ref,M.cast_ability,a);
    if(op==5)return can_use(M.cast_actor,M.cast_ability); // isolated capability query
    if(op==4)return performance_pending(a);
    if(op==7)return batch_commit(M.cast_batch_out);
    return batch_commit(&W->cast)&2;
}
#endif
#if !MOD_CORE && MOD_PART(MOD_NUMBERS)
#define st_names CONTOUR_REF_st_names
#include "forecast_text.inc"
#include "forecast_panel.inc"
u16 mod_entry(u8 op,u8 a)
{
    (void)a;
    if(op==5)return forecast_text(st.formula.actor,st.formula.target,st.formula.ability,M.forecast_out);
    if(op==6){make_forecast(st.formula.actor,st.formula.target,st.formula.ability);return 0;}
    return 0;
}
#endif
#if !MOD_CORE && MOD_PART(MOD_COMMAND)

#include "command.inc"
#include "incantation.inc"
u16 mod_entry(u8 op,u8 a)
{
    (void)a;
    if(!op)return command_skill(M.cast_actor,M.cast_ref,M.cast_ability);
    if(op==6)return weapon_ai_prepare();       // the AI's weapon cache (out of WEAPON: zone)
    if(op==3)return command_cast(M.cast_actor,M.cast_ref,M.cast_ability,a);
    if(op==4)return command_pending(a);
    command_defend(st.formula.actor);return 0;
}
#endif
#if !MOD_CORE && MOD_PART(MOD_RESPONSE)
#include "rewards.inc"
#include "magic_prepare.inc"
#include "reaction_runtime.inc"
#include "hamedo.inc"
#include "attack_start.inc"
#include "jump_order.inc"
#include "charge_math.inc"
#include "strike_runtime.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==7){strike_launch(a);return 0;}
    if(op==5)return jump_order(M.cast_actor,M.cast_ref,M.cast_ability);
    if(op==4)return attack_sequence(M.cast_actor,M.cast_ref,a);

    if(op==1)reaction_launch(a);
    if(op==2)reaction_return();
    if(op==3)reaction_rewards();
    return 0;
}
#endif
#if !MOD_CORE && MOD_PART(MOD_WEAPON)
#include "rewards.inc"
#include "weapon_commit.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==4)return attack_prediction(M.cast_actor,M.cast_ref);
    if(op==5)return weapon_forecast(M.cast_actor,M.cast_ref,M.cast_ability,a&1,(a>>1)&1);
    if(op==1)return weapon_commit();
    return 0;
}
#endif
#if !MOD_CORE && MOD_PART(MOD_PLANNER)
#define FFT_DIRECT_NAME direct_target
#define FFT_DIRECT_PANEL
#include "direct_trajectory.inc"
#undef FFT_DIRECT_PANEL
#undef FFT_DIRECT_NAME
#include "arc_trajectory.inc"
#include "melee_target.inc"
#include "status_policy.inc"
#include "reaction_restore.inc"
#include "weapon_prepare.inc"
#include "strike_target.inc"
u16 mod_entry(u8 op,u8 a)
{
    (void)a;
    if(op==1){weapon_prepare(st.atk,st.tgt);return 0;}
    if(op==3||op==4){weapon_preview(st.formula.actor,st.formula.target,st.formula.ability);
        st.formula.target=W->preview_target;if(op==4)W->nature_pending|=16;return 0;}
    if(op==5)return strike_target();
    if(op==6)return direct_target(st.formula.actor,st.formula.target);
    if(op==7){u8 who=st.formula.actor,t=st.formula.target,r=skill_target(who,t,st.formula.ability);
        W->direct_from=r==254?255:who;W->direct_to=t;W->direct_hit=r;return 0;}
    if(op==2){u8 who=st.formula.actor,t=st.formula.target,w=hand_weapon(&st.unit[who],0);
        if(w>=128)w=0;return cj_weapon(common,w)[1]&192?melee_target(who,t)!=255:
            (cj_weapon(common,w)[1]&16?arc_target(who,t)!=255:direct_target(who,t)!=255);}
    return melee_cache();
}
#endif
#if !MOD_CORE && MOD_PART(MOD_STATUS)
#include "reward_value.h"
#include "status_commit.inc"
#include "weapon_proc.inc"
#define FFT_STATUS_BATCH
#define batch_commit batch_status_commit
#define action_magic_commit status_magic_commit
#include "batch_commit.inc"
#undef action_magic_commit
#undef batch_commit
#undef FFT_STATUS_BATCH
u16 mod_entry(u8 op,u8 a)
{
    if(op==2)return weapon_proc_commit();
    if(op==3)return status_apply_request();
    if(op==12)return a?batch_status_commit(M.cast_batch_out):(batch_status_commit(&W->cast)&2);
    return status_scalar_commit();
}
#endif
#if !MOD_CORE && MOD_PART(MOD_ACTION)
#include "rewards.inc"
#include "action_module.inc"
#endif

#if MOD_CORE                            // a module's build (module.h): only its own part
#ifdef FFT_CHAPTER
#ifndef FFT_MODULES
static u8 action_reaction_blocked(u8 target);
#endif
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u16 battle_status_apply(u8 target,const CoreStatusDelta *delta,u8 removal_only)
{
    if(!delta||target>=NUNIT||!unit_status_request_supported(delta,removal_only))return STATUS_REJECTED;
    if(!st.unit[target].hp||st.unit[target].x>=MAP_W||st.unit[target].z>=MAP_H||UNIT_CELL(&st.unit[target])>=MAP_N)return STATUS_REJECTED;
    st.status_delta=*delta;st.formula.target=target;st.formula.roll=removal_only;
#ifdef FFT_MODULES
    return mod_call(MOD_STATUS,3,0);
#else
    return status_apply_request();
#endif
}
#endif
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 battle_reaction_blocked(u8 target)
{
    if(target>=NUNIT||!st.unit[target].hp||st.unit[target].x>=MAP_W||
       st.unit[target].z>=MAP_H||st.action.phase==CTX_IDLE)return 1;
    st.formula.target=target;
#ifdef FFT_MODULES
    return (u8)mod_call(MOD_ACTION,5,0);
#else
    return action_reaction_blocked(target);
#endif
}
#endif
#endif

// ---------------------------------------------------------------- the map in four orientations
u8 view_w(u8 rot) { return rot & 1 ? MAP_H : MAP_W; }
u8 view_h(u8 rot) { return rot & 1 ? MAP_W : MAP_H; }

void view_of(u8 rot, s16 x, s16 z, s16 *u, s16 *v)
{
    core_grid_view(MAP_W,MAP_H,rot,x,z,u,v);
}

void world_of(u8 rot, s16 u, s16 v, s16 *x, s16 *z)
{
    core_grid_world(MAP_W,MAP_H,rot,u,v,x,z);
}

const Tile *tile_at(s16 x, s16 z)
{
#ifdef FFT_CHAPTER
    u16 id;
    if(!W)return RT_NULL;
    id=node_at(x,z,0);return id<MAP_N?&map_tiles[id]:RT_NULL;
#else
    if ((u16)x >= MAP_W || (u16)z >= MAP_H) return RT_NULL;
    return &map_tiles[z * MAP_W + x];
#endif
}

u16 node_at(s16 x,s16 z,u8 layer)
{
    u8 cell;
#ifdef FFT_CHAPTER
    if(W->grid)return core_grid_find(W->grid,x,z,layer,&cell)?cell:256U;
    if(layer||!core_grid_rect_id(MAP_W,MAP_H,W->grid_row,x,z,&cell))return 256U;
    return cell;
#else
    if(layer||(u16)x>=MAP_W||(u16)z>=MAP_H)return 256U;
    return (u16)(z*MAP_W+x);
#endif
}
u8 unit_place(Unit *u,u8 cell)
{
    if((u16)cell>=MAP_N)return 0;
#ifdef FFT_CHAPTER
    u->cell=cell;
#endif
    u->x=TILE_X[cell];u->z=TILE_Z[cell];
#ifdef FFT_CHAPTER
    if(st.mode==M_AREA)W->area_ui.dirty=1;
#endif
    return 1;
}
u8 cursor_place(u8 cell)
{
    if((u16)cell>=MAP_N)return 0;
#ifdef FFT_CHAPTER
    st.cursor_cell=cell;
#endif
    st.cx=TILE_X[cell];st.cz=TILE_Z[cell];return 1;
}
u8 unit_at_cell(u8 cell)
{
    // A walked pointer: st.unit[i] cost a multiply by sizeof(Unit) per unit, and every
    // Move dot asks (dot_under_units), ~5.8k a scrolling frame.
    const Unit *u=st.unit;u8 i;
    for(i=1;i<=NUNIT;i++,u++)if(u->x<MAP_W&&u->z<MAP_H&&UNIT_CELL(u)==cell&&!DC_OBJ(u->dc))return i;
    return 0;
}


// view corner c of a tile is world corner (c - rot) & 3 (both numbered (0,0) (1,0) (1,1) (0,1))
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
u8 corner_h(u8 rot, s16 u, s16 v, u8 c)
{
    s16 x, z;
    if ((u16)u >= view_w(rot) || (u16)v >= view_h(rot)) return 0;
    world_of(rot, u, v, &x, &z);
    {const Tile *t=tile_at(x,z);return t?t->c[(c-rot)&3]:0;}
}
#endif
#endif

s16 scene_x(u8 rot, s16 u, s16 v) {
#ifdef FFT_SOURCE_CAMERA
    return SC_W - (s16)((u - v + view_h(rot)) * HW);
#else
    return (s16)((u - v + view_h(rot)) * HW);
#endif
}
s16 scene_y(s16 u, s16 v) { return (s16)(SC_OY + (u + v) * HH); }

#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
u8 unit_at(s16 x, s16 z)
{
#ifdef FFT_CHAPTER
    u16 cell=node_at(x,z,0);
    return cell<MAP_N?unit_at_cell((u8)cell):0;
#else
    u8 i;
    for (i = 0; i < NUNIT; i++)
        if (st.unit[i].x == x && st.unit[i].z == z && !DC_OBJ(st.unit[i].dc)) return i + 1;
    return 0;
#endif
}
#endif

// ---------------------------------------------------------------- the battle's units
// FFT's model (tools/battle.py, checked on the original at Ramza's first turn): raw stats of 24
// bits drawn from the unit type's base and variance, grown per level, times the job's
// multiplier; then the equipment; the abilities it knows: its job's JP (100..199 at level 1)
// spent in its skill set's order on each ability whose learn rate roll passes. Once per
// battle: the 32-bit divisions do not matter.
// Our own 32-bit xorshift for the battle's draws, seeded from the runtime's: the runtime's
// wyhash16 (a 16-bit state) ties two draws in a row (after a 4 % critical roll its next draw,
// the critical's bonus, was never 0: criticals seen 3.8 % for the original's 2.0 %)
static u32 rng32 = 1;
static void rand_seed(u16 s) { rng32 = 0x2545F491UL ^ ((u32)s << 16 | s); }
static u16 rand15(void)                                   // 0..32767, as the PS1's rand()
{
    rng32 ^= rng32 << 13; rng32 ^= rng32 >> 17; rng32 ^= rng32 << 5;
    return (u16)(rng32 >> 17);
}



#ifdef FFT_CHAPTER                      // rules.inc
static void fixed_units(void);
static u8 ranged_reach(u8 a, u8 o, u8 c);
static void weapon_effect(void);
static u8 pending_next(void);
static u8 charge_resolve(void);
#endif
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES                      // the opening's launch: MOD_SCENARIO 4, 5 (opening_launch.inc)
static u8 scen_call(u8 op,u8 a);
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
#define opening_start(n) (frame_stall=1,SURF_SEED(),(void)scen_call(4,(u8)(n)))
#else
#define opening_start(n) (SURF_SEED(),(void)scen_call(4,(u8)(n)))   // (surface_door.inc)
#endif
#define opening_battle(d) ((void)scen_call(5,(d)))
#else
static void opening_start(u16 n);
#endif
static u8 map_update(void);
static void map_render(void);
static void save_campaign(void);
static void prepare_rewards(void);
#ifndef FFT_MODULES
static u8 result_keys(void);             // campaign/brave_faith_ui.inc
static void bf_notice_draw(void);
#define RESULT_KEYS() result_keys()
#endif
static void party_load(void);
static void guests_restore(void);
static void funds_load(void);
#endif



// ---------------------------------------------------------------- turn order
// FFT's clock (RE_NOTES.md § Turn order, checked on the original's turns): each tick every unit's
// CT grows by its Speed (at most 254); a unit with CT >= 100 acts, the highest first, a tie to
// the lowest index; its CT loses 100 when picked and gains 20 for each of Move and Act left
// unused at the end, at most 60. A unit at 0 HP keeps its clock: each pick lowers its death
// counter (3 to 0), the next one turns it into a crystal or a chest (a player's unit 3 times in
// 4, an enemy 1 in 2) and its clock stops; the guest (Delita) never turns.
#ifdef FFT_MODULES
u8 ct_next(void){return (u8)mod_call(MOD_ORDER,17,0);}
#else
#include "ct_next.inc"
#endif

// ORDER15 (the turn order follows): CT credit, then the source
// upkeep (Poison/Regen, Brave +1 below 10); a no-op upkeep changes nothing.
u8 ct_end(u8 who, u8 moved, u8 acted)
{
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES
    st.formula.roll=(moved?1:0)|(acted?2:0);return (u8)mod_call(MOD_ORDER,15,who);
#else
    Unit *u=&st.unit[who];u->ct=core_status_end_ct(&u->statuses,u->ct,moved,acted);
    if(acted)status_turn_action(who);
    return status_upkeep(who);
#endif
#else
    u8 c = st.unit[who].ct;
    if (!moved) c += 20;
    if (!acted) c += 20;
    st.unit[who].ct = c > 60 ? 60 : c;
    return 0;
#endif
}

#ifdef FFT_MODULES
// Cold turn-list construction belongs to ORDER; impact callers have returned
// from that image before reaching this wrapper. No executing image is evicted.
void turn_order(void){mod_call(MOD_ORDER,0,0);}
// The Turn window's page (op 3, the row picked) and the unit cycle (op 19, forward):
// both answer the cell the cursor moves to and both live in ORDER's cold image, so the
// resident carries neither. ORDER is not executing when the resident asks.
static u8 order_cell(u8 op,u8 a){return (u8)mod_call(MOD_ORDER,op,a);}
// ...and the window itself: op 20 opens it (a: [right]'s preview), op 21 reads its keys.
#define order_turn(op,a) mod_call(MOD_ORDER,op,a)
#define order_area(a) mod_call(MOD_TARGETS,13,a)   // ...whose [diamond] names a cast's caster + 1
#else
#include "turn_order.inc"
static u8 order_cell(u8 op,u8 a){return op==3?turn_page(a):unit_cycle(a);}
#define order_turn(op,a) ((op)==20?order_open(a):order_keys())
#ifdef FFT_CHAPTER
#define order_area(a) ai_area_reach(a)
#else
#define order_area(a) ((void)(a))                  // the demo defers nothing: never asked
#endif
#endif

static void end_battle(u8 e);
static void bn_start(u8 kind);
static void ai_next(void);
#ifdef FFT_CHAPTER
static u8 cam_want(u8 a);
#endif

// the next turn: the cursor and the camera go to its unit (its Defending ends); enemies and the
// guest think (the AI), a player's unit opens its menu; the battle ends if Ramza just turned to
// crystal
static void turn_start(void)
{
    u8 me;
    if (W) W->upd_k += TURN_K;
#ifdef FFT_CHAPTER
    // A terminal all-KO formation must not enter another death-clock search.
    if(outcome()){end_battle(outcome());return;}
    // Consume empty/invalid due actions iteratively, without nesting turn_start.
    // One successful launch yields until its complete root/response settlement.
    do {
        u8 next=ct_next();
        if(next==CT_WAIT){st.mode=M_CLOCK;st.ai=AI_OFF;return;}
        if(next!=CT_DUE){st.act=next;break;}
        if(charge_resolve())return;
    }while(1);
#else
    st.act = ct_next();
#endif
#ifdef FFT_MODULES
    {u8 end=(u8)mod_call(MOD_ORDER,16,st.act);if(end){end_battle(end);return;}}
#else
    if(st.act==U_RAMZA)st.rounds++;
    st.pick_t=0;
#ifdef FFT_CHAPTER
    if(!map_cue(st.act))
#endif
    if(outcome()){end_battle(outcome());return;}
#ifdef FFT_CHAPTER
    status_turn_start(st.act);
#else
    st.unit[st.act].status&=(u8)~ST_DEFEND;
#endif
#endif
    cursor_place(UNIT_CELL(&st.unit[st.act]));
    me = st.unit[st.act].team == TEAM_PLAYER && !st.ai_all && !(st.auto_units & (1U << st.act))
#ifdef FFT_CHAPTER
        && !(st.unit[st.act].status_flags & STATUS_NO_CONTROL)
#endif
        ;
    st.ai = me ? AI_OFF : AI_THINK; st.ai_t = 0;
#ifdef FFT_CHAPTER
    cam_want(st.act);                    // the player's view back, or the dynamic camera's turn
#else
    if (me && st.prot != 0xFF) { st.want = st.prot; st.prot = 0xFF; }   // the player's view back
#endif
#ifndef FFT_MODULES
    if(W){W->ai_k=0;W->frz=W->frz_n=0;W->frz_h=0;}
    st.menu=MN_MOVE;st.moved=st.acted=0;
#endif
    st.mode=me?M_MENU:M_BROWSE;
    turn_order();
}

void turn_end(u8 moved, u8 acted)
{
    if(ct_end(st.act, moved, acted)&&outcome()){end_battle(outcome());return;}
    turn_start();
}

// ---------------------------------------------------------------- drawing targets
// Every drawing call takes scene coordinates; the target maps them to its own pixels (origin
// ox, oy) and clips to pixels [x0, x1) and rows [y0, y1) (Dst: with the work memory's types).
static Dst D;

static void dst_scene(void)
{
    D.l = scene_l; D.d = scene_d; D.stride = SC_BYTES; D.ox = D.oy = 0;
    D.x0 = 0; D.x1 = SC_W; D.y0 = 0; D.y1 = SC_H;
}

static void dst_screen(s16 camx, s16 camy)
{
    D.l = rt_light; D.d = rt_dark; D.stride = RT_PBYTES; D.ox = camx; D.oy = camy;
    D.x0 = 0; D.x1 = RT_W; D.y0 = 0; D.y1 = RT_H;
}

// A masked sprite of up to 24 columns (u32 rows, bit 31 = column 0): dest = dest & ~m | src & m,
// written as three 16-bit words per plane and row, each clipped
static void blit24(s16 x, s16 y, s16 rows, const PlaneWord *l, const PlaneWord *d, const PlaneWord *m)
{
    s16 w, sh, r = 0, k;
    u16 ck[3];
    u8 *pl, *pd;
    x -= D.ox; y -= D.oy;
    if (x >= D.x1 || x + 24 <= D.x0) return;
    if (y < D.y0) { r = D.y0 - y; y = D.y0; }
    if (y + rows - r > D.y1) rows = D.y1 - y + r;
    if (r >= rows) return;
    w = x >> 4; sh = x & 15;
    for (k = 0; k < 3; k++) {
        s16 lo = (w + k) << 4, a = lo < D.x0 ? D.x0 : lo, b = lo + 16 > D.x1 ? D.x1 : lo + 16;
        ck[k] = a < b ? (u16)((0xFFFFU >> (a - lo)) & (0xFFFFU << (lo + 16 - b))) : 0;
    }
    pl = D.l + y * D.stride + 2 * w; pd = D.d + y * D.stride + 2 * w;
    for (; r < rows; r++, pl += D.stride, pd += D.stride) {
        u32 mm = m[r] >> sh, ll = l[r] >> sh, dd = d[r] >> sh;
        u16 k0 = ck[0] & (u16)(mm >> 16), k1 = ck[1] & (u16)mm;
        if (k0) { RMW16(pl, k0, (u16)(ll >> 16) & k0); RMW16(pd, k0, (u16)(dd >> 16) & k0); }
        if (k1) { RMW16(pl + 2, k1, (u16)ll & k1); RMW16(pd + 2, k1, (u16)dd & k1); }
        if (sh > 8) {
            u16 k2 = ck[2] & (u16)(m[r] << (16 - sh));
            if (k2) {
                RMW16(pl + 4, k2, (u16)(l[r] << (16 - sh)) & k2);
                RMW16(pd + 4, k2, (u16)(d[r] << (16 - sh)) & k2);
            }
        }
    }
}

// Convex polygon (n <= 4 points, target coordinates) filled with an 8x8 pattern aligned to the
// target. Pixel (x, y) is inside when its centre is. Spans in 16-bit words.

#endif
#if MOD_PART(MOD_TURN)
#if !defined(FFT_EXPLORATION) || defined(FFT_FIXED) || defined(FFT_ULTRA_TRANSITION)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define lmask CONTOUR_REF_lmask
#else
static const u16 lmask[16] = { 0xFFFF, 0x7FFF, 0x3FFF, 0x1FFF, 0x0FFF, 0x07FF, 0x03FF, 0x01FF,
    0x00FF, 0x007F, 0x003F, 0x001F, 0x000F, 0x0007, 0x0003, 0x0001 };
#endif   // pixels >= x & 15

// rows ymin.. of the target from span_l/span_r, an 8 x 8 pattern of 16-bit rows aligned to
// the target's pixels (the rotation frames)
#ifdef __m68k__
// The rotation's shades are solid (art.h turn_pat: each plane all 0 or all 1): on the LCD's
// own target a row is a masked word at each end and plain stores between, both planes (the
// dark one at a fixed distance from the light). ~9.3k a polygon in C (fill_spans), measured.
#define TURN_SOLID(p) ((p) >= &turn_pat[0][0][0] && (p) < &turn_pat[0][0][0] + SHADES * 16)
// A whole quad in asm (the rotation's tops and walls): the top vertex, a y-monotone test
// (else fill_poly's spans), both edges stepped in registers and every row filled in the same
// loop, as mode7's TriSpans; each edge's x at a row is fill_poly's, so the pixels are too.
// The shades are solid (each plane all 0 or all 1): an end word is one OR (k) or AND (~k)
// in memory, a middle word one store; four copies of the row loop, one per pair of planes.
#define TQ_PRE_1(r) ""
#define TQ_PRE_0(r) "\tnot.w\t%%" r "\n"
#define TQ_OP_1 "or.w"
#define TQ_OP_0 "and.w"
#define TQ_MID_11(r) ""
#define TQ_MID_00(r) ""
#define TQ_MID_10(r) "\tnot.w\t%%" r "\n"
#define TQ_MID_01(r) "\tnot.w\t%%" r "\n"
#define TQ_E(r, vl, vd) TQ_PRE_##vl(r) "\t" TQ_OP_##vl "\t%%" r ",(%%a3)\n" TQ_MID_##vl##vd(r) \
        "\t" TQ_OP_##vd "\t%%" r ",0(%%a3,%%d7.l)\n"
#define TQ_ML_1 "\tmove.w\t#-1,(%%a3)\n"
#define TQ_ML_0 "\tclr.w\t(%%a3)\n"
#define TQ_MD_1 "\tmove.w\t#-1,0(%%a3,%%d7.l)\n"
#define TQ_MD_0 "\tclr.w\t0(%%a3,%%d7.l)\n"
// d6+1 rows from a0: x = d3 and d4 (16.16, stepped by a1 and a2), then rts
#define TQ_ROWS(vl, vd)                                                                    \
        "1:\tmove.l\t%%d3,%%d0\n\tswap\t%%d0\n\tmove.l\t%%d4,%%d1\n\tswap\t%%d1\n"           \
        "\tadd.l\t%%a1,%%d3\n\tadd.l\t%%a2,%%d4\n"                                           \
        "\tcmp.w\t%%d1,%%d0\n\tble.s\t0f\n\texg\t%%d0,%%d1\n"                                \
        "0:\ttst.w\t%%d0\n\tbge.s\t2f\n\tmoveq\t#0,%%d0\n"                       /* clipped */ \
        "2:\tcmp.w\t#%c6,%%d1\n\tble.s\t3f\n\tmove.w\t#%c6,%%d1\n"                           \
        "3:\tcmp.w\t%%d1,%%d0\n\tbge\t9f\n"                                                  \
        "\tmove.w\t%%d0,%%d2\n\tasr.w\t#4,%%d2\n"                          /* xa / 16 */     \
        "\tsubq.w\t#1,%%d1\n\tmove.w\t%%d1,%%d5\n\tasr.w\t#4,%%d5\n\tsub.w\t%%d2,%%d5\n" /* n */ \
        "\tadd.w\t%%d2,%%d2\n\tlea\t0(%%a0,%%d2.w),%%a3\n"                                 \
        "\tand.w\t#15,%%d0\n\tmoveq\t#-1,%%d2\n\tlsr.w\t%%d0,%%d2\n"          /* k */          \
        "\tand.w\t#15,%%d1\n\tmoveq\t#15,%%d0\n\tsub.w\t%%d1,%%d0\n"                         \
        "\tmoveq\t#-1,%%d1\n\tlsl.w\t%%d0,%%d1\n"                              /* kr */         \
        "\ttst.w\t%%d5\n\tbne.s\t4f\n\tand.w\t%%d1,%%d2\n"                                   \
        "4:\n" TQ_E("d2", vl, vd)                                                            \
        "\ttst.w\t%%d5\n\tbeq.s\t9f\n"                                                       \
        "\taddq.l\t#2,%%a3\n\tsubq.w\t#2,%%d5\n\tbmi.s\t6f\n"                                \
        "5:\n" TQ_ML_##vl TQ_MD_##vd "\taddq.l\t#2,%%a3\n\tdbra\t%%d5,5b\n"                   \
        "6:\n" TQ_E("d1", vl, vd)                                                            \
        "9:\tlea\t%c7(%%a0),%%a0\n\tdbra\t%%d6,1b\n\trts\n"
// Returns 0 (nothing drawn) for a quad that is not y-monotone.
static u8 __attribute__((noinline)) turn_quad(const s16 *px, const s16 *py, u16 vl, u16 vd)
{
    register u8 *a0 asm("%a0") = D.l;
    register const s16 *a4 asm("%a4") = px;
    register const s16 *a5 asm("%a5") = py;
    register s32 d3 asm("%d3") = vl;
    register s32 d4 asm("%d4") = vd;
    register s32 d7 asm("%d7") = D.d - D.l;
    asm volatile(
        // the row loop for this pair of planes
        "\ttst.w\t%%d3\n\tbeq.s\t80f\n\ttst.w\t%%d4\n\tbeq.s\t81f\n\tlea\t61f(%%pc),%%a6\n\tbra.s\t83f\n"
        "81:\tlea\t62f(%%pc),%%a6\n\tbra.s\t83f\n"
        "80:\ttst.w\t%%d4\n\tbeq.s\t82f\n\tlea\t63f(%%pc),%%a6\n\tbra.s\t83f\n"
        "82:\tlea\t64f(%%pc),%%a6\n"
        // ymin d3, ymax d4, the top vertex d2 (byte offset)
        "83:\tmove.w\t(%%a5),%%d3\n\tmove.w\t%%d3,%%d4\n\tmoveq\t#0,%%d2\n"
        "\tmove.w\t2(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#2,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        "1:\tmove.w\t4(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#4,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        "1:\tmove.w\t6(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#6,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        // y-monotone: from the top, y never falls then never rises, back to the top
        "1:\tmove.w\t%%d2,%%d1\n\tmoveq\t#4,%%d5\n"
        "84:\tmove.w\t%%d1,%%d0\n\taddq.w\t#2,%%d0\n\tand.w\t#6,%%d0\n"
        "\tmove.w\t0(%%a5,%%d0.w),%%d6\n\tcmp.w\t0(%%a5,%%d1.w),%%d6\n\tblt.s\t85f\n"
        "\tmove.w\t%%d0,%%d1\n\tsubq.w\t#1,%%d5\n\tbne.s\t84b\n\tbra.s\t86f\n"
        "85:\tmove.w\t%%d1,%%d0\n\taddq.w\t#2,%%d0\n\tand.w\t#6,%%d0\n"
        "\tmove.w\t0(%%a5,%%d0.w),%%d6\n\tcmp.w\t0(%%a5,%%d1.w),%%d6\n\tbgt\t97f\n"
        "\tmove.w\t%%d0,%%d1\n\tsubq.w\t#1,%%d5\n\tbne.s\t85b\n"
        // clip to the rows [0, RT_H)
        "86:\ttst.w\t%%d3\n\tbge.s\t1f\n\tclr.w\t%%d3\n"
        "1:\tcmp.w\t#%c8,%%d4\n\tble.s\t1f\n\tmove.w\t#%c8,%%d4\n"
        "1:\tcmp.w\t%%d4,%%d3\n\tbge\t96f\n"
        // locals: 0 y, 2 ymax, 4 A's end, 6 B's end, 8 A's vertex, 10 B's vertex
        "\tlea\t-12(%%sp),%%sp\n\tmove.w\t%%d3,(%%sp)\n\tmove.w\t%%d4,2(%%sp)\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tmove.w\t%%d3,%%d0\n\tmuls.w\t#%c7,%%d0\n\tadd.l\t%%d0,%%a0\n"
        "\tmove.w\t%%d3,%%d6\n\tmoveq\t#2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d3\n\tmove.l\t%%d0,%%a1\n\tmove.w\t%%d2,8(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,4(%%sp)\n"
        "\tmove.w\t10(%%sp),%%d2\n\tmoveq\t#-2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d4\n\tmove.l\t%%d0,%%a2\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,6(%%sp)\n"
        // rows up to the nearer edge end, then that edge's next one
        "87:\tmove.w\t4(%%sp),%%d6\n\tcmp.w\t6(%%sp),%%d6\n\tble.s\t1f\n\tmove.w\t6(%%sp),%%d6\n"
        "1:\tmove.w\t%%d6,%%d0\n\tsub.w\t(%%sp),%%d6\n\tmove.w\t%%d0,(%%sp)\n\tsubq.w\t#1,%%d6\n\tjsr\t(%%a6)\n"
        "\tmove.w\t(%%sp),%%d6\n\tcmp.w\t2(%%sp),%%d6\n\tbge.s\t89f\n"
        "\tcmp.w\t4(%%sp),%%d6\n\tbne.s\t88f\n"
        "\tmove.w\t8(%%sp),%%d2\n\tmoveq\t#2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d3\n\tmove.l\t%%d0,%%a1\n\tmove.w\t%%d2,8(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,4(%%sp)\n"
        "\tmove.w\t(%%sp),%%d6\n"
        "88:\tcmp.w\t6(%%sp),%%d6\n\tbne.s\t87b\n"
        "\tmove.w\t10(%%sp),%%d2\n\tmoveq\t#-2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d4\n\tmove.l\t%%d0,%%a2\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,6(%%sp)\n"
        "\tbra\t87b\n"
        "89:\tlea\t12(%%sp),%%sp\n"
        "96:\tmoveq\t#1,%%d3\n\tbra\t99f\n"
        "97:\tmoveq\t#0,%%d3\n\tbra\t99f\n"
        // the edge leaving vertex d2 (byte offset) by step d0 (2 or -2) that ends below row
        // d6: d1 its x at row max(d6, top)'s centre, d0 its step, d5 its last row, d2 its end
        "70:\tmove.w\t%%d2,%%d5\n\tadd.w\t%%d0,%%d5\n\tand.w\t#6,%%d5\n"
        "\tmove.w\t0(%%a5,%%d5.w),%%d1\n\tcmp.w\t%%d6,%%d1\n\tbgt.s\t71f\n"
        "\tmove.w\t%%d5,%%d2\n\tbra.s\t70b\n"
        "71:\tmove.w\t0(%%a4,%%d5.w),%%d0\n\tsub.w\t0(%%a4,%%d2.w),%%d0\n\text.l\t%%d0\n\tlsl.l\t#8,%%d0\n"
        "\tsub.w\t0(%%a5,%%d2.w),%%d1\n\tdivs.w\t%%d1,%%d0\n"
        "\tmove.w\t0(%%a5,%%d2.w),%%d1\n\tcmp.w\t%%d6,%%d1\n\tbge.s\t72f\n\tmove.w\t%%d6,%%d1\n"
        "72:\tsub.w\t0(%%a5,%%d2.w),%%d1\n\tadd.w\t%%d1,%%d1\n\taddq.w\t#1,%%d1\n"
        "\tmuls.w\t%%d0,%%d1\n\tlsl.l\t#7,%%d1\n\tadd.l\t#32768,%%d1\n"
        "\tswap\t%%d1\n\tadd.w\t0(%%a4,%%d2.w),%%d1\n\tswap\t%%d1\n"
        "\text.l\t%%d0\n\tlsl.l\t#8,%%d0\n"
        "\tmove.w\t%%d5,%%d2\n\tmove.w\t0(%%a5,%%d5.w),%%d5\n\trts\n"
        "61:\n" TQ_ROWS(1, 1)
        "62:\n" TQ_ROWS(1, 0)
        "63:\n" TQ_ROWS(0, 1)
        "64:\n" TQ_ROWS(0, 0)
        "99:\n"
        : "+a"(a0), "+d"(d3), "+d"(d4), "+a"(a4), "+a"(a5), "+d"(d7)
        : "i"(RT_W), "i"(RT_PBYTES), "i"(RT_H)
        : "d0", "d1", "d2", "d5", "d6", "a1", "a2", "a3", "a6", "cc", "memory");
    return (u8)d3;
}
#endif
static void fill_spans(s16 ymin, s16 rows, const u16 *pl, const u16 *pd)
{
    u8 *ql = D.l + ymin * D.stride, *qd = D.d + ymin * D.stride;
    const s16 *sa = span_l, *sb = span_r;
    s16 stride = D.stride, py8 = (ymin + D.oy) & 7;
    for (; rows > 0; rows--, ql += stride, qd += stride, py8 = (py8 + 1) & 7) {
        s16 xa = *sa++, xb = *sb++, n;
        u16 rl, rd, k, kr;
        u8 *al, *ad;
        if (xa < D.x0) xa = D.x0;
        if (xb > D.x1) xb = D.x1;
        if (xa >= xb) continue;
        rl = pl[py8]; rd = pd[py8];
        al = ql + ((xa >> 3) & ~1); ad = qd + ((xa >> 3) & ~1);
        k = lmask[xa & 15];
        kr = (u16)(0xFFFFU << (15 - ((xb - 1) & 15)));
        n = ((xb - 1) >> 4) - (xa >> 4);
        if (!n) k &= kr;
        RMW16(al, k, rl & k); RMW16(ad, k, rd & k);
        if (!n) continue;
        for (al += 2, ad += 2; --n > 0; al += 2, ad += 2) { WR16(al, 0, rl); WR16(ad, 0, rd); }
        RMW16(al, kr, rl & kr); RMW16(ad, kr, rd & kr);
    }
}

static void fill_poly(const s16 *px, const s16 *py, u8 n, const u16 *pl, const u16 *pd)
{
    s16 ymin = 32767, ymax = -32768, y, i, rows;
#ifdef __m68k__
    if (n == 4 && D.stride == RT_PBYTES && !D.x0 && D.x1 == RT_W && !D.y0 && D.y1 == RT_H
        && !D.ox && !D.oy && TURN_SOLID(pl) && TURN_SOLID(pd) && turn_quad(px, py, pl[0], pd[0]))
        return;
#endif
    for (i = 0; i < n; i++) {
        s16 yy = py[i] - D.oy;
        if (yy < ymin) ymin = yy;
        if (yy > ymax) ymax = yy;
    }
    if (ymin < D.y0) ymin = D.y0;
    if (ymax > D.y1) ymax = D.y1;
    rows = ymax - ymin;
    if (rows <= 0) return;
    {
        s16 *a = span_l, *b = span_r;
        for (y = rows; y > 0; y--) { *a++ = 32767; *b++ = -32768; }
    }
    for (i = 0; i < n; i++) {
        s16 j = i + 1 < n ? i + 1 : 0;
        s16 x0 = px[i] - D.ox, y0 = py[i] - D.oy, x1 = px[j] - D.ox, y1 = py[j] - D.oy;
        s16 ya, yb, *sl, *sr, dx8;
        s32 x, dx;
        if (y0 == y1) continue;
        if (y0 > y1) { s16 t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
        ya = y0 < ymin ? ymin : y0;
        yb = y1 > ymax ? ymax : y1;
        if (ya >= yb) continue;
        dx8 = divs32_16((s32)(x1 - x0) << 8, y1 - y0);            // 8.8 slope: |dx| < 128
        dx = (s32)dx8 << 8;
        x = ((s32)x0 << 16) + (muls16(dx8, (s16)(2 * (ya - y0) + 1)) << 7) + 0x8000;  // row centre
        sl = span_l + (ya - ymin); sr = span_r + (ya - ymin);
#ifdef __m68k__
        {                                // the edge's x at each row centre widens the spans
            register s32 d0 asm("%d0") = x;
            register s32 d1 asm("%d1") = dx;
            register s16 d2 asm("%d2") = (s16)(yb - ya - 1);
            register s16 *a0 asm("%a0") = sl, *a1 asm("%a1") = sr;
            asm volatile("1:\tmove.l\t%0,%%d3\n\tswap\t%%d3\n"
                         "\tcmp.w\t(%2),%%d3\n\tbge.s\t2f\n\tmove.w\t%%d3,(%2)\n"
                         "2:\tcmp.w\t(%3),%%d3\n\tble.s\t3f\n\tmove.w\t%%d3,(%3)\n"
                         "3:\taddq.l\t#2,%2\n\taddq.l\t#2,%3\n\tadd.l\t%4,%0\n\tdbra\t%1,1b\n"
                         : "+d"(d0), "+d"(d2), "+a"(a0), "+a"(a1) : "d"(d1) : "d3", "cc", "memory");
        }
#else
        for (y = yb - ya; y > 0; y--, x += dx, sl++, sr++) {
            s16 xi = (s16)(x >> 16);
            if (xi < *sl) *sl = xi;
            if (xi > *sr) *sr = xi;
        }
#endif
    }
    fill_spans(ymin, rows, pl, pd);
}
#endif
#endif
#if MOD_CORE

#define DENY_FRAMES 16                  // the cursor's blinks when [2nd] cannot pick its tile
#define AI_FAST 3                       // AI turn steps a frame while [2nd] is held
#ifndef AI_THINK_STEPS
#define AI_THINK_STEPS 4                // thinking steps a frame, every picture drawn: the
#endif                                  // units keep breathing (user 2026-12-14: the game first)
#define FAST_K 10
// The modes that show st.reach. A function like aiming() below: its six uses paid for the rain.
static u8 rings(u8 m)
{return m == M_CAST_RANGE || m == M_AREA || m == M_TARGET || m == M_AIM || (m == M_ORDER && (st.back == M_TARGET || st.back == M_AIM || st.back==M_CAST_RANGE));}
#define RINGS(m) rings(m)
// The modes whose rings are inverted: black, a white edge (the user's pick). A function, not
// an expression repeated at each of its seven uses: the bytes went to the Move's dots.
static u8 aiming(u8 m)
{return m == M_CAST_RANGE || m == M_AREA || m == M_AIM || (m == M_ORDER && (st.back == M_AIM || st.back==M_CAST_RANGE));}
#define AIMING(m) aiming(m)

// A tile's marker (a reach ring, or the cursor: cur) in view rot: the flat diamond (hi_*,
// cur_*, 24 x 12) at its standing height, or on a sloped tile the outline of its four corners
// at their heights (art.py slope_*), scene box left x, top y, its rows
typedef struct {
    const PlaneWord *l, *d, *m; s16 x, y, rows; u8 depth;
#ifdef FFT_REACH_CONTOUR
    u8 edges, shape;
#endif
} Marker;
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define hi_l CONTOUR_REF_hi_l
#define hi_m CONTOUR_REF_hi_m
#define cur_l CONTOUR_REF_cur_l
#define foe_gfx CONTOUR_REF_foe_gfx
#define foe_ko_gfx CONTOUR_REF_foe_ko_gfx
#define active_gfx CONTOUR_REF_active_gfx
#define hand_gfx CONTOUR_REF_hand_gfx
#define slope_key CONTOUR_REF_slope_key
#define slope_top CONTOUR_REF_slope_top
#define slope_rows CONTOUR_REF_slope_rows
#define slope_off CONTOUR_REF_slope_off
#define turn_pat CONTOUR_REF_turn_pat
#endif
static void marker(u8 rot, u8 i, u8 cur, Marker *k)
{
    s16 u, v, lo = 255, n;
    u8 h[4], c, sk = 0;
#ifdef FFT_REACH_CONTOUR
    k->edges=k->shape=0;
#endif
    view_of(rot,TILE_X[i],TILE_Z[i],&u,&v);
    k->x = scene_x(rot, u, v) - HW; k->depth = (u8)(u + v);
    for (c = 0; c < 4; c++) {
#ifdef FFT_SOURCE_CAMERA
        h[c]=map_tiles[i].c[((4-c)-rot)&3];
#else
        h[c]=map_tiles[i].c[(c-rot)&3];
#endif
        if (h[c] < lo) lo = h[c];
    }
    for (c = 0; c < 4; c++) sk |= (u8)((h[c] - lo > 3 ? 3 : h[c] - lo) << (2 * c));
    for (n = 0; sk && n < NSLOPE; n++)
        if (slope_key[n] == sk) {
            u8 o = slope_off[n];
#ifdef FFT_REACH_CONTOUR
            k->shape=(u8)(n+1);
#endif
            k->l = (cur ? sc_l : sl_l) + o; k->d = (cur ? sc_d : sl_d) + o; k->m = (cur ? sc_m : sl_m) + o;
            k->rows = slope_rows[n]; k->y = scene_y(u, v) - (lo + 2) * HU + slope_top[n];
            return;
        }
    k->l = cur ? cur_l : hi_l; k->d = cur ? cur_d : hi_d; k->m = cur ? cur_m : hi_m;
    // On water the tile is drawn at the surface, not on the wading floor (`stand`): there it
    // lay under the surface of the tile in front, so the depth rule hid it (Gariland's canal,
    // 12 of the 14 Move dots hidden in the first view; FFT draws its panels on the surface).
    k->rows = 12; k->y = scene_y(u, v) - map_tiles[i].stand * (HU / 2) - map_tiles[i].water * HU;
}

// A reach tile (its marker) drawn into the scene on a tile of view diagonal depth, but where
// the view has something in front of its pixels (a greater diagonal): there the view shows, but
// for a pattern of them: a hidden ring stays visible over the building, set apart from the seen
// ones. A 16-bit word at a time, its two depth bytes compared at once (diagonals < 128: t + 127 -
// depth has bit 7 set when t > depth, no carry between the bytes): ~6k a ring (a blit then the
// view put back over the whole box cost ~19k, and wiped a nearer tile's ring drawn before).
static const u8 hide_pat[2] = { 0xCC, 0x33 };   // 2-pixel dashes (picked over the whole ring
                                                // and a checkerboard)
#ifdef FFT_BANDED_VIEWS
#ifdef FFT_EDGE_WIDTH_REVIEW
#error The banded view carries no width mask
#endif
// A banded view (tools/band_views.py) cuts the colour planes into independent
// streams of BAND_ROWS rows, so a row can be reached by decoding one band
// instead of the whole plane. That is what makes compressing them possible at
// all: the readers below want arbitrary rows, and a pristine copy of both
// planes is 16,160 bytes against 9,606 free and a largest block of 9,600.
// (Sizes and cycles measured: campaign/CORE_REACH_ARCHIVE.md.)
#ifdef FFT_BAND_LZSA1
#define BAND_UNPACK(s, d) lzsa1_asm((s), (d))
#else
#define BAND_UNPACK(s, d) zx0_unpack((s), (d))
#endif
static u8 *band_buf;                      // one band of BAND_BYTES, or nothing
static s16 band_key;                      // the band it holds, -1 empty
static u8 band_rot;                       // of this view
// Without room for it the caller keeps its rows: decoding anyway wrote at address 0 --
// "Error: Protected memory" (campaign/QA.md B09).
static u8 band_reserve(void)
{
    if (!band_buf) { band_buf = malloc(BAND_BYTES); band_key = -1; }
    return band_buf != RT_NULL;
}
static u16 band_rows_of(s16 b)
{
    s16 left = (s16)(SC_H - (s16)(b << BAND_SHIFT));
    return (u16)(left < BAND_ROWS ? left : BAND_ROWS);
}
// Band b of rot, decoded unless the buffer holds it. Both the band AND the rotation are
// checked: a turn reuses the same band numbers.
static u8 *band_get(u8 rot, s16 b, u16 *nrows)
{
    const u8 *index;
    if (!band_reserve()) return RT_NULL;  // no buffer: the caller keeps its rows
    *nrows = band_rows_of(b);
    if (band_key != b || band_rot != rot) {
        index = views[rot] + 12;
        BAND_UNPACK(index + 2 * ((((u16)SC_H + BAND_ROWS - 1) >> BAND_SHIFT) + 1) + RD16(index, b), band_buf);
        band_key = b; band_rot = rot;
    }
    return band_buf;
}
#endif
// The Move's dots are drawn whole where the scenery hides them: dashed, a dot behind a house
// kept a few pixels of its 8 x 4 on a textured roof and the player could not see where the
// unit may go (user 2026-12-14). A dot mostly hidden is drawn inverted, white around black
// (ring_inv, ring_most_hidden), unless Settings asks them whole (SCENERY_HIDDEN_WHOLE).
// Aims and the cursor keep the dashed rule.
static u8 ring_whole, ring_inv;
// The dots are drawn in depth order, farthest first (ring_rev: the map backwards), so a dot
// drawn whole on the same pixels as a farther one covers it: in the same screen column a
// hidden tile below a terrace lands exactly on the terrace tile in front, and in map order
// its inverted dot painted over the visible one (Orbonne, Ramza's Move: user 2026-12-14).
// Two dots overlap only in one screen column, where the tiles differ by z, so z order is depth order.
static u8 ring_rev;
#define RING_TILE(j) (ring_rev ? (u16)(MAP_N - 1 - (j)) : (j))
#ifdef SCENERY_HIDDEN_WHOLE              // the State's scenery bits (chapter builds)
#define HIDDEN_WHOLE() (st.scenery & SCENERY_HIDDEN_WHOLE)
#else
#define HIDDEN_WHOLE() 0
#endif
#include "ring_scene.inc"

// The scene of orientation rot with the current reach rings: the view copied from its file,
// then a dotted ring on each reachable tile, behind what stands in front of it
static u8 scene_seq;                    // hl_seq it was made for
static u16 scene_ver;                   // bumped when the scene is made again whole (boxes
                                        // changed otherwise are patched into W->bg)
static u8 hl_seq;                       // bumped when the highlights may have changed

#ifdef FFT_TEXTURE_PREVIEW
static void preview_iso_apply(u8 rot);
#endif
#include "scene_asm.inc"

#ifdef FFT_VIEW_SPLIT
#ifndef FFT_BAND_LZSA1                   // (RC/RD: view_columns.inc turns the depth instead)
// The ragged depth just unpacked (extract.ragged_depth): each row's offset, then its mask bytes
// XORed back with the row above where both spans cover them, a word at a time (even spans)
static void depth_rows(void)
{
    DepthRow *r = (DepthRow *)vbuf;
    u16 y, off = (u16)(SC_H * sizeof(DepthRow));
    for (y = 0; y < SC_H; y++) { r[y].off = (u16)(off - r[y].x0); off += r[y].w; }
    vplane = (u16)(off - SC_H * sizeof(DepthRow));
    for (y = 1; y < SC_H; y++, r++) {           // r[1]: row y, r[0]: the row above
        u8 lo = r[1].x0 > r[0].x0 ? r[1].x0 : r[0].x0;
        u8 hi = (u8)(r[1].x0 + r[1].w), h2 = (u8)(r[0].x0 + r[0].w);
        u16 *p = (u16 *)(vbuf + r[1].off + vplane + lo);        // first mask, the second
        const u16 *q = (const u16 *)(vbuf + r[0].off + vplane + lo);   // vplane words on
        if (h2 < hi) hi = h2;
        if (lo < hi) depth_xor((u8 *)p, (const u8 *)q, (u16)(hi - lo) >> 1, 2 * (s32)vplane);
    }
}
#endif
#endif


#ifdef FFT_VIEW_SPLIT
static void bk_reset(void)
{
#ifndef FFT_ARCHIVE_COLOURS
    memset(W->bk_of, 0xFF, sizeof W->bk_of);
#endif
    W->bk_n = 0; W->bk_over = 0;
}

// Keep the view's colours of scene row y before a ring changes it; 0: the backup is full of
// rows still changed (rings drawn now or rows still to put back)
#ifndef FFT_ARCHIVE_COLOURS
static u8 bk_save(s16 y)
{
    u8 s;
    if (W->bk_of[y] != 0xFF) return 1;
    if (W->bk_n < BK_N) s = W->bk_n++;
    else {                                      // a row put back since: its slot again
        for (s = 0; s < BK_N; s++) {
            s16 r = W->bk_row[s];
            if ((r < W->ring_y0 || r >= W->ring_y1) && (r < W->drop_y0 || r >= W->drop_y1)) break;
        }
        if (s == BK_N) return 0;
        W->bk_of[W->bk_row[s]] = 0xFF;
    }
    W->bk_of[y] = s; W->bk_row[s] = (u8)y;
    fcopy(W->bk[s][0], scene_l + y * SC_BYTES, SC_BYTES);
    fcopy(W->bk[s][1], scene_d + y * SC_BYTES, SC_BYTES);
    return 1;
}
#endif
#endif

#ifdef FFT_VIEW_SPLIT
// R4 colors and optional width mask are read in place; only depth is unpacked.
// The explicit historical control uses R2/R3 and its obsolete row-pool scratch.
#ifndef FFT_ARCHIVE_COLOURS
typedef char EdgeMaskFitsBackups[sizeof(W->bk) >= SC_BYTES_MAX*SC_HMAX ? 1 : -1];
#endif
#ifdef FFT_BAND_LZSA1
#include "view_columns.inc"
#endif
static const u8 *unpack_colours(u8 rot)
{
    const u8 *p=views[rot]+8,*mask;
    u16 extra=RD16(views[rot],2);           // optional mask bytes (ZX0 only in the control)
#if defined(FFT_BANDED_VIEWS)
    // `packed` counts from the band_rows word to the mask, so the tail is still
    // walked from the header without knowing how well the colours compressed.
    mask=views[rot]+10+RD16(views[rot],4);
    {
        s16 b_,nb_=(s16)(((u16)SC_H+BAND_ROWS-1)>>BAND_SHIFT);
        for(b_=0;b_<nb_;b_++){
            u16 n_; u8 *d_=band_get(rot,b_,&n_);
            u16 o_;
            if(!d_)break;                 // out of RAM: the rows already there stay
            o_=(u16)((u16)(b_<<BAND_SHIFT)*SC_BYTES);
#ifdef FFT_BAND_LZSA1
            band_turn(d_,scene_l+o_,n_,n_);
#else
            memcpy(scene_l+o_,d_,(u16)(n_*SC_BYTES));
            memcpy(scene_d+o_,d_+(u16)(n_*SC_BYTES),(u16)(n_*SC_BYTES));
#endif
        }
    }
#elif defined(FFT_ARCHIVE_COLOURS)
    mask=p+RD16(views[rot],1);
    memcpy(scene_l,p,2*SC_PLANE);
#else
    mask=p+RD16(views[rot],1);
    zx0_unpack(p,scene_l);
#endif
#ifdef FFT_EDGE_WIDTH_REVIEW
    if(extra && (st.scenery&1)) {
        const PlaneWord *m;
        PlaneWord *l=(PlaneWord *)scene_l,*d=(PlaneWord *)scene_d;
        u16 n=(u16)SC_PLANE>>2;
#ifdef FFT_ARCHIVE_COLOURS
        m=(const PlaneWord *)mask;
#else
        zx0_unpack(mask,(u8 *)W->bk);m=(const PlaneWord *)W->bk;
#endif
        while(n--) {
            PlaneWord bits=*m++,ink=~*d&bits;
            *l=(*l&~bits)|ink;l++;
            *d=(*d&~bits)|ink;d++;
        }
    }
#endif
    bk_reset();
    return mask+extra;
}
#endif

static void unpack_view(u8 rot)
{
    if (vbuf_rot == rot) return;
#ifdef FFT_BANDED_VIEWS
    if (!band_reserve()) return;          // no cache, no colours: keep the picture
#endif
#if defined(FFT_BANDED_VIEWS) && defined(FFT_BAND_LZSA1)
    depth_columns(rot);                   // first: it goes through the scene's planes
    unpack_colours(rot);
#elif defined(FFT_VIEW_SPLIT)
    zx0_unpack(unpack_colours(rot),vbuf);
    depth_rows();
#else
    zx0_unpack(views[rot], vbuf);
#endif
#ifdef FFT_TEXTURE_PREVIEW
    preview_iso_apply(rot);
#endif
    vbuf_rot = rot;
}

#if !defined(__m68k__) && defined(FFT_VIEW_SPLIT)
// the tests: byte b of row y of depth plane k (0 depth, 1 mask, 2 depth, 3 mask), 0 outside
// the row's span, as the four full planes of the former layout
u8 depth_byte(u8 k, s16 y, u16 b)
{
    const u8 *t; u16 x0, w;
    DEPTH_ROW(y, t, x0, w);
    return (u16)(b - x0) < w ? t[b + k * DEPTH_STRIDE] : 0;
}
void depth_planes(u8 *out)
{
    u16 y, b; u8 k;
    for (k = 0; k < 4; k++) for (y = 0; y < SC_H; y++) for (b = 0; b < SC_BYTES; b++) *out++ = depth_byte(k, (s16)y, b);
}
#endif

// is scene pixel (x, y) in front of everything nearer than view diagonal depth (not covered)?
#ifndef FFT_WATER_BANK
static u8 seen(s16 x, s16 y, u8 depth)
{
    const u8 *t;
    u16 x0, w, o = (u16)(x >> 3);
    u8 b = (u8)(0x80 >> (x & 7));
    DEPTH_ROW(y, t, x0, w);
    if ((u16)(o - x0) >= w) return 1;
    t += o;
    return !((t[0] > depth && t[DEPTH_STRIDE] & b) || (t[2 * DEPTH_STRIDE] > depth && t[3 * DEPTH_STRIDE] & b));
}
#endif

// n bytes b0.. of scene row y (the last into *tail when given): the pixels with
// something in front of view depth `depth` (a greater diagonal). The cursor's, the units' and
// the blade's cover, each made again only when what it covers changes.
static u32 cover_bytes(s16 y, s16 b0, u8 depth, u8 n, u8 *tail)
{
    const u8 *t;
    u16 x0, w, j;
    s32 s = DEPTH_STRIDE;
    if (tail) *tail = (u8)cover_bytes(y, (s16)(b0 + --n), depth, 1, RT_NULL);   // (the blade's: rare)
    if ((u16)y >= SC_H) return 0;
    DEPTH_ROW(y, t, x0, w);
    if (!w) return 0;                           // nothing in front on this row
    t += b0; j = (u16)(b0 - x0);
    return cover_row(t, j, w, depth, n, s, 2 * s, 3 * s);
}

// The cursor's mask (marker mk of tile c) dashed as the hidden rings where the view has something
// in front of it (a canal tile behind a higher street tile): the view's depth bytes compared a
// byte (8 pixels) at a time, made again only when the cursor or view changes.
// Visibility is mandatory on the first frame, including the AI's selected tile.
static const PlaneWord *cursor_mask(const Marker *mk, u16 c)
{
    u16 k = (u16)(c | st.rot << 8 | 0x8000);   // c: the tile, | 0x1000 a reach tile's marker
    s16 r, b0 = mk->x >> 3, sh = mk->x & 7, yy = mk->y;
    if (vbuf_rot != st.rot) return mk->m;
    if (W->cur_k == k) return W->cur_m;
    W->cur_wait = 0; W->left -= CUR_K;
    W->cur_k = k;
    for (r = 0; r < mk->rows; r++, yy++) {
        u32 cv = cover_bytes(yy, b0, mk->depth, 4, RT_NULL);
        cv &= yy & 1 ? 0xCCCCCCCCUL : 0x33333333UL;  // hidden but for the dashes (hide_pat)
        W->cur_m[r] = mk->m[r] & ~(cv << sh);
    }
    return W->cur_m;
}

// The water's glints of orientation rot: 2-pixel dashes on a lattice of the scene's pixels
// (every other row, one even column in 16, staggered by row: half the old one's, the water
// mock-ups' density, user 2026-12-18 "mets-en 2 fois moins") that slides 2 px right each
// phase (a current), on the water tiles' tops where the view shows them (not under a bank or a roof)
static void make_glints(u8 rot)
{
    u16 i;
#ifdef FFT_WATER_BANK                   // the chapter's descriptor (tools/chapter_desc.py)
    const u8 *p=cdesc+CD(WATER);
    p+=RD16(p,rot);
    for(i=0;i<4;i++) {
        u8 n=(u8)RD16(p,0);p+=2;W->glints[i]=n;
        W->puddle[i]=p;p+=(u16)n*2;
    }
#else
    memset(W->glints, 0, sizeof W->glints);
    for (i = 0; i < MAP_N; i++) {
        s16 u, v, x, y, r, px;
        if (!map_tiles[i].water) continue;
        view_of(rot, TILE_X[i], TILE_Z[i], &u, &v);
        x = scene_x(rot, u, v) - HW;    // the surface: `stand` is the wading floor (surface.inc)
        y = scene_y(u, v) - map_tiles[i].stand * (HU / 2) - map_tiles[i].water * HU;
        for (r = 1; r < 11; r++) {
            s16 py = y + r, k = r < 6 ? r : 11 - r;
            if ((py & 1) || (u16)py >= SC_H) continue;
            for (px = (x + 10 - 2 * k + 1) & ~1; px + 1 < x + 14 + 2 * k; px += 2) {
                u8 ph = (u8)(((px >> 1) + 3 * (py >> 1)) & 7), n;
                if (ph > 3 || px < 0 || px + 1 >= SC_W) continue;
                n = W->glints[ph];
                if (n >= GLINTS || !seen(px, py, (u8)(u + v)) || !seen(px + 1, py, (u8)(u + v))) continue;
                W->glint[ph][n].x = px; W->glint[ph][n].y = py;
                W->glints[ph] = (u8)(n + 1);
            }
        }
    }
#endif
}

// this frame's glints on the screen, white (a phase every 8 frames)
#ifndef GLINTS_HOOK
#define GLINTS_HOOK                     // (a PC check counts the frames that drew them)
#endif
// A glint's two pixels in one byte (two only when they straddle, x & 7 == 7), the mask from a
// table and the row by shifts: ti-cycles on Lenalia's water (157 glints a phase), 71.0k -> 39.3k
// a frame (41.3k with an odd camera x) -- the per-pixel loop shifted by a variable count twice.
#if RT_PBYTES != 30
#error draw_glints computes y * 30 with shifts
#endif
static void draw_glints(void)
{
    u8 ph = (u8)((st.tick >> 3) & 3), n = W->glints[ph];
    u8 *const l = (u8 *)rt_light, *const d = (u8 *)rt_dark;
    GLINTS_HOOK;
#ifdef FFT_WATER_BANK                   // scene_asm.inc: the loop in 68000 asm on the TI
    glint_rows(W->puddle[ph], n, st.camx, st.camy, l, d);
#else
    u8 i;
    for (i = 0; i < n; i++) {
        s16 x = W->glint[ph][i].x - st.camx, y = W->glint[ph][i].y - st.camy;
        u16 o;
        u8 b;
        if ((u16)y >= RT_H || (u16)x >= RT_W - 1) continue;
        o = ((u16)y << 5) - ((u16)y << 1) + ((u16)x >> 3);
        b = GLINT_MASK[x & 7];
        l[o] &= b; d[o] &= b;
        if ((x & 7) == 7) { l[o + 1] &= 0x7F; d[o + 1] &= 0x7F; }
    }
#endif
}
#ifdef FFT_CHAPTER
#include "rain.inc"
#endif
#if defined(FFT_SURFACE) && !defined(FFT_MODULES)
#include "surface.inc"           // water and terrain effects (campaign/SURFACE_FX.md)
#endif

// the screen-aligned copy of the scene (W->bg) brought up to date on a box of the scene (pixels
// x .. x + w - 1, rows y .. y + h - 1) that changed: it stays valid while rings come and go
static void bg_patch(s16 x, s16 y, s16 w, s16 h)
{
    s16 j0, j1, sh = st.camx & 15, wb = (st.camx >> 4) << 1;
    if (!(W->bg_ok || W->bg_part) || W->bg_x != st.camx || W->bg_y != st.camy) return;
    x -= st.camx; y -= st.camy;                // (a copy partly made: the rest comes after)
    if (y < 0) { h += y; y = 0; }
    if (y + h > RT_H) h = RT_H - y;
    if (h <= 0 || x + w <= 0 || x >= RT_W) return;
    j0 = x < 0 ? 0 : x >> 4; j1 = (x + w - 1) >> 4;
    if (j1 >= RT_W / 16) j1 = RT_W / 16 - 1;
    bg_rows(scene_l + (st.camy + y) * SC_BYTES + wb + 2 * j0, (u8 *)W->bg[0] + y * (RT_W / 8) + 2 * j0,
            h, (s16)(j1 - j0 + 1), (u16)sh, (u16)SC_BYTES, (u16)SC_PLANE, (u16)sizeof W->bg[0]);
}

// a new view, or many rings to drop (a Move's): copied whole (130k); a few (an attack's): only
// their boxes put back from the view (~7k each; the frame an attack starts went over the
// budget with the whole copy). The new rings are then all drawn in one frame (~18k each), as
// FFT shows them at once: a Move's is a stall (zone 10 under ti-cycles), as a turn of the view

static u8 bg_usable(void)
{
    return W->bg_ok && W->bg_x == st.camx && W->bg_y == st.camy && W->bg_ver == scene_ver;
}
// scene rows [y, y + n) put back from the view (u32 copies: ~0.6k a row)
static void scene_rows(s16 y, s16 n)
{
#if defined(FFT_BANDED_VIEWS)
    s16 end=(s16)(y+n);
    while(y<end){
        u16 bn_; u8 *d=band_get(scene_rot,(s16)(y>>BAND_SHIFT),&bn_);
        s16 first,take;
        if(!d)return;                     // out of RAM: the rows already there stay
        first=(s16)(y&~(BAND_ROWS-1));take=(s16)(first+(s16)bn_-y);
        if(take>(s16)(end-y))take=(s16)(end-y);
#ifdef FFT_BAND_LZSA1
        band_turn(d+(y-first),scene_l+(u16)(y*SC_BYTES),bn_,(u16)take);
#else
        {
            u16 off=(u16)((u16)(y-first)*SC_BYTES),bytes=(u16)(take*SC_BYTES);
            memcpy(scene_l+(u16)(y*SC_BYTES),d+off,bytes);
            memcpy(scene_d+(u16)(y*SC_BYTES),d+(u16)(bn_*SC_BYTES)+off,bytes);
        }
#endif
        y=(s16)(y+take);
    }
#elif defined(FFT_ARCHIVE_COLOURS)
    const u8 *p=views[scene_rot]+8+(u16)(y*SC_BYTES),*q=p+SC_PLANE;
    u16 bytes=(u16)(n*SC_BYTES);
    memcpy(scene_l+y*SC_BYTES,p,bytes);memcpy(scene_d+y*SC_BYTES,q,bytes);
#ifdef FFT_EDGE_WIDTH_REVIEW
    if((st.scenery&1)&&RD16(views[scene_rot],2)){
        const u8 *m=q+SC_PLANE;u8 *l=scene_l+y*SC_BYTES,*d=scene_d+y*SC_BYTES;
        u16 count=bytes>>1;
        while(count--){u16 bits=RD16(m,0),ink=(u16)~RD16(d,0)&bits;
            WR16(l,0,(RD16(l,0)&~bits)|ink);WR16(d,0,(RD16(d,0)&~bits)|ink);
            m+=2;l+=2;d+=2;}
    }
#endif
#elif defined(FFT_VIEW_SPLIT)                    // historical row backup control
    for (; n > 0; n--, y++) {
        u8 s = W->bk_of[y];
        if (s == 0xFF) continue;
        fcopy(scene_l + y * SC_BYTES, W->bk[s][0], SC_BYTES);
        fcopy(scene_d + y * SC_BYTES, W->bk[s][1], SC_BYTES);
    }
#else
    PlaneWord *a = (PlaneWord *)(scene_l + y * SC_BYTES), *b = (PlaneWord *)(scene_d + y * SC_BYTES);
    const PlaneWord *p = (const PlaneWord *)(vbuf + y * SC_BYTES), *q = (const PlaneWord *)(vbuf + SC_PLANE + y * SC_BYTES);
    u16 k = (u16)(n * (SC_BYTES / 4));
    while (k--) { *a++ = *p++; *b++ = *q++; }
#endif
}

#ifdef FFT_REACH_CONTOUR
// The Move's style the reach is drawn in: aims keep their inverted full tiles.
static u8 move_style(void) { return AIMING(st.mode) ? 0 : st.reach_contour; }
#endif
static u8 ring_style(void)
{
    return RINGS(st.mode) ? (u8)(1 | (AIMING(st.mode) ? 2 : 0) | (st.over ? 4 : 0)
        | (HIDDEN_WHOLE() ? 32 : 0)
#ifdef FFT_REACH_CONTOUR
        | (move_style()==REACH_DOTS ? 16 : move_style() && contour_gfx ? 8 : 0)
#endif
        ) : 0;
}

// Reach costs can change without changing any displayed tile. Compare exact
// membership bits only on invalidation, never in the ordinary frame path.
static u8 rings_unchanged(void)
{
    u16 i=0;u8 j=0;
    if(W->ring_style!=ring_style())return 0;
    if(!W->ring_style)return 1;
    while(i<MAP_N){
        u8 bits=0,bit=1;
        do {if(st.reach[i]!=0xFF)bits|=bit;i++;bit=(u8)(bit<<1);}
        while(bit && i<MAP_N);
        if(bits!=W->ring_bits[j++])return 0;
    }
    return 1;
}

#ifdef FFT_REACH_CONTOUR
// Four-neighbour boundary, including holes and disconnected landing regions.
// Screen edges are top-right, right-bottom, bottom-left, left-top. Rotate the
// world neighbour bits, then reflect them with the same source-camera rule.
static u8 reach_edges(u8 i,u8 rot)
{
    #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define reflected CONTOUR_REF_reflected
#else
static const u8 reflected[16]={0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
#endif
    u8 bits=0,x=TILE_X[i],z=TILE_Z[i];
#ifdef FFT_CHAPTER
    static const s8 dx[4]={0,1,0,-1},dz[4]={-1,0,1,0};
    u8 side,layer=node_layer(i);
    for(side=0;side<4;side++) {
        u16 next=node_at(x+dx[side],z+dz[side],layer);
        if(next>=MAP_N||st.reach[next]==255)bits|=(u8)(1U<<side);
    }
#else
    if(!z||st.reach[i-MAP_W]==0xFF)bits|=1;
    if(x==MAP_W-1||st.reach[i+1]==0xFF)bits|=2;
    if(z==MAP_H-1||st.reach[i+MAP_W]==0xFF)bits|=4;
    if(!x||st.reach[i-1]==0xFF)bits|=8;
#endif
    bits=(u8)(((bits<<rot)|(bits>>(4-rot)))&15);
#ifdef FFT_SOURCE_CAMERA
    return reflected[bits];
#else
    return bits;
#endif
}
#endif

// The marker a reach tile draws, or 0 when the contour style hides it. Split
// out because the banded traversal below asks for it twice: once to sort the
// tiles by band, once to draw them in that order.
#ifdef FFT_REACH_CONTOUR
// The Move's default style: an 8 x 4 white diamond outlined in black at the tile's centre,
// composed by the rings' own routine (whole where the scenery hides it: ring_whole) on
// four rows instead of the tile's twelve: opening Gariland's 45-tile Move costs about half.
// Its mask is dot[0..3], its black dot[3..6].
static const PlaneWord dot[7]={0x003C0000UL,0x00FF0000UL,0x00FF0000UL,0x003C0000UL,0x00C30000UL,0x00C30000UL,0x003C0000UL};
#endif
static u8 ring_marker(u8 rot, u8 i, Marker *k)
{
#ifdef FFT_REACH_CONTOUR
    u8 s=move_style();
    if(s==1 && contour_gfx){
        u8 edges=reach_edges(i,rot);
        if(!edges)return 0;
        marker(rot,i,1,k);k->edges=edges;return 1;
    }
#endif
    marker(rot,i,0,k);
#ifdef FFT_REACH_CONTOUR
    if(s==REACH_DOTS){k->y+=(k->rows>>1)-2;k->rows=4;k->m=dot;k->l=dot+3;}   // the dot's four rows only
#endif
    return 1;
}

#ifdef FFT_REACH_CONTOUR
// The Move's dots behind a unit. The units are drawn after the scene, so a dot under a unit's
// head showed nothing at all (Orbonne, Ramza's Move: the tiles behind Agrias and Gafgarion,
// user 2026-12-14). The ring pass lists, farthest first, the dots a unit's drawn box (outline,
// diamond) overlaps from behind, those the scenery hides in front of one (its cover keeps a
// visible one, not a hidden one) and those on the same pixels as a listed one; they are drawn
// again over the units, whole, by the scenery's own rule: inverted when the scenery hides the
// dot, or when it lies behind a unit with its centre in the body box. Decided once per pass,
// from the standing units' feet (W->feet), so a breathing unit cannot make one blink.
static __attribute__((noinline)) void dot_under_units(const Marker *mk, u8 i)
{
    const Unit *u = st.unit;
    const Feet *f = W->feet;
    s16 mx = mk->x, my = mk->y;
    u8 k = W->dov_n, fl = 0, n = ring_inv, c = NUNIT;
    typeof(W->dov[0]) *d = W->dov, *e = d + k;
    if (my < 0) { my += (mk->rows >> 1) - 2; fl = 1; }   // above the scene: always listed (ensure_scene)
    if (k >= DOV_N || unit_at_cell(i)) return;
    for (; c; c--, u++, f++) {                  // the dot's 8 x 4 against the unit's boxes
        s16 x = mx + 8 - f->x, y = my - f->y;
        u8 top = u->team == TEAM_ENEMY ? UNIT_FOOT + FOE_H + 4 : UNIT_FOOT + 4;
        if (u->x >= MAP_W || (u16)(x + 16) > 24 || (u16)(y + top) > UNIT_SH - UNIT_FOOT + top) continue;
        if (mk->depth >= f->depth) { fl |= n; continue; }   // in front: the unit's cover keeps
        fl = 1;                                 // it, unless the scenery hides it
        if ((u16)(x + 12) < 16 && (u16)(y + 2 + UNIT_FOOT) < UNIT_SH)
            n = 1;                              // behind, its centre in the body: half hidden
    }
    if (!fl) {                                  // or a dot drawn again over it (same column)
        for (; d < e; d++) if ((u16)(d->x - mx) < 2 && (u16)(d->y - my + 3) < 7) goto add;
        return;
    }
add:
    e->x = mx | n; e->y = my; W->dov_n = k + 1;
}
#endif
static void ensure_scene(u8 rot)
{
    u16 i, j, drawn;
    u8 spread = 0;                      // the composition may stop on the budget
    Marker mk;
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
    if (scene_rot != rot) frame_stall = 1;       // initial load or a rotated view
#endif
    if (scene_rot == rot && scene_seq == hl_seq) {
        if (W->drop_y0 < W->drop_y1) goto drop;
        if (W->ring_i >= MAP_N && !W->ring_patch) return;
        goto rings;
    }
    if(scene_rot==rot && W->drop_y0>=W->drop_y1 && W->ring_i>=MAP_N && !W->ring_patch && rings_unchanged()){
        scene_seq=hl_seq;return;
    }
    unpack_view(rot);
    if (scene_rot != rot) {
        make_glints(rot);
#ifndef FFT_VIEW_SPLIT                          // (split: unpack_view wrote them there)
        memcpy(scene_l, vbuf, 2 * SC_PLANE);
#endif
        scene_ver++;
        W->drop_y0 = W->drop_y1 = 0;
    } else if (W->ring_y0 < W->ring_y1) {          // the rows the rings are on, put back below
        if (W->drop_y0 >= W->drop_y1) { W->drop_y0 = W->ring_y0; W->drop_y1 = W->ring_y1; }
        else {
            if (W->ring_y0 < W->drop_y0) W->drop_y0 = W->ring_y0;
            if (W->ring_y1 > W->drop_y1) W->drop_y1 = W->ring_y1;
        }
    }
    scene_rot = rot; scene_seq = hl_seq;
    W->ring_i = 0; W->ring_patch = 0;   // a pass that was interrupted starts over

    W->ring_y0 = SC_H; W->ring_y1 = 0;
drop:
    if (W->drop_y0 < W->drop_y1) {                 // the rings going: their rows put back from
        // Input feedback is mandatory: old ranges disappear in this render,
        // never row-by-row over later frames (GAME_DESIGN.md).
        s16 n = W->drop_y1 - W->drop_y0;
        W->drop_wait = 0;
#ifdef FFT_VIEW_SPLIT
        if (W->bk_over) {                          // rings went past the backup: the colours
            unpack_colours(scene_rot);            // same selected width, no rings
            scene_ver++;
            W->drop_y0 = W->drop_y1; W->left -= RELOAD_K;
            goto rings;
        }
#endif
        scene_rows(W->drop_y0, n);                 // copy, 130k, or the rings' boxes one by one,
        bg_patch(0, W->drop_y0, SC_W, n);          // ~10k each, went over the budget)
        W->drop_y0 += n; W->left -= n * ROW_K;
        // The old rings going is the frame's work; the new ones start on the
        // next one rather than piling a second pass onto the same budget.
        if (W->drop_y0 < W->drop_y1 || W->left < 0) return;
    }
rings:
    dst_scene();
    if (!RINGS(st.mode)) { W->ring_i = MAP_N; W->ring_patch = 0; W->ring_style=0; return; }
    if (W->reach_wait) return;          // a partial reach would draw a partial ring
    ZB(10);
    if (W->ring_patch) goto patch;
    // Spreading is only safe while the screen is served from its copy: without
    // it `screen_scene` draws the scene itself, which would show the rings half
    // composed. Then the pass runs to the end in this frame, as it used to.
    // The player's own Move does not spread either: spread over the frames the rest of the
    // picture costs, its 35 rings showed 28 emulated frames after ENTER; in one frame, 10: the
    // one after the menu closes (2026-12-04, at the price of that one long frame). The AI's moves and the aims keep it.
    spread = bg_usable() && (st.ai || st.mode != M_TARGET);
    if (W->ring_i == 0) {               // the pass starts: the union and the bits are fresh
        memset(W->ring_bits,0,sizeof W->ring_bits);
#ifdef FFT_REACH_CONTOUR
        W->dov_n = 0;
#endif
        W->ring_x0 = SC_W; W->ring_x1 = 0;
    }
    // The ring pass no longer reads the view, so the band cache is untouched by
    // it: the markers are drawn straight in map order, without the sort, the
    // second marker() per reach tile and the per-band scan the band order cost
    // (campaign/CORE_REACH_ARCHIVE.md).
#ifdef FFT_REACH_CONTOUR
    ring_whole = (u8)(move_style() == REACH_DOTS);
    ring_rev = (u8)(ring_whole && ((rot + 1) & 2));    // core_grid_view: depth u + v falls with z in views 1, 2
#endif
    ring_inv = 0;
    for (j = W->ring_i, drawn = 0; j < MAP_N; j++) {
        i = RING_TILE(j);
        if (st.reach[i] == 0xFF) continue;
        W->ring_bits[i>>3]|=(u8)(1U<<(i&7));
        // The scene is off screen until the patch below, so the composition can
        // stop on the budget and go on next frame: the rings still appear all
        // at once, but the game never stands still waiting for them.
        // The opening frame already carries the reach computed: it composes one
        // marker, not the floor the frames after it get.
        // Stop while a marker can still be paid for, not once the budget is already spent:
        // the test is made before composing, so `< 0` overshoots by a whole marker.
        if (spread && drawn >= (W->ring_i ? RING_MIN : 1) && W->left < RING_K) { W->ring_i = j; ZE(10); return; }
        drawn++;
        if (!ring_marker(rot, (u8)i, &mk)) continue;
#ifdef FFT_REACH_CONTOUR
        ring_inv = (u8)(ring_whole && !st.over && !HIDDEN_WHOLE() && ring_most_hidden(&mk));
        // On the rows the view's window cuts (copy_view) the scene has none: a tile there is one of
        // the dots drawn over the screen, whatever the style, black for an aim.
        if (mk.y < 0 && AIMING(st.mode)) ring_inv = 1;
        if (ring_whole || mk.y < 0) dot_under_units(&mk, (u8)i);
        if (mk.y < 0) continue;
#endif
        W->left -= RING_K * mk.rows / 12;
        if (mk.y < W->ring_y0) W->ring_y0 = mk.y;
        if (mk.y + mk.rows > W->ring_y1) W->ring_y1 = mk.y + mk.rows > SC_H ? SC_H : mk.y + mk.rows;
#if defined(FFT_VIEW_SPLIT) && !defined(FFT_ARCHIVE_COLOURS)
        { s16 y; for (y = W->ring_y0 > mk.y ? W->ring_y0 : mk.y; y < mk.y + mk.rows && y < SC_H; y++) if (!bk_save(y)) W->bk_over = 1; }
#endif
        ring_into_scene(&mk);
        ring_inv = 0;
        if(mk.x<W->ring_x0)W->ring_x0=mk.x;
        if(mk.x+24>W->ring_x1)W->ring_x1=mk.x+24;
    }
    W->ring_i = MAP_N;                  // every reach tile is drawn
    // All rings appear together. Patch their union once, avoiding repeated
    // screen-cache shifts where adjacent/sloped markers overlap -- and on its
    // own frame when the last composed markers already spent the budget, so no
    // frame of the pass carries both.
    if (spread && W->left < PATCH_K && !W->ring_patch) { W->ring_patch = 1; ZE(10); return; }
patch:
    W->ring_patch = 0;
    bg_patch(W->ring_x0,W->ring_y0,W->ring_x1-W->ring_x0,W->ring_y1-W->ring_y0);
    W->ring_style=ring_style();
    ZE(10);
}

#ifdef FFT_REACH_CONTOUR
// (dot_under_units, above ensure_scene, lists them; dots_blit.inc draws them.)
#include "dots_blit.inc"
static __attribute__((noinline)) void dots_over_units(void)
{
    if (!W->dov_n || W->ring_i < MAP_N || W->ring_patch || !RINGS(st.mode)) return;
    dots_blit(&W->dov[0].x, W->dov_n, (s16)(st.camx - 8), st.camy, (u8 *)rt_light, (u8 *)rt_dark);
}
#endif

#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u16 scene_checksum(void)
{
    u16 a = 0, b = 0, i;
    for (i = 0; i < (u16)(SC_BYTES * SC_H); i++) {
        a = (a + scene_l[i]) % 255; b = (b + a) % 255;
        a = (a + scene_d[i]) % 255; b = (b + a) % 255;
    }
    return (u16)(b << 8 | a);
}
#endif

// ---------------------------------------------------------------- reach and paths
static const s8 dir_x[4] = { 1, -1, 0, 0 }, dir_z[4] = { 0, 0, 1, -1 };
#ifdef FFT_CHAPTER
#define EDGE_ROW(id) (W->eg+((u16)(id)<<W->edge_shift))
// Direction is stored only for leaps; absent first nodes remain explicit.
// This retains the accepted one-gap blocker policy while removing via rows.
static u16 edge_via(u8 id,u8 kind)
{return kind&4?MAP_N:W->via[id][kind>>6];}
#define CORE_NAV_COMPACT
#else
#define EDGE_ROW(id) W->eg[id]
#endif
#define CORE_NAV_MAP W
#ifdef FFT_CHAPTER
#define FFT_NAV_SPANS
#endif
#include "tactical_search.inc"
#undef CORE_NAV_MAP
#undef CORE_NAV_COMPACT

// FFT's movement spread (battle_move_calculate_spread, measured on the original's move ranges;
// RE_NOTES.md § Moving): the Move points each tile costs from tile c: a step 1, from water to
// water 2, not into water from land with the last point; a jump over one tile 2 (from water 3;
// Jump 2 or more: to a tile no lower by at most Jump half units, over ground no higher than it,
// no enemy there); a step's height within Jump (out of water: from its surface); enemies block,
// allies can be crossed. limit: the most it spends (dist 0xFF beyond); from: the previous tile.
#ifdef FFT_CHAPTER
#include "movement_runtime.inc"
#endif
static u8 lower(u8 c)                    // a tile's height a unit leaves it from (half units)
{
    return (u8)(map_tiles[c].stand + (map_tiles[c].water << 1));
}
static u8 tile_h(const Tile *t);

// the moves out of each tile a unit with that Jump can make whatever the units (to a walkable
// tile, within its heights; a jump: over lower ground), made once: each its tile and kind (1 a
// jump, 2 into water)
#ifdef FFT_MODULES
static void edges(u8 jump)
{
    ModCtx *c;mod_call(MOD_MOVEMENT,255,0);c=mod_context(MOD_MOVEMENT);
    c->cast_ability=jump;mod_call(MOD_MOVEMENT,0,255);
}
#else
#include "movement_edges.inc"
#endif

#ifdef FFT_CHAPTER
// Tactical binding only: the chapter frontend supplies matching scenery/depth.
// Validate before changing live pointers. Counts include256; cell IDs stay bytes.
// Topology allocation failure retains the previous complete binding.
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 battle_bind_grid(const CoreGrid *grid,const Tile *tiles,const u8 *x,const u8 *z)
{
    u16 i;u8 grid_upper=0;
    if(!W||!tiles||!x||!z)return 0;
    if(grid) {
        if(!core_grid_valid(grid)||grid->count>MAP_NMAX||
           grid->width>MAP_WMAX||grid->height>MAP_HMAX)return 0;
        for(i=0;i<grid->count;i++) {
            CoreTilePosition p;
            if(!core_grid_position(grid,(u8)i,&p))return 0;
            if(x[i]!=p.x||z[i]!=(p.z_layer&31))return 0;
            if(p.z_layer&32)grid_upper=SURFACE_GRID_UPPER;
        }
    }
    if(!nav_reserve(grid?grid->count:MAP_N,grid_upper!=0))return 0;
    if(grid){map_w=grid->width;map_h=grid->height;map_n=grid->count;}
    grid_tables();
    W->surface_flags=grid_upper;
    W->surface=RT_NULL; // a tactical rebind must not retain another map's collision columns
    W->grid=grid;W->node_x=x;W->node_z=z;map_tiles=tiles;
#ifdef FFT_MODULES
    mod_id=0;
#endif
    for(i=0;i<MAP_N;i++) {
        W->hs[i]=tiles[i].stand;W->hl[i]=lower((u8)i);
        W->hw[i]=(u8)((tiles[i].walk!=0)|(tiles[i].water<<1));
        W->top[i]=(u16)(tile_h(&tiles[i])*12);
    }
    W->ej=255;W->edge_sig=0;W->from_who=0;W->cur_k=0;W->reach_pre=0;
    memset(W->feet_k,0,sizeof W->feet_k);
    W->bg_ok=W->bg_part=0;
    return 1;
}
#endif
#endif

#ifdef FFT_CHAPTER
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 battle_bind_surface(const u8 *bank,u16 bytes)
{
    if(!W||!surface_valid(bank,bytes,MAP_W,MAP_H))return 0;
    W->surface=bank+SURFACE_HEADER;
    W->surface_flags=(W->surface_flags&SURFACE_GRID_UPPER)|surface_profile(W->surface,(u16)MAP_W*MAP_H)|(bank[3]=='2'?SURFACE_TERRAIN:0);
    if(W->surface_flags&SURFACE_GRID_UPPER)W->surface_flags|=SURFACE_ROOM;
    W->ej=255;W->edge_sig=0;movement_profile();
    return 1;
}
#endif
#endif

// started by spread_start, carried on by spread_go a number of tiles at a time (the AI's spread
// over the map takes several frames); 1 once done
static void spread_start(u8 who, u8 c, u8 limit, u8 *dist, u8 *from, u8 out, const u8 *need, u16 left)
{
    const Unit *un = &st.unit[who];
    u8 *blk = W->blk, i, foe = un->team == TEAM_ENEMY, jump=un->jump;
#ifdef FFT_CHAPTER
    if(W->surface)jump=step_jump_cap(jump);
    if(core_status_current(&un->statuses,2)&64)out|=CORE_NAV_FLOAT;
#endif
#ifdef FFT_CHAPTER
    if (!W->move_kind&&W->ej!=jump) edges(jump);
#else
    if(W->ej!=jump)edges(jump);
#endif
    memset(blk, 0, MAP_N);
    for (i = 0; i < NUNIT; i++) {
        const Unit *u = &st.unit[i];
        if (!DC_OBJ(u->dc) && (u->team == TEAM_ENEMY) != foe) blk[UNIT_CELL(u)] = 1;
    }
    // Resident callers use validated map IDs, generated edges and bounded
    // Move/AI limits; keep repeated parameter validation outside this hot path.
#ifdef FFT_CHAPTER
    if(W->move_kind){
        if(W->move_kind>=2){movement_direct(who,c,limit,dist,from,out);return;}
        out|=CORE_NAV_CUSTOM|CORE_NAV_WIDE;
    }
#endif
    core_nav_begin(&W->nav,MAP_N,c,limit,dist,from,blk,out,need,left);
}

static u8 spread_go(u16 n)
{
    // This build binds rows to Work at compile time; no dynamic graph view is needed.
    return core_nav_step(&W->nav,RT_NULL,n);
}

static void bfs(u8 who, u8 *from)
{
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
    movement_ready(who);
#endif
    const Unit *un = &st.unit[who];
    spread_start(who, (u8)(UNIT_CELL(un)), un->move, st.reach, from, 0, RT_NULL, 0);
    spread_go(0xFFFF);
}

#ifdef FFT_MODULES
static void reach_bind(u8 who){ModCtx *ctx;movement_ready(who);mod_call(MOD_MOVEMENT,255,0);ctx=mod_context(MOD_MOVEMENT);ctx->cast_actor=who;}
void compute_reach(u8 who){reach_bind(who);mod_call(MOD_MOVEMENT,8,0);}
static u8 compute_reach_begin(u8 who){reach_bind(who);return (u8)mod_call(MOD_MOVEMENT,14,0);}
static u8 compute_reach_step(u8 who,u8 n){ModCtx *ctx;mod_call(MOD_MOVEMENT,255,0);ctx=mod_context(MOD_MOVEMENT);ctx->cast_actor=who;return (u8)mod_call(MOD_MOVEMENT,15,n);}
#else
#include "reach_menu.inc"
#endif

#ifdef FFT_CHAPTER
// THE MOVE CAMERA (Settings' Camera row, "dynamic", the default; 3DS report 6e0c6cf3: "the
// unit fully hidden"): the player's own Move turns to the view that shows the most of its
// markers, counted from the map's table of the markers each view shows (MOD_AI_SETUP's op 7,
// ai_camera.inc move_step). The resident keeps a flag and the call, in game_render before the
// scene: the heap is the battle's tightest budget.
static u8 move_cam;                    // reach_open: the player's own Move, its camera asked
#define MOVE_CAM
#endif

// The player's Move reach is spread over frames: the spread alone costs ~90k, which the
// opening frame cannot pay on top of composing the rings. Nothing reads `st.reach` while
// it is pending -- the scene keeps its rings off, and the one input block that reads it
// forces the spread to its end in its own frame (campaign/CORE_REACH_ARCHIVE.md).
//
// Opening Move only arms it: the frame that closes the turn menu redraws the whole scene
// and has no room for the preparation (60k) on top, so the slices start on the next one.
static void reach_open(u8 who)
{
    W->reach_wait = (u8)(who + 1); W->reach_go = 0;
#ifdef MOVE_CAM
    move_cam = 1;                       // the player's own Move: its camera once its reach stands
#endif
}
static void reach_force(void)
{
    u8 who = W->reach_wait;
    if (!who) return;
    W->reach_wait = 0;
    if (W->reach_go == 2) return;                 // the spread finished, the rings are next
    if (W->reach_pre == who && W->pre_seq == hl_seq) {   // made while the menu waited:
        W->pre_seq = ++hl_seq;                    // the rings only
        return;
    }
    if (!W->reach_go && compute_reach_begin((u8)(who - 1))) return;
    while (!compute_reach_step((u8)(who - 1), 255)) {}
    W->reach_pre = who; W->pre_seq = hl_seq;      // ...and kept for a Move opened again
}

// The player's Move reach made while the turn menu waits (the user, 2026-12-14: the reach tiles
// at once after [ENTER] on Move): once the menu has stood whole PRE_IDLE frames with no key, the
// camera still, the whole reach in that one frame (the module, the spread: ~190k). [ENTER] then
// only composes the rings: the frame that opens Move loses the spread. st.reach stays valid while
// the battle stays in the menu or the tile choice; anything else (an aim's range, a walk, the AI)
// drops it. The hl_seq the spread bumps is put back: the scene keeps its picture (no rings in
// the menu), and reach_force bumps it when the rings are due.
#define PRE_IDLE 8
static void reach_prepare(void)
{
    u8 who = st.act, seq;
    if (W->reach_pre == who + 1 && W->pre_seq == hl_seq) return;
    if (st.ai || st.moved || !W->hud_ok || rt_keys || !bg_usable()) { W->pre_idle = 0; return; }
    if (++W->pre_idle < PRE_IDLE) return;
#ifdef FFT_CHAPTER
    if (!unit_can_move(&st.unit[who])) return;
#endif
    seq = hl_seq;
    compute_reach(who);
    hl_seq = seq;
    W->reach_pre = (u8)(who + 1); W->pre_seq = seq;
    W->left = 0;                                  // this frame's optional work waits
}

// the path to (tx, tz) from the steps of who's reach (made again unless compute_reach made them:
// a spread costs ~90k)
#ifndef FFT_PRODUCTION_CORE
u8 make_path(u8 who, u8 tx, u8 tz)
{
    u16 cell=node_at(tx,tz,0);
    if(cell>=MAP_N){st.path_n=0;return 0;}
    return make_path_cell(who,(u8)cell);
}
#endif
#ifdef FFT_MODULES
u8 make_path_cell(u8 who,u8 c)
{
    ModCtx *ctx;movement_ready(who);mod_call(MOD_MOVEMENT,255,0);ctx=mod_context(MOD_MOVEMENT);
    ctx->cast_actor=who;ctx->cast_ref=c;return (u8)mod_call(MOD_MOVEMENT,7,0);
}
#else
#include "path_menu.inc"
#endif

// ---------------------------------------------------------------- attack
// FFT's Attack with the battle's weapons (RE_NOTES.md § Attack: read in the decompilation,
// checked on the original's previews and attacks). A sword or knife strikes the four tiles
// around the unit whose standing height is at most 3 below or 2.5 above its own; the target
// facing the attacker evades with its class evade (no shields, accessories or Weapon Guard
// at Gariland), from the side or the back it is always hit. XA: PA (a sword, bare hands) or
// (PA + Speed) / 2 (a knife), changed by the signs' compatibility, then on a critical hit
// (4 %) XA + 0..XA - 1 and the target pushed a tile away; damage XA * WP (bare hands: PA *
// Brave / 100), at most 999.
#ifdef FFT_MODULES
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
void attack_range(u8 who){st.formula.actor=who;mod_call(MOD_TURN,2,0);}
#endif
#else
#include "attack_range.inc"
#endif

// from the target: the attack's dominant axis against its facing (a tie: either axis)
u8 attack_side(u8 a, u8 t)
{
    const Unit *ua = &st.unit[a], *ut = &st.unit[t];
    s16 dx = (s16)ua->x - ut->x, dz = (s16)ua->z - ut->z;
    s16 ax=dx<0?-dx:dx,az=dz<0?-dz:dz,d;
    if(!ax&&!az)return SIDE_BACK;
    if(ut->face<2){if(ax<az)return SIDE_SIDE;d=dx;}
    else{if(az<ax)return SIDE_SIDE;d=dz;}
    if(ut->face&1)d=-d;
    return d>0?SIDE_FRONT:SIDE_BACK;
}

// from the front the target evades with its class evade, from the front or a side with its
// shield's (SHIELD_EV); Defending halves the base hit (100): the chance (base - evade) * 100
// / base, times (base - shield) / base
u8 hit_chance(u8 a,u8 t)
{
#ifdef FFT_CHAPTER
    return magic_hit(a,t,NO_ABIL,0);
#else

#ifdef FFT_CHAPTER
    if(!unit_can_act(&st.unit[a]))return 0;
    if(unit_petrified(&st.unit[t])||unit_airborne(&st.unit[t]))return 0;
    if((st.unit[t].status_flags&STATUS_NO_EVADE)||unit_transparent(&st.unit[a]))return 100;
#endif
    const Unit *ut = &st.unit[t];
    u8 side = attack_side(a, t), base = unit_physical_base(&st.unit[a],ut), ev = side == SIDE_FRONT ? jobs[ut->job].cev : 0;
    u16 hit;
    if (ev > base) ev = base;
    hit = (u16)((base - ev) * 100 / base);
#ifdef FFT_CHAPTER
    if (side != SIDE_BACK && (ev = SHIELD_EV(ut)) != 0) {
        if (ev > base) ev = base;
        hit = (u16)(hit * (base - ev) / base);
    }
#endif
    return (u8)hit;
#endif
}

// XA = x changed by the signs' compatibility (at least 1)
static s16 zodiac_xa(const Unit *ua, const Unit *ut, s16 xa)
{
    u8 c = zodiac_compat[ua->zodiac > ut->zodiac ? ua->zodiac - ut->zodiac : ut->zodiac - ua->zodiac];
    u16 p = (u16)(xa * 25);
    if (c == 3) c = ua->female == ut->female ? 4 : 5;       // opposite signs: worst, best
    if (c == 1) xa -= p / 100;
    else if (c == 2) xa += p / 100;
    else if (c == 4) xa -= p / 50;
    else if (c == 5) xa += p / 50;
    return xa < 1 ? 1 : xa;
}

static u16 weapon_amount(u8 a,u8 t,u8 weapon,u8 crit,u16 r,u8 awake,u8 charge,u16 base_roll)
{
    const Unit *ua=&st.unit[a],*ut=&st.unit[t];
    const Item *w=weapon!=255?&items[weapon]:RT_NULL;
    u8 jump=charge==255;
    s16 xa,ya;
#ifdef FFT_CHAPTER
    // Holy/Dark Sword (awake bit 2): raw PA whatever the sword (source store_pa_and_weapon_power).
    xa=jump||(awake&4)?ua->pa:weapon_plain_gun(weapon)?w->wp:
        weapon_base_xa(weapon==255?0:cj_equipment_item(common,weapon)[0],ua,base_roll&32767);
#else
    xa=w&&w->knife&&!jump?(ua->pa+ua->sp)>>1:ua->pa;
#endif
    u16 d;
    if(jump){if((u8)(weapon-99)<8)xa+=xa>>1;}else{if(awake&2)xa=zodiac_xa(ua,ut,xa);if(!(awake&4))xa+=charge;if(base_roll&32768)xa=(s16)(muls16(xa,5)>>2);}
#ifdef FFT_CHAPTER
    // Source support stage, before Berserk/Frog and target status/zodiac.
    if(!jump){
        if(core_two_hands(common,ua->job,st.support[a],ua->eq,weapon))xa<<=1;
        if(st.support[a]==SUPPORT_ATTACK_UP)xa=(s16)(muls16(xa<<2,21846)>>16);
        if(weapon==255&&st.support[a]==SUPPORT_MARTIAL_ARTS)xa+=xa>>1;
    }
    if(core_status_current(&ua->statuses,2)&8)xa+=xa>>1;
    if(UNIT_FROG(ua))xa=1;
    if(st.support[t]==SUPPORT_DEFENSE_UP)xa=(s16)(muls16(xa<<1,21846)>>16);
    xa=unit_protect_xa(ut,xa);
    if((core_status_current(&ut->statuses,0)&8)||
       ((core_status_current(&ut->statuses,4)&0x10)&&(!(awake&1)||(ut->statuses.innate[4]&0x10))))xa+=xa>>1;
    if(core_status_current(&ut->statuses,2)&6)xa+=xa>>1;   // Chicken or Frog
#endif
    if(!jump||(ua->zodiac!=12&&ut->zodiac!=12))xa=zodiac_xa(ua,ut,xa);
    if (crit) xa += (s16)(muls16((s16)r,xa)>>15);
    ya = w ? w->wp : (s16)((u16)(ua->pa * ua->brave) / 100);
    if (ya < 1) ya = 1;
    if (awake & 4) ya += charge;            // Holy Sword: PA x (WP + Y)
    d = (u16)(xa * ya);
    return d;
}

static u16 __attribute__((noinline)) attack_weapon_damage(u8 a,u8 t,u8 weapon,u8 crit,u16 r,u8 awake,u8 charge)
{
    u16 n=weapon_amount(a,t,weapon,crit,r,awake,charge,16384);return charge&&charge!=255?n:n>999?999:n;
}

#ifdef FFT_CHAPTER
#include "magic_stages.inc"
#include "reaction_live.h"
// THE DAMAGE MATHS LIVE IN THE COMPANION IMAGE.
//
// `magic_math.inc` and `magic_evasion.inc` are 5,902 bytes and run once per
// action, never per frame -- exactly the profile for code that should not be
// resident. The battle program had 81 bytes to spare and the effect layer needs
// 5,101 (campaign/ENGINE.md), so they had to go somewhere.
//
// NOT into the zone: a module install is 48,612 cycles and these are called
// from inside other modules. The COMPANION block is a second residence,
// installed once and called through `comp_bind`/`comp_entry` -- the same way
// monster bodies are drawn every frame with no reinstall.
//
// The five names below stay in the ModCtx exactly as they were, so every module
// that calls them is untouched; they are thunks now. Arguments ride the context
// union that `special()` already uses -- actor, ref, ability -- plus the entry's
// own second byte for the one extra flag each takes.
#ifdef FFT_MODULES
u8 skill_kind(u8 a,u8 t,AbId ab);          /* thunks, defined past comp_bind */
u16 magic_amount(u8 a,u8 t,u16 spec);
u16 magic_heal(u8 a,u8 t,AbId ab,u8 query);
u8 magic_hit(u8 a,u8 t,AbId ab,u8 execute);
u8 magic_target(u8 t);
#else
#include "magic_math.inc"
#include "magic_evasion.inc"
#endif
#ifdef FFT_MODULES
#include "reaction_live.h"
static u16 target_query(u8 who,u16 criterion){
    if(criterion&32768U)return criterion<32768U+NABIL?magic_applicable(who,criterion&32767U):0;
    return criterion==255?magic_target(who):criterion==254?reaction_live(who):criterion==253?reaction_critical_ready(who):criterion==252?jump_limits(who):(u16)TARGETS_INVALID;
}
#endif
#endif
#if !defined(__m68k__) || !defined(FFT_PRODUCTION_CORE) || defined(FFT_WEAPON_TEST_API)
u16 attack_damage(u8 a,u8 t,u8 crit,u16 r)
{
    return attack_weapon_damage(a,t,
#ifdef FFT_CHAPTER
        current_weapon(a),
#else
        st.unit[a].eq[EQ_WEAPON],
#endif
        crit,r,0,0);
}
#endif
#ifdef FFT_CHAPTER
// Punch Art strikes 0x31/0x32 (CORE_PUNCH_ART.md): PA, Attack UP, Martial Arts,
// target statuses, zodiac. roll bit 15: execution, low bits the critical draw (0
// none); otherwise roll draws Repeating Fist's hits.
#ifdef FFT_MODULES
u16 punch_strike(u8 a,u8 t,AbId ab,u16 r);     /* thunk, defined past comp_bind */
#else
#include "punch_strike.inc"
#endif
// Holy Sword (formula 0x2D, battle_formula_damage_pa_times_wp_plus_y_status): the primary
// weapon's ordinary physical stages with XA = PA (swords) and YA = WP + Y, strengthened and
// halved/doubled by the weapon's element; null/absorb are the category (skill_kind).
static u16 sword_skill_amount(u8 a,u8 t,AbId ab,u8 crit,u16 roll)
{
    u8 w=hand_weapon(&st.unit[a],0),e=w==255||abilities[ab].formula==0x2F?0:cj_weapon(common,w)[6];s16 n;   // Dark Sword: no element stage
    n=(s16)weapon_amount(a,t,w,crit,roll,4,abilities[ab].y,(st.affinity[a][4]&e)?16384|32768:16384);
    n=magic_half_weak(t,e,n);
    return n>999?999:(u16)n;
}
u16 charge_query(u8 a,u8 t,AbId ab,u8 flags,u16 roll)
{
    if(jump_ability(ab))return jump_reaches(a,t,flags);
    u8 f=(u8)(abilities[ab].formula-0x25);  // 0x25/26 equipment, 0x28 Steal Exp, 0x2b/2c breaks, 0x31/32
    if(f<=13&&(0x30CFU>>f)&1)return punch_strike(a,t,ab,roll);
    if((u8)(f-8)<=2)return sword_skill_amount(a,t,ab,(flags>>2)&1,roll);   // 0x2D Holy, 0x2E Mighty, 0x2F Dark Sword
    return attack_weapon_damage(a,t,hand_weapon(&st.unit[a],flags&1),
        (flags>>2)&1,roll,(flags>>1)&1,abilities[ab].y);
}
#ifdef FFT_MODULES
#if !defined(FFT_PRODUCTION_CORE) || defined(FFT_WEAPON_TEST_API)
u16 attack_prediction(u8 a,u8 t)
{
    ModCtx *m;mod_call(MOD_WEAPON,255,0);m=mod_context(MOD_WEAPON);m->cast_actor=a;m->cast_ref=t;
    return mod_call(MOD_WEAPON,4,0);
}
#endif
#else
#include "weapon_effects.inc"
#endif

#else
#define attack_prediction(a,t) attack_damage(a,t,0,0)
#endif

// the evades rolled, each source in turn (RE_NOTES.md § Attack): a miss when rand() * base /
// 32768 < the evade (base 100, 50 Defending); the class evade from the front, then a
// shield's from the front or a side (none: no roll)
static u8 roll_hit(u8 a,u8 t)
{
#ifdef FFT_CHAPTER
    return unit_can_act(&st.unit[a])&&magic_hit(a,t,NO_ABIL,1);
#else

#ifdef FFT_CHAPTER
    if(!unit_can_act(&st.unit[a]))return 0;
    if(unit_transparent(&st.unit[a])){u8 n=4;do{rand15();}while(--n);return 1;}
    if(st.unit[t].status_flags&STATUS_NO_EVADE)return 1;
#endif
    const Unit *ut = &st.unit[t];
    u8 side = attack_side(a, t), base = unit_physical_base(&st.unit[a],ut), ev = side == SIDE_FRONT ? jobs[ut->job].cev : 0;
    if (((u32)rand15() * base >> 15) < ev) return 0;
#ifdef FFT_CHAPTER
    if (side != SIDE_BACK && (ev = SHIELD_EV(ut)) != 0) return (u8)(((u32)rand15() * base >> 15) >= ev);
#endif
    return 1;
#endif
}

// the act starts: the user turns to its target (M_ACT)
#ifdef FFT_MODULES
static void act_start(u8 a,u8 t)
{
    st.formula.actor=a;st.formula.target=t;mod_call(MOD_ACTION,1,0);
}
#else
#include "action_start.inc"
#endif
#ifdef FFT_CHAPTER

#endif

// knockback: one tile away along the dominant axis (a tie: z), onto a free targetable tile.
// Source-bound chapters select the highest eligible floor using facing edges/headroom.
// Legacy unbound fixtures retain their dry same-floor rule. A fall of more
// than Jump levels costs (levels - Jump) * max HP / 10
// KNOCKBACK LIVES IN THE COMPANION IMAGE (knockback.inc). It is 349 instructions
// of the resident for something a 4 % critical asks for, and the damage maths it
// sits beside moved there already. `module.h` maps the name to a context entry
// for every image; that entry points at this thunk, which the companion's own
// definition replaces behind an `#undef`.
#if !defined(FFT_MODULES) || !defined(FFT_CHAPTER)
#include "knockback.inc"
#endif

// the hit rolled, then the critical (4 %: XA + 0..XA - 1 and a knockback) and the damage
#if !defined(FFT_MODULES)||!defined(FFT_PRODUCTION_CORE)||defined(RT_CYCLES)
#include "weapon_roll.inc"
#endif

#ifdef FFT_CHAPTER
// Engine entry for consecutive ordinary strikes; no equipment/passive producer
// selects two yet. Those producers must supply independent hand/formula policy.
#ifdef FFT_MODULES
// Pure line query may load AI. Complete it before either effect owner executes.
static void hamedo_line(u8 a,u8 t)
{
    if(a<NUNIT&&t<NUNIT&&st.reaction[t]==REACTION_HAMEDO&&WEAPON_REACH(&st.unit[t])>1){
        u8 actor=st.formula.actor,target=st.formula.target;
        W->ai_traj=battle_line_clear(t,a);
        st.formula.actor=actor;st.formula.target=target;
    }
}
u8 attack_sequence(u8 a,u8 t,u8 count)
{
    ModCtx *c;hamedo_line(a,t);mod_call(MOD_RESPONSE,255,0);c=mod_context(MOD_RESPONSE);
    c->cast_actor=a;c->cast_ref=t;return (u8)mod_call(MOD_RESPONSE,4,count);
}
#else
#include "hamedo.inc"
#include "attack_start.inc"
#endif
void attack(u8 a,u8 t){if(a<NUNIT)attack_sequence(a,t,hand_count(a));}
#else
void attack(u8 a, u8 t)
{
    act_start(a, t);
    st.abil = NO_ABIL;
    attack_roll(a,t);
}
#endif

// ---------------------------------------------------------------- abilities
// FFT's abilities at Gariland (RE_NOTES.md § Abilities: read in the decompilation, checked on
// the original's previews and outcomes): what a unit knows is drawn with it (battle_units)
// `set` and `learned` say which command is being listed: a unit's own job set, or the
// Secondary it has taken from another job. k == 255 counts instead of picking.
static AbId known_of(u8 who, u8 set, LearnBits learned, u8 k)
{
    u8 i, n = 0, count = k == 255;
#ifdef FFT_CHAPTER
    if(set==21&&st.mode!=M_STATUS)return math_known(who,k);
    if(set==18&&st.mode!=M_STATUS)return count?1:k?NO_ABIL:JUMP_FIRST;
    if(set==20){
        AbId ab;for(ab=512;ab<NABIL;ab++)if(throw_available(who,ab)){
            if(count)n++;else if(!k--)return ab;
        }
        return count?n:NO_ABIL;
    }
#else
    (void)who;
#endif
    for (i = 0; i < SET_N; i++) if (learned & (1U << i)) {
        AbId ab = SET_ABILITY(set, i);
#ifdef FFT_CHAPTER
        if(ab&&abilities[ab].kind!=255){if(count)n++;else if(!k--)return ab;}
#else
        if(ab!=NO_ABIL){if(count)n++;else if(!k--)return ab;}
#endif
    }
    return count?n:NO_ABIL;
}
AbId known(u8 who, u8 k)
{
    const Unit *u = &st.unit[who];
    return known_of(who, u->set, u->learned, k);
}
#ifdef FFT_CHAPTER
// The Secondary command's own list; empty when the unit carries none.
AbId known2(u8 who, u8 k)
{
    const Unit *u = &st.unit[who];
    if (!u->set2) return k == 255 ? 0 : NO_ABIL;
    return known_of(who, u->set2, u->learned2, k);
}
// Whichever of the two the turn menu is listing.
AbId known_cmd(u8 who, u8 k) { return st.skill2 ? known2(who, k) : known(who, k); }
#endif

#if MOD_CORE
#include "ability_access.inc"
#endif

// the tiles at most `range` steps away (FFT spreads the range over the map, heights aside),
#ifdef FFT_MODULES
// MOVEMENT owns cold range construction; caller has returned from every image.
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
void skill_range(u8 who,AbId ab)
{
    st.formula.actor=who;st.formula.ability=ab;mod_call(MOD_MOVEMENT,5,0);
}
#endif
#else
#include "skill_range.inc"
#endif

// Throw Stone is evaded as an attack; Dash, Wish and the items always land; a cure needs one of
// its statuses on the target, Phoenix Down a KO target


// AB_DAMAGE: (r * Y / 32768 + 1) * XA, XA the user's PA and the signs (no critical); AB_HEAL:
// Y x 10; AB_REVIVE: r * Y / 32768 + 1; AB_WISH: twice the user's max HP / 5


// rolled and started (M_ACT); an item leaves the bag whatever the outcome; Dash and Throw Stone
// push the target when rand() * its Brave / 32768 < rand() * the user's Brave / 32768
#ifndef FFT_MODULES
#include "command.inc"
#ifdef FFT_CHAPTER
#include "jump_order.inc"
#include "incantation.inc"
#include "performance_lifecycle.inc"
#endif
#endif
#ifdef FFT_CHAPTER
static u8 batch_commit(CastBatch *b);
static u8 batch_status_commit(CastBatch *b);
#include "performance_commit.inc"
#ifdef FFT_MODULES
// Direct-targeting casts (flags_4 0x20): the trajectory is the weapon planner's. Complete it
// before TARGETS executes; an unprepared query there resolves to nobody.
static void cast_direct_fetch(u8 a,u8 ref,AbId ab,u8 follow)
{
    const u8 *r=ab<512?cj_range(common,ab):0;u16 c;u8 i;
    W->direct_from=255;
    if(!r||!(r[6]&32)||a>=NUNIT||follow>1)return;
    c=cast_target_cell(follow,ref);
    for(i=0;i<NUNIT;i++)if(i!=a&&target_query(i,255)&&UNIT_CELL(&st.unit[i])==c){
        u8 actor=st.formula.actor,target=st.formula.target;
        st.formula.actor=a;st.formula.target=i;
        W->direct_hit=(u8)mod_call(MOD_PLANNER,6,0);W->direct_from=a;W->direct_to=i;
        st.formula.actor=actor;st.formula.target=target;
        return;
    }
}
#endif
#ifndef FFT_PRODUCTION_CORE   // isolated packet API; gameplay uses owned prepare/commit
u8 cast_batch(u8 op,CastBatch *b)
{
    u8 result;
    if(op>CAST_BATCH_COMMIT||!b)return 0;
#ifdef FFT_MODULES
    u8 status=op&&b->ability<512&&b->ability!=109&&b->ability!=116&&magic_status_formula(abilities[b->ability].formula);
        u8 id=op?(b->ability==109||b->ability==116?MOD_PERFORMANCE:status?MOD_STATUS:(b->ability<512&&performance_formula(abilities[b->ability].formula))?MOD_PERFORMANCE:MOD_SAVE):MOD_TARGETS;
    if(!op)cast_direct_fetch(b->actor,b->ref,b->ability,b->follow);
    mod_call(id,255,0);mod_context(id)->cast_batch_out=b;
    result=(u8)mod_call(id,status?12:op?7:1,status?1:0);
#else
    result=op?(b->ability<512&&magic_status_formula(abilities[b->ability].formula)?batch_status_commit(b):batch_commit(b)):batch_prepare(b,0);
#endif
    if(result&2)turn_order();
    return result&1;
}
#endif
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 cast_forecast(CastBatch *b)
{
#ifdef FFT_MODULES
    cast_direct_fetch(b->actor,b->ref,b->ability,b->follow);
    mod_call(MOD_TARGETS,255,0);mod_context(MOD_TARGETS)->cast_batch_out=b;
    return (u8)mod_call(MOD_TARGETS,3,0);
#else
    return batch_forecast(b);
#endif
}
#endif
#endif
#ifdef FFT_CHAPTER
// Called only after COMMAND returns. No image may evict its own executing code.
static u8 cast_dispatch(u8 result)
{
    if(result==CAST_EFFECT_DISPATCH){
#ifdef FFT_MODULES
        // A direct action's recipient (direct_skill.h), traced by the planner for COMBAT.
        mod_call(MOD_PLANNER,7,0);
        hamedo_line(st.formula.actor,st.formula.target);
        result=(u8)mod_call(MOD_COMBAT,0,0);
#else
        result=command_effect(st.formula.actor,st.formula.target,st.formula.ability);
#endif
    }
    else if(result==CAST_AREA_DISPATCH){
#ifdef FFT_MODULES
        cast_direct_fetch(W->cast.actor,W->cast.ref,W->cast.ability,W->cast.follow);
        result=(u8)mod_call(MOD_TARGETS,2,0);
#else
        result=batch_owned_prepare();
#endif
    }
#ifdef FFT_MODULES
    else if(st.mode==M_ACT)mod_call(MOD_ACTION,255,0);
#endif
    return result;
}
u8 cast_order(u8 a,u8 ref,AbId ab,u8 follow)
{
    u8 result;
#ifdef FFT_MODULES
    ModCtx *c;
    u8 id=ab<512&&performance_formula(abilities[ab].formula)?MOD_PERFORMANCE:MOD_COMMAND;
    mod_call(id,255,0);c=mod_context(id);
    c->cast_actor=a;c->cast_ref=ref;c->cast_ability=ab;
    result=(u8)mod_call(id,3,follow);
#else
    result=ab<512&&performance_formula(abilities[ab].formula)?performance_order(a,ref,ab,follow):command_cast(a,ref,ab,follow);
#endif
    result=cast_dispatch(result);
    if(result==2&&st.ai)ai_next();
    return result;
}
#endif
#if defined(FFT_CHAPTER) && defined(FFT_MODULES)
s16 cast_targets(u8 a,u8 ref,AbId ab,u8 follow)
{
    ModCtx *c;cast_direct_fetch(a,ref,ab,follow);mod_call(MOD_TARGETS,255,0);c=mod_context(MOD_TARGETS);
    c->cast_actor=a;c->cast_ref=ref;c->cast_ability=ab;
    return (s16)mod_call(MOD_TARGETS,0,follow);
}
#endif
#ifdef FFT_CHAPTER
static u8 aim(AbId ab);
static void area_control(u8 op)
{
    u8 result;
#ifdef FFT_MODULES
    result=(u8)mod_call(MOD_AREA_UI,op,0);
#else
    result=area_input(op==AREA_BEGIN);
#endif
    if(result==AREA_QUERY){
#ifdef FFT_MODULES
        cast_direct_fetch(W->area_ui.forecast.actor,W->area_ui.forecast.ref,W->area_ui.forecast.ability,W->area_ui.forecast.follow);
        result=(u8)mod_call(MOD_TARGETS,4,0);
#else
        result=area_preview();
#endif
        if(!result){aim(st.abil);st.deny=16;}
    }else if(result==AREA_SEND){
        AreaUi *q=&W->area_ui;u8 follow=q->forecast.follow==MATH_BIND?MATH_BIND:q->follow_id!=255&&!q->answer;
        if(!cast_order(st.act,follow==MATH_BIND?q->forecast.ref:follow?q->follow_id:q->centre,st.abil,follow))st.deny=16;
    }else if(result==AREA_BACK){if(st.unit[st.act].set==21){st.mode=M_SKILLS;st.skill=0;}else aim(st.abil);}
}
#endif

void skill(u8 a,u8 t,AbId ab)
{
    u8 charged;
#ifdef FFT_CHAPTER
    if(ab<512&&(abilities[ab].flags&AF_CAST)&&!st.open_resolving){cast_order(a,t,ab,1);return;}
#endif
#ifdef FFT_MODULES
    ModCtx *c;mod_call(MOD_COMMAND,255,0);c=mod_context(MOD_COMMAND);
    c->cast_actor=a;c->cast_ref=t;c->cast_ability=ab;
    charged=(u8)mod_call(MOD_COMMAND,0,0);
    if(charged==5){
        mod_call(MOD_RESPONSE,255,0);c=mod_context(MOD_RESPONSE);
        c->cast_actor=a;c->cast_ref=t;c->cast_ability=ab;charged=(u8)mod_call(MOD_RESPONSE,5,0);
    }
    if(charged==CAST_EFFECT_DISPATCH)charged=cast_dispatch(charged);
    if(charged==4)return;
    // COMMAND has returned. Prepare impact code during wind-up, not at ACT_HIT.
    if(st.mode==M_ACT)mod_call(abilities[ab].kind==AB_CLEANSE?MOD_STATUS:MOD_ACTION,255,0);
#else
    charged=command_skill(a,t,ab);
#ifdef FFT_CHAPTER
    if(charged==5)charged=jump_order(a,t,ab);
#endif
#endif
    if(charged==3){attack(a,t);return;}           // an equipment break with nothing to break
    if(charged==2&&st.ai)ai_next();
}
void defend(u8 a)
{
#ifdef FFT_MODULES
    if(!action_available(a,a))return;
    st.formula.actor=a;mod_call(MOD_COMMAND,1,0);
#else
    command_defend(a);
#endif
}

u8 act_kind(void)
{
#ifdef FFT_CHAPTER
    if(st.abil==NO_ABIL||(st.abil<512&&(abilities[st.abil].flags&AF_CHARGE)))return st.effect_kind&EFFECT_KIND_MASK;
    if(st.abil>=512&&st.abil<NABIL)return st.effect_kind&EFFECT_KIND_MASK;
    if(st.effect_kind==AB_CATCH||st.effect_kind==AB_MP_DAMAGE)return st.effect_kind;
    if(st.effect_kind==AB_GOLEM)return AB_GOLEM;   // a Golem cast or guard
    if(st.abil<512&&((abilities[st.abil].flags&AF_CAST)||restore_ability(st.abil)||reaction_typed(st.abil)))return st.effect_kind&EFFECT_KIND_MASK;
#endif
    return st.abil == NO_ABIL ? AB_DAMAGE : st.abil == ABIL_DEFEND ? AB_DEFEND : abilities[st.abil].kind;
}

// ---------------------------------------------------------------- KO and the end
// FFT's rewards (RE_NOTES.md § KO and the end: read in the decompilation, checked on the
// original): an action that did something earns its user 10 EXP (a kill: 20 / the times the
// target was KO) + the target's level - the user's, 1 to 99; at 100 EXP a level up (EXP back
// to 0, the stats grown, HP and MP kept); and 8 + 2 x its job level + its level / 4 JP, a
// quarter of them to each living unit of its side in the same job. A KO user earns nothing.
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define job_jp CONTOUR_REF_job_jp
#else
static const u16 job_jp[8] = { 100, 200, 350, 550, 800, 1150, 1550, 2100 };
#endif   // job levels

u8 job_level(const Unit *u)
{
    u8 k = 0;
    while (k < 8 && u->tjp >= job_jp[k]) k++;
    return k;
}

#ifdef FFT_MODULES
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
void rewards(u8 a,u8 t,u8 kill)
{
    st.formula.actor=a;st.formula.target=t;st.formula.roll=kill;
    mod_call(MOD_ACTION,7,0);
}
#endif
#else
#include "rewards.inc"
#ifdef FFT_CHAPTER
#include "equipment_runtime.inc"
#include "combat_response.inc"
#include "nature_runtime.inc"
static void movement_settle(u8 who){movement_post(who);}
#endif
#endif

// victory: every enemy KO (or a crystal or a chest); defeat: Ramza a crystal or a chest, or
// every unit of the player's side KO, the guest included (FFT checks the defeat first)
u8 outcome(void)
{
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES
    return (u8)mod_call(MOD_ORDER,1,0);
#else
    return battle_outcome();
#endif
#else
    u8 i, foes = 0, blue = 0;
    const Unit *u;
    for (i = 0, u = st.unit; i < NUNIT; i++, u++)
        if (u->hp) { if (u->team == TEAM_ENEMY) foes++; else blue++; }
    if (DC_OBJ(st.unit[U_RAMZA].dc) || !blue) return END_DEFEAT;
    return foes ? END_NONE : END_VICTORY;
#endif
}

// a crystal gives back all HP and MP (FFT also offers its abilities: not kept); a chest one of
// the dead unit's equipment, drawn (shown: there is no inventory); then the object is gone
#ifdef FFT_MODULES
void pick_up(u8 who,u8 obj){st.formula.actor=who;mod_call(MOD_PARTY,6,obj);}
#else
#include "loot.inc"
#endif

static void end_battle(u8 e)
{
    st.end = e; st.mode = M_END; st.ai = AI_OFF;
#ifdef FFT_CHAPTER
    if(flow_bank&&e==END_VICTORY){prepare_rewards();st.banner=0;st.open_clock=0;return;}
#endif
    bn_start(e == END_VICTORY ? BN_VICTORY : BN_DEFEAT);   // then the results
}

// M_ACT, once per frame: the outcome lands at ACT_HIT (HP lost or healed, statuses removed, the
// target pushed; a KO or a revival: the turn order again), the menu comes back at ACT_END or,
// after the EXP and the JP shown, ACT_GAIN_END (the turn ends if the user fell: Wish)
#ifndef FFT_MODULES
static u8 status_magic_commit(void);
#ifdef FFT_CHAPTER
#include "allegiance.inc"
#endif
#include "action_resolve.inc"
#ifdef FFT_CHAPTER
#include "batch_commit.inc"
#include "status_commit.inc"
#include "weapon_proc.inc"
#define FFT_STATUS_BATCH
#define batch_commit batch_status_commit
#define action_magic_commit status_magic_commit
#include "batch_commit.inc"
#undef action_magic_commit
#undef batch_commit
#undef FFT_STATUS_BATCH
#endif
#endif
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
#define FFT_DIRECT_NAME direct_target
#define FFT_DIRECT_PANEL
#include "direct_trajectory.inc"
#undef FFT_DIRECT_PANEL
#undef FFT_DIRECT_NAME
#include "arc_trajectory.inc"
#include "melee_target.inc"
#include "weapon_freeze.inc"
#include "weapon_prepare.inc"
#include "weapon_commit.inc"
#include "weapon_proc.inc"
#endif
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
static u8 area_number_prepare(void);
#endif
static u8 reaction_step(void)
{
#ifdef FFT_CHAPTER
    u8 kind;
    if(st.action.phase==CTX_APPLIED){
#ifdef FFT_MODULES
        mod_call(MOD_RESPONSE,2,0);
#else
        reaction_return();
#endif
    }
    while(st.action.pending){
#ifdef FFT_MODULES
        kind=(u8)mod_call(MOD_RESULTS,3,0);
#else
        kind=reaction_select();
#endif
        if(!kind)return 0;
#ifdef FFT_MODULES
        mod_call(kind==7||kind==10?MOD_TARGETS:kind==9||kind==6?MOD_EQUIPMENT:MOD_RESPONSE,
            kind==10?12:kind==7?11:kind==9?6:kind==6?7:1,kind);
#else
        if(kind==7||kind==10)reaction_area_launch(kind==10);else if(kind==9)combat_response_launch();else reaction_launch(kind);
#endif
        return 1;
    }
#endif
    return 0;
}
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
#include "mime_runtime.inc"
#endif
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES
static u8 companion_body(u8 op,s16 sx,s16 sy,u8 rot,u8 i,const Cover *c);   // further down
#define MONSTER_BODY_START(i) companion_body(250,0,0,0,(i),RT_NULL)
#else
static u8 monster_body_start(u8 i);            // monster_body.inc
#define MONSTER_BODY_START(i) monster_body_start(i)
#endif
#ifndef FFT_MODULES
#include "gesture_start.inc"
#endif
// A monster's gesture has a clock of its own: it lasts longer than the eleven ticks from
// ACT_WIND to ACT_HIT. The action waits one tick short of the impact until the gesture lands
// (Attack) or is done (a technique: the original starts the effect after it), before any wash;
// the gesture stands still under the wash and ends over the result. 1: the action waits.
static u8 monster_body_hold(void)
{
    if(st.act_t<ACT_WIND-1)return 0;
    if(st.act_t==ACT_WIND-1){
        W->body_who=W->body_t=W->body_need=W->gest_blow=0;
        if(unit_monster(&st.unit[st.atk])){memset(W->gest,0,sizeof W->gest);MONSTER_BODY_START(st.atk);}
#ifdef FFT_MODULES
        else mod_call(MOD_ACTION,8,0);
#else
        else gesture_start();
#endif
        return 0;
    }
    if(st.act_t==ACT_HIT-1&&W->body_t>=W->body_need)return 0;
    if(W->body_t!=255)W->body_t++;
    return st.act_t==ACT_HIT-1;
}
#endif
static void attack_step(void)
{
#ifdef FFT_CHAPTER
    if(st.action.phase==CTX_IDLE)goto action_finished;
#endif
#ifdef FFT_CHAPTER
    if(area_impact_root()&&st.act_t<ACT_HIT&&W->area_impact.next<=NUNIT){
#ifdef FFT_MODULES
        mod_call(MOD_AREA_UI,AREA_NUMBERS,0);
#else
        area_number_prepare();
#endif
    }
#endif
    if (st.act_t == ACT_HIT) {
#ifdef FFT_MODULES
        u8 area,id=MOD_ACTION,op=0;
#ifdef FFT_REACH_CONTOUR
        if(st.dbg&DBG_GOD)mod_call(MOD_CONFIG,14,0);   // debug_battle.inc
#endif
        area=W->cast.phase==CAST_BATCH_READY;
        if(st.abil==NO_ABIL||(st.abil<512&&(abilities[st.abil].flags&AF_CHARGE))){id=MOD_WEAPON;op=1;}
        else if(st.abil==109||st.abil==116){id=MOD_PERFORMANCE;op=8;}
        else if(st.abil<512&&(magic_status_formula(abilities[st.abil].formula)||abilities[st.abil].kind==AB_CLEANSE||reaction_self(st.abil))){id=MOD_STATUS;op=area?12:13;}
        else if(area){id=performance_formula(abilities[st.abil].formula)?MOD_PERFORMANCE:MOD_SAVE;op=8;}
        if(mod_call(id,op,0))turn_order();
#else
#ifdef FFT_CHAPTER
#ifdef FFT_REACH_CONTOUR
        {void debug_hit_direct(void);if(st.dbg&DBG_GOD)debug_hit_direct();}
#endif
        if(W->cast.phase==CAST_BATCH_READY){
            if((magic_status_formula(abilities[W->cast.ability].formula)?batch_status_commit(&W->cast):batch_commit(&W->cast))&2)turn_order();
        }else
        if (st.abil<512&&(magic_status_formula(abilities[st.abil].formula)||abilities[st.abil].kind==AB_CLEANSE||reaction_self(st.abil))?status_scalar_commit():action_commit()) turn_order();
#else
        if(action_commit())turn_order();
#endif
#endif
    }
#ifdef FFT_CHAPTER
    if(monster_body_hold())return;
#endif
#ifdef FFT_COMBAT_FX
    // The batch has just committed: from here an area cast presents its victims
    // one at a time rather than all on the same tick (fx_play.inc).
    if (st.act_t == ACT_HIT) fx_parade_arm();
    // An ability with a wash holds the clock here, one tick short of the impact,
    // for exactly as long as its effect plays. Everything the impact owns -- the
    // commit above, the number, the recoil, the fall -- then runs its ordinary
    // course over the last frames of that effect (fx_play.inc).
    if (fx_wash_hold()) return;
    if (++st.act_t >= fx_act_end()) {
        // ...and the action does not end while a victim is still waiting its turn:
        // the clock is rewound onto the next one instead. Nothing is recomputed.
        if (fx_parade_next()) return;
#else
    if (++st.act_t >= ACT_REWARD_END) {
#endif
#ifdef FFT_CHAPTER
        if((st.action.phase==CTX_IMPACT||st.action.phase==CTX_APPLIED)&&st.action.left){
            u8 target;
#ifdef FFT_MODULES
            target=(u8)mod_call(MOD_PLANNER,5,0);
#else
            target=strike_target();
#endif
            // Trajectory may load AI, only after ACTION has returned.
            if(target){
#ifdef FFT_MODULES
                mod_call(MOD_RESPONSE,7,target-1);
#else
                strike_launch(target-1);
#endif
                if((st.action.phase&254)!=CTX_IMPACT)return;
            }
        }
        if(st.action.phase>=CTX_SECONDARY||st.action.pending)if(reaction_step())return;
        if(st.primary.reward){
#ifdef FFT_MODULES
            mod_call(MOD_RESPONSE,3,0);
#else
            reaction_rewards();
#endif
            if(st.gain)return;
        }
        if(!core_action_close(&st.action)){st.act_t--;return;}
action_finished:
        W->cast.phase=CAST_BATCH_EMPTY;
        if(W->mime.active||W->mime.pending){
            u8 result;
#ifdef FFT_MODULES
            result=(u8)mod_call(MOD_NATURE,9,0);
#else
            result=mime_next();
#endif
            if(result){
                if(result==7){
                    u8 a=st.formula.actor,t=st.formula.target;
                    attack(a,t);
                }else{
                    u8 resolving=st.open_resolving;
                    cast_dispatch(result);st.open_resolving=resolving;
                }
                return;
            }
        }
#endif
        if (outcome()) { end_battle(outcome()); return; }
#ifdef FFT_CHAPTER
        if (st.open_resolving) { st.open_resolving = 0; turn_start(); return; }
#endif
        if (!st.unit[st.act].hp) { turn_end(st.moved, 1); return; }
        st.mode = M_MENU; st.menu = st.moved ? MN_WAIT : MN_MOVE;
        cursor_place(UNIT_CELL(&st.unit[st.act]));
        if (st.ai) ai_next();
    }
}

#endif
#ifdef FFT_CHAPTER
#ifdef FFT_CHAPTER
static u8 draw_monster_body(s16 sx,s16 sy,u8 rot,u8 i,const Cover *c);  // monster_body.inc
static u8 monster_body_start(u8 i);
#endif
#include "companion.inc"               // after the resident: its PC build reuses magic_stages.h
#endif
// ---------------------------------------------------------------- the AI
// FFT's AI for the enemies and the guest (RE_NOTES.md § Enemy AI: read in the decompilation,
// checked on the original's turns). FFT plays each candidate in its battle engine, random rolls
// at their middle (no critical), and scores the field: a unit is worth HP * 128 / max HP, -32
// Critical, -192 KO, the actor's side +, the other -; here that change is computed on the units
// an action touches. A turn: a focus (the nearest enemy; a guest under 45/128 HP or a Critical
// unit retreating: the nearest unit that heals, or a crystal), each tile's danger (10 - steps,
// summed over the enemies acting before its next turn), the steps from the focus, the tiles to
// act from and to fall back to; each usable ability's best (origin, target) kept if it beats
// standing on the fallback tile, the best eight drawn in order on their hit chance (none: to the
// fallback tile, Defend if it has it); acting from its own tile, it acts first, then moves to
// the safest tile. The setup, then an ability per frame.
#define AI_UNREACHED 125                // FFT's steps to a tile its spread does not reach
enum { NT_ENEMY, NT_HEALER, NT_IMMINENT, NT_ANY_ENEMY };

static u8 blue(const Unit *u) { return u->team != TEAM_ENEMY; }

static u8 tile_h(const Tile *t)         // FFT's tile height: its lowest corner
{
    u8 h = t->c[0];
    if (t->c[1] < h) h = t->c[1];
    if (t->c[2] < h) h = t->c[2];
    if (t->c[3] < h) h = t->c[3];
    return h;
}
#if defined(FFT_CHAPTER) && MOD_PART(MOD_RESOURCES)
// A chapter's cold grid tables after its topology reservation (RESOURCES20 on the TI).
#if MOD_CORE
static void setup_glyphs(void);
#endif
static void chapter_grid(void)
{
    u16 i;
#if !MOD_CORE
    *M.chapter_story_after=STAGED;
    if(CD(MAP_SCRIPT))for(i=0;i<cdesc[CD(MAP_SCRIPT)+1];i++)*M.chapter_story_after|=cdesc[CD(MAP_SCRIPT)+4+8*i]&1;
#endif
    W->surface_flags=(W->surface_flags&SURFACE_TERRAIN)|surface_profile(W->surface,MAP_N);
    W->node_x=cdesc+CD(NODE_XZ);W->node_z=W->node_x+MAP_N;   // read in place (chapter_desc.py)
    grid_tables();
    for (i = 0; i < MAP_N; i++) {
        const Tile *t = &map_tiles[i];
        W->hs[i] = t->stand; W->hl[i] = (u8)(t->stand + (t->water << 1));   // lower()
        W->hw[i] = (u8)((t->walk != 0) | t->water << 1);
        W->top[i] = (u16)(tile_h(t) * 12);
    }
    for(i=0;i<NUNIT;i++)W->cover[i].rot=0xFF;
    W->edge_sig=0;W->wrot=0xFF;setup_glyphs();
}
#endif

#define AI_SPREAD 90
#ifdef FFT_CHAPTER
#define AI_WORK 12                     // the chapter's abilities carry geometry and overlays
#else
#define AI_WORK 50                     // the demo's nine are plain range checks (its own
                                       // measured value, before the chapter lowered this)
#endif
#if MOD_PART(MOD_AI) || MOD_PART(MOD_AI_SETUP)
// a unit's worth with hp HP and those statuses (Poison -26, Darkness -64: FFT's weights)

// clock ticks before a unit acts (a KO one, a crystal or a chest: never)
#ifdef FFT_CHAPTER
#include "ai_clock.h"
#else
static u16 ai_ticks(const Unit *u)
{
    if (!u->hp || !u->sp
#ifdef FFT_CHAPTER
        ||unit_petrified(u)
#endif
    ) return 0xFFFF;
    return u->ct >= 100 ? 0 : (u16)((u16)(100 - u->ct + u->sp - 1) / u->sp);
}

#endif

// an ability the unit can use now: the enemies' items of their level, the party's in the bag
static u8 ai_usable(u8 a, AbId ab)
{
    const Unit *u = &st.unit[a];
#ifdef FFT_CHAPTER
    if (ab>=NABIL || abilities[ab].kind==255 || !unit_can_act(u) || skill_blocked(a,ab)) return 0;
#endif
#ifdef FFT_CHAPTER
    if(hand_count(a)==2&&(abilities[ab].flags&AF_WEAPON)&&!(abilities[ab].flags&AF_CHARGE))return 0;
#endif
#ifdef FFT_CHAPTER
    if(ab>=512){
        AbId other;if(!throw_available(a,ab))return 0;
        // Strict damage dominance within one element; cheaper/lower id wins ties.
        for(other=512;other<NABIL;other++)if(other!=ab&&abilities[other].element==abilities[ab].element&&
            (abilities[other].y>abilities[ab].y||(abilities[other].y==abilities[ab].y&&other<ab))&&throw_available(a,other))return 0;
        return 1;
    }
    if(abilities[ab].kind==AB_THROW_SELECTOR)return 0;
#endif
    if (!(abilities[ab].flags & AF_ITEM)) return 1;
    return
#ifdef FFT_CHAPTER
        unit_home_team(u)==TEAM_ENEMY
#else
        u->team==TEAM_ENEMY
#endif
        ? abilities[ab].lv<=u->level : st.bag[abilities[ab].bag]!=0;
}

// its range for the AI (an item: at most the unit's Move, as FFT's AI takes it)

// whether ab used from tile o reaches tile c (attack_range and skill_range's rules)

// worth using ab on t (FFT's classify): damage on a living enemy, HP on an ally under half HP,
// a cure on an ally with one of its statuses, a revival on a KO ally
static u8 ai_useful(u8 a, AbId ab, u8 t)
{
    const Unit *ua = &st.unit[a], *ut = &st.unit[t];
    // Same trap as in ai_score: NO_ABIL is the weapon's Attack, not an abilities[] index.
    // The demo's weapon_order() is 0, so this read ran off the table and the AI decided
    // Attack was useful against nobody -- it was never even tried.
    u8 kind = weapon_order(ab) ? weapon_kind(a,t,ab) : ab == NO_ABIL ? AB_DAMAGE : abilities[ab].kind;
    if (DC_OBJ(ut->dc)) return 0;
#ifdef FFT_CHAPTER
    if(restore_ability(ab)){
        if(!restore_applicable(t,ab))return 0;kind=skill_kind(a,t,ab);
        if(effect_damage(kind))return !blue(ut)!=!blue(ua)&&t!=a;
        if(blue(ut)!=blue(ua))return 0;
        if(kind==AB_REVIVE)return 1;
        if(kind!=AB_MP_HEAL&&(u16)(ut->hp<<1)<ut->max_hp)return 1;
        return (kind==AB_MP_HEAL||kind==AB_HP_MP_HEAL||kind==AB_HP_DAMAGE_MP_HEAL)&&restore_magic_user(t)&&(u16)(ut->mp<<1)<ut->max_mp;
    }
    if(ab!=NO_ABIL&&abilities[ab].kind==AB_CLEANSE)return magic_applicable(t,ab)&&
        cleanse_ai_gain(t,ab,magic_heal(a,t,ab,0),blue(ut)==blue(ua))>0;
    if(unit_petrified(ut))return 0;
    if(ab!=NO_ABIL&&(magic_formula(abilities[ab].formula)||abilities[ab].formula==99))return magic_applicable(t,ab)&&skill_kind(a,t,ab)!=AB_NULL;
#endif
    if (kind == AB_DAMAGE) return ut->hp && blue(ut) != blue(ua) && t != a;
    if (blue(ut) != blue(ua)) return 0;
    if (kind == AB_REVIVE) return !ut->hp;
    if (!ut->hp) return 0;
    if (kind == AB_CURE) return status_curable(ut,abilities[ab].y) != 0;
    return (u16)(ut->hp << 1) < ut->max_hp;
}

// a unit that can give HP to its allies (FFT's CAN_HEAL_ALLIES: Potion, Wish)
static u8 ai_heals(u8 i)
{
    u8 k; AbId ab;
    for (k = 0; (ab = known(i, k)) != NO_ABIL; k++)
        if ((abilities[ab].kind == AB_HEAL || abilities[ab].kind == AB_WISH || abilities[ab].kind == AB_HP_MP_HEAL) && ai_usable(i, ab)) return 1;
    return 0;
}

// the nearest unit (steps heights aside, a tie: the first) of a kind; the actor if none
static u8 ai_nearest(u8 a, u8 mode, u16 skip)
{
    const Unit *ua = &st.unit[a];
    u16 lim = ai_ticks(ua);
    u8 i, best = a, bd = 0xFF;
    for (i = 0; i < NUNIT; i++) {
        const Unit *u = &st.unit[i];
        s16 dx = (s16)u->x - ua->x, dz = (s16)u->z - ua->z;
        u8 d;
        if (u->dc == DC_GONE || skip & (1 << i)) continue;
#ifdef FFT_CHAPTER
        if(unit_hidden_enemy(ua,u))continue;
#endif
        if (mode == NT_HEALER && u->dc == DC_CRYSTAL) ;     // a crystal heals too
        else if (!u->hp) continue;
        else if (mode == NT_HEALER) { if (blue(u) != blue(ua) || !ai_heals(i)) continue; }
        else if (blue(u) == blue(ua)) continue;
        d = (u8)((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz));
        if (mode == NT_IMMINENT && (ai_ticks(u) > lim || (d < 2 &&
            (s16)tile_h(&map_tiles[UNIT_CELL(u)]) - tile_h(&map_tiles[UNIT_CELL(ua)]) < -2))) continue;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

// the Move points from tile c over the map by unit a's moves (FFT's spread from its focus), as
// far as the tiles it can stop on
static void ai_flood(u8 a, u8 c)
{
    u16 i, n = 0;
    for (i = 0; i < MAP_N; i++) n += W->ai_m[i] & 1;        // until its own tiles' are final
    spread_start(a, c, AI_UNREACHED - 1, W->ai_dist, RT_NULL, 1, W->ai_m, n);
}

// what stepping on tile c gives unit a: a crystal's HP, +2 for a crystal or a chest unless it is
// Critical or retreating (FFT's tile priority, negated)
static s16 ai_gain(u8 a, u8 c)
{
    const Unit *u = &st.unit[a];
    s16 g = 0;
    u8 i;
    for (i = 0; i < NUNIT; i++) {
        const Unit *o = &st.unit[i];
        if (!DC_OBJ(o->dc) || o->dc == DC_GONE || UNIT_CELL(o) != c) continue;
        if (o->dc == DC_CRYSTAL) g += worth(u, u->max_hp, u->status) - worth(u, u->hp, u->status);
        if (!(u->hp && (u16)(u->hp * 5) <= u->max_hp) && !W->ai_retreat) g += 2;
    }
    return g;
}

// FFT's choice of a tile among those of set bit: the lowest gain-and-danger key, then the
// fewest steps from the focus (dist_first: the fewest steps, then the key); a tie: the later
static u16 ai_select(u8 bit, s16 maxd, u8 dist_first)
{
    s16 best = 0x7FFF, bd = 0x7FFF;
    u16 c, r = 256;
    for (c = 0; c < MAP_N; c++) {
        s16 sc;
        s16 d;
        if (!(W->ai_m[c] & bit)) continue;
        d = W->ai_dist[c];
        if (maxd < d) continue;
        sc = W->ai_key[c];
        if (dist_first) {
            if (maxd == d && best < sc) continue;
            maxd = d;
        } else {
            if (best < sc) continue;
            if (sc == best && bd < d) continue;
        }
        best = sc; bd = d; r = c;
    }
    return r;
}

static u8 ai_select_or_nearest(u8 bit, s16 maxd)
{
    u16 c = ai_select(bit, maxd, 0);
    return (u8)(c < MAP_N ? c : ai_select(bit, 0x7FFF, 1));
}

// FFT's direct trajectory (battle_effect_check_direct_trajectory_between_units: Throw Stone, an
// item thrown 2 tiles or more): a straight line from the user's body to the target's (two
// thirds of a unit's 36-unit height above its feet; a KO target: 12), a point every 2 units,
// blocked inside a tile's column (to its height) or another standing unit's 16 x 16 x 36 box
// (world units: a tile 28, a height level 12)
#include "direct_trajectory.inc"
#ifdef FFT_CHAPTER
#include "weapon_reflect_score.inc"
#endif

// FFT's score of actor a standing on o (already there) using ab on t: the worth changed, the
// pickup at o; its hit chance (AI_BAD: no use)
static s16 __attribute__((noinline)) ai_score(u8 a, AbId ab, u8 t, u8 o, u8 *hit)
{
    Unit *ua = &st.unit[a], *ut = &st.unit[t];
    u8 isweapon=weapon_order(ab);
    // NO_ABIL is the weapon's Attack, and it is no index into abilities[]: the chapter
    // catches it through weapon_order(), but the demo's weapon_order() is 0, so this read
    // ran off the end of the nine-ability table. The AI then scored every Attack on a
    // garbage kind and never ranked one.
    u8 kind = isweapon ? weapon_kind(a,t,ab) : ab == NO_ABIL ? AB_DAMAGE : abilities[ab].kind;
    u8 status = ut->status;
    u16 hp = ut->hp, m;
    s16 d;
#ifdef FFT_CHAPTER
    if(ab!=NO_ABIL&&((abilities[ab].flags&AF_CAST)||abilities[ab].formula==99||restore_ability(ab)))kind=skill_kind(a,t,ab);
#endif
#ifdef FFT_CHAPTER
    // Conservative guest/enemy action policy, before any evaluation (no copy in the AI image).
    if (st.pending[a].state==DEFER_PERFORMING||unit_airborne(ut)||unit_hidden_enemy(ua,ut))return AI_BAD;
    if (kind == AB_BREAK||kind==AB_STEAL_EXP||kind==AB_EQUIP_BREAK||kind==AB_STEAL_EQUIP||kind==AB_STEAL_GIL) return AI_BAD;
#endif
    *hit = ab == NO_ABIL ? hit_chance(a, t) : skill_hit(a, t, ab);
    if (!*hit) return AI_BAD;
    if (ab != NO_ABIL && abilities[ab].range > 1 && (!(abilities[ab].flags & AF_ITEM)
        || (u8)((ua->x > ut->x ? ua->x - ut->x : ut->x - ua->x) + (ua->z > ut->z ? ua->z - ut->z : ut->z - ua->z)) >= 2)
        && !jump_ability(ab) && !isweapon
        && (W->ai_traj = 1, !ai_clear(a, t))) return AI_BAD;
    if (effect_damage(kind)) {
        m = ab == NO_ABIL ? attack_prediction(a,t) : skill_amount(a,t,ab,
            (u16)(0x4000|((abilities[ab].flags&AF_CHARGE)?FORMULA_FORECAST:0)));
        hp =
#ifdef FFT_CHAPTER
            (isweapon||(ab!=NO_ABIL&&magic_formula(abilities[ab].formula)))?magic_hp(kind,hp,ut->max_hp,m):
#endif
            action_hp(kind,hp,ut->max_hp,m);
    } else if (kind == AB_CURE) status = action_status(kind,status,status_curable(ut,abilities[ab].y));
    else {
        m = ab==NO_ABIL?attack_prediction(a,t):skill_amount(a, t, ab, (u16)(0x4000|((abilities[ab].flags&AF_CHARGE)?FORMULA_FORECAST:0)));
        hp =
#ifdef FFT_CHAPTER
            (isweapon||magic_formula(abilities[ab].formula))?magic_hp(kind,hp,ut->max_hp,m):
#endif
            action_hp(kind,hp,ut->max_hp,m);
    }
#ifdef FFT_CHAPTER
    if(kind==AB_CLEANSE)return cleanse_ai_gain(t,ab,skill_amount(a,t,ab,0),blue(ut)==blue(ua))+W->ai_gain[o];
#endif
    d = worth(ut, hp, status) - worth(ut, ut->hp, ut->status);
#ifdef FFT_CHAPTER
    if(restore_ability(ab)&&(kind==AB_MP_HEAL||kind==AB_HP_MP_HEAL||kind==AB_HP_DAMAGE_MP_HEAL)&&restore_magic_user(t)){
        u16 gain=kind!=AB_MP_HEAL?restore_cap(ut->max_mp):skill_amount(a,t,ab,0),space=ut->max_mp-ut->mp;
        if(gain>space)gain=space;d+=(gain+7)>>3;
    }
#endif
    if (blue(ut) != blue(ua)) d = -d;
#ifdef FFT_CHAPTER
    if (kind == AB_RAISE) return 0; // no unlimited self-buffing in guest AI
    if(ab!=NO_ABIL&&(abilities[ab].flags&AF_CHARGE)
        && W->ai_turn_ticks[t]<=charge_ticks[ab-0x196]) d >>= 1;
#endif
#ifdef FFT_CHAPTER
    if(isweapon){u8 row=ab==NO_ABIL?0:ab-0x195;d+=W->ai_panel_bonus[row][t]+weapon_reflect_score(t,row,o);}
#endif
    if (kind == AB_WISH) {
        m = ua->max_hp / 5;
        d += worth(ua, m >= ua->hp ? 0 : ua->hp - m, ua->status) - worth(ua, ua->hp, ua->status);
    }
    return d + W->ai_gain[o];
}

// a candidate into the ranking (FFT: above the fallback tile's score; then by score, hit
// chance, the origin's danger; a tie: the earlier)


// one candidate: a (standing on o) using ab on unit i of tile t, kept if better than *best;
// whether it could be tried (a hit chance, a clear trajectory)
static u8 ai_try(u8 a, AbId ab, u8 o, u8 t, u8 i, AiAct *best)
{
#ifdef FFT_CHAPTER
    if(weapon_order(ab)&&!(W->ai_melee_mask[o]&((u16)1<<i)))return 0;
#endif
    u8 hit, take;
    s16 p = ai_score(a, ab, i, o, &hit);
    if (p == AI_BAD) return 0;
    take = best->pri == AI_BAD || ai_better(p, hit, o, best);
#ifdef FFT_CHAPTER
    // Confusion ignores worth (its ai_base is AI_BAD): a draw keeps a candidate.
    if (best->pri != AI_BAD && (core_status_current(&st.unit[a].statuses, 1) & 16)) take = rand15() & 1;
#endif
    if (take) {
        best->pri = p; best->hit = hit; best->ab = ab; best->o = o; best->t = t;
    }
    return 1;
}

// ability ab's best candidate into the ranking (only on the actor itself: self). Attack from
// every tile; the others try each target once, from the safest tile that reaches it (an item
// the actor could use on itself: from every tile); an ability that can reach the user also from
// its own tile and the tile it would move to. Started by ai_ability, carried on by
// ai_ability_go a number of candidates at a time (1 once done, its best ranked).
static void ai_ability(u8 a, AbId ab, u8 self)
{
    Unit *ua = &st.unit[a];
    u8 home=UNIT_CELL(ua),me=home,i,n;
    AiAct *best = &W->ab_best;
    W->ab = ab; W->ab_k = 0; W->ab_done = 0; W->ab_n = 0;W->ab_walk=0;
    W->ab_all = ab == NO_ABIL || (abilities[ab].flags & AF_ITEM && ai_useful(a, ab, a));
    best->pri = AI_BAD; best->hit = 0; best->f = 0;
#ifdef FFT_CHAPTER
    if((ua->set==21&&ab==414)||(ab<512&&(abilities[ab].flags&(AF_CAST|AF_AREA))==(AF_CAST|AF_AREA))){W->ai_k=4;return;}
#endif
    W->ai_use = 0;
#ifdef FFT_CHAPTER
    n = !self && (core_status_current(&ua->statuses, 1) & 16);   // Confusion: any other unit
#endif
    for (i = 0; i < NUNIT; i++)
        if ((!self || i == a) && (
#ifdef FFT_CHAPTER
            n ? i != a && st.unit[i].hp && !DC_OBJ(st.unit[i].dc) :
#endif
            ai_useful(a, ab, i))) W->ai_use |= (u16)(1 << i);
#ifdef FFT_CHAPTER
    if (core_status_current(&ua->statuses, 2) & 8) W->ai_use &= (u16)(1 << W->ai_focus);   // Berserk
#endif
    if (!W->ai_use) { W->ab_k = W->ai_no; return; }
    if (ab != NO_ABIL && abilities[ab].flags & AF_SELF && W->ai_use & (1 << a)) {
        if (ai_try(a, ab, W->ai_c1, me, a, best)) best->t = me;  // from its tile, then to the tile
        best->f = best->pri != AI_BAD;                           // it would move to (the same:
        unit_place(ua,W->ai_c1);        // first wins)
        if (ai_try(a, ab, W->ai_c1, W->ai_c1, a, best)) best->f = best->t == me;
        unit_place(ua,home);
        if (best->pri != AI_BAD) ai_insert(best);
        best->pri = AI_BAD; best->f = 0;
    }
    for (i = n = 0; i < NUNIT; i++)             // the targets but itself, in map order
        if (i != a && W->ai_use & (1 << i)) {
            u8 j, c2 = (u8)(UNIT_CELL(&st.unit[i]));
            for (j = n++; j > 0 && W->ai_tt[j - 1] > c2; j--) { W->ai_tt[j] = W->ai_tt[j - 1]; W->ai_tu[j] = W->ai_tu[j - 1]; }
            W->ai_tt[j] = c2; W->ai_tu[j] = i;
        }
    W->ab_n = n;
}

static u8 ai_ability_go(u8 a, s16 *work)
{
    Unit *ua = &st.unit[a];
    AbId ab = W->ab; u8 home=UNIT_CELL(ua),n=W->ab_n,i,c,o;
    AiAct *best = &W->ab_best;
    while(W->ab_k<W->ai_no&&*work>0){
        o = ab == NO_ABIL ? W->ai_grid[W->ab_k] : W->ai_ord[W->ab_k];
        unit_place(ua,o);
        if(!W->ab_walk){W->ab_walk=1;W->ab_j=0;W->ab_self=(u8)(W->ai_use>>a&1);*work-=1;}
        while(*work>0){
            u8 j=W->ab_j;
            if(W->ab_self&&(j==n||o<W->ai_tt[j])){
                W->ab_self=0;*work-=1;
                if (ai_reaches(a, ab, o, o)) { *work -= 1; ai_try(a, ab, o, o, a, best); }
                continue;
            }
            if(j==n){W->ab_k++;W->ab_walk=0;break;}
            W->ab_j++;*work-=1; // rejected pairs also consume their range-query work
            c = W->ai_tt[j]; i = W->ai_tu[j];
            if(W->ab_done&(1<<i))continue;
#ifdef FFT_CHAPTER
            // The frozen geometry pass already checked range and the actual
            // recipient for every weapon origin/slot. Do not repeat that query.
            if(weapon_order(ab)?!(W->ai_melee_mask[o]&((u16)1<<i)):!ai_reaches(a,ab,o,c))continue;
#else
            if(!ai_reaches(a,ab,o,c))continue;
#endif
            W->ai_traj = 0;
            if (ai_try(a, ab, o, c, i, best) && !W->ab_all) W->ab_done |= (u16)(1 << i);
            *work -= weapon_order(ab)?4:W->ai_traj?8:1;
        }
    }
    unit_place(ua,home);
    if (W->ab_k < W->ai_no) return 0;
    if (best->pri != AI_BAD) ai_insert(best);
    return 1;
}

// the setup of unit a's decision (acted: it has acted, no ability left), in two frames: its
// abilities, the tiles it can stop on and their danger, the focus; then the steps from the focus
// and the tiles to act from and to fall back to
static void ai_setup(u8 a, u8 acted)
{
#ifdef FFT_CHAPTER
    u8 clock_i;for(clock_i=0;clock_i<NUNIT;clock_i++)W->ai_turn_ticks[clock_i]=ai_ticks(&st.unit[clock_i]);
#endif
    Unit *u = &st.unit[a];
    AbId ab;
    u16 c;
    u8 me = (u8)(UNIT_CELL(u)), i, k, n = 0, er = 0xFF, ar = 0xFF, ranged = 0, ally = 0, weak = 0, ctl = 0;
    u8 ex[UNIT_CAPACITY], ez[UNIT_CAPACITY], ne = 0;
    u16 lim = ai_ticks(u);
    W->ai_n = 0;
#ifdef FFT_CHAPTER
    W->ai_weapon = WEAPON_REACH(u);
#endif
#ifdef FFT_CHAPTER
    acted|=!unit_can_act(u);
    // Source battle_ai_choose_status_action: a Chicken only flees, a Berserk
    // unit only Attacks (its nearest enemy: ai_ability), Confusion draws.
    ctl=core_status_current(&u->statuses,2);
    if(ctl&4)acted=1;
#endif
    if (!acted) W->ai_list[n++] = NO_ABIL;
    if(!acted&&!(ctl&8)&&u->set==21&&known(a,0)!=NO_ABIL)W->ai_list[n++]=414;
    for (k = 0; !acted && !(ctl & 8) && u->set!=21 && (ab = known(a, k)) != NO_ABIL; k++)
        if (n<1+SET_N&&ai_usable(a, ab)) W->ai_list[n++] = ab;
    W->ai_nab = n;
#ifdef FFT_CHAPTER
    W->ai_weapon_left=n?513:0;W->ai_weapon_at=0;W->ai_melee_at=0;
    for(k=0;k<n;k++)if((u16)(W->ai_list[k]-0x196)<8)W->ai_weapon_left|=(u16)2<<(W->ai_list[k]-0x196);
    W->ai_panel_left=W->ai_weapon_left&511;W->ai_panel_at=0;
#endif
    for (k = 0; k < n; k++) {                   // the reach: the shortest range against an enemy,
        u8 rg;                                  // for an ally (an item counts half)
        ab = W->ai_list[k];
        rg = ai_range(a, ab);
        if (rg > 1) ranged = 1;
        if (ab == NO_ABIL || abilities[ab].kind == AB_DAMAGE) { if (rg < er) er = rg; }
        else {
            if (abilities[ab].flags & AF_ITEM) rg = (u8)((rg + 1) >> 1);
            if (rg < ar) ar = rg;
        }
    }
    W->ai_er = er; W->ai_ar = ar; W->ai_ranged = ranged;
    // the tiles it can stop on (only its own once it has moved), their danger
    memset(W->ai_m, 0, MAP_N);
    if (!st.moved
#ifdef FFT_CHAPTER
        && unit_can_move(u)
#endif
    ) {
        bfs(a, RT_NULL);
        for (c = 0; c < MAP_N; c++) W->ai_m[c] = st.reach[c] != 0xFF && map_tiles[c].walk == 1;
        for (i = 0; i < NUNIT; i++)
            if (!DC_OBJ(st.unit[i].dc)) W->ai_m[UNIT_CELL(&st.unit[i])] = 0;
    }
    W->ai_m[me] = 1;
    for (i = 0; i < NUNIT; i++) {               // the enemies acting before its next turn
        const Unit *e = &st.unit[i];
        if (e->hp && blue(e) != blue(u) && ai_ticks(e) <= lim) { ex[ne] = e->x; ez[ne++] = e->z; }
    }
    for (c = 0; c < MAP_N; c++) {
        u8 p = 0;
        if (W->ai_m[c])
            for (i = 0; i < ne; i++) {
                s16 dx = (s16)ex[i] - TILE_X[c], dz = (s16)ez[i] - TILE_Z[c], dd;
                dd = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                if (dd < 10) p += (u8)(10 - dd);
            }
        W->ai_prox[c] = p;
    }
    // a Critical unit retreats while its side has two units, one not Critical (the enemies lose
    // that for good)
    for (i = 0; i < NUNIT; i++)
        if (st.unit[i].hp && blue(&st.unit[i]) == blue(u)) {
            ally++;
            if ((u16)(st.unit[i].hp * 5) <= st.unit[i].max_hp) weak++;
        }
    if ((ally < 2 || ally == weak) && u->team == TEAM_ENEMY) st.ai_nosup = 1;
    W->ai_retreat = (ctl & 4) || ((u16)(u->hp * 5) <= u->max_hp && ally >= 2 && ally != weak && !(u->team == TEAM_ENEMY && st.ai_nosup) && !(ctl & 8));
    memset(W->ai_gain, 0, sizeof W->ai_gain);   // a crystal or a chest it can step on
    for (i = 0; i < NUNIT; i++)
        if (DC_OBJ(st.unit[i].dc) && st.unit[i].dc != DC_GONE) {
            c = (u8)(UNIT_CELL(&st.unit[i]));
            if (W->ai_m[c]) W->ai_gain[c] = ai_gain(a, c);
        }
    for (c = 0; c < MAP_N; c++)                 // FFT's tile priority, then the danger
        W->ai_key[c] = (s16)((s16)-W->ai_gain[c] * 128 + W->ai_prox[c]);   // (under 128)
    // the focus, the steps from it (spread over the next frames)
    if (W->ai_retreat || (blue(u) && !(ctl & 8) && divs32_16((long)u->hp << 7, (short)u->max_hp) < 45)) W->ai_focus = ai_nearest(a, NT_HEALER, 0);
    else W->ai_focus = ai_nearest(a, NT_ENEMY, 0);
    if (W->ai_focus == a) { memset(W->ai_dist, 0, MAP_N); W->nav.done = 1; }
    else ai_flood(a, (u8)(UNIT_CELL(&st.unit[W->ai_focus])));
}

// Merge origins by score, then later node first. Reuse idle map-order scratch;
// no extra allocation and no quadratic shifting on256 equally safe origins.
static void ai_origin_order(void)
{
    u8 *src=W->ai_ord,*dst=order;u16 width,n=W->ai_no;
    for(width=1;width<n;width<<=1) {
        u16 base;
        for(base=0;base<n;base+=width+width) {
            u16 left=base,middle=base+width,end=middle+width,right,out=base;
            if(middle>n)middle=n;if(end>n)end=n;right=middle;
            while(left<middle&&right<end) {
                u8 a=src[left],b=src[right];s16 ka=W->ai_key[a],kb=W->ai_key[b];
                if(ka<kb||(ka==kb&&a>b)){dst[out++]=a;left++;}
                else {dst[out++]=b;right++;}
            }
            while(left<middle)dst[out++]=src[left++];
            while(right<end)dst[out++]=src[right++];
        }
        {u8 *swap=src;src=dst;dst=swap;}
    }
    if(src!=W->ai_ord)memcpy(W->ai_ord,src,n);
}

static void ai_setup2(u8 a, u8 acted)
{
    Unit *u = &st.unit[a];
    u16 i,c;
    u8 me = (u8)(UNIT_CELL(u)), k, f = W->ai_focus, er = W->ai_er, ar = W->ai_ar;
    s16 d, r;
    for (i = 0; i < MAP_N; i++) if (W->ai_dist[i] == 0xFF) W->ai_dist[i] = AI_UNREACHED;
    if (W->ai_retreat) {                        // the safest tile, then the nearest to the focus
        W->ai_c0 = W->ai_c1 = ai_select(1, 0xFF, 0);
        W->ai_m[W->ai_c0] |= 2; W->ai_m[me] |= 2;
    } else {
        if ((u16)(u->hp << 1) < u->max_hp)      // under half HP: the crystals draw it
            for (i = 0; i < NUNIT; i++)
                if (st.unit[i].dc == DC_CRYSTAL) W->ai_dist[UNIT_CELL(&st.unit[i])] = 1;
        d = W->ai_dist[me];
        r = f != a && blue(&st.unit[f]) != blue(u) ? (er == 0xFF ? 0xFF : er + u->move) : (ar == 0xFF ? 0 : ar) + u->move;
        k = 0;                                  // set 1: the tiles for the search
        for (c = 0; c < MAP_N; c++)
            if (W->ai_m[c] && W->ai_dist[c] <= (r >= d ? u->move + d : d - 1)) { W->ai_m[c] |= 2; k = 1; }
        if (!k) for (c = 0; c < MAP_N; c++) W->ai_m[c] |= (u8)(W->ai_m[c] << 1);
        if (r >= d) {                           // within reach: the safest tile, and to act from
            W->ai_c1 = ai_select(2, 0x7FFF, 0); // (not yet acted) the safest one step nearer (3
            if (!acted) {                       // steps with a ranged ability on an enemy)
                s16 lim2 = d - 1;
                if (f != a && blue(&st.unit[f]) != blue(u) && W->ai_ranged && lim2 < 3) lim2 = 3;
                W->ai_c0 = ai_select_or_nearest(1, lim2);
            } else W->ai_c0 = W->ai_c1;
        } else {                                // out of reach: nearer, the safest from which
            if (u->team == TEAM_ENEMY && !(rand15() % 7)) r >>= 1;   // to strike next turn
            W->ai_c0 = W->ai_c1 = ai_select_or_nearest(2, r);
        }
        W->ai_m[me] |= 2;
    }
    W->ai_base = W->ai_gain[W->ai_c0];
#ifdef FFT_CHAPTER
    if (core_status_current(&u->statuses, 1) & 16) W->ai_base = AI_BAD;   // Confusion: any candidate ranks
#endif
    // the origins: in map order (Attack), the safest first (the others; a tie: the later)
    W->ai_no = 0;
    for (c = 0; c < MAP_N; c++) {
        if (!(W->ai_m[c] & 2)) continue;
        W->ai_grid[W->ai_no]=W->ai_ord[W->ai_no]=(u8)c;
        W->ai_no++;
    }
    ai_origin_order();
}

// the ranking drawn: each action taken if rand() % 100 < its hit chance, else the first; none:
// to the fallback tile, Defending if it can
static void ai_choose(u8 a)
{
    Unit *u = &st.unit[a];
    u8 i, me = (u8)(UNIT_CELL(u));
    const AiAct *r = W->ai_rank;
    for (i = 0; i < W->ai_n && rand15() % 100 >= r[i].hit; i++) ;
    if (i >= W->ai_n) i = 0;
#ifdef FFT_CHAPTER
    if (W->ai_n && (core_status_current(&u->statuses, 1) & 16)) i = (u8)(rand15() % W->ai_n);   // Confusion
#endif
    if (W->ai_n) {
        if(r[i].f&128)st.sub=192|((r[i].f>>1)&15);
        st.ai_ab = r[i].ab; st.ai_o = r[i].f ? me : r[i].o; st.ai_tgt = r[i].t;
    } else {
        st.ai_ab = u->defend && !st.acted
#ifdef FFT_CHAPTER
            && unit_can_act(u) && !(u->status_flags & STATUS_NO_CONTROL) && st.pending[a].state!=DEFER_PERFORMING
#endif
            ? ABIL_DEFEND : AI_NONE;
        st.ai_o = W->ai_c0; st.ai_tgt = W->ai_c0;
    }
    st.ai_first = st.ai_ab != AI_NONE && st.ai_ab != ABIL_DEFEND && st.ai_o == me;
}

// the thinking, a step a frame: the setup's first half; the spread from the focus, AI_SPREAD
// tiles a frame; the setup's second half; the abilities' candidates, AI_WORK a frame (a tile to
// act from 1, a candidate 1, with a trajectory 8, the next ability 5; ~4k cycles a unit); the
// choice. 1 once the plan is made
static u8 ai_candidates(void)
{
    u8 a=st.act,done;s16 w=weapon_order(W->ab)?48:AI_WORK;
    while (W->ai_a < W->ai_nab) {
#ifdef FFT_CHAPTER
        if(W->ai_k>=4)return 0;
#endif
        if (w <= 0) return 0;
        done = ai_ability_go(a, &w);
        if (!done) return 0;
        if (++W->ai_a < W->ai_nab) { ai_ability(a, W->ai_list[W->ai_a], W->ai_self); w -= 5; }
    }
    if (W->ai_n || !W->ai_self || !W->ai_nab) {
#ifndef FFT_MODULE
        ai_choose(a);                           // modules: AI_SETUP5, after this image returns
#endif
        return 1;
    }
    W->ai_self = 0; W->ai_a = 0;
    ai_ability(a, W->ai_list[0], 0);
    return 0;
}
static u8 ai_think(void)
{
    u8 a = st.act, done;
    if (W->ai_k == 0) {                             // its abilities, tiles, danger, focus
#ifdef FFT_CHAPTER
        if(!movement_poll(a))return 0;
#endif
        ai_setup(a, st.acted);
        W->ai_k = 1;
    } else if (W->ai_k == 1) {                      // the steps from the focus
        done = spread_go(AI_SPREAD);
        if (done) W->ai_k = 2;
    } else if (W->ai_k == 2) {                      // the tiles to act from and to fall back to
#ifdef FFT_CHAPTER
        if(W->ai_weapon_left){
            if(W->ai_weapon_left==512){if(W->ai_panel_left)weapon_panel_ai();else melee_cache();}
            else weapon_ai_prepare();return 0;
        }
#endif
        ai_setup2(a, st.acted);
        W->ai_k = 3; W->ai_a = 0; W->ai_self = W->ai_retreat;
        if (W->ai_nab) ai_ability(a, W->ai_list[0], W->ai_self);
#ifdef FFT_CHAPTER
    } else if(W->ai_k>=4){
        if(area_ai_step()){
            W->ai_k=3;
            if(++W->ai_a<W->ai_nab)ai_ability(a,W->ai_list[W->ai_a],W->ai_self);
        }
#endif
    } else {                                        // each usable ability's best candidate
        return ai_candidates();
    }
    return 0;
}

#if MOD_CORE                            // tests' hooks (no modules)
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
void ai_plan(u8 a, u8 acted)
{
    u8 act = st.act, ac = st.acted;
    st.act = a; st.acted = acted; W->ai_k = 0;
    while (!ai_think()) ;
    st.act = act; st.acted = ac;
}
#endif

#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
const AiAct *ai_ranked(u8 *n) { *n = W->ai_n; return W->ai_rank; }
#endif

#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 ai_fallback(void) { return W->ai_c0; }
#endif
#endif

// FFT's facing at Wait: towards the nearest enemy that acts before its next turn (else the
// nearest enemy) by quadrant, unless the tile that way is off the map, blocked or 3 higher; else
// the next such enemy; at last its own facing, or the last open side
#if MOD_CORE || MOD_PART(MOD_AI_SETUP)
u8 ai_facing(u8 a)
{
    static const s8 fx[4] = { 0, -1, 0, 1 }, fz[4] = { -1, 0, 1, 0 };   // FFT's S W N E
    static const u8 ours[4] = { 3, 1, 2, 0 };                          // FFT's facing <-> ours
    const Unit *u = &st.unit[a];
    u8 ok[4], d, last = 0, h = tile_h(&map_tiles[UNIT_CELL(u)]), t, any = 0;
    u16 skip = 0;
    for (d = 0; d < 4; d++) {
        u16 cell=node_at(u->x+fx[d],u->z+fz[d],node_layer(UNIT_CELL(u)));
        const Tile *n=cell<MAP_N?&map_tiles[cell]:RT_NULL;
        ok[d] = n && n->walk && (s16)tile_h(n) - h < 3;
        if (ok[d]) last = d;
    }
    if (!(ok[0] | ok[1] | ok[2] | ok[3])) ok[0] = ok[1] = ok[2] = ok[3] = 1;
    for (;;) {
        s16 dx, dz, p, q;
        t = ai_nearest(a, NT_IMMINENT, skip);
        if (t == a) { t = ai_nearest(a, NT_ANY_ENEMY, 0); any = 1; }
        if (t == a) return u->face;
        dx = (s16)st.unit[t].x - u->x; dz = (s16)st.unit[t].z - u->z;
        p = dz - dx; q = dz + dx;
        d = p <= 0 && q < 0 ? 0 : p > 0 && q <= 0 ? 1 : p >= 0 && q > 0 ? 2 : 3;
        if (ok[d]) return ours[d];
        if (!any) { skip |= (u16)(1 << t); continue; }
        return ok[ours[u->face]] ? u->face : ours[last];
    }
}
#endif
#endif

#if !MOD_CORE && MOD_PART(MOD_AI)
u16 mod_entry(u8 op, u8 a)
{
    if (!op) return ai_candidates();
    if(op==4)return ai_clear(st.formula.actor,st.formula.target);
    if (op == 1) { if(W->ai_nab)ai_ability(st.act,W->ai_list[W->ai_a],W->ai_self);return 0; }
    return op == 2 ? skill_hit(st.formula.actor, st.formula.target, st.formula.ability)
                   : skill_amount(st.formula.actor, st.formula.target, st.formula.ability, st.formula.roll);
}
#endif
#if !MOD_CORE && MOD_PART(MOD_AI_SETUP)
#include "ai_camera.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==2)return ai_facing(a);
    if(op==3){ai_camera();return 0;}
    if(op==4)return view_hides(a,M.cast_actor);
#ifdef FFT_CHAPTER
    if(op==6)return cam_want(a);
#endif
#ifdef FFT_CHAPTER
    if(op==7)return move_step();      // the Move camera (fft.c move_cam)
#endif
    a=st.act;
    if(op==5){ai_choose(a);return 0;}
    if(!op){ai_setup(a,st.acted);W->ai_k=1;}
    else {ai_setup2(a,st.acted);W->ai_k=3;W->ai_a=0;W->ai_self=W->ai_retreat;}
    return 0;
}
#endif
#if MOD_CORE
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 ai_frozen(void) { return W->frz; }
#endif
#ifdef FFT_MODULES
// Two validated FMB3 archive ranges, one execution zone. Cache record pointers
// once at startup so warm/cold calls need no shard selection or file lookup.
// The zone is a heap block (mod_ready), not part of the program: HW3Patch is required
// (history/campaign/CHAPTER1_READINESS.md § 4), an unpatched Titanium freezes running it.
#include "module_bank.h"
#ifndef FFT_MODULE_HEADER
#define FFT_MODULE_HEADER "campaign/data/modules.h"
#endif
#include FFT_MODULE_HEADER             // private matching exports can override the generated header
static u16 *mod_zone;
static const u8 *mod_images[MOD_COUNT];
// One address calculation across cold call sites; keeps the real packed core
// below TTPack's64936-byte input ceiling without another overlay crossing.
static ModCtx *__attribute__((noinline)) mod_context(u8 id)
{
    const u8 *m=mod_images[id];
    return (ModCtx *)((u8 *)mod_zone+RD16(m,4));
}
long __attribute__((__stkparm__)) __divsi3(long a, long b);
unsigned long __attribute__((__stkparm__)) __udivsi3(unsigned long a,unsigned long b);
long __attribute__((__stkparm__)) __mulsi3(long a, long b);
static void draw_unit_covered(s16 sx, s16 sy, u8 rot, u8 i, const Cover *c);
static void cover(u16 *cm, s16 fx, s16 fy, u8 depth);
#ifdef FFT_ACTOR_BANK
static const u8 *actor_frame(u16 logical, u8 slot);
#endif
static void ensure_scene(u8 rot);
static void copy_view(void);
static Feet unit_feet(u8 rot, u8 i);
static u8 unit_direction(u8 rot, u8 i);
#ifdef FFT_CHAPTER
static const u8 *opening_story, *pgfx;
#ifndef FFT_MODULES
static void opening_battle(u8 direct);
#endif
#endif
static void ui_text(s16 x, s16 y, const char *s, u8 color, s16 limit);
static u8 ui_width(const char *s);
static u8 put_s(char *s, u8 n, const char *t);
static u8 put_n(char *s, u8 n, u16 v);
static void text_into(u16 *l, u16 *d, s16 x, s16 y, const char *s, u8 color);
static void portrait(u8 gfx, s16 x, s16 y);
static void draw_hand(s16 x, s16 y);
static void copy_box(const u16 *l, const u16 *d, u8 x, u8 y, u8 words, u8 rows);
static void gauge(s16 x, s16 y, u16 v, u16 max, u8 color, u8 width);
static void unit_card_battle(u8 i,u8 layout,u8 part,u8 context);
static u8 area_paint(u8 who);

static u16 special(u8 a,u8 t,AbId ab,u8 query);
static u8 module_save_load(Save *out);
#ifdef FFT_CHAPTER
static u8 unit_flash(u8 i);             // bound into the context below, defined with the
static u8 unit_pose(u8 i);              // rest of the drawing
#ifdef FFT_MODULES
static u32 cover_bytes(s16 y, s16 b0, u8 depth, u8 n, u8 *tail);
static const u8 *object_frame(u8 i);
static u16 morph_bits(u8 r);
static u8 morph_first(void);
static const KoCtx ko_ctx={&ko_gfx,&acache,&ac_key,&ac_age,cover_bytes,object_frame,morph_bits,morph_first,&ac_live
#ifdef __m68k__
    ,lzsa1_asm
#endif
    };
#endif
#endif
#if defined(FFT_CHAPTER) && defined(FFT_FX_BAKED)
static const u8 *fx_index(u16 *count);   // fx_bank.h, below: MOD_CONFIG's DEBUG list
#endif
#include "module_defaults.inc"
// Copies image id into dst (the zone, or the companion's block) and binds its context.
static void mod_install(u8 id,u8 *dst)
{
    const u8 *m = mod_images[id];
    // An absent image used to be read anyway: RD16(m,4) off a null pointer takes
    // its offset from the exception vectors, and the ModCtx written at dst+that
    // lands wherever -- an odd one faults the 68000 on the first u16 field, which
    // is how three TI checks died (ti68k-c-patterns.md). Refuse instead.
    if(!m)return;
    {
        u16 offset=RD16(m,4);
        ModCtx *c=(ModCtx *)(dst+offset);
        fcopy(dst,m+10,offset);               // (fcopy: 109k with AMS's memcpy for MOVEMENT)
        fcopy((u8 *)c+sizeof *c,m+12+offset,RD16(m,3)-offset-sizeof *c);
        memcpy(c,&mod_defaults,sizeof *c);
        c->map_w=map_w;
        c->map_h=map_h;
        c->map_n=map_n;
        c->unit_count=encounter_units;
        c->sc_h=sc_h;
        c->sc_top=sc_top;
        c->sc_bytes=sc_bytes;c->sc_plane=sc_plane;
        c->state=&st;
        c->w=W;
        c->abilities=abilities;
        c->map_tiles=map_tiles;
        c->contour_gfx=contour_gfx;
        c->cdesc=cdesc;
        c->items=items;
        c->cgfx=cgfx;
        c->jobs=jobs;
        c->unit_defs=unit_defs;
        c->common=common;
        c->charge_ticks=charge_ticks;
        c->igfx=igfx;
        c->flow_bank=flow_bank;
        c->flow_ui=flow_ui;
    }
}
// One block, two mutually exclusive owners. Cold Save reads may replace the
// graphics image only while no companion call is active. Rendering restores it
// once, invalidating cached context/entry pointers; warm frames never switch.
static u16 *comp_block;
static u8 comp_id;
static ModCtx *comp_ctx;
static u16 (*comp_entry)(u8,u8);
static ModCtx *comp_bind(u8 id)
{
    const u8 *m=mod_images[id];
    ModCtx *c;
    if(!m)return RT_NULL;
    c=(ModCtx *)((u8 *)comp_block+RD16(m,4));
    if(comp_id!=id+1||c->w!=W||c->map_tiles!=map_tiles||c->unit_count!=encounter_units){
        mod_install(id,(u8 *)comp_block);comp_id=(u8)(id+1);comp_ctx=RT_NULL;
    }
    return c;
}
static u8 companion_reserve(void)
{
    if(comp_block)return 1;
    if(RD16(mod_images[MOD_COMPANION],3)>FFT_CORE_COMPANION_MAX||
       RD16(mod_images[MOD_SAVE_READER],3)>FFT_CORE_COMPANION_MAX||
       RD16(mod_images[MOD_BODY],3)>FFT_CORE_COMPANION_MAX||
       !(comp_block=malloc(FFT_CORE_COMPANION_MAX)))return 0;
    comp_id=0;return 1;
}
static u16 special(u8 a,u8 t,AbId ab,u8 query)
{
    // The window's blit is in both images of the block: a menu open over a monster would
    // otherwise install the two in turn, twice a frame (~100k cycles).
    ModCtx *c;u8 id=query==CMP_WINDOW&&comp_id==MOD_BODY+1?MOD_BODY:MOD_COMPANION;
    if(!comp_block)return 0;
    c=comp_bind(id);c->cast_actor=a;c->cast_ref=t;c->cast_ability=ab;
    return ((u16 (*)(u8,u8))((u8 *)comp_block+RD16(mod_images[id],2)))(query,0);
}
#ifdef FFT_CHAPTER
// THE DAMAGE MATHS' FIVE DOORS. The ModCtx entries are unchanged, so every module
// that calls them is untouched; they reach the companion instead of resident code
// that is no longer there. One `comp_bind` -- which only reinstalls when the block
// holds something else -- and the entry call.
#define CMP_SKILL_KIND   240
#define CMP_MAGIC_AMOUNT 241
#define CMP_MAGIC_HEAL   242
#define CMP_MAGIC_HIT    243
#define CMP_MAGIC_TARGET 244
static u16 comp_math(u8 op,u8 a,u8 t,u16 ab,u8 arg)
{
    ModCtx *c;
    if(!comp_block)return 0;
    c=comp_bind(MOD_COMPANION);
    if(!c)return 0;
    c->cast_actor=a;c->cast_ref=t;c->cast_ability=ab;
    return ((u16 (*)(u8,u8))((u8 *)comp_block+RD16(mod_images[MOD_COMPANION],2)))(op,arg);
}
u8 skill_kind(u8 a,u8 t,AbId ab){return (u8)comp_math(CMP_SKILL_KIND,a,t,ab,0);}
u16 magic_amount(u8 a,u8 t,u16 spec){return comp_math(CMP_MAGIC_AMOUNT,a,t,spec,0);}
u16 magic_heal(u8 a,u8 t,AbId ab,u8 query){return comp_math(CMP_MAGIC_HEAL,a,t,ab,query);}
u8 magic_hit(u8 a,u8 t,AbId ab,u8 execute){return (u8)comp_math(CMP_MAGIC_HIT,a,t,ab,execute);}
u8 magic_target(u8 t){return (u8)comp_math(CMP_MAGIC_TARGET,0,t,0,0);}
// Punch Art and the stat breaks went with the maths: `magic_xa` alone is 470
// bytes and this was its only resident caller. The second halfword rides its own
// context field, since `cast_ability` already carries the first.
// ...and the knockback with them: 349 instructions of resident for what a 4 %
// critical asks for, and it already reached the maths through the context.
#define CMP_KNOCKBACK 246
void knockback(u8 a,u8 t){comp_math(CMP_KNOCKBACK,a,t,0,0);}

#define CMP_PUNCH_STRIKE 245
u16 punch_strike(u8 a,u8 t,AbId ab,u16 r)
{
    ModCtx *c;
    if(!comp_block)return 0;
    c=comp_bind(MOD_COMPANION);
    if(!c)return 0;
    c->math_r=r;
    return comp_math(CMP_PUNCH_STRIKE,a,t,ab,0);
}
#endif
#ifdef FFT_CHAPTER
// op 253 a wide body, 252 a monster's KO pose: MOD_BODY draws both
static u8 companion_body(u8 op,s16 sx,s16 sy,u8 rot,u8 i,const Cover *c)
{
    ModCtx *x=comp_ctx;
    if(!comp_block)return 0;
    // MOD_BODY, not MOD_COMPANION: the renderer is the block's second peer now
    // (companion.inc). `comp_bind` clears `comp_ctx` whenever it reinstalls, so a
    // maths call between two frames is what brings the renderer back, once.
    if(!x||comp_id!=MOD_BODY+1||x->w!=W||x->map_tiles!=map_tiles||x->unit_count!=encounter_units){
        comp_ctx=x=comp_bind(MOD_BODY);
        comp_entry=(u16 (*)(u8,u8))((u8 *)comp_block+RD16(mod_images[MOD_BODY],2));
    }
    x->body_x=sx;x->body_y=sy;x->body_cover=c;x->body_rot=rot;
#ifdef FFT_VIEW_SPLIT
    x->ctx_vbuf=vbuf;x->ctx_vplane=vplane;
#endif
    return (u8)comp_entry(op,i);
}
#endif
static void companion_free(void){if(comp_block)free(comp_block);comp_block=RT_NULL;comp_ctx=RT_NULL;comp_id=0;}
#ifdef FFT_SURFACE
#include "surface_door.inc"      // ...and MOD_SURF's, in a block of its own (campaign/SURFACE_FX.md)
#endif
static u8 module_save_load(Save *out)
{
    ModCtx *c;if(!comp_block||!out)return 0;
    c=comp_bind(MOD_SAVE_READER);c->save_out=out;
    return (u8)((u16 (*)(u8,u8))((u8 *)comp_block+RD16(mod_images[MOD_SAVE_READER],2)))(254,0);
}
static u16 mod_call(u8 id, u8 op, u8 a)
{
    const u8 *m = mod_images[id];
    if (mod_id != id + 1) {
        mod_install(id,(u8 *)mod_zone);
        mod_id = id + 1;
    }
    if(op==255)return 0;                // reserve255 for preload without execution
    {u16 result=((u16 (*)(u8,u8))((u8 *)mod_zone+RD16(m,2)))(op,a);
     if(W){
         static const struct {u8 mask,id,op;} requests[5]={{4,MOD_PLANNER,1},{3,MOD_NATURE,1},{8,MOD_STATUS,2},{16,MOD_NUMBERS,6},{32,MOD_FORMULA,14}};
         const typeof(requests[0]) *p=requests;u8 n=5;
         do{u8 request=W->nature_pending&p->mask;
             if(request&&(p->mask!=3||id!=MOD_NATURE)){
                 u16 value;W->nature_pending&=(u16)~p->mask;
                 value=mod_call(p->id,request==2||request==3?0:p->op,0);
                 if(p->mask==8)result|=value;
             }
             p++;
         }while(--n);
     }
     if(W&&W->rebuild&&id!=MOD_EQUIPMENT)mod_call(MOD_EQUIPMENT,0,0);
     return result;}
}

// the bank found, each module of this build and within the zone
static u8 mod_ready(void)
{
    static const char names[MOD_BANKS][5]={"ffbm","ffbn","ffbo","ffbp","ffbq"};
    static const u8 ends[MOD_BANKS]=MOD_BANK_ENDS;   // (data/modules.h: each shard's end id)
    const u8 *bank[MOD_BANKS];u16 size[MOD_BANKS],id=0;u8 k;
    for(k=0;k<MOD_BANKS;k++){size[k]=0;bank[k]=rt_file(names[k],&size[k]);}
    mod_id=0;mod_images[MOD_RESOURCES]=RT_NULL; // (statics outlive a run: the RAM message's test)
    if(!mod_zone&&!(mod_zone=malloc(MOD_ZONE)))return 0;   // freed by final_release
    if(!module_shards_valid(bank,size,ends,MOD_BANKS,sizeof(ModCtx),MOD_SIG,MOD_ZONE,MOD_COMPANION))return 0;
    for(k=0;k<MOD_BANKS;k++){
        u16 first=id;
        for(;id<ends[k];id++)mod_images[id]=bank[k]+RD16(bank[k],7+id-first);
    }
    return 1;
}

static u8 ai_think(void)
{
    if(W->ai_k==0){if(!movement_poll(st.act))return 0;mod_call(MOD_AI_SETUP,0,0);}
    else if(W->ai_k==1){if(spread_go(AI_SPREAD))W->ai_k=2;}
    else if(W->ai_k==2){if(W->ai_weapon_left){
        u8 geometry=W->ai_weapon_left==512,panels=geometry&&W->ai_panel_left;
        mod_call(geometry?(panels?MOD_AI_PREP:MOD_PLANNER):MOD_COMMAND,geometry?(panels?2:0):6,0);return 0;
    }mod_call(MOD_AI_SETUP,1,0);if(W->ai_nab)mod_call(MOD_AI,1,0);}
    else if(W->ai_k>=4){
        if(W->ai_k==4&&st.unit[st.act].set==21)mod_call(MOD_NATURE,5,0);
        if(mod_call(st.unit[st.act].set==21||W->ai_k==4||W->ai_k==8?MOD_AI_PREP:MOD_AREA_AI,0,0)){
            W->ai_k=3;
            if(++W->ai_a<W->ai_nab)mod_call(MOD_AI,1,0);
        }
    }
    else if(mod_call(MOD_AI,0,0)){mod_call(MOD_AI_SETUP,5,0);return 1;}
    return 0;
}
static void draw_turn(void) { mod_call(MOD_TURN, 0, 0); }
#ifdef FFT_CHAPTER                          // the Brave/Faith pages after the spoils (brave_faith_ui.inc)
#define RESULT_KEYS() ((u8)mod_call(MOD_CONFIG,6,0))
static void draw_end(void)
{
    u8 id=MOD_RESULTS;
#ifdef __m68k__      // two ids in a row: GCC computes the choice (scc, a saved register), 6 bytes more
    if(st.reward_page>=3)asm("moveq %1,%0":"=d"(id):"i"(MOD_CONFIG));
#else
    if(st.reward_page>=3)id=MOD_CONFIG;
#endif
    mod_call(id,0,0);
}
#else
static void draw_end(void) { mod_call(MOD_RESULTS, 0, 0); }
#endif
static void draw_status(void) { mod_call(st.page > 2 ? MOD_MASTERY : MOD_SCREENS, 1, 0); }   // 3, 4: mastery.inc
#ifdef FFT_CHAPTER
static void map_framing(void) { if(W->f2f_on&0x80)mod_call(MOD_STAGE,0,0); }   // F2F_DUE, mapcold.inc
static u8 map_update(void)
{
    u8 active=(u8)mod_call(MOD_BEATS,0,0);
    map_framing();
    if(st.open_stage==OPEN_BEGIN)opening_battle(0);
    return active;
}
static void map_render(void) { if(mod_call(MOD_BEATS,1,0))mod_call(MOD_STAGE,1,0); }   // 1: a menu over it
static void map_start(u8 after)
{
    mod_call(MOD_BEATS,2,after);map_framing();
    if(st.open_stage==OPEN_BEGIN)opening_battle(0);
}
static void save_campaign(void) { mod_call(MOD_SAVE, 0, 0); }
static void prepare_rewards(void) { mod_call(MOD_RESOURCES,17,0); }
// The campaign save read in place, looked up here: an image cannot call rt_save_view, and
// save.inc's save_view_load (PARTY 1, 11, 12, 13) takes it from battle_save.view.
#include "campaign/save_slots.h"
static void save_view_find(void){battle_save.view=(const Save *)rt_save_view(SAVE_SESSION_NAME,sizeof(Save));}
static void party_load(void) { save_view_find();mod_call(MOD_PARTY, 1, 0);if(W->nature_units)mod_call(MOD_NATURE,1,0); }
static void funds_load(void) { save_view_find();mod_call(MOD_PARTY, 11, 0); }
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
void battle_units(void) { mod_call(MOD_PARTY, 2, 0); }
#endif
static void fixed_units(void) { mod_call(MOD_PARTY, 4, 0); }
static s16 math_targets(u8 a,u8 code)
{
 st.formula.actor=a;st.formula.roll=code;return (s16)mod_call(MOD_NATURE,6,0);
}
// Keep a resident AI overlay resident: it already contains the identical evaluator.
// Otherwise load the much smaller formula image. No hot AI/formula copy ping-pong.
// Formulas 0x25..0x2c (breaks, steals, Talk) always use FORMULA: the AI/ACTION copies leave the
// breaks and Steal Exp out (the AI rejects them first; ACTION never evaluates them).
static u16 __attribute__((noinline)) formula_call(u8 op)
{
    u16 ab=st.formula.ability;u8 id=mod_id;
    if(ab<512&&(u8)(abilities[ab].formula-0x25)<=7)id=0;
    if(ab==265||ab==NO_ABIL||(ab<512&&(abilities[ab].flags&AF_CHARGE)))id=0;
    if(id==MOD_AI+1)op+=2;
    else id=MOD_FORMULA+1;
    return mod_call((u8)(id-1),op,0);
}
#ifndef FFT_PRODUCTION_CORE
u8 skill_hit(u8 a, u8 t, AbId ab)
{
    st.formula.actor = a; st.formula.target = t; st.formula.ability = ab;
    return (u8)formula_call(0);
}
u16 skill_amount(u8 a, u8 t, AbId ab, u16 r)
{
    st.formula.actor = a; st.formula.target = t; st.formula.ability = ab; st.formula.roll = r;
    return formula_call(1);
}

#endif
#endif
u8 ai_facing(u8 a) { return (u8)mod_call(MOD_AI_SETUP, 2, a); }
#endif

#ifdef FFT_CHAPTER
// Resident preflight for the equipped weapon's trajectory family; no nested image load.
u8 battle_line_clear(u8 a,u8 t)
{
#ifndef FFT_PRODUCTION_CORE
    if(!W||a>=NUNIT||t>=NUNIT)return 0;
#endif
#ifdef FFT_MODULES
    st.formula.actor=a;st.formula.target=t;
    return (u8)mod_call(MOD_PLANNER,2,0);
#else
    return cj_weapon(common,hand_weapon(&st.unit[a],0))[1]&192?melee_target(a,t)!=255:
        (cj_weapon(common,hand_weapon(&st.unit[a],0))[1]&16?arc_target(a,t)!=255:direct_target(a,t)!=255);
#endif
}
#endif

// ---------------------------------------------------------------- units on screen
#ifndef FFT_CHAPTER
#include "step_profile.h"
#endif
static const u8 step_kind_frames[3] = { WALK_FRAMES, CLIMB_FRAMES, FLY_FRAMES };
#ifdef FFT_CHAPTER
#define step_frames(i) (step_kind_frames[W->path_step[i] >> 6])
#define hop_peak(i) (W->path_step[i] & 63)
#else
#define step_frames(i) (step_kind_frames[step_profile(i) >> 6])
#define hop_peak(i) (step_profile(i) & 63)
#endif

// a step's frame t: how far along (64ths) and the hop (pixels, up to 8 at mid-step) of a climb,
// the first WALK_FRAMES for a walk, the next CLIMB_FRAMES for a climb (no divide per frame)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define walk_q CONTOUR_REF_walk_q
#else
static const u8 walk_q[WALK_FRAMES + CLIMB_FRAMES] = { 0, 13, 26, 38, 51,
    0, 8, 16, 24, 32, 40, 48, 56 };
#endif
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define walk_h CONTOUR_REF_walk_h
#else
static const u8 walk_h[CLIMB_FRAMES] = { 0, 4, 6, 8, 8, 8, 6, 4 };
#endif

// A DIRECT step: the unit leaves the ground, crosses, and comes down.
//
// Fly and Teleport do not walk. `movement_direct` hands them any reachable tile
// at once and `make_path_cell` makes a path of TWO points, origin and
// destination (path_menu.inc), so what the presentation got was a climb: a
// seven-pixel hop and ten frames, whatever the distance -- a unit sliding in a
// straight line, through whatever stood between.
//
// The flags behind it are the source's own, read from the job's innate
// movement: `core_movement_config` gives kind 0 for Fly (ability 507) and kind
// 1 for Teleport (498/499), and only Fly sets `jump` to 31, so a flying unit
// ignores height entirely. Eleven jobs carry it on the disc -- Juravis, Steel
// Hawk and Cocatoris; Hyudra, Hydra and Tiamat; the Black Chocobo, Ahriman,
// Plague, Flotiball and the Angel of Death. The ordinary Chocobo does not fly:
// it walks on water.
//
// The arc rises 20 pixels, well clear of a unit's own 26, so the flight reads
// as a flight and not as a long hop. It is NOT a pose change: the generic human
// sheet has no wings, and no chapter shipped so far fields a flying monster.
//
// Teleport takes the same arc. The original shows a distortion there instead
// (`battle_unit_animate_teleport_distortion`), which is a different piece of
// work; an arc is at least not a slide.
// The arc is a FRACTION of 32, scaled by how far the step goes: a hop to the
// next tile and a flight across six of them had the same twenty pixels, and the
// long one then read as a short one played slowly. `fly_peak` is the only place
// the distance enters, and it is two subtractions on the step's own two cells
// -- no state, nothing to carry across frames.
static const u8 fly_q[FLY_FRAMES] = { 0, 4, 7, 11, 14, 18, 21, 25, 28,
                                      32, 36, 39, 43, 46, 50, 53, 57, 60 };
static const u8 fly_h[FLY_FRAMES] = { 0, 8, 14, 21, 26, 29, 30, 32, 32,
                                      32, 30, 29, 26, 21, 14, 8, 3, 0 };
#define FLY_PEAK_MIN 14                // a one-tile hop still leaves the ground
#define FLY_PEAK_MAX 40                // ...and nothing rises past half a screen
static u8 fly_peak(u8 i)
{
    s16 dx = (s16)PATH_X(i) - PATH_X(i + 1), dz = (s16)PATH_Z(i) - PATH_Z(i + 1);
    s16 d = (s16)((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz));
    d = (s16)(FLY_PEAK_MIN + 3 * d);
    return (u8)(d > FLY_PEAK_MAX ? FLY_PEAK_MAX : d);
}

// FFT keeps a grounded human at the canal floor and selects the submerged SHP.
// At depth 1 a hop above that floor uses the ordinary pose. Both endpoints of
// a flat canal step are wet; a drop into water becomes submerged on landing.
#ifdef FFT_EXPLORATION
__attribute__((noinline))                       // GCC4TI register allocation workaround
#endif
u8 unit_in_water(u8 i)
{
    const Unit *u = &st.unit[i];
    if (DC_OBJ(u->dc) || u->x >= MAP_W || u->z >= MAP_H) return 0;
    if (st.mode == M_WALK && st.sel == i && st.path_i + 1 < st.path_n) {
        u8 a=st.path_i;
        if (step_frames(st.path_i) != WALK_FRAMES && st.walk_t) return 0;   // in the air
        // On a level step, change terrain at the tile edge.
        if (st.walk_t >= (WALK_FRAMES + 1) / 2 && step_frames(st.path_i) == WALK_FRAMES) a++;
        return map_tiles[PATH_CELL(a)].water;
    }
    return map_tiles[UNIT_CELL(u)].water;
}

// a unit's feet: scene position of its tile centre at its standing height, interpolated
// while walking (with a hop on a climb, a drop or a jump); depth: the diagonal it is drawn
// after (both tiles' while walking)
static Feet unit_feet(u8 rot, u8 i)
{
    Feet f;
    s16 u, v;
    const Unit *un = &st.unit[i];
    view_of(rot, un->x, un->z, &u, &v);
    f.x = scene_x(rot, u, v);
    f.y = scene_y(u, v) + HH - map_tiles[UNIT_CELL(un)].stand * (HU / 2);
    f.depth = (u8)(u + v);
    if (st.mode == M_WALK && st.sel == i && st.path_i + 1 < st.path_n) {
        u8 a=st.path_i,b=(u8)(a+1);
        s16 u2, v2, x2, y2, t = st.walk_t, hop = 0, q;
        s16 sa=map_tiles[PATH_CELL(a)].stand,sb=map_tiles[PATH_CELL(b)].stand;
        view_of(rot,PATH_X(a),PATH_Z(a),&u,&v);
        view_of(rot,PATH_X(b),PATH_Z(b),&u2,&v2);
        f.x = scene_x(rot, u, v); f.y = scene_y(u, v) + HH - sa * (HU / 2);
        x2 = scene_x(rot, u2, v2); y2 = scene_y(u2, v2) + HH - sb * (HU / 2);
        {
            u8 sf = step_frames(st.path_i);
            if (sf == FLY_FRAMES) {
                hop = (s16)(((u16)fly_h[t] * fly_peak(st.path_i)) >> 5);
                q = fly_q[t];
            }
            else {
                if (sf == CLIMB_FRAMES) { hop = (s16)((walk_h[t] * hop_peak(st.path_i)) >> 3); t += WALK_FRAMES; }
                q = walk_q[t];
            }
        }
        f.x += ((x2 - f.x) * q) >> 6;
        f.y += (((y2 - f.y) * q) >> 6) - hop;
        f.depth = (u8)(u + v > u2 + v2 ? u + v : u2 + v2);
    }
    return f;
}
static u16 unit_feet_key(u8 i,u8 rot)
{
    return (u16)(UNIT_CELL(&st.unit[i])|(u16)rot<<8|0x8000);
}

// Cover mask of a unit: the pixels in front of it (the view's depth: diagonals greater than
// its own) in its sprite's 16 x COVER_H box, one bit per pixel. Kept per unit (W->cover) and
// made again only when its feet, its depth or the view change: a unit standing still costs nothing.
static void cover(u16 *cm, s16 fx, s16 fy, u8 depth)
{
    s16 bx = fx - 8, by = fy - UNIT_FOOT, b0 = bx >> 3, sh = 8 - (bx & 7), r;
#ifdef FFT_VIEW_SPLIT                           // (inline, as before the ragged depth: 13 units'
    const DepthRow *dr = (const DepthRow *)vbuf + by;   // rows after a turn; dr read only in the scene)
    s32 v1 = vplane, v2 = 2 * v1, v3 = v2 + v1;
    for (r = 0; r < COVER_H; r++, dr++) {
        u32 m = 0;
        if ((u16)(by + r) < SC_H && dr->w)
            m = cover_row(vbuf + dr->off + b0, (u16)(b0 - dr->x0), dr->w, depth, 3, v1, v2, v3);
#else
    for (r = 0; r < COVER_H; r++) {
        u32 m = cover_bytes(by + r, b0, depth, 3, RT_NULL);
#endif
        cm[r] = (u16)(m >> sh);
    }
}

// FFT's battle idle (TYPE1.SEQ 6 / 7: frames 11 10 9 10 11 12 13 12 for 6 8 10 8 ticks at
// 60 Hz) and walk (8 / 9: the same frames for 2 4 6 4 ticks), in our frames (~30 per second)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define idle_seq CONTOUR_REF_idle_seq
#else
static const u8 idle_seq[32] = { 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1,
    2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 3, 3, 3, 3 };
#endif
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define walk_seq CONTOUR_REF_walk_seq
#else
static const u8 walk_seq[16] = { 2, 1, 1, 0, 0, 0, 1, 1, 2, 3, 3, 4, 4, 4, 3, 3 };
#endif

// Armed body and blade phase, 0 outside a weapon Attack. Skills and bare hands use fftu.
static u8 armed_pose(u8 i)
{
#ifdef FFT_CHAPTER
    // The blow of a weapon, or of bare hands: the plain Attack and every ability that strikes
    // with the weapon in the original (Agrias's sword arts, the Breaks, Charge). It plays while
    // the action's clock is held at ACT_HIT - 1, so 4 is the answer for all of an effect.
    if (st.mode != M_ACT || i != st.atk || !W->gest_blow
#else
#ifdef FFT_COMBAT_FX
    // A SWORD ART IS A SWORD BLOW. The blade was reserved for the plain Attack
    // (`st.abil == NO_ABIL`) because no ability had a picture of its own; one that
    // does is still swung. Agrias draws, strikes, and stands with the blade down
    // while the effect plays -- and it plays while the action's clock is held at
    // ACT_HIT - 1, so the pose below already answers 4 for every frame of it.
    u8 art = (u8)(st.abil != NO_ABIL && st.abil < 512
                  && (abilities[st.abil].flags & AF_WEAPON) && fx_washes());
    if (st.mode != M_ACT || (st.abil != NO_ABIL && !art) || i != st.atk ||
#else
    if (st.mode != M_ACT || st.abil != NO_ABIL || i != st.atk ||
#endif
        st.unit[i].eq[EQ_WEAPON]==255
#endif
        || st.act_t < ACT_WIND || st.act_t >= BLADE_END) return 0;
    return st.act_t < ACT_BLOW ? 1 : st.act_t == ACT_BLOW ? 2 : st.act_t == ACT_BLOW + 1 ? 3 : 4;
}

#ifdef FFT_CHAPTER
// The armed pose whose blade shows (gesture_start.inc)
static u8 blade_pose(u8 i)
{
    return W->gest_blow == 2 ? armed_pose(i) : 0;
}
#else
#define blade_pose(i) armed_pose(i)
#endif

static u8 hit_flash(u8 i)
{
    u8 t = (u8)(st.act_t - ACT_HIT);
#ifdef FFT_CHAPTER
    if(area_impact_root()){
        if(W->cast.phase!=CAST_BATCH_APPLIED||!(W->cast.mask&((u16)1<<i))||
           !area_impact_harm(i)||t>=FLASH_FRAMES)return 0;
        return t<2||t>=10?1:2;
    }
#endif
#ifdef FFT_COMBAT_FX
    // The wash lands in the middle of the effect, before the action's clock is
    // released, so the flash runs on the wash's clock until ACT_HIT takes over.
    if (st.mode == M_ACT && st.act_t < ACT_HIT && i == st.tgt && fx_pain_on) {
        u8 p = (u8)(fx_pain_on - 1);
        return p >= FX_PAIN_FLASH ? 0 : p < 2 || p >= 8 ? 1 : 2;
    }
#endif
    if (st.mode != M_ACT || i != st.tgt || !st.hit || st.abil == ABIL_DEFEND || !effect_damage(act_kind())
        || t >= (u8)(FLASH_FRAMES << st.crit)) return 0;   // CRIT_FLASH_FRAMES on a critical
    // a critical (3DS 4bc6af57) flashes twice as long and inverts: white, then black (3)
    if (st.crit) return t < 2 || t >= CRIT_FLASH_FRAMES - 2 ? 1 : (t + 2) & 4 ? 2 : 3;
    return t < 2 || t >= 10 ? 1 : 2;
}

// A miss (3DS QA, 2026-12-21): its target takes FFT's DEFEND frame, slides up to three
// pixels aside, away from its attacker, and back, then idles -- every "Miss" over a unit
// other than the actor (an area cast and Defend target their actor: excluded). The pixels,
// 255 when unit i is not dodging. Kept small: the band-2 effect draw has ~100 bytes left.
static u8 __attribute__((noinline)) dodge_slide(u8 i)
{
    static const u8 slide[DODGE_FRAMES] = { 1, 2, 3, 3, 3, 3, 3, 3, 3, 2, 1, 0 };
    u8 t = (u8)(st.act_t - ACT_HIT);
    return st.mode == M_ACT && i == st.tgt && i != st.atk && !st.hit && t < DODGE_FRAMES ? slide[t] : 255;
}

// a unit's flash: a blow's, or the enemies pulsing as a hit while the objective shows (FFT
// lights up the units it names)
static u8 unit_flash(u8 i)
{
    u8 t = (u8)(st.banner_t & 15);
    if (st.banner == BN_START && st.unit[i].hp && (
#ifdef FFT_CHAPTER
        W->goal ? ((RD16(W->goal,1)|RD16(W->goal,2))&((u16)1<<i)) :
#endif
         st.unit[i].team == TEAM_ENEMY))
        return t < 2 || (t >= 10 && t < 12) ? 1 : t < 10 ? 2 : 0;
    return st.mode == M_ACT ? hit_flash(i) : 0;
}

// View facing: 0 front, 1 back, 2 mirrored front, 3 mirrored back.
static u8 unit_direction(u8 rot, u8 i)
{
    #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define facing_sprite CONTOUR_REF_facing_sprite
#else
static const u8 facing_sprite[4][4] = { { 2, 1, 0, 3 }, { 0, 3, 1, 2 }, { 1, 2, 3, 0 }, { 3, 0, 2, 1 } };
#endif
    return facing_sprite[rot][st.unit[i].face]
#ifdef FFT_SOURCE_CAMERA
        ^2
#endif
        ;
}

#ifdef FFT_CHAPTER
// The attacker's gesture at its clock: a pose, or 0 (the raised arms, a throw).
static u8 gesture_pose(void)
{
    const u8 *g = W->gest;
    u8 t = W->body_t & W->gest_wrap;
    return t < g[0] ? g[1] : t < g[2] ? g[3] : g[4];
}
#endif
// a unit's pose (units.h: P_*), 0 for the idle or the walk: KO lying, the attacker's swing,
// the target hit, kneeling with little HP left (FFT's Critical: HP <= max / 5)
static u8 unit_pose(u8 i)
{
    const Unit *un = &st.unit[i];
#ifdef FFT_CHAPTER
    if (st.mode == M_ACT && i == st.atk && st.act_t >= ACT_WIND && st.act_t < ACT_HIT) {
        u8 k = gesture_pose();
        if (k) return k;
    }
    if(area_impact_root()){
        if(i==st.atk&&st.act_t>=ACT_WIND&&st.act_t<ACT_HIT)return P_WIND;
        if(W->cast.phase==CAST_BATCH_APPLIED&&(W->cast.mask&((u16)1<<i))&&area_impact_harm(i)&&
           st.act_t>=ACT_HIT&&st.act_t<ACT_HIT+HIT_FRAMES)return P_HIT;
    }else
#endif
    if (st.mode == M_ACT && st.abil != ABIL_DEFEND) {
        if (i == st.atk && st.act_t >= ACT_WIND && st.act_t < ACT_HIT)   // Throw Stone (the evaded
                                                                         // skill) and items:
            return st.act_t < ACT_BLOW ? P_WIND    // FFT's throw after the same wind-up
                : st.abil != NO_ABIL && abilities[st.abil].flags & (AF_EVADE | AF_ITEM) ? P_THROW : P_BLOW;
        if (i == st.tgt && st.act_t >= ACT_HIT && st.act_t < ACT_HIT + HIT_FRAMES && st.hit
            && effect_damage(act_kind())) return P_HIT;
#ifdef FFT_COMBAT_FX
        // ...and under a wash, from the middle of the effect: the action's clock
        // is held at ACT_HIT - 1, so without this the victim stands untouched
        // while the blade goes through it (fx_play.inc).
        if (i == st.tgt && fx_pain_on) return P_HIT;
#endif
    }
    if (!un->hp) return P_KO;
#ifdef FFT_CHAPTER
    if (st.pending[i].state == 1)                    // charging: it sways, still from the back
        return unit_monster(un) ? P_WIND : P_GEST + (st.tick & 8 && !(unit_direction(st.rot, i) & 1) ? GP_SWAY2 : GP_SWAY);
#endif
    return (u16)(un->hp * 5) <= un->max_hp ? P_KNEEL : 0;
}

// The clock changes loot logically at once. Present pending events in unit order;
// the dissolve is purely visual, with the same sprite cover and no random draws.
static u8 morph_first(void)
{
    u8 i = 0;
    u16 m = st.morph_mask;
    while (m && !(m & 1)) { m >>= 1; i++; }
    return i;
}

#ifdef FFT_CHEER
// The level-up cheer's clock (0 .. CHEER_N - 1), 255 when unit i is not cheering: the user
// of an action that levelled it up, from the "LvUp" on. Monsters keep their idle (their own
// bodies). A unit in water plays the same frames, its top rows only and never lifted
// (draw_unit_water): the source hops lower at depth 1 (SEQ 0x1d) and sinks at depth 2.
static u8 cheer_t(u8 i)
{
    u8 t = (u8)(st.act_t - CHEER_T);
    return st.mode == M_ACT && st.lvup && i == st.atk && t < CHEER_N && !unit_monster(&st.unit[i]) ? t : 255;
}
// SEQ 0x1c: unit_frame picks the frames, cheer.inc lifts the blow frame (CHEER_UP ..).
static u8 cheer_air;                    // 1 + the unit unit_frame gave the blow frame in the air
#endif
#ifdef FFT_ACTOR_BANK
static const u8 *unit_frame(u8 rot, u8 i);
#ifdef FFT_CHAPTER
static u8 monster_ko_active(u8 i);
static u8 monster_body_active(u8 i);
#endif
#include "actors.inc"
#ifdef FFT_CREATURE_BODY
// A transformed unit wears the original's own creature instead of its body.
// OTHER.SHP holds one frame list and a sheet-Y offset picks the creature; frames
// 1-5 face the camera and 6-10 face away, and the engine's mirror bit would give
// left from right. The frames come straight from the program, never from the
// actor bank, so actor_show below must not mark such a unit resolved in
// render_poses: unit_frame would then answer from a cache entry nobody filled
// and the unit would paint as a solid white block.
static const u8 *unit_creature(const Unit *un)
{
    if(DC_OBJ(un->dc))return RT_NULL;
    if(core_status_current(&un->statuses,SID_CHICKEN>>3)&(u8)(0x80>>(SID_CHICKEN&7)))return chicken_gfx;
    if(core_status_current(&un->statuses,SID_FROG>>3)&(u8)(0x80>>(SID_FROG&7)))return frog_gfx;
    return RT_NULL;
}
#define CREATURE_WORN(k) (unit_creature(&st.unit[k])!=RT_NULL)
#else
#define CREATURE_WORN(k) 0
#endif
// One copy for its four callers: the expanded test cost more than the call on a
// path that decodes a frame. A monster never reaches the human 16-column lookup:
// its own banks draw it, and if a chapter ships without its family it is left
// undrawn rather than given a human frame.
static void actor_show(const u8 *visible,u8 k)
{
    u8 budget=W->actor_budget;
#ifdef FFT_CHAPTER
    if(visible[k]&&(DC_OBJ(st.unit[k].dc)||!unit_monster(&st.unit[k]))){
        unit_frame(st.rot,k);
        if(budget&&!DC_OBJ(st.unit[k].dc)&&!CREATURE_WORN(k))render_poses|=(u16)(1U<<k);
    }
#else
    if(visible[k]){unit_frame(st.rot,k);if(budget&&!DC_OBJ(st.unit[k].dc)&&!CREATURE_WORN(k))render_poses|=(u16)(1U<<k);}
#endif
}

// THE ANIMATION GOES WHERE THE PLAYER LOOKS (user 2026-12-15, Orbonne). A new pose costs a
// lookup (~2.3k), maybe a decode (one a frame, ACTOR_BUDGET) and the composition of its rows
// (~8.3k, one a frame beyond ring 0): with a whole army on screen that cannot be paid for every unit
// on every pose change, so each unit gets a ring around the action -- the cursor's tile, the
// walker, the attacker, else the middle of the view -- and its ring says how often it is
// looked at (the rings are reckoned every 2nd frame; the units of the turn, the walker, the
// attacker and the target are looked at every frame):
//   0  the unit of the turn, of the action, on the cursor, and the nearest one: every 2nd
//      frame, and its rows composed whenever its pose changes and the frame has room;
//   1  within POSE_RING pixels: every 2nd frame;   2  the rest of the screen: every 4th;
//   3  cropped by the screen's edge: every 16th;   off screen: never.
// Rings 1-3 then share one composition a frame: on the even frames nearest ring first, on the
// odd ones the next unit in turn (PoseRings.rr), looked at too -- the odd frames' spare decode
// goes round every unit on screen, so none waits more than ~2 s (2026-12-19, bug
// 89dc10ddad38cf75: far and cropped units waited up to 15 s). Before, three units a frame
// were looked at in turn and the one composition went to the first unit DRAWN -- the farthest:
// the frontmost unit lost it on most frames (Fukes, Orbonne's bottom-left Chemist, a third of
// his frames behind his pose). A unit that waits shows its previous pose (draw_unit_covered).
// The rings, one pass over the units: rp->m[r] gets the visible units of ring r (the unit
// of the turn, of the action and on the cursor in m[0]), rp->nb the nearest of rings 1-2
// (actor_animate moves it to ring 0), rp->due those of rings 1-3 on their ring's frame.
// On the TI one 68000 routine does it all (actor_animate below); the C
// under its #else is the same rule, for the PC. Measured on an AI-played battle, reckoning
// every frame cost 5k more than before: hence every 2nd frame. The battle program is at its
// size wall (RESIDENT_BUDGET.md): masks, not lists, and the opening's launch moved to
// MOD_SCENARIO to pay for them (opening/opening_launch.inc).
typedef struct {
    u16 m[4], due, nb; s16 lx, ly;      // lx, ly: the fully-on-screen box
    u8 tick, cc;                        // the clock, the cursor's cell
    u8 rr, tries;                       // odd frames: the unit in turn, its tries so far
} PoseRings;
#if defined(__m68k__) && defined(FFT_CHAPTER)   // (the cells: st.cursor_cell, unit.cell)
typedef char PoseRingsFeet[sizeof(Feet)==6?1:-1];   // the asm steps it by 6
typedef char PoseRingsBox[offsetof(PoseRings,due)==8&&offsetof(PoseRings,nb)==10&&offsetof(PoseRings,lx)==12
    &&offsetof(PoseRings,ly)==14&&offsetof(PoseRings,tick)==16&&offsetof(PoseRings,cc)==17
    &&offsetof(PoseRings,rr)==18&&offsetof(PoseRings,tries)==19?1:-1];  // the asm's offsets
typedef char PoseRingsModes[M_WALK==2&&M_ACT==7?1:-1];   // the asm's #2, #7
typedef char PoseRingsStill[ST_DEFEND==1&&offsetof(Unit,status)+1==offsetof(Unit,statuses)&&offsetof(CoreStatus,inflicted)==0&&offsetof(CoreStatus,innate)==5?1:-1];   // the asm's btst #0, +1/+3 and +6/+8 (unit_still)
typedef char PoseRingsCover[offsetof(Cover,bvalid)==70&&offsetof(Cover,bd)==66&&sizeof(Cover)==328
    &&sizeof(Unit)==116?1:-1];          // the asm's offsets and strides
#define PR_S2(x) #x
#define PR_S(x) PR_S2(x)
// One routine for the TI, 68000 asm: the focus, the rings, the units looked at (actor_show),
// the room rule and the composition. The C under #else is the same rule, for the PC.
static void __attribute__((noinline)) actor_animate(const u8 *visible,const Feet *f)
{
    static PoseRings rp;                // the odd frames reuse the even frame's rings
    register const Feet *a0 asm("%a0")=f;
    register const u8 *a1 asm("%a1")=visible;
    register State *a2 asm("%a2")=&st;
    register PoseRings *a3 asm("%a3")=&rp;
    register u16 d0 asm("%d0")=(u16)(NUNIT-1);
    asm volatile(
        "\tmoveq\t#1,%%d4\n"                         /* d4: forced, 1 << the turn's unit */
        "\tmove.b\t%c[act](%%a2),%%d1\n"
        "\tlsl.w\t%%d1,%%d4\n"
        "\tmove.w\t%c[camx](%%a2),%%d5\n"            /* d5, d6: the focus, the view's middle */
        "\tadd.w\t#" PR_S(RT_W) "/2,%%d5\n"
        "\tmove.w\t%c[camy](%%a2),%%d6\n"
        "\tadd.w\t#" PR_S(RT_H) "/2,%%d6\n"
        "\tmoveq\t#0,%%d1\n"
        "\tmove.b\t%c[mode](%%a2),%%d2\n"
        "\tcmp.b\t#2,%%d2\n"
        "\tjbne\t1f\n"
        "\tmove.b\t%c[sel](%%a2),%%d1\n"             /* ...or the walker's feet */
        "\tjbra\t2f\n"
        "1:\tcmp.b\t#7,%%d2\n"
        "\tjbne\t3f\n"
        "\tmove.b\t%c[tgt](%%a2),%%d1\n"             /* ...or the attacker's; the target forced */
        "\tmoveq\t#1,%%d2\n"
        "\tlsl.w\t%%d1,%%d2\n"
        "\tor.w\t%%d2,%%d4\n"
        "\tmove.b\t%c[atk](%%a2),%%d1\n"
        "2:\tmoveq\t#1,%%d2\n"
        "\tlsl.w\t%%d1,%%d2\n"
        "\tor.w\t%%d2,%%d4\n"
        "\tmove.w\t%%d1,%%d2\n"                      /* its Feet: k * 6 */
        "\tadd.w\t%%d1,%%d2\n"
        "\tadd.w\t%%d1,%%d2\n"
        "\tadd.w\t%%d2,%%d2\n"
        "\tmove.w\t0(%%a0,%%d2.w),%%d5\n"
        "\tmove.w\t2(%%a0,%%d2.w),%%d6\n"
        "3:\tmove.w\t%%d4,%%d3\n"                    /* an odd frame: the forced units only */
        "\tmoveq\t#0,%%d7\n"
        "\tbtst\t#0,%c[tick](%%a2)\n"
        "\tjbne\t20f\n"
        "\tmove.b\t%c[cur](%%a2),%%d1\n"             /* the cursor's cell, 255 while the HUD */
        "\ttst.b\t%[hb]\n"                           /* works or when the cursor moved */
        "\tjbne\t4f\n"
        "\tcmp.b\t%[pcc],%%d1\n"
        "\tjbeq\t5f\n"
        "4:\tmove.b\t%%d1,%[pcc]\n"
        "\tst\t%%d1\n"
        "5:\tmove.b\t%%d1,17(%%a3)\n"
        "\tclr.l\t(%%a3)\n"                          /* m[0..3], due, nb */
        "\tclr.l\t4(%%a3)\n"
        "\tclr.l\t8(%%a3)\n"
        "\tmove.w\t%c[camx](%%a2),%%d1\n"            /* the fully-on-screen box */
        "\taddq.w\t#8,%%d1\n"
        "\tmove.w\t%%d1,12(%%a3)\n"
        "\tmove.w\t%c[camy](%%a2),%%d1\n"
        "\tadd.w\t#" PR_S(UNIT_FOOT) ",%%d1\n"
        "\tmove.w\t%%d1,14(%%a3)\n"
        "\tmove.b\t%c[tick](%%a2),%%d1\n"            /* the rings' clock: every 2nd frame */
        "\tlsr.b\t#1,%%d1\n"
        "\tmove.b\t%%d1,16(%%a3)\n"
        "\tlea\t%c[cell0](%%a2),%%a4\n"
        "\tmovea.w\t#0x7fff,%%a5\n"                  /* the nearest distance so far */
        "\tmoveq\t#1,%%d1\n"                         /* the unit's bit */
        "\tmoveq\t#0,%%d2\n"                         /* its number */
        "\tmove.l\t%%a1,-(%%sp)\n"
        "6:\ttst.b\t(%%a1)+\n"
        "\tjbeq\t18f\n"
        "\tmove.w\t%%d4,%%d3\n"
        "\tand.w\t%%d1,%%d3\n"
        "\tjbne\t15f\n"                              /* of the turn, of the action */
        "\tmove.b\t17(%%a3),%%d3\n"
        "\tcmp.b\t(%%a4),%%d3\n"
        "\tjbeq\t15f\n"                              /* on the cursor */
        "\tmove.w\t(%%a0),%%d3\n"                    /* d = |x - fx| + |y - fy| */
        "\tsub.w\t%%d5,%%d3\n"
        "\tjbpl\t7f\n"
        "\tneg.w\t%%d3\n"
        "7:\tmove.w\t2(%%a0),%%d7\n"
        "\tsub.w\t%%d6,%%d7\n"
        "\tjbpl\t8f\n"
        "\tneg.w\t%%d7\n"
        "8:\tadd.w\t%%d7,%%d3\n"
        "\tmove.w\t(%%a0),%%d7\n"                    /* cropped: x - lx over 0..144 */
        "\tsub.w\t12(%%a3),%%d7\n"
        "\tcmp.w\t#" PR_S(RT_W) "-16,%%d7\n"
        "\tjbhi\t13f\n"
        "\tmove.w\t2(%%a0),%%d7\n"                   /* or y - ly over 0..74 */
        "\tsub.w\t14(%%a3),%%d7\n"
        "\tcmp.w\t#" PR_S(RT_H) "-" PR_S(UNIT_SH) ",%%d7\n"
        "\tjbhi\t13f\n"
        "\tcmpa.w\t%%d3,%%a5\n"                      /* the nearest so far */
        "\tjble\t9f\n"
        "\tmovea.w\t%%d3,%%a5\n"
        "\tmove.w\t%%d1,10(%%a3)\n"
        "9:\tcmp.w\t#" PR_S(POSE_RING) ",%%d3\n"
        "\tjbhi\t10f\n"
        "\tor.w\t%%d1,2(%%a3)\n"                     /* ring 1: every pass */
        "\tmoveq\t#0,%%d3\n"
        "\tjbra\t14f\n"
        "10:\tor.w\t%%d1,4(%%a3)\n"                  /* ring 2: every 2nd pass */
        "\tmoveq\t#1,%%d3\n"
        "\tjbra\t14f\n"
        "13:\tor.w\t%%d1,6(%%a3)\n"                  /* ring 3: every 8th */
        "\tmoveq\t#7,%%d3\n"
        "14:\tmove.b\t16(%%a3),%%d7\n"
        "\tadd.b\t%%d2,%%d7\n"
        "\tand.b\t%%d3,%%d7\n"
        "\tjbne\t18f\n"
        "\tor.w\t%%d1,8(%%a3)\n"
        "\tjbra\t18f\n"
        "15:\tor.w\t%%d1,(%%a3)\n"                   /* ring 0 */
        "18:\taddq.l\t#6,%%a0\n"
        "\tadda.w\t#116,%%a4\n"
        "\taddq.w\t#1,%%d2\n"
        "\tadd.w\t%%d1,%%d1\n"
        "\tdbra\t%%d0,6b\n"
        "\tmove.l\t(%%sp)+,%%a1\n"
        "\tmove.b\t17(%%a3),%%d1\n"              /* the nearest joins ring 0 */
        "\taddq.b\t#1,%%d1\n"
        "\tjbeq\t19f\n"
        "\tmove.w\t10(%%a3),%%d1\n"
        "\tjbeq\t19f\n"
        "\tor.w\t%%d1,(%%a3)\n"
        "\tnot.w\t%%d1\n"
        "\tand.w\t%%d1,2(%%a3)\n"
        "\tand.w\t%%d1,4(%%a3)\n"
        "19:\tmove.w\t(%%a3),%%d3\n"                 /* looked at: ring 0, then the due */
        "\tmove.w\t%%d3,%%d7\n"
        "\tnot.w\t%%d7\n"
        "\tand.w\t8(%%a3),%%d7\n"
        "20:\tmoveq\t#0,%%d2\n"
        "21:\ttst.w\t%%d3\n"
        "\tjbeq\t23f\n"
        "\tlsr.w\t#1,%%d3\n"
        "\tjbcc\t22f\n"
        "\tmovem.l\t%%d2/%%a1,-(%%sp)\n"             /* actor_show(visible, k) */
        "\tmove.l\t%%a1,%%a0\n"
        "\tmove.b\t%%d2,%%d0\n"
        "\tjbsr\t%c[show]\n"
        "\tmovem.l\t(%%sp)+,%%d2/%%a1\n"
        "22:\taddq.b\t#1,%%d2\n"
        "\tjbra\t21b\n"
        "23:\tmove.w\t%%d7,%%d3\n"
        "\tmoveq\t#0,%%d7\n"
        "\ttst.w\t%%d3\n"
        "\tjbne\t20b\n"
        "\tmovea.l\t%[W],%%a4\n"                     /* ring 0's rows from the frame's room */
        "\tcmp.w\t#2*" PR_S(HUMAN_MISS_K) ",%c[left](%%a4)\n"
        "\tjbge\t24f\n"
        "\tmove.w\t%%d4,%%d1\n"                      /* none: it queues with ring 1 */
        "\tnot.w\t%%d1\n"
        "\tand.w\t(%%a3),%%d1\n"
        "\tor.w\t%%d1,2(%%a3)\n"
        "\tjbra\t25f\n"
        "24:\tor.w\t(%%a3),%%d4\n"
        "25:\tbtst\t#0,%c[tick](%%a2)\n"            /* odd frames: rings 1-3 in turn */
        "\tjbeq\t40f\n"
        "\tmove.w\t2(%%a3),%%d3\n"
        "\tor.w\t4(%%a3),%%d3\n"
        "\tor.w\t6(%%a3),%%d3\n"
        "\tjbeq\t40f\n"
        "\tmoveq\t#0,%%d6\n"
        "\tmove.b\t18(%%a3),%%d6\n"
        "31:\tbtst\t%%d6,%%d3\n"                    /* the next one from rr */
        "\tjbne\t32f\n"
        "\taddq.b\t#1,%%d6\n"
        "\tand.b\t#15,%%d6\n"
        "\tjbra\t31b\n"
        "32:\tlea\t%c[akey](%%a4),%%a5\n"            /* d3: its pose before the look */
        "\tmove.w\t%%d6,%%d7\n"                      /* (a5, d7, d3 kept across the calls) */
        "\tadd.w\t%%d7,%%d7\n"
        "\tmove.w\t0(%%a5,%%d7.w),%%d3\n"
        "\tmove.l\t%%a1,%%a0\n"                      /* actor_show(visible, k) */
        "\tmove.b\t%%d6,%%d0\n"
        "\tjbsr\t%c[show]\n"
        "\tmoveq\t#0,%%d1\n"
        "\tmove.w\t%%d6,%%d2\n"                      /* its Cover: k * 328 */
        "\tmulu.w\t#328,%%d2\n"
        "\tlea\t%c[cov](%%a4),%%a0\n"
        "\tadda.w\t%%d2,%%a0\n"
        "\tcmp.b\t#2,70(%%a0)\n"                    /* 0 none, 1-2 a monster's box */
        "\tjbls\t33f\n"
        "\tmove.w\t66(%%a0),%%d5\n"
        "\tcmp.w\t0(%%a5,%%d7.w),%%d5\n"
        "\tjbeq\t33f\n"
        "\tbset\t%%d6,%%d1\n"                        /* a new pose: its composition */
        "\tcmp.w\t0(%%a5,%%d7.w),%%d3\n"             /* the look changed it: the next unit */
        "\tjbne\t35f\n"
        "\ttst.b\t19(%%a3)\n"                         /* rows stale, pose the same: once more */
        "\tjbne\t35f\n"
        "\taddq.b\t#1,19(%%a3)\n"
        "\tjbra\t29f\n"
        "33:\ttst.w\t%%d1\n"
        "\tjbne\t35f\n"
        "\tmove.w\t%%d6,%%d2\n"                      /* none: a unit held still (unit_still) */
        "\tmulu.w\t#116,%%d2\n"                     /* is passed at once: its Unit, k * 116 */
        "\tlea\t0(%%a2,%%d2.l),%%a0\n"
        "\tbtst\t#0,%c[sts]-1(%%a0)\n"             /* Defend (Unit.status) */
        "\tjbne\t35f\n"
        "\tmove.b\t%c[sts]+3(%%a0),%%d2\n"            /* Stop */
        "\tor.b\t%c[sts]+8(%%a0),%%d2\n"
        "\tbtst\t#1,%%d2\n"
        "\tjbne\t35f\n"
        "\tmove.b\t%c[sts]+1(%%a0),%%d2\n"            /* Petrify */
        "\tor.b\t%c[sts]+6(%%a0),%%d2\n"
        "\tjbmi\t35f\n"
        "\tmove.b\t%%d6,%%d0\n"                      /* a fixed pose (KO, kneeling): unit_pose */
        "\tjbsr\t%c[pose]\n"
        "\tmoveq\t#0,%%d1\n"
        "\ttst.b\t%%d0\n"
        "\tjbne\t35f\n"
        "\taddq.b\t#1,19(%%a3)\n"                     /* else the same unit again, 4 at most */
        "\tcmp.b\t#3,19(%%a3)\n"
        "\tjbls\t40f\n"
        "35:\taddq.b\t#1,%%d6\n"
        "\tand.b\t#15,%%d6\n"
        "34:\tmove.b\t%%d6,18(%%a3)\n"
        "\tclr.b\t19(%%a3)\n"
        "\ttst.w\t%%d1\n"
        "\tjbne\t29f\n"
        "40:\tlea\t2(%%a3),%%a5\n"                   /* the composition: rings 1-3, nearest */
        "\tmoveq\t#2,%%d5\n"                         /* ring first, whose rows are not its pose */
        "26:\tlea\t%c[cov](%%a4),%%a0\n"
        "\tlea\t%c[akey](%%a4),%%a1\n"
        "\tmoveq\t#1,%%d1\n"
        "\tmove.w\t(%%a5)+,%%d3\n"
        "\tjbra\t28f\n"
        "27:\tlsr.w\t#1,%%d3\n"
        "\tjbcc\t30f\n"
        "\tcmp.b\t#2,70(%%a0)\n"
        "\tjbls\t30f\n"
        "\tmove.w\t66(%%a0),%%d6\n"
        "\tcmp.w\t(%%a1),%%d6\n"
        "\tjbne\t29f\n"
        "30:\tlea\t328(%%a0),%%a0\n"
        "\taddq.l\t#2,%%a1\n"
        "\tadd.w\t%%d1,%%d1\n"
        "28:\ttst.w\t%%d3\n"
        "\tjbne\t27b\n"
        "\tdbra\t%%d5,26b\n"
        "\tmoveq\t#0,%%d1\n"
        "29:\tor.w\t%%d1,%%d4\n"
        "\tmove.w\t%%d4,%[go]\n"
        "\tclr.b\t%c[bud](%%a4)\n"
        : "+a"(a0), "+a"(a1), "+d"(d0), [pcc] "+m"(pose_cc), [go] "=m"(pose_go)
        : "a"(a2), "a"(a3), [W] "m"(W), [hb] "m"(hud_busy), [show] "i"(actor_show), [pose] "i"(unit_pose),
          [act] "i"(offsetof(State,act)), [sel] "i"(offsetof(State,sel)),
          [atk] "i"(offsetof(State,atk)), [tgt] "i"(offsetof(State,tgt)),
          [mode] "i"(offsetof(State,mode)), [tick] "i"(offsetof(State,tick)),
          [camx] "i"(offsetof(State,camx)), [camy] "i"(offsetof(State,camy)),
          [cur] "i"(offsetof(State,cursor_cell)),
          [cell0] "i"(offsetof(State,unit)+offsetof(Unit,cell)),
          [left] "i"(offsetof(Work,left)), [bud] "i"(offsetof(Work,actor_budget)),
          [cov] "i"(offsetof(Work,cover)), [akey] "i"(offsetof(Work,actor_key)),
          [sts] "i"(offsetof(State,unit)+offsetof(Unit,statuses))
        : "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a4", "a5", "memory", "cc");
}
#else
static void pose_rings(const u8 *visible,const Feet *f,s16 fx,s16 fy,
                                                 u16 forced,u8 cc,PoseRings *rp)
{
    rp->m[0]=rp->m[1]=rp->m[2]=rp->m[3]=rp->due=rp->nb=0;
    rp->lx=(s16)(st.camx+8);rp->ly=(s16)(st.camy+UNIT_FOOT);
    rp->tick=(u8)(st.tick>>1);rp->cc=cc;   // run every 2nd frame: its own clock
    {
        static const u8 period[4]={0,0,1,7};
        u8 k,r; u16 bit=1,best=0xFFFF;
        for(k=0;k<NUNIT;k++,bit<<=1){
            s16 dx=f[k].x-fx,dy=f[k].y-fy;
            u16 d;
            if(!visible[k])continue;
            if((forced&bit)||UNIT_CELL(&st.unit[k])==rp->cc){rp->m[0]|=bit;continue;}
            if(dx<0)dx=-dx;
            if(dy<0)dy=-dy;
            d=(u16)(dx+dy);
            if((u16)(f[k].x-rp->lx)>RT_W-16||(u16)(f[k].y-rp->ly)>RT_H-UNIT_SH)r=3;
            else{if(d<best){best=d;rp->nb=bit;}r=d<=POSE_RING?1:2;}
            rp->m[r]|=bit;
            if(!((u8)(rp->tick+k)&period[r]))rp->due|=bit;
        }
    }
}
// After the lookups: the unit of rings 1-3 whose new pose gets the frame's composition, the
// nearest ring's first one whose decoded pose (W->actor_key) is not the one its rows hold.
// One pass that stops with the last unit of those rings; 68000 asm, the same rule in C.
static u16 pose_pick(const PoseRings *rp)
{
    u8 r,k;
    for(r=1;r<4;r++){
        const Cover *c=W->cover;
        u16 bit=1;
        for(k=0;k<NUNIT;k++,bit<<=1,c++)
            if((rp->m[r]&bit)&&c->bvalid>2&&RD16(&c->bd,0)!=W->actor_key[k])return bit;
    }
    return 0;
}
static void __attribute__((noinline)) actor_animate(const u8 *visible,const Feet *f)
{
    static PoseRings rp;                // the odd frames reuse the even frame's rings
    u8 k,p,cc;
    u16 b,todo,due=0;
    s16 fx=(s16)(st.camx+RT_W/2),fy=(s16)(st.camy+RT_H/2);
    u16 forced=(u16)(1U<<st.act);
    if(st.mode==M_WALK){fx=f[st.sel].x;fy=f[st.sel].y;forced|=(u16)(1U<<st.sel);}
    else if(st.mode==M_ACT){fx=f[st.atk].x;fy=f[st.atk].y;forced|=(u16)(1U<<st.atk|1U<<st.tgt);}
    todo=forced;                        // odd frames: the forced units only, looked at
    if(!(st.tick&1)){
        // The HUD first: while a plate or a menu is being made, or when the cursor moved
        // (its plate is made whole then), the unit on the cursor and the nearest are not
        // ring 0: their pose would cost the frame a composition and a decode the HUD needs.
        cc=(u8)CURSOR_CELL;
        if(hud_busy||cc!=pose_cc){pose_cc=cc;cc=255;}   // 255: a corner, harmless
        pose_rings(visible,f,fx,fy,forced,cc,&rp);
        if(cc!=255&&(b=rp.nb)){rp.m[0]|=b;rp.m[1]&=(u16)~b;rp.m[2]&=(u16)~b;}
        todo=rp.m[0];due=rp.due&(u16)~todo;
    }
    // Ring 0 first: it has the frame's decode (ACTOR_BUDGET); then the others due this frame.
    for(p=0;p<2;p++,todo=due)
        for(k=0,b=1;todo;k++,b<<=1)if(todo&b){todo&=(u16)~b;actor_show(visible,k);}
    // Ring 0's rows only from the frame's room (W->left, the optional work's): else they wait
    // for the one composition with ring 1 (an AI glide, a pan: the frame is full).
    if(W->left<2*HUMAN_MISS_K)rp.m[1]|=rp.m[0]&(u16)~forced;else forced|=rp.m[0];
    // Odd frames: the next unit of rings 1-3 in turn is looked at and given the composition
    // (ring 0's are in ring 1 or forced by now). The odd frames' decode (ACTOR_BUDGET) went
    // unused, and the even frames' always to the nearest: far and cropped units waited up to
    // 15 s for a new pose (bug 89dc10ddad38cf75). A unit that got none is tried again, four
    // odd frames at most: the budget went to a forced unit, or its idle pose had not changed.
    // A unit held still (unit_still: Stop, Petrify, Defend) or in a fixed pose (unit_pose: KO,
    // kneeling) is not tried again: its pose cannot change, and four tries each for a few
    // defenders kept the others waiting past 2 s (pose-fair-test, 3DS 9482dc53); Orbonne's
    // four bodies did too once the source's STAND / DEFEND frames took their own cache entries.
    // A look that leaves the unit's pose as it was does not end its turn either, even when its
    // cached rows differ (b): a unit cropped by the screen's edge is composed on every frame,
    // so its rows stay stale, and its look could fall on the one idle frame still cached --
    // Gariland's cropped u10 then went round after round on that frame, 77 frames, once the
    // level-up cheer had shifted the battle by 13 frames (2026-12-20). It gets one more look.
    b=0;
    if(st.tick&1){
        u16 m=rp.m[1]|rp.m[2]|rp.m[3];
        if(m){
            const Cover *c;
            u16 was;
            k=rp.rr;
            while(!(m>>k&1))k=(u8)((k+1)&15);
            was=W->actor_key[k];
            actor_show(visible,k);
            c=&W->cover[k];
            if(c->bvalid>2&&RD16(&c->bd,0)!=W->actor_key[k])b=(u16)(1U<<k);
            if(b?W->actor_key[k]!=was||rp.tries++:unit_still(&st.unit[k])||unit_pose(k)||++rp.tries>3){rp.rr=(u8)((k+1)&15);rp.tries=0;}
        }
    }
    pose_go=forced|(b?b:pose_pick(&rp));
    W->actor_budget=0;
}
#endif
#endif

static const u8 *object_frame(u8 i)
{
    static const u8 chest_bob[8] = {
        OBJ_CHEST, OBJ_CHEST, OBJ_CHEST_UP1, OBJ_CHEST_UP1,
        OBJ_CHEST_UP2, OBJ_CHEST_UP2, OBJ_CHEST_UP1, OBJ_CHEST_UP1
    };
    u8 phase = (u8)(((st.tick >> 2) + i) & (CRYSTAL_FRAMES - 1));
    // Keep the conversion's target steady; then float at most two sprite pixels.
    u8 obj = st.unit[i].dc == DC_CHEST
        ? (st.morph_mask & (u16)(1U << i) ? OBJ_CHEST : chest_bob[(st.tick >> 3) & 7])
        : phase ? (u8)(phase + 1) : OBJ_CRYSTAL;
#ifdef FFT_ACTOR_BANK
    return actor_frame((u16)(ACTOR_OBJECTS + obj), NUNIT);
#else
    return ugfx + (u32)UNIT_GFX_N * 2 * UNIT_FRAMES * UNIT_FB + (u16)obj * UNIT_FB;
#endif
}

static u16 morph_bits(u8 r)
{
    #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define dissolve CONTOUR_REF_dissolve
#else
static const u16 dissolve[5][4] = {
        { 0, 0, 0, 0 }, { 0xAAAA, 0, 0xAAAA, 0 },
        { 0xAAAA, 0x5555, 0xAAAA, 0x5555 },
        { 0xFFFF, 0x5555, 0xFFFF, 0x5555 }, { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF }
    };
#endif
    u8 t=st.morph_t,phase=t<8?0:t<24?(u8)((t-8)>>2):4;
    return dissolve[phase][r&3];
}
static const u8 *morph_frame(const u8 *old, const u8 *obj)
{
    u8 r, plane, t = st.morph_t;
    u8 *out = (u8 *)W->morph_g;
    for (plane = 0; plane < 4; plane++, old += 2 * UNIT_SH, obj += 2 * UNIT_SH, out += 2 * UNIT_SH)
        for (r = 0; r < UNIT_SH; r++) {
            u16 a = RD16(old, r), b = RD16(obj, r);
            WR16(out, r, a ^ ((a ^ b) & morph_bits(r)));
        }
    out = (u8 *)W->morph_g;
    if (t >= 4 && t < 24)
        for (r = 0; r < UNIT_FOOT - 1; r++) {
            u16 in = RD16(out, 3 * UNIT_SH + r);
            WR16(out, r, RD16(out, r) & ~in);
            WR16(out, UNIT_SH + r, RD16(out, UNIT_SH + r) & ~in);
        }
    return out;
}

// a unit's frame (units.h) seen from orientation rot: its facing turned into the view, front
// frames looking down-left (+v), back ones up-left (-u), mirrored for +u and -v as in FFT (the
// mirrored frames are stored after the others)
static const u8 *unit_frame(u8 rot, u8 i)
{
#ifdef FFT_ACTOR_BANK
    // actor_animate already resolved this pose during the current render.
    // Revalidate ownership: another actor may have evicted its decoded entry.
    if(render_poses&((u16)1U<<i)){
        u8 e=W->actor_ent[i];
        if(ac_key[e]==W->actor_key[i]){ac_age[e]=W->ac_now;return (const u8 *)acache[e];}
    }
#endif
    const Unit *un = &st.unit[i];
    u8 t = (u8)(st.tick + 11 * i), k, dir = unit_direction(rot, i), armed;
#ifdef FFT_CREATURE_BODY
    {
        const u8 *cg = unit_creature(un);
        if (cg)
            return cg + (u16)((dir & 1 ? CREATURE_BACK : 0)
                              + ((t >> 3) & (CREATURE_IDLE - 1))) * UNIT_FB;
    }
#endif
    if (DC_OBJ(un->dc)) {
        if (st.morph_mask & (u16)(1U << i)) {
            if (un->gfx == 255) return object_frame(i);   // a monster: no human Dead frame
#ifdef FFT_ACTOR_BANK
            const u8 *ko = actor_frame((u16)(un->gfx * 44 + P_KO + (dir & 1) + (dir & 2 ? 22 : 0)), i);
#else
            const u8 *ko = ugfx + (u32)(u16)(un->gfx * (2 * UNIT_FRAMES)
                + P_KO + (dir & 1) + (dir & 2 ? UNIT_FRAMES : 0)) * UNIT_FB;
#endif
            return morph_first() == i ? morph_frame(ko, object_frame(i)) : ko;
        }
        return object_frame(i);
    }
    armed = st.mode == M_ACT && i == st.atk ? armed_pose(i) : 0;
    k = 0;
#ifdef FFT_CHEER
    // The level-up cheer (SEQ 0x1c): idle_seq[0] (11 / 16), P_WIND, the blow frame P_BLOW
    // (lifted by draw_unit_cheer), P_WIND, frames every body already has.
    if ((k = cheer_t(i)) != 255) {
        armed = 0;
        if (k < 6) k = t = 0;
        else if (k < CHEER_UP || k >= CHEER_DOWN) k = P_WIND;
        else { k = P_BLOW; cheer_air = i + 1; }  // draw_unit_covered lifts it (and clears this)
    } else
#endif
    // Held still after the fixed poses (KO, kneeling): the idle frame, standing straight,
    // under Stop and Petrify (STILL_HOLD), FFT's DEFEND frame while Defending (unit_still; SHP
    // 25 / 26): a body's block holds per facing its four armed frames, then DEFEND (units.STILL).
    if (!armed && !(k = unit_pose(i))) {
        if (dodge_slide(i) != 255) armed = STILL_DEFEND; else {
#ifdef FFT_CHAPTER
        armed = unit_still(un);
        if (armed == STILL_HOLD) { armed = 0; t = 0; }
#else
        armed = un->status & ST_DEFEND ? STILL_DEFEND : 0;
#endif
        }
    }
#ifdef FFT_CHAPTER
    if (!armed && k >= P_GEST) armed = k - P_GEST;          // (armed: k is cheer_t's 255)
#endif
#ifdef FFT_ACTOR_BANK
    if (armed) return actor_frame((u16)(ACTOR_ARMED + un->gfx * UNIT_BODY_N + (dir >> 1) * (UNIT_BODY_N / 2) + (dir & 1) * (UNIT_BODY_N / 4) + armed - 1), i);
#else
    if (armed) return wgfx + (u32)(u16)(un->gfx * UNIT_BODY_N + (dir >> 1) * (UNIT_BODY_N / 2) + (dir & 1) * (UNIT_BODY_N / 4) + armed - 1) * UNIT_FB;
#endif
    if (k) k += dir & 1;                              // a pose: front, back
    else {
        // the walk's legs at the source's pace though its tiles go faster (WALK_FRAMES): a
        // quarter faster, its poses took the decodes the units standing wait for (67 frames)
        k = st.mode == M_WALK && i == st.sel ? walk_seq[t & 15] : idle_seq[t & 31];
        if (dir & 1) k += 5;
    }
    if (dir & 2) k += UNIT_FRAMES;
#ifdef FFT_ACTOR_BANK
    return actor_frame((u16)(un->gfx * (2 * UNIT_FRAMES) + k), i);
#else
    return ugfx + (u32)(u16)(un->gfx * (2 * UNIT_FRAMES) + k) * UNIT_FB;
#endif
}

#define DC_Y 18                         // a death counter's top above the feet

#ifdef FFT_CHAPTER
#ifdef FFT_MODULES
#define MONSTER_KO_ACTIVE_ONLY                  // the renderer is MOD_BODY's (op 252)
#endif
#include "monster_ko.inc"
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_BODY) && defined(FFT_CHAPTER)
#include "monster_ko.inc"
#endif
#if !MOD_CORE && MOD_PART(MOD_SURF) && defined(FFT_SURFACE)
#include "surface.inc"           // MOD_SURF's image: the surface effects (surface_door.inc)
#endif
#if (MOD_CORE || MOD_PART(MOD_BODY)) && defined(FFT_CHAPTER)
#include "monster_body.inc"
#endif
#if (MOD_CORE || MOD_PART(MOD_BODY)) && defined(FFT_CHEER)
#include "cheer.inc"             // the cheer in the air: MOD_BODY's op 251 (the resident's on the PC)
#endif
#if MOD_CORE
#ifdef FFT_CHAPTER
// The resident reaches the renderer through the companion image; a zone image that draws
// units keeps its own copy, as it did before.
#ifdef FFT_MODULES
#define MONSTER_BODY_DRAW(sx,sy,rot,i,c) companion_body(253,(sx),(sy),(rot),(i),(c))
#define MONSTER_KO_DRAW(sx,sy,rot,i,c) companion_body(252,(sx),(sy),(rot),(i),(c))
#else
#define MONSTER_BODY_DRAW(sx,sy,rot,i,c) draw_monster_body((sx),(sy),(rot),(i),(c))
#define MONSTER_KO_DRAW(sx,sy,rot,i,c) draw_monster_ko((sx),(sy),(rot),(i),(c)?(c)->depth:255)
#endif
#endif

// A covered body's interior is white, preserving its white/black contour: letting a busy
// roof texture show through made the hollow silhouette look like ordinary sprite detail.
// Covered shadows stay transparent. c RT_NULL draws the ordinary unoccluded sprite.
// On the TI the rows it leaves alone are drawn straight from the data file,
// the others copied first.
// Depth-1 shader: a short, constant-height pass. The ordinary dry shader
// stays unchanged; standing units reuse their cached terrain classification.
#ifdef FFT_STATUS_PICTO
// The pictogram above unit i this second, or NULL. A unit carrying several
// statuses shows them one at a time, about a second each, because there is no
// room to stack them sideways: the unit is sixteen pixels wide and the enemy
// diamond already takes five of them. st.tick is the ~30 Hz animation clock, so
// >> 5 holds each picture for about a second and >> 3 twinkles the charge star.
#define PICTO_PAIR_SHIFT 3              // half the diamond and glyph pair
#define PICTO_RAISE 1                   // clear of the diamond's own outline
#ifndef charge_cycle                    // archived on the native chapter, see above
static const u8 charge_cycle[16] = { 0,1,2,3,4,0,1,2,3,4,0,1,2,3,4,0 };
#endif
// The active unit's charge star shares its pointer's slot (draw_active), so it leaves this
// list, which then holds only what stands beside the pointer.
static const u16 *unit_picto(u8 i)
{
    // core_status_current's bytes, walked: indexing st.unit[i] in the loop cost a
    // 70-cycle multiply by sizeof(Unit) on each of the five bytes, for every unit drawn.
    const u8 *cs = st.unit[i].statuses.inflicted;
    u8 list[8], n = 0, b, j, g, k, v;

    if (st.scenery & SCENERY_NO_PICTO) return RT_NULL;   // turned off in CATALOG
    if (!st.unit[i].hp) return RT_NULL;             // a KO unit shows its counter instead
    for (b = 0; b < 5 && n < 8; b++, cs++) {
        v = (u8)(cs[0] | cs[sizeof ((CoreStatus *)0)->inflicted]);   // inflicted | innate
        while (v) {                                 // a clear byte costs one test, the usual case
            for (j = 0; !(v & (u8)(0x80 >> j)); j++) ;
            v &= (u8)~(0x80 >> j);
            g = picto_of_sid[(b << 3) + j];
            if (g != 0xFF && n < 8 && (g != PICTO_COUNT || i != st.act)) list[n++] = g;
        }
    }
    if (!n) return RT_NULL;
    k = (u8)((st.tick >> 5) & 7);                   // no division: n is at most eight
    while (k >= n) k -= n;
    g = list[k];
    if (g == PICTO_COUNT) g = (u8)(PICTO_COUNT + charge_cycle[(st.tick >> 3) & 15]);
    return picto_blob + (u16)g * PICTO_STRIDE;
    return picto_blob + (u16)g * PICTO_STRIDE;
}
#endif

// The frames that draw the active unit's pointer above its head (draw_active).
#define ACTIVE_UP() (st.mode != M_WALK && st.mode != M_ACT && !st.banner && !st.morph_mask)

// The team diamond, the status pictogram and a KO unit's death counter, drawn
// above the head. Shared by the water and ordinary unit paths, which carried the
// same block twice.
static void draw_unit_markers(s16 sx, s16 sy, u8 i)
{
    RtSprite s;
    s16 bx = sx - 8;
#ifdef FFT_STATUS_PICTO
    const u16 *pic = unit_picto(i);
#endif

    s.w = 16;
    if (st.unit[i].team == TEAM_ENEMY) {        // the team at a glance: a diamond above enemies,
        if (st.unit[i].hp) {                    // never covered (it shows a hidden one too); a
            s.h = FOE_H;                        // small one above a KO enemy
            s.light = foe_gfx[0]; s.dark = foe_gfx[1]; s.mask = foe_gfx[2];
        } else { s.h = FOE_KO_H; s.light = foe_ko_gfx[0]; s.dark = foe_ko_gfx[1]; s.mask = foe_ko_gfx[2]; }
#ifdef FFT_STATUS_PICTO
        // With a pictogram beside it the diamond steps left by half the pair, so
        // the two stay centred on the unit and their outlines share a column.
        draw_sprite(pic ? (s16)(bx - PICTO_PAIR_SHIFT) : bx, sy - UNIT_FOOT - s.h + 1, &s);
#else
        draw_sprite(bx, sy - UNIT_FOOT - s.h + 1, &s);
#endif
    }
#ifdef FFT_STATUS_PICTO
    if (pic) {
        s.h = PICTO_H; s.light = pic; s.dark = pic + PICTO_H; s.mask = pic + 2 * PICTO_H;
        // right of the diamond, or a little further right of the active unit's pointer: one
        // line (the user's rule, 3DS KCK_04)
        draw_sprite(st.unit[i].team == TEAM_ENEMY ? (s16)(bx + PICTO_PAIR_SHIFT)
                    : i == st.act ? (s16)(bx + 2 * PICTO_PAIR_SHIFT) : bx,
                    sy - UNIT_FOOT - s.h + 1 - PICTO_RAISE, &s);
    }
#endif
    if (!st.unit[i].hp && st.unit[i].team != TEAM_GUEST
#ifdef FFT_COMBAT_FX
        // The counter WAITS. It came up on the frame the unit died, which is the
        // frame the damage number comes up, and the two numbers sat on top of each
        // other over the same head. NUM_T is 28, so DC_WAIT ticks lets the damage be
        // read and the body fall before the count starts.
        && !(st.mode == M_ACT && i == st.tgt && st.act_t >= ACT_HIT && st.act_t < ACT_HIT + DC_WAIT)
#endif
       ) {   // a KO unit's death counter above it
        s.w = 8; s.h = 7; s.light = s.dark = W->dcg[st.unit[i].dc][0]; s.mask = W->dcg[st.unit[i].dc][1];
        draw_sprite(sx - 3, sy - DC_Y, &s);
    }
}

// The full compositor of a frame's first n rows, shared by the wading and the uncached
// units: cover c's rows r0..r1 hide the body (its pixels opaque white below the feet, not
// terrain); a flash lays the inner body light (1), white (2) or black (3) above the feet; `plain`
// keeps the inner body as the mask, no outline while someone else is the victim.
static void __attribute__((noinline)) unit_rows(const u8 *g, const Cover *c, u8 flash, u8 plain,
    u8 n, u8 r0, u8 r1, u16 *ml, u16 *md, u16 *mk)
{
    u8 r;
    for (r = 0; r < n; r++) {
        u16 g3 = RD16(g, 3 * UNIT_SH + r);
        u16 k = c && r >= r0 && r <= r1 ? c->cm[r] & g3 : 0;
        u16 in = flash && r < UNIT_FOOT - 1 ? g3 : 0;
        mk[r] = (plain ? (u16)~g3 : RD16(g, 2 * UNIT_SH + r)) | (r >= UNIT_FOOT ? k : 0);
        ml[r] = ((RD16(g, r) & ~in) | (flash & 1 ? in : 0)) & ~k;
        md[r] = ((RD16(g, UNIT_SH + r) & ~in) | (flash == 3 ? in : 0)) & ~k;
    }
}

static void __attribute__((noinline)) draw_unit_water(s16 sx, s16 sy, u8 rot, u8 i, const Cover *c)
{
    RtSprite s;
    u16 mk[WATER_ROWS], ml[WATER_ROWS], md[WATER_ROWS], l, d = 0, m;
    const u8 *g = unit_frame(rot, i);
    u8 plain = FX_PLAIN_UNIT(i);
    unit_rows(g, c, unit_flash(i), plain, WATER_ROWS, 0, 255, ml, md, mk);   // every row covered
    sy -= UNIT_FOOT;
    s.w = 16; s.h = WATER_ROWS; s.light = ml; s.dark = md; s.mask = mk;
    draw_sprite(sx - 8, sy, &s);
    // The light edge follows the same contour cover rule as the body.
    l = plain ? RD16(g, 3 * UNIT_SH + WATER_ROWS - 1)
              : (u16)~RD16(g, 2 * UNIT_SH + WATER_ROWS - 1);
    if (c) l &= (u16)~(c->cm[WATER_ROWS - 1] & RD16(g, 3 * UNIT_SH + WATER_ROWS - 1));
    m = (u16)~l;
    s.h = 1; s.light = &l; s.dark = &d; s.mask = &m;
    draw_sprite(sx - 8, sy + WATER_ROWS - 1, &s);
    sy += UNIT_FOOT;
    if (DC_OBJ(st.unit[i].dc)) return;
    draw_unit_markers(sx, sy, i);
}

#if defined(FFT_CHAPTER) && defined(FFT_ACTOR_BANK)
#include "unit_blit.inc"
#endif
#ifndef __m68k__
// The PC's instrument, not the engine's (check_units_drawn.c): which units reached the
// drawing this frame, which were on screen, and whether the frame was entitled to leave
// them out (a kept picture served whole, or an effect's cut-away). QA.md B16.
u32 dbg_unit_drawn, dbg_unit_vis;
u8 dbg_frame_excused;
u16 dbg_unit_key[32];                   // the pose each unit was last drawn with (check_pose_fair.c)
#endif
static void draw_unit_covered(s16 sx, s16 sy, u8 rot, u8 i, const Cover *c)
{
#ifndef __m68k__
    dbg_unit_drawn |= 1UL << i;
#endif
#ifdef FFT_CHAPTER
    if(unit_airborne(&st.unit[i]))return;
#endif
    RtSprite s;
    u16 mk[COVER_H], ml[COVER_H], md[COVER_H];
    u8 r, flash = unit_flash(i);
    const u8 *g;
    // While an action plays, only its victim keeps the white outline every unit
    // normally wears: the others are drawn through the frame's INNER mask, which
    // is the body without that outline and which the record already carries (the
    // hit flash paints it). One `~` on a mask the row loop already builds, and the
    // cached blit carries it in its own validity byte, so the only cost is one
    // recomposition when the outline goes and one when it comes back.
    u8 plain = FX_PLAIN_UNIT(i);
    s.w = 16;
#ifdef FFT_CHAPTER
    if(unit_monster(&st.unit[i])) {
        // A human's composed rows (UNIT_BLIT_VALID: 3, 5) are no scenery of this body's box; the
        // body's own (1, 2) stay, or every new picture reads the scenery again (from
        // 2026-11-28 to 12-27 they were dropped here on every draw: ~70k a frame, Sweegy).
        if(c&&c->bvalid>2)((Cover *)c)->bvalid=0;
        if(ko_gfx&&MONSTER_KO_DRAW(sx,sy,rot,i,c)){sy-=UNIT_FOOT;goto markers;}
        if((r=MONSTER_BODY_DRAW(sx,sy,rot,i,c))!=0){  // markers above a body taller than a human
            if(r>=UNIT_FOOT)sy-=r-UNIT_FOOT+1;
            sy-=UNIT_FOOT;goto markers;}
        // No bank draws this monster: its markers only, never a human frame.
        if(!DC_OBJ(st.unit[i].dc)){sy-=UNIT_FOOT;goto markers;}
    }
#endif
    if ((c ? c->wet : unit_in_water(i)) && !DC_OBJ(st.unit[i].dc)) {
        draw_unit_water(sx, sy, rot, i, c);
#if !defined(__m68k__) && defined(FFT_ACTOR_BANK)
        dbg_unit_key[i] = W->actor_key[i];
#endif
        return;
    }
#ifdef FFT_CHEER
    // The level-up cheer in the air (cheer.inc: MOD_BODY draws it, HUMAN_MISS_K charged)
    // (actor_show resolved every visible unit's pose before the drawing: one byte to test)
    if (cheer_air == i + 1) { cheer_air = 0; if (CHEER_DRAW(sx, sy, i, c)) { sy -= UNIT_FOOT; goto markers; } }
#endif
#if defined(FFT_CHAPTER) && defined(FFT_ACTOR_BANK)
    // The pose is resolved only where it is read: on a blit-cache hit nothing
    // looks at `g`, and resolving one costs almost as much as the blit itself.
    g = RT_NULL;
    if(!flash&&!DC_OBJ(st.unit[i].dc)) {
        u16 pkey=W->actor_key[i];u8 blit;   // not `key`: fft.c #defines it as W->key
#ifndef FFT_POSE_WAIT_OFF
        // A NEW POSE WAITS ITS TURN. Composing its rows costs ~10k (HUMAN_MISS_K); a unit
        // actor_animate did not let through (pose_go: its ring) standing where
        // its composed rows still fit keeps showing its previous pose and takes the new one
        // on a later frame. The units of the turn and of the action never wait (POSE_NOW),
        // and a unit that moved always recomposes. Without this, the 32-entry pose cache cost
        // frames: fewer poses waited on a decode, so several units changed pose on the
        // same frame and each one recomposed (real-check 733 dropped against 557).
        if(c&&!(pose_go&(u16)(1U<<i))&&!UNIT_BLIT_FRESH((const Cover *)c,sx-8,pkey,plain)
           &&UNIT_BLIT_FRESH((const Cover *)c,sx-8,RD16(&((const Cover *)c)->bd,0),plain))
            pkey=RD16(&((const Cover *)c)->bd,0);
#endif
        if(!UNIT_BLIT_FRESH((const Cover *)c,sx-8,pkey,plain))g=unit_frame(rot,i);
        blit=unit_blit_covered(sx-8,sy-UNIT_FOOT,g,(Cover *)c,pkey,plain);
        if(blit!=1)W->left-=HUMAN_MISS_K;
#ifndef __m68k__
        dbg_unit_key[i]=pkey;
#endif
        if(blit){sy-=UNIT_FOOT;goto markers;}
    }
    if(!g)g=unit_frame(rot,i);          // the slow compositor below does read it
#ifndef __m68k__
    dbg_unit_key[i]=W->actor_key[i];
#endif
#else
    g = unit_frame(rot, i);
#endif
    sy -= UNIT_FOOT;
    s.h = UNIT_SH;
    // Nothing to mask (no cover: the turn frames' units; no flash, no plain outline): the
    // record's own planes are what the row loop below would rebuild (~120k a turn frame).
    // The TI only: the PC's sprites are native words, the records big-endian bytes.
#ifdef __m68k__
    if (!c && !flash && !plain) {
        s.light = g; s.dark = (const u16 *)g + UNIT_SH; s.mask = (const u16 *)g + 2 * UNIT_SH;
    } else
#endif
    {
    // The cached path handles ordinary human rows. Rare oversized/object poses
    // and flashes share one full compositor and one ExtGraph call.
    {u8 r0 = 0, r1 = 255;                      // a flash: every covered row
    if (c && !flash) { r0 = c->r0; r1 = c->r1; }
    unit_rows(g, c, flash, plain, UNIT_SH, r0, r1, ml, md, mk);}
    s.light = ml; s.dark = md; s.mask = mk;
    }
    draw_sprite(sx - 8, sy, &s);

markers:
    sy += UNIT_FOOT;
    if (DC_OBJ(st.unit[i].dc)) return;
    draw_unit_markers(sx, sy, i);
}

#ifndef FFT_COMPACT_UI
static u8 weapon_pose(u8 i, u8 phase)
{
    u8 dir = unit_direction(st.rot, i);
    return (u8)((
#ifdef FFT_CHAPTER
        GFX_CHEMIST(st.unit[i].gfx)
#else
        st.unit[i].gfx >= UG_CHEMIST_M
#endif
        ? 24 : 0)
        + (items[
#ifdef FFT_CHAPTER
        current_weapon(i)
#else
        st.unit[i].eq[EQ_WEAPON]
#endif
        ].knife ? 0 : 12)
        + (dir >> 1) * 6 + (dir & 1) * 3 + phase - 2);
}

// Three fixed swing-phase slots; duplicate logical poses in a slot share the same key.
static const u8 *weapon_frame(u8 pose, u8 slot)
{
    u8 id = wgfx[WEAPON_INDEX + pose], cache_key = id + 1;
    if (W->blade_k[slot] != cache_key) {
        ZB(19);
        lzsa1_asm(wgfx + WEAPON_OFF + RD16(wgfx + WEAPON_ZOFF, id), (u8 *)W->blade[slot]);   // LZSA1 (tools/weapons.py)
        ZE(19);
        W->blade_k[slot] = cache_key;
    }
    return (const u8 *)W->blade[slot];
}

// The original blade behind the armed body, at the same sorted depth, through scenery.
// Its 32-column cover is cached independently of the body's 16-column cover.
static void draw_weapon(s16 sx, s16 sy, u8 i, u8 depth)
{
    u8 phase = blade_pose(i), k, r, rows;
    const u8 *g;
    u32 l[WEAPON_SH], d[WEAPON_SH], m[WEAPON_SH];
    RtSprite sp;
    s16 bx, by, b0, sh;
    if (phase < 2) return;
    rows = unit_in_water(i) ? WEAPON_FOOT - HU : WEAPON_SH;
    k = weapon_pose(i, phase);
    g = weapon_frame(k, phase - 2);
    bx = sx + weapon_x[k]; by = sy - WEAPON_FOOT;
    b0 = bx >> 3; sh = bx & 7;
    if (W->wx != bx || W->wy != by || W->wrot != st.rot || W->wdepth != depth) {
        for (r = 0; r < WEAPON_SH; r++) {
            u8 tail = 0;
            u32 cm = cover_bytes(by + r, b0, depth, 5, &tail);
            W->wcover[r] = (cm << sh) | ((u32)tail >> (8 - sh));
        }
        W->wx = bx; W->wy = by; W->wrot = st.rot; W->wdepth = depth;
    }
    for (r = 0; r < rows; r++) {
        u32 c = W->wcover[r];
        l[r] = RD32(g, 2 * r) & ~c; d[r] = RD32(g, 2 * (WEAPON_SH + r)) & ~c;
        m[r] = RD32(g, 2 * (2 * WEAPON_SH + r)) | c;
    }
    sp.w = 32; sp.h = rows; sp.light = l; sp.dark = d; sp.mask = m;
    draw_sprite(bx - st.camx, by - st.camy, &sp);
}
#endif

#ifdef FFT_MODULES
static void setup_glyphs(void){mod_call(MOD_RESOURCES,18,0);}
#else
#include "setup_glyphs.inc"
#endif

// Shared world and original sprite frames; no second tactical engine.
#ifdef FFT_EXPLORATION
#include "perspective.inc"
#endif

#endif
#if MOD_PART(MOD_TURN)
// ---------------------------------------------------------------- the rotation animation
#if !defined(FFT_EXPLORATION) || defined(FFT_FIXED)
// 32 angles per turn: S = round(6 sqrt2 sin a * 256), view r is at 45 + 90 r degrees (index
// 4 + 8 r), where the projection equals the cardinal one exactly (6 * 256)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define sin32 CONTOUR_REF_sin32
#else
static const s16 sin32[32] = { 0, 424, 831, 1207, 1536, 1806, 2007, 2130, 2172, 2130, 2007,
    1806, 1536, 1207, 831, 424, 0, -424, -831, -1207, -1536, -1806, -2007, -2130, -2172, -2130,
    -2007, -1806, -1536, -1207, -831, -424 };
#endif

#if !defined(FFT_TURN_LOWPOLY_NATIVE) || defined(FFT_TURN_TEXTURE)
static void __attribute__((noinline)) turn_expand(void)
{
    const u8 *hl=half[0],*hd=half[1]; u8 *dl=rt_light,*dd=rt_dark; s16 i,j;
    for(i=0;i<TH;i++,dl+=2*RT_PBYTES,dd+=2*RT_PBYTES)
        for(j=0;j<TW/8;j++) {
            u16 l=dbl[*hl++],d=dbl[*hd++];
            WR16(dl,j,l); WR16(dl+RT_PBYTES,j,l);
            WR16(dd,j,d); WR16(dd+RT_PBYTES,j,d);
        }
}
#endif

// Drawn at half resolution (80 x 50, every size halved, a level = 3 px) then doubled onto the
// screen: the rows are what costs (ti-cycles: ~9k per polygon at full size)
// (the battle defines FFT_TURN_LOWPOLY_NATIVE in fft.h: native 160 x 100 there)
#ifdef FFT_TURN_LOWPOLY_NATIVE
#define TURN_W RT_W
#define TURN_H RT_H
#define TURN_PIVOT_SHIFT 0
#define TURN_X_SHIFT 8
#define TURN_Y_SHIFT 9
#define TURN_HEIGHT HU
#define TURN_SORT_BIAS 1024
#define TURN_SORT_SHIFT 3
#else
#define TURN_W TW
#define TURN_H TH
#define TURN_PIVOT_SHIFT 1
#define TURN_X_SHIFT 9
#define TURN_Y_SHIFT 10
#define TURN_HEIGHT (HU / 2)
#define TURN_SORT_BIAS 512
#define TURN_SORT_SHIFT 2
#endif

#ifndef FFT_TURN_NO_EDGES
// Short tile-top segments. Step the byte address/mask; no per-pixel multiply/divide.
// Bounds checks also cover partially off-screen tiles without another clip buffer.
static void turn_edge(s16 x, s16 y, s16 xb, s16 yb, u8 white)
{
    s16 dx, dy, sy, err, off, rowstep;
    u8 mask;
    if (x > xb) { s16 t=x; x=xb; xb=t; t=y; y=yb; yb=t; }
    if (xb < 0 || x >= D.x1 || (y < 0 && yb < 0) || (y >= D.y1 && yb >= D.y1)) return;
    dx=xb-x; dy=yb-y; sy=dy<0 ? -1:1; if (dy<0) dy=-dy;
    err=dx-dy; rowstep=sy*D.stride; off=y*D.stride+(x>>3);
    mask=(u8)(0x80U>>(x&7));
    if (x>=0 && xb<D.x1 && y>=0 && y<D.y1 && yb>=0 && yb<D.y1) {
        // Most lips are wholly inside the LCD: keep plane pointers and skip pixel clipping.
        u8 *l=D.l+off, *d=D.d+off;
        s16 count=(dx>dy ? dx:dy)+1;
#ifdef __m68k__
        {   // the same steps in registers: the mask turns with ror (a carry = the next byte)
            register u8 *a0 asm("%a0") = l;
            register s32 d7 asm("%d7") = d - l;
            register s16 a1 asm("%a1") = rowstep;
            register u8 d0 asm("%d0") = white ? (u8)~mask : mask;
            register s16 d1 asm("%d1") = err, d2 asm("%d2") = dx, d3 asm("%d3") = dy;
            register s16 d4 asm("%d4") = (s16)-dy, d5 asm("%d5") = (s16)(count - 1);
#define TE_ASM(op, wrap) asm volatile(                                                     \
                "1:\t" op ".b\t%0,(%1)\n\t" op ".b\t%0,0(%1,%2.l)\n"                         \
                "\tmove.w\t%3,%%d6\n\tadd.w\t%%d6,%%d6\n"                                     \
                "\tcmp.w\t%6,%%d6\n\tble.s\t3f\n\tsub.w\t%5,%3\n"                            \
                "\tror.b\t#1,%0\n\t" wrap ".s\t3f\n\taddq.l\t#1,%1\n"                          \
                "3:\tcmp.w\t%4,%%d6\n\tbge.s\t4f\n\tadd.w\t%4,%3\n\tadda.w\t%8,%1\n"           \
                "4:\tdbra\t%7,1b\n"                                                      \
                : "+d"(d0), "+a"(a0), "+d"(d7), "+d"(d1), "+d"(d2), "+d"(d3), "+d"(d4), "+d"(d5) \
                : "a"(a1) : "d6", "cc", "memory")
            if (white) TE_ASM("and", "bcs"); else TE_ASM("or", "bcc");
#undef TE_ASM
        }
        return;
#endif
        for (;;) {
            s16 twice;
            if (white) { *l&=(u8)~mask; *d&=(u8)~mask; }
            else { *l|=mask; *d|=mask; }
            if (!--count) return;
            twice=err+err;
            if (twice > -dy) {
                err-=dy; mask>>=1; if (!mask) { mask=0x80; l++; d++; }
            }
            if (twice < dx) { err+=dx; l+=rowstep; d+=rowstep; }
        }
    }
    for (;;) {
        s16 twice;
        if ((u16)x < (u16)D.x1 && (u16)y < (u16)D.y1) {
            if (white) { D.l[off]&=(u8)~mask; D.d[off]&=(u8)~mask; }
            else { D.l[off]|=mask; D.d[off]|=mask; }
        }
        if (x==xb && y==yb) break;
        twice=err+err;
        if (twice > -dy) {
            err-=dy; x++; mask>>=1; if (!mask) { mask=0x80; off++; }
        }
        if (twice < dx) { err+=dx; y+=sy; off+=rowstep; }
    }
}
#endif

#ifdef FFT_TURN_UNIT_TRACE
// Where draw_turn() put each unit this frame, so a test can hold the units to the
// same oracle as the grid. Never defined by a shipping build.
s16 turn_unit_x[UNIT_CAPACITY], turn_unit_y[UNIT_CAPACITY];
#endif
static const s8 turn_fdx[4] = { 1, -1, 0, 0 }, turn_fdz[4] = { 0, 0, 1, -1 };
// face f's two top corners, and the neighbour's corners facing them
static const u8 turn_fa[4] = { 1, 3, 2, 0 }, turn_fb[4] = { 2, 0, 3, 1 };
static const u8 turn_mir[4][4] = { { 1, 0, 3, 2 }, { 1, 0, 3, 2 }, { 3, 2, 1, 0 }, { 3, 2, 1, 0 } };
#ifdef FFT_ROT_IN_BG
// The walls a turn draws depend on the heights, not on the angle: each tile's four
// neighbours are found once, on the turn's first frame (they took ~560 tile_at a frame,
// ~600k cycles on Orbonne), never kept across turns (W->bg is the screen's copy between).
static void turn_neighbours(void)
{
    u16 i;
    u8 f;
#ifdef FFT_CHAPTER
    // node_at() inlined for layer 0 (it cost ~350k a turn's first frame on Orbonne)
    const CoreGrid *g = W->grid;
    const u8 *row = g ? g->row : W->grid_row, *look = g ? g->lookup : 0, *pres = g ? g->present : 0;
    u8 w = g ? g->width : MAP_W, h = g ? g->height : MAP_H;
    for (i = 0; i < MAP_N; i++) {
        u8 x = TILE_X[i], z = TILE_Z[i];
        for (f = 0; f < 4; f++) {
            u8 nx = (u8)(x + turn_fdx[f]), nz = (u8)(z + turn_fdz[f]), q = (u8)i;
            if (nx < w && nz < h) {
                u8 at = (u8)(row[nz] + nx);
                if (!look) q = at;
                else if (pres[at >> 3] & (1 << (at & 7))) q = look[at];
                if (q >= MAP_N) q = (u8)i;
            }
            nbr[i][f] = q;
        }
    }
#else
    for (i = 0; i < MAP_N; i++)
        for (f = 0; f < 4; f++) {
            u16 id = node_at((s16)(TILE_X[i] + turn_fdx[f]), (s16)(TILE_Z[i] + turn_fdz[f]), 0);
            nbr[i][f] = id < MAP_N ? (u8)id : (u8)i;
        }
#endif
    for (i = 0; i < MAP_N; i++) {              // a face has a wall when it stands above its neighbour
        const Tile *t = &map_tiles[i];
        u8 m = 0;
        for (f = 0; f < 4; f++) {
            u8 q = nbr[i][f], ha = t->c[turn_fa[f]], hb = t->c[turn_fb[f]], na = 0, nb = 0;
            if (q != i) { na = map_tiles[q].c[turn_mir[f][turn_fa[f]]]; nb = map_tiles[q].c[turn_mir[f][turn_fb[f]]]; }
            if (na < ha || nb < hb) m |= (u8)(1 << f);
        }
        wall[i] = m;
    }
}
#endif
static void draw_turn(void)
{
    s16 a = (s16)(4 + 8 * st.rot + st.turn * (s16)(st.turn_t + 1) * (8 / (TURN_FRAMES + 1))) & 31;
    s16 S = sin32[a], C = sin32[(a + 8) & 31];
    s16 pvx, pvy, cu, cv, i, x, z;
    u16 n = 0;
    // the pivot (cursor tile centre) stays where it is on screen
    view_of(st.rot, st.cx, st.cz, &cu, &cv);
    pvx = scene_x(st.rot, cu, cv) - st.camx;
    pvy = scene_y(cu, cv) + HH - st.camy;
#ifdef FFT_TURN_LOWPOLY_NATIVE
    memset(rt_light,0,RT_H*RT_PBYTES); memset(rt_dark,0,RT_H*RT_PBYTES);
    D.l=rt_light; D.d=rt_dark; D.stride=RT_PBYTES;
#else
    memset(half, 0, sizeof half);
    D.l = half[0]; D.d = half[1]; D.stride = TW / 8;
#endif
    D.ox = D.oy = 0;
    D.x0 = 0; D.x1 = TURN_W; D.y0 = 0; D.y1 = TURN_H;
    for (z = 0; z <= MAP_H; z++)                                   // grid corners at height 0
        for (x = 0; x <= MAP_W; x++) {
            s16 x2 = 2 * (x - st.cx) - 1, z2 = 2 * (z - st.cz) - 1;
            gx[x][z] = (pvx >> TURN_PIVOT_SHIFT)
#ifdef FFT_SOURCE_CAMERA
                -
#else
                +
#endif
                (s16)((muls16(x2, C) - muls16(z2, S)) >> TURN_X_SHIFT);
            gy[x][z] = (pvy >> TURN_PIVOT_SHIFT) + (s16)((muls16(x2, S) + muls16(z2, C)) >> TURN_Y_SHIFT);
        }
    for (i = 0; i < MAP_N; i++) {
        s16 k; x=TILE_X[i];z=TILE_Z[i];
        k=(gy[x][z]+gy[x+1][z+1]+TURN_SORT_BIAS)>>TURN_SORT_SHIFT;
        key[i]=k<0?0:k>255?255:k;
    }
    tile_order();n=MAP_N;
#ifdef FFT_ROT_IN_BG
    if (!st.turn_t) turn_neighbours();
#endif
#if defined(FFT_ROT_IN_BG) && !defined(FFT_TURN_NO_EDGES)
    u8 fmask = (u8)((S > 0) | (S < 0) << 1 | (C > 0) << 2 | (C < 0) << 3);  // faces seen
    u8 lk[4] = { C >= 0, C <= 0, S <= 0, S >= 0 };   // lit: the normal's screen x < 0
#endif
    for (i = 0; i < n; i++) {
        u8 o = order[i], f;
#ifndef FFT_TURN_NO_EDGES
        u8 ledges=0;
#endif
        const Tile *t = &map_tiles[o];
        s16 tx=TILE_X[o],tz=TILE_Z[o],cx[4],cy[4],px[4],py[4];
#ifdef FFT_ROT_IN_BG
        {
            const s16 *g = &gx[tx][tz], *h = &gy[tx][tz];
            cx[0] = g[0]; cx[1] = g[MAP_HMAX + 1]; cx[2] = g[MAP_HMAX + 2]; cx[3] = g[1];
            cy[0] = h[0]; cy[1] = h[MAP_HMAX + 1]; cy[2] = h[MAP_HMAX + 2]; cy[3] = h[1];
        }
#else
        cx[0] = gx[tx][tz]; cx[1] = gx[tx + 1][tz]; cx[2] = gx[tx + 1][tz + 1]; cx[3] = gx[tx][tz + 1];
        cy[0] = gy[tx][tz]; cy[1] = gy[tx + 1][tz]; cy[2] = gy[tx + 1][tz + 1]; cy[3] = gy[tx][tz + 1];
#endif
        {                                       // off screen: box of the column down to h 0
            s16 xa = cx[0], xb = cx[0], ya = cy[0], yb = cy[0];
            u8 c;
            for (c = 1; c < 4; c++) {
                if (cx[c] < xa) xa = cx[c];
                if (cx[c] > xb) xb = cx[c];
                if (cy[c] < ya) ya = cy[c];
                if (cy[c] > yb) yb = cy[c];
            }
            if (xb < 0 || xa >= TURN_W || yb < 0) continue;
        }
        cy[0] -= t->c[0] * TURN_HEIGHT; cy[1] -= t->c[1] * TURN_HEIGHT;
        cy[2] -= t->c[2] * TURN_HEIGHT; cy[3] -= t->c[3] * TURN_HEIGHT;
        {                   // below the screen: its highest corner, not MAXH (Orbonne's reach 31)
            s16 top = cy[0];
            if (cy[1] < top) top = cy[1];
            if (cy[2] < top) top = cy[2];
            if (cy[3] < top) top = cy[3];
            if (top >= TURN_H) continue;
        }
        // faces towards the viewer: +x (corners 1, 2) if S > 0, -x (3, 0) if S < 0,
        // +z (2, 3) if C > 0, -z (0, 1) if C < 0; lit when facing left
#if defined(FFT_ROT_IN_BG) && !defined(FFT_TURN_NO_EDGES)
        ledges = wall[o];                       // the walls were found once a turn
        {
            u8 dm = ledges & fmask;
            for (f = 0; dm; f++, dm >>= 1) {
                u8 q, a, b, ha, hb, na = 0, nb = 0, k;
                if (!(dm & 1)) continue;
                q = nbr[o][f]; a = turn_fa[f]; b = turn_fb[f];
                ha = t->c[a]; hb = t->c[b];
                if (q != o) { na = map_tiles[q].c[turn_mir[f][a]]; nb = map_tiles[q].c[turn_mir[f][b]]; }
                px[0] = px[3] = cx[a]; py[0] = cy[a];
                px[1] = px[2] = cx[b]; py[1] = cy[b];
                py[2] = cy[b] + (hb > nb ? (hb - nb) * TURN_HEIGHT : 0);
                py[3] = cy[a] + (ha > na ? (ha - na) * TURN_HEIGHT : 0);
                k = t->look[1 + f] + lk[f];                            // the views' grey, one
                if (k >= SHADES) k = SHADES - 1;                       // darker facing right
                fill_poly(px, py, 4, turn_pat[k][0], turn_pat[k][1]);
            }
        }
#else
        for (f = 0; f < 4; f++) {
            static const u8 fa[4] = { 1, 3, 2, 0 }, fb[4] = { 2, 0, 3, 1 };
            static const u8 mir[4][4] = { { 1, 0, 3, 2 }, { 1, 0, 3, 2 }, { 3, 2, 1, 0 }, { 3, 2, 1, 0 } };
            s16 facing = f == 0 ? S : f == 1 ? -S : f == 2 ? C : -C, lit;
            const Tile *nt;
            u8 ha, hb, na = 0, nb = 0, k;
#ifdef FFT_TURN_NO_EDGES
            if (facing <= 0) continue;
#endif
#ifdef FFT_ROT_IN_BG
            { u8 q = nbr[o][f]; nt = q == o ? RT_NULL : &map_tiles[q]; }
#else
            nt = tile_at(tx + turn_fdx[f], tz + turn_fdz[f]);
#endif
            ha = t->c[fa[f]]; hb = t->c[fb[f]];
            if (nt) { na = nt->c[mir[f][fa[f]]]; nb = nt->c[mir[f][fb[f]]]; }
            if (na >= ha && nb >= hb) continue;
#ifndef FFT_TURN_NO_EDGES
            ledges|=(u8)(1<<f);
            if (facing <= 0) continue;
#endif
            px[0] = cx[fa[f]]; py[0] = cy[fa[f]];
            px[1] = cx[fb[f]]; py[1] = cy[fb[f]];
            px[2] = cx[fb[f]]; py[2] = cy[fb[f]] + (hb > nb ? (hb - nb) * TURN_HEIGHT : 0);
            px[3] = cx[fa[f]]; py[3] = cy[fa[f]] + (ha > na ? (ha - na) * TURN_HEIGHT : 0);
            lit = f == 0 ? C : f == 1 ? -C : f == 2 ? -S : S;      // normal's screen x < 0
            k = t->look[1 + f] + (lit >= 0);                       // the views' grey, one
            if (k >= SHADES) k = SHADES - 1;                       // darker facing right
            fill_poly(px, py, 4, turn_pat[k][0], turn_pat[k][1]);
        }
#endif
        fill_poly(cx, cy, 4, turn_pat[t->look[0]][0], turn_pat[t->look[0]][1]);
#ifndef FFT_TURN_NO_EDGES
        // Top lips only; painter order lets nearer terrain cover earlier strokes.
        if (ledges&1) turn_edge(cx[1],cy[1],cx[2],cy[2],t->look[0]>=2);
        if (ledges&2) turn_edge(cx[3],cy[3],cx[0],cy[0],t->look[0]>=2);
        if (ledges&4) turn_edge(cx[2],cy[2],cx[3],cy[3],t->look[0]>=2);
        if (ledges&8) turn_edge(cx[0],cy[0],cx[1],cy[1],t->look[0]>=2);
#endif
    }
#ifndef FFT_TURN_LOWPOLY_NATIVE
    turn_expand();
#endif

    // units on top, at their projected feet (no occlusion while turning).
    // The X term takes the SAME sign as the grid above: the source camera mirrors it,
    // and a unit that disagreed with its own ground turned the other way around the
    // pivot -- the ones near the cursor barely moved, the far ones slid off the map.
    for (i = 0; i < NUNIT; i++) {
        const Unit *un = &st.unit[i];
        s16 x2 = 2 * (un->x - st.cx), z2 = 2 * (un->z - st.cz), sx, sy;
        if (un->x >= MAP_W) continue;
        sx = pvx
#ifdef FFT_SOURCE_CAMERA
            -
#else
            +
#endif
            (s16)((muls16(x2, C) - muls16(z2, S)) >> 8);
        sy = pvy + (s16)((muls16(x2, S) + muls16(z2, C)) >> 9) - map_tiles[UNIT_CELL(un)].stand * (HU / 2);
#ifdef FFT_TURN_UNIT_TRACE                      // test-only: campaign/check_qa_turns.c
        turn_unit_x[i] = sx; turn_unit_y[i] = sy;
#endif
        draw_unit_covered(sx, sy, st.rot, (u8)i, RT_NULL);
    }
}
#ifdef FFT_TURN_TEXTURE
#include "turn_texture.inc"
#endif
#ifdef FFT_FIXED
static void render_turn(void)
{
#ifdef FFT_TURN_TEXTURE
    if(tt_ready) {tt_turn(); return;}
#endif
    draw_turn();
}
#endif
#endif
#if !MOD_CORE
#include "math_menu.inc"
#include "math_aim.inc"
#include "attack_range.inc"
#include "target_pick.inc"
#include "item_help.inc"
#include "menu_help.inc"                // [MODE]'s help in the turn menus (CHOICE_MENU.md rule 10)
u16 mod_entry(u8 op, u8 a) { if(op==8)return help_key();if(op==7){menu_help();return 0;}if(op==4)return aim_ok(a);if(op==5)return pickable(a,M.cast_ref);if(op==6)return twin(a,M.cast_ref);if(op==1)return math_menu();if(op==2){attack_range(st.formula.actor);return 0;}if(op==3){math_aim();return 0;}draw_turn();return 0; }
#endif
#endif
#if MOD_CORE

// ---------------------------------------------------------------- camera
#include "camera_clamp.h"
#ifdef FFT_FX_BAKED
#include "fx_bank.h"
#endif
// The camera target is RESIDENT, modules or not. It runs every frame, and as a
// BEATS call it was 9,521 of the 20,768 module installs of a 9,500-frame AI
// replay -- and, by evicting whoever was in the zone, it paid for most of the
// others too: BEATS/SCREENS, BEATS/RESULTS and BEATS/AREA_UI alone were 66 % of
// all transitions. Measured on that replay: 20,768 installs, 107,456 cycles a
// frame; with this call resident, 3,271 installs. The two cases that were
// already carved out by hand (the baked effect's headroom, the command window)
// are the same code below, so nothing is lost by taking the whole file.
#include "camera_target.inc"

static s16 ease(s16 c, s16 t)
{
    s16 d = (t - c) >> 2;
    if (!d) d = t > c ? 1 : t < c ? -1 : 0;
    return c + d;
}

// ---------------------------------------------------------------- game
static u8 *sbuf;
#ifdef FFT_CHAPTER
static u16 scene_capacity;
static u8 scene_shifts;                   // wide monster body slots past Work (scene_replace)
#ifndef FFT_MODULES
#include "scene_buffer.inc"
#endif
#endif


static void
#ifdef __m68k__
__attribute__((__stkparm__))
#endif
release(void)
{
#ifdef FFT_SURFACE
    surf_free();                                 // before the pose cache: it may hold a part of the layer
#endif
#ifdef FFT_CONFIG
    pidle_free();
#endif
#ifdef FFT_ACTOR_BANK
    if (acache) free(acache);
    acache = RT_NULL;
#endif
#ifdef FFT_CHAPTER
    if(navbuf)free(navbuf);
    navbuf=RT_NULL;nav_capacity=0;
#endif
    if (sbuf) free(sbuf);
    if (vbuf) free(vbuf);
    sbuf = vbuf = RT_NULL;
#ifdef FFT_BANDED_VIEWS
    if (band_buf) free(band_buf);
    band_buf = RT_NULL;
#endif
#ifdef FFT_CHAPTER
    scene_capacity=0;scene_shifts=0;
#endif
    scene_l = scene_d = RT_NULL;
}

#ifdef FFT_CHAPTER
// The battle releases its large buffers before the supervisor resumes. Keep
// State alive through that handoff and free it only on actual program exit.
static void
#ifdef __m68k__
__attribute__((__stkparm__))
#endif
final_release(void)
{
    release();
    if(battle_state){
        if(battle_save.copy)free(battle_save.copy);
        if(battle_save.victory)free(battle_save.victory);
        free(battle_state);
    }
    battle_state=RT_NULL;rt_state=RT_NULL;rt_state_size=0;
#ifdef FFT_MODULES
    if(mod_zone)free(mod_zone);
    mod_zone=RT_NULL;companion_free();
#endif
}
// The battle program's chapters (FFT_BATTLE, campaign/ENGINE.md M4): each one's banks are "ff",
// its letter, then v0..v3 (views), a (actor frame keys), i (interface), d (descriptor); every
// chapter shares ffcw, ffca, ffcb, ffcu and the modules (ffbm)
static u8 chapter_now;                          // the chapter loaded + 1 (0: none)
static u8 story_after;                          // its script plays beats after the victory

void game_init(void)
{
    // THE RESETS BELOW ARE THE STATICS' OWN INITIAL VALUES: every pointer and count 0,
    // sc_bytes 40, ac_live AC_N. They matter where game_init can find the statics of an
    // earlier run: the PC's tests, which call it again, and an unpacked TI program, whose
    // writes stay in its variable. The shipped fftbat is packed (campaign/Makefile,
    // FFT_FRESH_STATICS on its -pack line only): TIGCC's launcher (starters/pstarter.s)
    // decompresses the archive into a new handle at every launch, relocates it, runs it and
    // frees the handle, and rt_ti.c calls game_init once per launch, before anything else
    // reads them. There they already hold these values: 212 resident bytes
    // saved (2026-12-20).
#ifndef FFT_FRESH_STATICS
#ifdef FFT_ACTOR_BANK
    render_poses=0;
#endif
#ifndef __m68k__
    if(battle_state){
        if(battle_save.copy)free(battle_save.copy);
        if(battle_save.victory)free(battle_save.victory);
        free(battle_state);
    }
#endif
    battle_state=RT_NULL;rt_state=RT_NULL;rt_state_size=0;
    chapter_now = 0; encounter_units = 0; W = RT_NULL; igfx = RT_NULL;ko_gfx=RT_NULL;memset(body_gfx,0,sizeof body_gfx);
    sc_bytes=40;sc_plane=0;
#ifdef FFT_SURFACE
    SURF_RESET();                              // (a block of a previous run is gone)
#endif
    flow_bank=flow_ui=RT_NULL;
#ifdef __m68k__
    navbuf=RT_NULL;nav_capacity=0;
    sbuf=vbuf=RT_NULL;acache=RT_NULL;
#ifdef FFT_BANDED_VIEWS
    band_buf=RT_NULL;
#endif // reset before any allocation can fail
    scene_capacity=0;scene_shifts=0;
#endif
#ifdef FFT_MODULES
    mod_zone=RT_NULL;comp_block=RT_NULL;
#endif
#endif // FFT_FRESH_STATICS
#ifndef FFT_MODULES
    battle_state=malloc(BATTLE_STORAGE_BYTES);
    if(!battle_state)return;
    memset(battle_state,0,BATTLE_STORAGE_BYTES);rt_state=battle_state;rt_state_size=sizeof(State);
#endif
#ifdef __m68k__
    atexit(final_release);
#endif
#ifdef FFT_MODULES
    {
        static const CoreBoot boot={&flow_bank,&flow_ui,&wgfx,abank,&cgfx,&common,&charge_ticks,&job_sets,
                                   &abilities,&jobs,&job_names,&items,
                                   &battle_state,&rt_state,&rt_state_size,&vbuf,&sbuf,&navbuf,&nav_capacity,&acache,&ac_key,&ac_age,
                                   &sl_l,&sl_m,&sc_l,&sc_m,
#ifdef FFT_CAMPAIGN_FLOW
                                   1
#else
                                   0
#endif
        };
        if(!mod_ready()||!companion_reserve())return;   // the companion first: no play-time malloc
        mod_call(MOD_RESOURCES,255,0);mod_context(MOD_RESOURCES)->boot=&boot;
        if(!mod_call(MOD_RESOURCES,13,0))return;
        scene_capacity=0;scene_shifts=0; // RESOURCES10 reserves the first descriptor's exact size
        mod_id=0;
    }
#else
#ifdef FFT_CAMPAIGN_FLOW
    flow_bank=rt_file("ffflow",RT_NULL);
    if(!qvalid(flow_bank))flow_bank=RT_NULL;
    if(flow_bank)flow_ui=rt_file("ffmg",RT_NULL);
#endif
    wgfx = rt_file("ffcw", RT_NULL);
    actor_banks(abank);
    cgfx = rt_file("ffcu", RT_NULL);
    {                                          // the jobs and items every chapter shares
        u16 cj_size;const u8 *cj = rt_file("ffcj", &cj_size);
#ifdef FFT_MODULES
        // Bootstrap has a static executable zone but no Work allocation yet.
        // RESOURCES14 validates only its supplied catalogue pointer and byte count.
        if(!mod_ready())return;
        mod_call(MOD_RESOURCES,255,0);
        mod_context(MOD_RESOURCES)->common=cj;
        mod_context(MOD_RESOURCES)->desc_size=cj_size;
        if(!mod_call(MOD_RESOURCES,14,0))return;
        mod_id=0; // next load must bind the newly allocated Work/map pointers
#else
        if (!cj_valid(cj,cj_size)) return;
#endif
        common = cj; abilities = (const Ability *)cj_section(cj, CJ_BATTLE);
        charge_ticks = (const u8 *)abilities + CJ_EXECUTABLES * 12U;
        jobs = (const Job *)(cj + RD16(cj, 2)); job_names = (const char *)cj + RD16(cj, 3);
        job_sets = cj + RD16(cj, 4); items = (const Item *)(cj + RD16(cj, 5));
    }
    if (!wgfx || !abank[0] || !abank[1] || !cgfx) return;
#endif
#ifndef FFT_MODULES
    if (!sbuf) {                               // two blocks: AMS allocates at most ~64 KB; the
        vbuf = malloc(VIEW_BYTES);              // the core's depth envelope
        sbuf = RT_NULL; scene_capacity=0;scene_shifts=0;       // descriptor owns the first scene allocation
        acache = vbuf ? malloc(AC_N * (UNIT_FB + 4)) : RT_NULL;
        if (!acache) {                         // not enough memory: a message, ESC quits
            if (vbuf) free(vbuf);
            vbuf = RT_NULL;
            return;
        }
        ac_key = (u16 *)acache[AC_N]; ac_age = ac_key + AC_N;
#ifdef __m68k__
        // final_release owns these buffers and the longer-lived State.
#else
        (void)release;
#endif
    }
#endif
}

// chapter c's banks, sizes and tables (1: ready); its work memory starts afresh
#ifdef FFT_MODULES
// THE COLD LOAD IS MOD_SCENARIO'S (scenario_load.inc, 2026-12-14): copied into the view buffer
// and run there -- it calls RESOURCES, PARTY and NATURE in the zone -- with the resident names
// it writes behind one table. The view and the scene are composed again afterwards.
static u16 scen_n;                             // game_scenario's n, for op 6
static const ScenRefs scen_refs={&W,&sbuf,&scene_capacity,&scene_shifts,&vbuf,&acache,
    &cgfx,&igfx,&ugfx,&cdesc,&contour_gfx,&ko_gfx,body_gfx,
#ifdef FFT_ACTOR_BANK
    abank,
#else
    RT_NULL,
#endif
    &chapter_now,&encounter_units,&mod_id,&story_after,&map_w,&map_h,
    &map_n,&sc_bytes,&sc_plane,&sc_h,&sc_top,&unit_defs,&map_tiles,&scene_l,&scene_d,
    mod_call,(void *(*)(u8))mod_context,resource_file,&navbuf,&nav_capacity,
    turn_start,turn_end,unit_frame,cam_target,actor_reset,save_view_find,rand_seed,rt_ticks,&scen_n};
// op 1: chapter_load(a); 2: the party, monsters and objective of door a (0xFF: no); 3: the objective;
// 4: opening_start(a); 5: opening_battle(a); 6: game_scenario(scen_n)
static u8 scen_call(u8 op,u8 a)
{
    const u8 *m=mod_images[MOD_SCENARIO];u8 r;
    if(!vbuf)return op==1?0:0xFF;
    mod_install(MOD_SCENARIO,vbuf);
    ((ModCtx *)(vbuf+RD16(m,4)))->scen_refs=&scen_refs;
    r=(u8)((u16 (*)(u8,u8))(vbuf+RD16(m,2)))(op,a);
    vbuf_rot=scene_rot=0xFF;                   // the image overwrote the view
    return r;
}
#define chapter_load(c) scen_call(1,(c))
#define objective_bind() scen_call(3,0)       // opening.inc
#else
#include "chapter_validate.h"
#include "chapter_files.inc"
static u8 chapter_load(u8 c)
{
    u16 i;
    const u8 *surface;
    SceneBuffer request;request.slot=&sbuf;request.capacity=&scene_capacity;request.shifts=&scene_shifts;
    W = RT_NULL; igfx = RT_NULL; chapter_now = 0; encounter_units = 0; contour_gfx = RT_NULL;ko_gfx=RT_NULL;memset(body_gfx,0,sizeof body_gfx);
    scene_l=scene_d=RT_NULL;
    if (!vbuf || !acache || !cgfx) return 0;
    {char letter=chapter_route(c);i=letter?chapter_files(letter):0;
     if(i&&!scene_replace(&request,2U*SC_PLANE,monster_shift_slots()))i=0;}
    if(!i){igfx=RT_NULL;return 0;}
    {u16 size;ko_gfx=resource_file("ffko",&size);
     if(ko_gfx&&!monster_ko_valid(ko_gfx,size)){ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}
     {char name[5];u8 b;                  // ffmb, ffmc, ffmd, then the gestures' ffme
      name[0]=name[1]='f';name[2]='m';name[4]=0;
      for(b=0;b<MB_FILES;b++){
          name[3]=(char)('b'+b);
          body_gfx[b]=resource_file(name,&size);
          if(body_gfx[b]){
              if(b<MB_BANKS?monster_body_valid(body_gfx[b],size):monster_gesture_valid(body_gfx[b],size))continue;
              memset(body_gfx,0,sizeof body_gfx);ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}}}}
#ifdef FFT_ACTOR_BANK
    if(ko_gfx){u16 k;u32 total=0;
        for(k=0;k<ACTOR_BANKS&&abank[k];k++)total+=RD16(abank[k],0);
        if(total>=32768U-256){ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}}
#endif
    surface=cdesc+i;
    story_after = 0;
    if(STAGED)story_after=1;
    if (CD(MAP_SCRIPT))
        for (i = 0; i < cdesc[CD(MAP_SCRIPT) + 1]; i++) story_after |= cdesc[CD(MAP_SCRIPT) + 4 + 8 * i] & 1;
#ifdef __m68k__
    sl_l = (const PlaneWord *)UI_SHARED(SLOPES);
#else
    for (i = 0; i < 4 * SLOPE_ROWS; i++) slope_pc[i] = RD32(UI_SHARED(SLOPES), 2 * i);
    sl_l = slope_pc;
#endif
    sl_m = sl_l + SLOPE_ROWS; sc_l = sl_m + SLOPE_ROWS; sc_m = sc_l + SLOPE_ROWS;
    W = (Work *)(sbuf + scene_capacity);
    memset(W, 0, sizeof(Work) + (u16)scene_shifts * sizeof(BodyShift));
    W->bshift = (BodyShift *)(W + 1); W->bshift_n = scene_shifts;
    if(!nav_reserve(MAP_N,2)){W=RT_NULL;igfx=RT_NULL;encounter_units=0;return 0;}
    W->surface=surface+SURFACE_HEADER;
    W->surface_flags=surface[3]=='2'?SURFACE_TERRAIN:0;
    chapter_grid();
    movement_profile();
    edges(3);                                  // Gariland's units all have Jump 3
    scene_l = sbuf; scene_d = sbuf + SC_PLANE;
    scene_rot = vbuf_rot = 0xFF;
    chapter_now = (u8)(c + 1);
    return 1;
}
#endif
#else
void game_init(void)
{
    u16 i;
#ifdef FFT_REACH_CONTOUR
    u16 view_size=0;
    contour_gfx=RT_NULL;
#endif
    rt_state = &st;
    rt_state_size = sizeof(st);
#ifdef __m68k__
    sbuf = vbuf = RT_NULL;
#ifdef FFT_CONFIG
    pidle=RT_NULL;
#endif
#endif
#if defined(__m68k__) && defined(FFT_CONFIG) && !defined(RT_CYCLES)
    // Compact movable AMS variables before our large malloc blocks lock their layout.
    // Take all archive/data pointers only afterwards. The cycle runner has no AMS heap.
    HeapCompress();
#endif
    for (i = 0; i < 4; i++) {                  // read in place (archived on the TI): fetched
        char name[6] = "fftv0";                // again each run, the archive may have moved
        name[4] = (char)('0' + i);
        views[i] = rt_file(name,
#ifdef FFT_REACH_CONTOUR
            i==0 ? &view_size :
#endif
            RT_NULL);
    }
#ifdef FFT_REACH_CONTOUR
#ifdef FFT_CONTOUR_OFFSET
    contour_gfx=views[0] ? views[0]+FFT_CONTOUR_OFFSET:RT_NULL; // historical isolated control
#else
    // ttbin2oth's OTH/dat variable includes a six-byte trailer on TI; the
    // PC file is raw. Validate the footer and its offset before any mask read.
#ifdef __m68k__
    if(view_size>=6)view_size-=6;
#endif
    if(views[0] && !(view_size&1) && view_size>=CONTOUR_BYTES+10){
        const u8 *f=views[0]+view_size-10;
        if(RD32(f,0)==0x46433032UL){
            u16 off=RD16(f,3);
            if(!(off&1) && off+CONTOUR_BYTES==view_size-10 &&
               RD16(f,4)==CONTOUR_BYTES)contour_gfx=views[0]+off;
        }
    }
#endif
    if(!contour_gfx){W=RT_NULL;return;}
#endif
    ugfx = rt_file("fftu", RT_NULL);
    wgfx = rt_file("fftw", RT_NULL);
    igfx = rt_file("ffti", RT_NULL);
    if (!igfx) { W = RT_NULL; return; }       // a message, ESC quits
    map_tiles = (const Tile *)(igfx + UI_TILES);
#ifdef __m68k__
    sl_l = (const PlaneWord *)UI_SHARED(SLOPES);
#else
    for (i = 0; i < 4 * SLOPE_ROWS; i++) slope_pc[i] = RD32(UI_SHARED(SLOPES), 2 * i);
    sl_l = slope_pc;
#endif
    sl_m = sl_l + SLOPE_ROWS; sc_l = sl_m + SLOPE_ROWS; sc_m = sc_l + SLOPE_ROWS;
    if (!sbuf) {                               // two blocks: AMS allocates at most ~64 KB
        vbuf = malloc(VIEW_BYTES);
        sbuf = vbuf ? malloc(2 * SC_PLANE + sizeof(Work)) : RT_NULL;
        if (!sbuf) {                           // not enough memory: a message, ESC quits
            if (vbuf) free(vbuf);
            vbuf = RT_NULL; W = RT_NULL;
            return;
        }
        W = (Work *)(sbuf + 2 * SC_PLANE);
        memset(W, 0, sizeof(Work));
        for (i = 0; i < MAP_N; i++) {
#ifndef FFT_TABLES_ARCHIVED
            W->tx[i] = (u8)(i % MAP_W); W->tz[i] = (u8)(i / MAP_W);
#endif
            W->hs[i] = map_tiles[i].stand; W->hl[i] = lower((u8)i);
            W->hw[i] = (u8)((map_tiles[i].walk != 0) | map_tiles[i].water << 1);
            W->top[i] = (u16)(tile_h(&map_tiles[i]) * 12);
        }
#ifndef FFT_TABLES_ARCHIVED
        for (i = 0; i < MAP_W * 28; i++) TILE_COL[i] = (u8)(i / 28);
        for (i = 0; i < MAP_H * 28; i++) TILE_ROW[i] = (u8)(i / 28 * MAP_W);
#endif
        edges(3);                              // Gariland's units all have Jump 3
        for (i = 0; i < NUNIT; i++) W->cover[i].rot = 0xFF;
        W->wrot = 0xFF;
        setup_glyphs();
        scene_l = sbuf; scene_d = sbuf + SC_PLANE;
#ifdef __m68k__
        atexit(release);
#else
        (void)release;
#endif
    }
#ifdef FFT_EXPLORATION
    perspective_init();
#ifdef FFT_CONFIG
    pidle_init(); // allocation failure preserves the cold renderer
    pidle_active=0;
#endif
#ifdef FFT_TURN_TEXTURE
    tt_init();
#endif
#ifdef FFT_ULTRA_TRANSITION
    ultra_assets();
#endif
#ifdef FFT_CINEMA
    cinema_assets();
#ifdef FFT_TEXTURE_PREVIEW
    preview_assets();
    preview_iso_assets();
#endif
#endif

#endif
#ifndef FFT_COMPACT_UI
    memset(W->blade_k, 0, sizeof W->blade_k); // rt_file may reload the bank on the PC
#endif
    scene_rot = vbuf_rot = 0xFF;
#ifndef FFT_TABLES_ARCHIVED
    for (i = 0; i < 256; i++) {
        u16 d = 0;
        u8 b;
        for (b = 0; b < 8; b++) if (i & (0x80 >> b)) d |= 0xC000 >> (2 * b);
        dbl[i] = d;
    }
#endif
}

#endif

// a target for the weapon or the ability: a living unit (Phoenix Down: a KO one; unit_at never
// gives a crystal or a chest)
#ifdef FFT_MODULES
static u16 pick_query(u8 op,u8 cell,u8 aiming);
// Asked again on every frame of an aim (the HUD's target mark), where the AI's pace calls
// MOD_SCREENS: two module installs a frame, ~75k (ti3ds-pc, 2026-12-14). The answer holds
// while the same ability points at the same unit on consecutive frames.
static u8 aim_ok(u8 t)
{
    if (!W) return (u8)pick_query(4,t,0);
    if (W->ak_t != t + 1 || W->ak_ab != st.abil || (u16)(rt_frame - W->ak_f) > 1) {
        W->ak_t = (u8)(t + 1); W->ak_ab = st.abil; W->ak_r = (u8)pick_query(4,t,0);
    }
    W->ak_f = rt_frame;
    return W->ak_r;
}
#else
static u8 aim_ok(u8 t);
#endif

#ifdef FFT_MODULES
static u8 aim(AbId ab)
{
    ModCtx *ctx;mod_call(MOD_MOVEMENT,255,0);ctx=mod_context(MOD_MOVEMENT);
    ctx->cast_ability=ab;{u8 result=(u8)mod_call(MOD_MOVEMENT,10,0);if(result){st.formula.actor=st.act;mod_call(MOD_TURN,result,0);}}
    return 0;
}
#else
#ifdef FFT_CHAPTER
#include "math_aim.inc"
#endif
#include "aim_menu.inc"
#endif

#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)   // (modules: MOD_SCENARIO's scen_party)
#include "objective_load.inc"
#include "guest_load.inc"
static u8 objective_bind(void)
{
    u8 ok=guest_load((u8)(chapter_now-1));
    if(ok&2)guests_restore();
    if(ok)ok=objective_load((u8)(chapter_now-1));
    if(!ok){W=RT_NULL;igfx=RT_NULL;return 0;}
    return 1;
}
static u8 scenario_prepare(u8 n);
#endif
#ifndef SURF_SEED
#define SURF_SEED() ((void)0)               // (no MOD_SURF door: rt_seed draws)
#endif
#if defined(FFT_CHAPTER) && defined(FFT_MODULES)
// A BATTLE'S LAUNCH IS MOD_SCENARIO'S (op 6, scenario_load.inc scen_launch, 2026-12-15): once a
// battle, run from the view buffer like the cold load it starts; ~380 bytes the resident, and
// so the heap, no longer carry (the surface effects' parts need them: RESIDENT_BUDGET.md).
void game_scenario(u16 n)
{
    SURF_SEED();                                  // the surface effects' own (surface_door.inc)
    scen_n=n;(void)scen_call(6,0);
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
    if(chapter_now&&CD(START))frame_stall=1;     // (as the opening's launch did)
#endif
}
#else
void game_scenario(u16 n)
{
    u8 bag_i;
#ifdef FFT_CHAPTER
    if(W){memset(&W->mime,0,sizeof W->mime);W->move_post=W->move_owner=W->trap_message=0;}
    u8 manual;
    u8 c = (u8)(n < 100 ? FFT_DEFAULT_CHAPTER : n / 100 - 1);   // the chapter, then its door
    n %= 100;
    if (chapter_now != c + 1 && !chapter_load(c)) return;
    if (CD(START)) {                            // a story start: beats before the battle
        opening_start(n);
#ifdef FFT_CONTOUR_DEFAULT
        st.reach_contour=1; // isolated benchmark control, ordinary battles default to full tiles
#endif
        return;
    }
#endif
#if !defined(FFT_EXPLORATION) && !defined(FFT_CHAPTER)
    u8 i;
#endif
#ifdef FFT_EXPLORATION
    if (!n) n = 61;                            // exploration launcher: Ramza immediately
#endif
#ifndef FFT_MODULES
    memset(&st, 0, sizeof st);
#ifdef FFT_CONFIG
    st.pzoom = 1; st.psolid = 1;      // unchecked options: low-poly, wide, filled
#endif
#ifdef FFT_CONTOUR_DEFAULT
    st.reach_contour=1;
#endif
    st.want = st.prot = st.ai_view = 0xFF;
#endif
    if (!W) return;
#ifdef FFT_ACTOR_BANK
    actor_reset();                                // every actor decoded again, at once
#endif
    rt_seed = n ? n : rt_ticks();                 // a new draw each battle; the tests: fixed
    SURF_SEED();                                  // the surface effects' own (surface_door.inc)
#ifdef FFT_EXPLORATION
    if (n >= 61 && n <= 68) rt_seed = 61;         // identical actors/equipment for all cameras
#endif
    rand_seed(rt_seed);
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES
    save_view_find();manual=scen_call(2,(u8)n);   // the party, monsters and objective
    if(manual==0xFF)return;
#ifdef FFT_CONTOUR_DEFAULT
    st.reach_contour=1;
#endif
#else
    manual=scenario_prepare((u8)n);
#endif
#else
    battle_units();                               // Gariland's eleven units at their start tiles
    for (bag_i = 0; bag_i < NBAG; bag_i++) st.bag[BAG_SLOT(bag_i)] = bag_init[bag_i];
#endif
#ifdef FFT_CHAPTER
#ifndef FFT_MODULES
    if(!objective_bind())return;
#endif
    if(manual){cam_target(&st.camx,&st.camy);map_start(0);return;}
#endif
#ifndef FFT_CHAPTER
    st.ai_all = n == 16;                          // the AI plays both sides to the end
#endif
    turn_start();
    while (n && n != 16 && !st.end && st.act != U_RAMZA) turn_end(0, 0); // terminal doors cannot wait for Ramza
    if(st.end)return;                            // do not overwrite the terminal mode with a test door
#if !defined(FFT_EXPLORATION) && !defined(FFT_CHAPTER)
    if (n >= 1 && n <= 4) {                       // an enemy behind a building, each view
        st.unit[U_HIDE].x = 1; st.unit[U_HIDE].z = 11;    // (fft_test --find)
        st.rot = (u8)(n - 1);
        st.cx = st.unit[U_HIDE].x; st.cz = st.unit[U_HIDE].z;
    } else if (n == 5) {                          // Ramza selected, his range shown
        st.mode = M_TARGET; st.sel = U_RAMZA;
        compute_reach(U_RAMZA);
    } else if (n == 6) {                          // in the middle of a rotation
        st.turn = 1; st.turn_t = TURN_FRAMES / 2;
    } else if (n == 7) {                          // Ramza walking
        st.sel = U_RAMZA;
        if (make_path(U_RAMZA, 4, 8)) { st.mode = M_WALK; st.path_i = 1; st.walk_t = 2; }    } else if (n == 8 || n == 9) {                // an enemy in front of Ramza: aimed at, hit
        st.unit[1].x = 4; st.unit[1].z = 10; st.unit[1].face = 2;
        st.mode = M_AIM; st.cx = 4; st.cz = 10;
        attack_range(U_RAMZA);
        if (n == 9) {                             // (a hit: drawn again after a miss)
            st.acted = 1;
            do attack(U_RAMZA, 1); while (!st.hit);
            while (st.act_t < ACT_HIT + 3) attack_step();
        }
    } else if (n >= 11 && n <= 13) {              // abilities: the female Chemist's items (she
        Unit *c = &st.unit[U_CHEMIST];            // always knows Potion: rate 100, 30 JP), the
        st.unit[U_RAMZA].hp = 20;                 // Potion aimed at Ramza hurt; Ramza's Wish
        st.act = U_CHEMIST; st.cx = c->x; st.cz = c->z;   // landing on the recruit south of him
        st.mode = M_SKILLS; st.skill = 0;
        if (n == 12) { aim(known(U_CHEMIST, 0)); st.cx = 4; st.cz = 11; }
        if (n == 13) {
            st.act = U_RAMZA; st.acted = 1; st.unit[10].hp = 10;
            skill(U_RAMZA, 10, known(U_RAMZA, 0));
            while (st.act_t < ACT_HIT + 3) attack_step();
        }
    } else if (n == 14) {                         // the end at hand: four enemies KO, the last
        for (i = 2; i <= 5; i++) st.unit[i].hp = 0;   // with 1 HP in front of Ramza, its back to
        st.unit[1].x = 4; st.unit[1].z = 10; st.unit[1].face = 3; st.unit[1].hp = 1;   // him
    } else if (n == 15) {                         // the recruits KO, Delita in front of Ramza
        for (i = 7; i < NUNIT; i++) st.unit[i].hp = 0;    // (5 HP: his Wish knocks him out)
        st.unit[0].x = 4; st.unit[0].z = 10; st.unit[U_RAMZA].hp = 5;
    } else if (n >= 17 && n <= 25) {              // armed blows in four views, and bare hands
        u8 a = U_RAMZA, knife = n >= 21;
        st.rot = (u8)((n - 17) & 3);
        st.unit[1].x = 4; st.unit[1].z = 10; st.unit[1].face = 2;
        for (i = 0; i < NITEM; i++) if (items[i].id == (knife ? 1 : 0x13)) break;
        st.unit[a].eq[EQ_WEAPON] = i; unit_stats(&st.unit[a]);
        if (n == 25) {                          // Gariland's enemy Chemist is unarmed
            a = 3; st.unit[a].x = 4; st.unit[a].z = 11;
            st.unit[a].eq[EQ_WEAPON] = 0xFF;
            st.unit[U_RAMZA].x = 200;
        }
        st.act = a; st.ai = AI_OFF; st.cx = 4; st.cz = 10;
        do attack(a, 1); while (!st.hit || st.push);
    }
    if (n >= 26 && n <= 40) {              // milestone 26: each interface state
        st.ai = AI_OFF; st.mode = M_MENU; st.act = st.sel = U_RAMZA;
        cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));
        if (n == 27) st.mode = M_ACTS;
        if (n == 28) { st.act = U_CHEMIST; st.mode = M_SKILLS; }
        if (n == 29 || n == 30) {
            st.unit[1].x = 4; st.unit[1].z = 10; st.unit[1].face = 2;
            if (n == 30) { st.act = U_CHEMIST; st.unit[U_RAMZA].hp = 20; aim(known(U_CHEMIST, 0)); st.cx = 4; st.cz = 11; }
            else { aim(NO_ABIL); st.cx = 4; st.cz = 10; }
        }
        if (n >= 31 && n <= 33) { st.mode = M_STATUS; st.back = M_MENU; st.page = n == 32; if (n == 33) st.sel = 1; }
        if (n == 34) { st.mode = M_BROWSE; st.cx = 1; st.cz = 5; }
        if (n == 35) { st.mode = M_BROWSE; st.cx = st.unit[7].x; st.cz = st.unit[7].z; }
        if (n == 36 && make_path(U_RAMZA, 4, 8)) { st.mode = M_WALK; st.path_i = 0; st.walk_t = 0; }
        if (n == 37) { st.unit[1].x = 4; st.unit[1].z = 10; do attack(U_RAMZA, 1); while (!st.hit); }
        if (n == 38) { st.mode = M_ORDER; st.back = M_MENU;   // its first page, as the key opens it
            st.status_row = 0; W->win_k[1] = 0xFFFF; order_cell(3, 0); }
        if (n == 39) { st.mode = M_QUIT; st.quit = 1; }
        if (n == 40) { st.act = U_CHEMIST; st.mode = M_STATUS; st.sel = U_CHEMIST; st.back = M_MENU; st.page = 1; }
    }
    if (n >= 41 && n <= 52) {              // milestone 27: canal display and traversal
        static const u8 actors[6] = { U_RAMZA, 0, 1, 5, 3, U_CHEMIST };
        static const u8 pos[6][2] = { {5, 10}, {5, 9}, {5, 8}, {5, 11}, {6, 11}, {7, 11} };
        for (i = 0; i < NUNIT; i++) st.unit[i].x = 200;
        st.ai = AI_OFF; st.mode = M_BROWSE; st.act = st.sel = U_RAMZA;
        st.unit[U_RAMZA].x = 5; st.unit[U_RAMZA].z = 10;
        st.cx = 5; st.cz = 10;
        if (n <= 44) {
            st.rot = (u8)(n - 41);
            for (i = 0; i < 6; i++) { st.unit[actors[i]].x = pos[i][0]; st.unit[actors[i]].z = pos[i][1]; }
        } else if (n <= 47) {
            u8 x = 5, z = 11;
            if (n == 45) { st.unit[U_RAMZA].x = 4; st.unit[U_RAMZA].z = 11; }
            if (n == 47) { st.unit[U_RAMZA].z = 11; x = 4; }
            if (make_path(U_RAMZA, x, z)) { st.mode = M_WALK; st.path_i = 0; st.walk_t = 0; }
            cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));
        } else if (n == 48 || n == 49 || n == 52) {
            st.unit[1].x = 5; st.unit[1].z = 9;
            if (n == 49) st.unit[1].hp = 1;
            if (n == 52) {
                for (i = 0; i < NABIL; i++) if (abilities[i].flags & AF_EVADE && abilities[i].range > 1) break;
                do skill(U_RAMZA, 1, i); while (!st.hit);
            } else do attack(U_RAMZA, 1); while (!st.hit || st.push);
        } else if (n == 50) { st.unit[1].x = 5; st.unit[1].z = 9; st.unit[1].hp = 0; st.unit[1].dc = DC_CRYSTAL; }
        else if (n == 51) st.unit[U_RAMZA].hp = 1;
    }
    if (n >= 53 && n <= 58) {                     // equipment and ability inspection
        // The sheet's tab is st.page, and status_col follows it: 53..55 inspect a
        // piece of equipment, so they open on Eqp., not on the ability page.
        st.ai = AI_OFF; st.mode = M_STATUS; st.back = M_MENU; st.status_info = 1;
        st.page = (u8)(n >= 56);
        st.sel = U_RAMZA; st.status_row = n == 53 ? EQ_WEAPON : n == 55 ? 4 : 0;
        if (n >= 56) {
            st.status_col = 1;
            if (n == 56) { for (i = 0; i < SET_N && known(st.sel, i) != NO_ABIL; i++) if (abilities[known(st.sel, i)].kind == AB_WISH) break; st.status_row = i; }
            if (n == 57) st.sel = st.act = U_CHEMIST;
            if (n == 58) { st.unit[st.sel].defend = 1; for (i = 0; i < SET_N && known(st.sel, i) != NO_ABIL; i++) ; st.status_row = i; }
        }
    }
    if (n == 59 || n == 60) end_battle(n == 59 ? END_VICTORY : END_DEFEAT);
#endif
#if defined(FFT_MODULES) && defined(FFT_CHAPTER)
    mod_call(MOD_PARTY,14,(u8)n);
#else
    if (n >= 61 && n <= 68) {                 // direct Ramza; the three shoulder views
        st.ai = AI_OFF; st.mode = M_MENU; st.act = st.sel = U_RAMZA;
        cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));
        st.want = st.prot = 0xFF; st.turn = 0;
#ifdef FFT_EXPLORATION
        if (n >= 62 && n <= 64) perspective_enter((u8)(n - 61));
#ifdef FFT_CINEMA
#ifdef FFT_CAMERA_MOTION
        st.cenabled = 1;
#endif
        if (n >= 65) {
            // Native combat fixtures: original enemies, Ramza already in attack range.
            st.unit[U_RAMZA].x = n == 66 ? 4 : 5;
            st.unit[U_RAMZA].z = n == 66 ? 6 : 5;
            if (n == 66) st.unit[U_RAMZA].learned |= 2; // Throw Stone for the ranged review
            cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));
            st.menu = MN_ACT;
        }
#endif
#endif
    }
#ifndef FFT_CHAPTER
    if (n >= 69 && n <= 72) {                 // loot presentation: crystal, chest, queue, covered
        st.ai = AI_OFF; st.mode = M_MENU; st.act = st.sel = U_RAMZA;
        st.want = st.prot = 0xFF; st.turn = st.banner = 0;
        st.unit[1].x = n == 72 ? 1 : 5; st.unit[1].z = n == 72 ? 11 : 9;
        st.unit[1].hp = 0; st.unit[1].dc = n == 70 ? DC_CHEST : DC_CRYSTAL;
        st.morph_mask = 1U << 1; st.morph_t = 0;
        if (n == 71) {
            st.unit[2].x = 6; st.unit[2].z = 9; st.unit[2].hp = 0; st.unit[2].dc = DC_CHEST;
            st.morph_mask |= 1U << 2;
        }
        cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));
    }
#endif
    W->status_i = 0; W->pan_k[0][0] = W->pan_k[1][0] = 0; W->pan_ok[0] = W->pan_ok[1] = 0; W->fc_key = 0; W->win_k[0] = 0;
#endif
    if (!n) bn_start(BN_START);                  // a battle: its objective first
    cam_target(&st.camx, &st.camy);
    hl_seq++;
}
#endif

#ifdef FFT_MODULES
static u8 view_input(u8 op,s16 du,s16 dv)
{
    ModCtx *c;mod_call(MOD_SCREENS,255,0);c=mod_context(MOD_SCREENS);
    c->cast_actor=(u8)du;c->cast_ref=(u8)dv;return (u8)mod_call(MOD_SCREENS,op,0);
}
static void move_cursor(s16 du,s16 dv){view_input(8,du,dv);}
static u8 face_of(s16 du,s16 dv){return view_input(9,du,dv);}
#else
static void move_cursor(s16 du, s16 dv)
{
    s16 u, v, x, z;
#ifdef FFT_SOURCE_CAMERA
    s16 swap=du;du=dv;dv=swap;
#endif
    view_of(st.rot, st.cx, st.cz, &u, &v);
    u += du; v += dv;
    if ((u16)u >= view_w(st.rot) || (u16)v >= view_h(st.rot)) return;
    world_of(st.rot, u, v, &x, &z);
    {
        u16 cell=node_at(x,z,node_layer(CURSOR_CELL));
        if(cell>=MAP_N)cell=node_at(x,z,0);
        if(cell<MAP_N)cursor_place((u8)cell);
    }
}

// a step (du, dv) in the view as a facing (world +x, -x, +z, -z), and back
static u8 face_of(s16 du, s16 dv)
{
    s16 x0, z0, x, z;
#ifdef FFT_SOURCE_CAMERA
    s16 swap=du;du=dv;dv=swap;
#endif
    world_of(st.rot, 1, 1, &x0, &z0);
    world_of(st.rot, 1 + du, 1 + dv, &x, &z);
    return x > x0 ? 0 : x < x0 ? 1 : z > z0 ? 2 : 3;
}

#endif

static void to_menu(void)
{
    st.mode = M_MENU;
    cursor_place(UNIT_CELL(&st.unit[st.act]));
}

// Manual / this unit / all allies. Never reset Move/Act or advance the CT clock.
// Cancellation lets a committed walk, blow or loot message complete normally.
#ifdef FFT_MODULES
static void auto_control(u8 choice){mod_call(MOD_SCREENS,7,choice);}
#else
static void auto_control(u8 choice)
{
    u8 i;
    if (!choice) {
        st.auto_units=0; st.ai_all=0;
        if (st.unit[st.act].team!=TEAM_PLAYER || !st.ai) return;
#ifdef FFT_CHAPTER
        if(st.unit[st.act].status_flags&STATUS_NO_CONTROL)return;
#endif
    } else if (choice==2) {
        for (i=0;i<NUNIT;i++) if (st.unit[i].team==TEAM_PLAYER) st.auto_units|=(u16)(1U<<i);
    } else st.auto_units|=(u16)(1U<<st.act);
    st.ai=choice ? AI_THINK:AI_OFF; st.ai_t=0;
    W->ai_k=W->frz=W->frz_n=W->hold=0; W->frz_h=0;
    if (choice) st.mode=M_BROWSE;
    else if (st.mode!=M_WALK && st.mode!=M_ACT && st.mode!=M_PICK) to_menu();
    hl_seq++;
}

#endif

// the turn menu: Move and Act once each (a move undone with [shift] before acting), Wait
// (then the facing), Status
#ifdef FFT_MODULES
static void menu_keys(void)
{
    if(input_pressed(K_UP|K_DOWN|K_LEFT|K_RIGHT|K_A|K_ENTER|K_ESC|K_B)&&mod_call(MOD_SCREENS,5,0))reach_open(st.act);
}
static u8 modal_keys(void){return (u8)mod_call(MOD_SCREENS,13,0);}
static void acts_keys(void)
{
    if(!unit_can_act(&st.unit[st.act])){to_menu();return;}
    u8 math=st.unit[st.act].set==21&&(st.mode==M_SKILLS||(st.sub==1&&input_pressed(K_A|K_ENTER)));
    u8 result=(u8)mod_call(math?MOD_TURN:MOD_SCREENS,math?1:6,0);
    if(result==2){
        if(st.unit[st.act].set==21&&st.abil!=NO_ABIL){W->upd_k+=AIM_K;area_control(AREA_BEGIN);}
        else aim(st.abil);
    }else if(result==3)defend(st.act);
    else if(result==4)equipment_control(1);
}
#else
static void menu_keys(void)
{
    Unit *u = &st.unit[st.act];
    st.menu=choice_move(st.menu,MN_N,rt_keys&~rt_prev);
    if (input_pressed(K_A | K_ENTER)) {
        if (st.menu == MN_MOVE && !st.moved
#ifdef FFT_CHAPTER
            && unit_can_move(u)
#endif
        ) {
            st.mode = M_TARGET; st.sel = st.act;
            reach_open(st.act);
        } else if (st.menu == MN_ACT && !st.acted
#ifdef FFT_CHAPTER
            && unit_can_act(u)
#endif
        ) {
            st.mode = M_ACTS; st.sub = 0;
        } else if (st.menu == MN_WAIT) {
            st.mode = M_FACE; st.wface = u->face;
        } else if (st.menu == MN_STATUS) {
            st.mode = M_STATUS; W->status_i = 0; st.page = 0; st.sel = st.act; st.back = M_MENU;
            st.status_col = st.status_row = st.status_info = 0;
        } else if (st.menu == MN_AUTO) {
            st.mode=M_AUTO; st.sub=1;
        }
    } else if (input_pressed(K_ESC | K_B)) {
        if (st.moved && !st.acted && !st.pick_t
#ifdef FFT_CHAPTER
            && !movement_is_teleport(st.act)
#endif
            ) {   // the move undone (not after a pick-up)
#ifdef FFT_CHAPTER
            unit_place(u,st.move_cell);u->face=st.mface;
#else
            u->x = st.mx; u->z = st.mz; u->face = st.mface;
#endif
            st.moved = 0; st.menu = MN_MOVE;
            to_menu();
        } else st.mode = M_BROWSE;                 // looking around
    }
}

// Act's list (Attack, the unit's skill set) and the abilities it knows (an item without any
// left greyed); [shift] goes back a level
#ifdef FFT_CHAPTER
#include "math_menu.inc"
#endif
static void acts_keys(void)
{
    u8 n = 0;
#ifdef FFT_CHAPTER
    if(!unit_can_act(&st.unit[st.act])){to_menu();return;}
    if(st.unit[st.act].set==21&&(st.mode==M_SKILLS||(st.sub==1&&input_pressed(K_A|K_ENTER)))){
        if(math_menu()==2){W->upd_k+=AIM_K;area_control(AREA_BEGIN);}return;
    }
#endif
    if (st.mode == M_ACTS) {
        u8 m = (u8)(2 + st.unit[st.act].defend
#ifdef FFT_CHAPTER
            +cj_support(common,st.unit[st.act].job,st.support[st.act],480)
#endif
        );  // Attack, the skill set, Defend
        st.sub=choice_move(st.sub,m,rt_keys&~rt_prev);
        if (input_pressed(K_A | K_ENTER)) {
            if (!st.sub) aim(NO_ABIL);
            #ifdef FFT_CHAPTER
            else if(st.sub==2+st.unit[st.act].defend){equipment_control(1);}
#endif
            else if (st.sub == 2) { st.acted = 1; defend(st.act); }
            else if (known(st.act, 0) != NO_ABIL) { st.mode = M_SKILLS; st.skill = 0; }
        } else if (input_pressed(K_ESC | K_B)) st.mode = M_MENU;
        return;
    }
    n=(u8)known(st.act,255);
    st.skill=choice_move(st.skill,n,rt_keys&~rt_prev);
    if (input_pressed(K_A | K_ENTER)) {
        AbId ab = known(st.act, st.skill);
        if (can_use(st.act, ab)) aim(ab);
    } else if (input_pressed(K_ESC | K_B)) st.mode = M_ACTS;
}
#include "modal_input.inc"

#endif

#ifdef FFT_MODULES
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
u8 view_hides(u8 rot,u8 i)
{
    mod_call(MOD_AI_SETUP,255,0);mod_context(MOD_AI_SETUP)->cast_actor=i;
    return (u8)mod_call(MOD_AI_SETUP,4,rot);
}
#endif
static void ai_camera(void){mod_call(MOD_AI_SETUP,3,0);}
#ifdef FFT_CHAPTER
static u8 cam_want(u8 a){return (u8)mod_call(MOD_AI_SETUP,6,a);}
#endif
#ifdef MOVE_CAM
#define move_step() (u8)mod_call(MOD_AI_SETUP, 7, 0)
#endif
#else
#include "ai_camera.inc"
#endif

// an AI turn on screen, as a player's without the menus: what comes next in its plan (st.ai_*):
// act (from its tile, or once moved: the view turned if needed, the cursor gliding to the
// target, the preview, an ability's name), move (the cursor gliding to the tile, its range
// shown, then the walk), after acting from its tile think again where to go, then the facing
static void ai_next(void)
{
    Unit *u = &st.unit[st.act];
    u8 me = (u8)(UNIT_CELL(u));
    st.ai_t = 0;
    st.mode = M_BROWSE;
    W->frz = W->frz_n = 0; W->frz_h = 0;
    cursor_place(UNIT_CELL(u));
    if (!st.acted && st.ai_ab != AI_NONE && (st.ai_o == me || st.moved)) {
        if (st.ai_ab == ABIL_DEFEND) { st.acted = 1; defend(st.act); return; }
        st.ai = AI_AIM;
        aim(st.ai_ab);
#ifdef FFT_CHAPTER
#ifdef FFT_MODULES                                      // an area cast's footprint
        mod_call(MOD_TARGETS,13,0);
#else
        ai_area_reach(0);
#endif
#endif
        if (st.ai_view != 0xFF && st.ai_view != st.rot) {   // the view turned first
            if (st.prot == 0xFF) st.prot = st.rot;
            st.want = st.ai_view;
        }
        st.ai_view = 0xFF;
    } else if (!st.moved && st.ai_o != me) {
        st.ai = AI_MOVE;
        st.mode = M_TARGET; st.sel = st.act;
        compute_reach(st.act);
    } else if (st.acted && !st.moved && st.ai_first) {
        st.ai = AI_THINK; st.ai_first = 0;
        st.ai_t = AI_HOLD_SKIP;                 // thinking again after acting: no hold
        W->ai_k = 0;
    } else {
        st.ai = AI_FACE;
        st.mode = M_FACE;
        u->face = ai_facing(st.act); W->upd_k += FACE_K;
    }
}

// AI_MOVE, AI_AIM, once per frame: the cursor glides to the tile (a tile every AI_GLIDE
// frames), then stays: the move range AI_SHOW frames, the preview AI_PREVIEW, an ability's name
// AI_NAME more; done?
#ifdef FFT_MODULES
static u8 ai_shown(void){return (u8)mod_call(MOD_SCREENS,10,0);}
#else
static u8 ai_shown(void)
{
    u8 c=st.ai==AI_MOVE?st.ai_o:st.ai_tgt,x=TILE_X[c],z=TILE_Z[c];
    if (st.cx != x || st.cz != z || CURSOR_CELL!=c) {
        if (++st.ai_t >= AI_GLIDE) {
            st.ai_t = 0;
            s16 nextx=st.cx,nextz=st.cz;u16 cell;
            if (nextx != x) nextx+=nextx<x?1:-1;
            else if(nextz!=z)nextz+=nextz<z?1:-1;
            cell=node_at(nextx,nextz,node_layer(CURSOR_CELL));
            if(cell>=MAP_N)cell=node_at(nextx,nextz,0);
            if(cell<MAP_N)cursor_place((u8)cell);
            if(nextx==x&&nextz==z)cursor_place(c);
        }
        return 0;
    }
    if (!W->hud_ok) return 0;                   // the time shown counts once the HUD is drawn
    return ++st.ai_t >= (st.ai == AI_MOVE ? AI_SHOW : st.ai_ab == NO_ABIL ? AI_PREVIEW : AI_PREVIEW + AI_NAME);
}

#endif

// Resident-only clock: no battle/save/overlay layout growth. ai_t=0 arms a new
// turn; the normal replan path carries AI_HOLD_SKIP. Unsigned subtraction wraps.
static u16 ai_hold_start;
static void ai_step(void)
{
    if (st.ai == AI_THINK) {                    // once the picture stands still (game_render)
        if (!st.ai_t) { ai_hold_start=rt_ticks(); st.ai_t=1; }
        if (W->frz || ++W->frz_n > 40) {        // (40 frames at most for the camera)
            u8 done = 0, n = 0;                 // a few steps a frame: a step is small (Gariland,
            ZB(9);                              // Delita: 41 steps in 1.4 s, the CPU half idle)
            while (n++ < AI_THINK_STEPS && st.ai == AI_THINK && !(done = ai_think())) ;
            ZE(9);
            if (done) st.ai = AI_GO;            // (this frame keeps the picture)
        }
    } else if (st.ai == AI_GO) {                // thinking counts toward the turn's pause
        // [2nd] held skips the rest of the pause. It is counted in real ticks, not in frames,
        // so the extra steps of a held [2nd] cannot shorten it: without this it pinned every AI
        // turn to AI_HOLD_TICKS however fast the rest ran -- a third of a sped-up turn's frames.
        if (st.ai_t != AI_HOLD_SKIP && !(st.dbg & DBG_FAST) && !(rt_keys & (K_A | K_ENTER))
            && (u16)(rt_ticks()-ai_hold_start)<AI_HOLD_TICKS) return;
        ai_camera(); ai_next(); W->hold = 1;    // then the plan shown from the next
    }                                           // frame (this one keeps the picture)
    else if (st.ai == AI_FACE ? ++st.ai_t >= AI_SHOW / 2 : ai_shown()) {
        if (st.ai == AI_MOVE) {
            Unit *u = &st.unit[st.act];
            if (make_path_cell(st.act,st.ai_o)) {
                st.mx = u->x; st.mz = u->z; st.mface = u->face;
#ifdef FFT_CHAPTER
                st.move_cell=UNIT_CELL(u);
#endif
                st.mode = M_WALK; st.path_i = 0; st.walk_t = 0;
            } else { st.moved = 1; ai_next(); }
        } else if (st.ai == AI_AIM) {
            u8 o = unit_at_cell(st.ai_tgt);
#ifdef FFT_CHAPTER
            if(st.ai_ab<512&&(st.unit[st.act].set==21||(abilities[st.ai_ab].flags&(AF_CAST|AF_AREA))==(AF_CAST|AF_AREA))){
                if(!cast_order(st.act,st.unit[st.act].set==21?st.sub&15:st.ai_tgt,st.ai_ab,st.unit[st.act].set==21?MATH_BIND:0)){
                    W->ai_k=0;st.ai=AI_THINK;st.mode=M_BROWSE;
                }
                return;
            }
#endif
            st.acted = 1;
            if (!o) ai_next();
            else if (st.ai_ab == NO_ABIL) attack(st.act, o - 1);
            else skill(st.act, o - 1, st.ai_ab);
        } else turn_end(st.moved, st.acted);
    }
}

// can tile c be picked: a reachable tile to walk to, or (aim) a unit in reach to act on?
#ifndef FFT_MODULES
#include "target_pick.inc"
#else
static u16 pick_query(u8 op,u8 cell,u8 aiming)
{
    mod_call(MOD_TURN,255,0);mod_context(MOD_TURN)->cast_ref=aiming;
    return mod_call(MOD_TURN,op,cell);
}
static u8 pickable(u8 c,u8 aiming){return (u8)pick_query(5,c,aiming);}
static u16 twin(u8 c,u8 aiming){return pick_query(6,c,aiming);}
#endif

#ifdef FFT_MODULES
// The job mastery (MOD_MASTERY, mastery.inc) takes pages 3 and 4, and the Status tab's [ENTER]
// when the unit has one; SCREENS everything else.
static void status_keys(void)
{
    if (st.page < 2 || (st.page == 2 && !input_pressed(K_A | K_ENTER)) || !mod_call(MOD_MASTERY, 2, 0))
        mod_call(MOD_SCREENS, 4, 0);
}
#else
#include "status_input.inc"
#endif

// The views a map ships (some maps keep two or three of the four: the Studio's orientations,
// user 2026-12-10): a view not shipped has no variable, so views[q] is null. The next view
// shipped from the current one in direction d; the current one when it is the only one.
static u8 view_next(s8 d)
{
    u8 i, q;
    for (i = 1; i < 4; i++) if (views[q = (u8)((st.rot + d * i) & 3)]) return q;
    return st.rot;
}
// The turn toward view q: one quarter each way as before; half a turn steps through a shipped
// neighbour (the AI's want, as before) or, with none, turns the two quarters at once
static s8 view_turn(u8 q)
{
    u8 d = (u8)((q - st.rot) & 3);
    if (d == 2) return views[(st.rot + 1) & 3] ? 1 : views[(st.rot + 3) & 3] ? -1 : 2;
    return d == 3 ? -1 : (s8)d;
}

// a frame's update (fast: an extra step of a held [2nd], the keys already read)
static u8 panel_shown(u8 side, u8 who);
// The player's cursor just put on a unit whose plate is not shown: the camera holds one frame,
// the frame that makes the plate whole (render), and glides on from the next. Standing, that
// frame copies the kept scene (~25k) instead of the view (~90k), and the plate fits a 9-tick
// frame instead of a 12-tick one: it shows a frame sooner (fluidity-check's plates,
// 2026-12-15). Never two frames running, nor without a kept copy to gain from.
static u8 cam_held;
static u8 cam_plate_hold(void)
{
    u8 o;
    if (st.ai || cam_held || !bg_usable() || (st.mode != M_BROWSE && st.mode != M_TARGET)) return cam_held = 0;
    o = unit_at_cell(CURSOR_CELL);
    if (!o || o - 1 == st.act || panel_shown(1, o)) return 0;
    return cam_held = 1;
}
static u8 update(u8 fast)
{
    if (W) W->upd_k = 0;
    s16 tx, ty;
    u8 mode0 = st.mode;
    if (!views[st.rot]) st.rot = view_next(1);  // a battle or a script starting on a view not shipped
    if (!W || !ugfx || !wgfx || !igfx || !views[st.rot]) return !input_pressed(K_ESC);
    if (!fast && st.ai && st.mode!=M_END && (st.auto_units || st.ai_all)) {
        // [MODE] (the 3DS's Select) stops the automation, and only that: no Settings (the
        // user, 2026-12-21); [shift]/[ESC] too. Consumed, including during animation. A held
        // [2nd] only speeds the turns up (battle_update), it never stops them.
        if (input_pressed(K_MODE | K_ESC | K_B)) { auto_control(0); return 1; }
    }
    {                                           // the units stay animated while an AI thinks
#ifdef FFT_CHAPTER
        if(!flow_bank||st.mode!=M_END)
#endif
        st.tick++;
    }
    if (st.deny) st.deny--;
    if (st.morph_mask) {
        W->frz = W->hold = 0;
        // Keep the KO visible during the pan, then play the whole effect on screen.
        cam_target(&tx, &ty);
        st.camx = ease(st.camx, tx); st.camy = ease(st.camy, ty);
        if (st.camx == tx && st.camy == ty && ++st.morph_t >= MORPH_FRAMES) {
            st.morph_mask &= (u16)~(1U << morph_first()); st.morph_t = 0;
        }
        return 1;
    }
    if (st.banner) {                               // a banner: the units move, the battle waits
        if (input_pressed(K_A | K_ENTER))          // skipped: the shade leaves, or it ends
            st.banner_t = st.banner_t < W->bn_end - DK_N ? (u8)(W->bn_end - DK_N - 1) : W->bn_end;
        if (++st.banner_t >= W->bn_end) {
            st.banner = 0; W->status_i = 0;
            if (st.mode == M_END) { scene_rot = 0xFF; W->end_n = 0; }   // the scene buffer: the results
        }
        cam_target(&tx, &ty);
        st.camx = ease(st.camx, tx); st.camy = ease(st.camy, ty);
        return 1;
    }
#if !defined(FFT_CHAPTER) || !defined(FFT_REACH_CONTOUR)
    if (!fast && input_pressed(K_MODE)) { st.over ^= 1; hl_seq++; }
#endif
    if (st.turn) {                                 // rotating: nothing else moves the view
        if (++st.turn_t >= TURN_FRAMES) {          // done: the cursor stays where it was
            s16 u, v, px, py;
            view_of(st.rot, st.cx, st.cz, &u, &v);
            px = scene_x(st.rot, u, v) - st.camx; py = scene_y(u, v) - st.camy;
            st.rot = (st.rot + st.turn) & 3;
            st.turn = 0; st.turn_t = 0;
            view_of(st.rot, st.cx, st.cz, &u, &v);
            st.camx = scene_x(st.rot, u, v) - px; st.camy = scene_y(u, v) - py;
            cam_clamp(&st.camx, &st.camy);
        }
    } else {
        u8 q = st.want;                            // the view an AI unit wants (0xFF: none)
        if (!fast && input_pressed(K_F5 | K_F1)) { // the player's view from now on: [F1]
            // (the 3DS's L) +1, [F5] (R) -1, swapped on the user's word (2026-12-17)
            q = view_next(input_pressed(K_F1) ? 1 : -1);
            st.want = st.prot = 0xFF;
            st.cam_hand = 1;
        }
        if (q != 0xFF) {
            if (q == st.rot) st.want = 0xFF;
            else { st.turn = view_turn(q); st.turn_t = 0; }
        }
    }

#ifdef FFT_CHAPTER
    if(st.mode==M_CLOCK){
        if(!fast&&input_pressed(K_ESC)){st.back=M_CLOCK;st.mode=M_QUIT;st.quit=1;}
        else if(!st.turn)turn_start();
        return 1;
    }
    if((st.unit[st.act].status_flags&STATUS_CT_FROZEN)&&st.mode!=M_WALK&&st.mode!=M_ACT&&st.mode!=M_PICK&&st.mode!=M_END&&!(st.mode==M_QUIT&&st.back==M_CLOCK)){
        turn_end(st.moved,st.acted);return 1;
    }
#endif
    if (st.mode == M_WALK) {
        u8 a=st.path_i,b=(u8)(a+1);
        st.unit[st.sel].face=PATH_X(b)>PATH_X(a)?0:PATH_X(b)<PATH_X(a)?1:PATH_Z(b)>PATH_Z(a)?2:3;
        if (++st.walk_t >= step_frames(st.path_i)) {
            st.walk_t = 0;
            st.path_i++;
            unit_place(&st.unit[st.sel],PATH_CELL(st.path_i));
            cursor_place(UNIT_CELL(&st.unit[st.sel]));
            if (st.path_i + 1 >= st.path_n) {      // back to the menu, on Act (Wait once acted),
                u8 i;                              // or a crystal or a chest there picked up
                st.mode = M_MENU; st.moved = 1; st.menu = st.acted ? MN_WAIT : MN_ACT;
#ifdef FFT_CHAPTER
                W->move_post=1;W->move_owner=st.sel;W->trap_message=0;
#endif
                for (i = 0; i < NUNIT; i++)
                    if (UNIT_CELL(&st.unit[i])==CURSOR_CELL && DC_OBJ(st.unit[i].dc)&&st.unit[i].dc!=DC_GONE) pick_up(st.sel, i);
#ifdef FFT_CHAPTER
                if(st.mode!=M_PICK)movement_settle(st.sel);
#endif
                if (st.ai && st.mode == M_MENU) ai_next();
            }
        }
    } else if (st.mode == M_ACT) {
#ifdef FFT_CHAPTER
        // The dynamic camera (cam_want): a player's action, its actor or target hidden, turns
        // first (st.want stays set until the turn ends) and starts once the view stands
        // (act_t leaves 0 at the action's first step and never comes back: after the turn
        // the view asked again stands)
        if (!st.act_t && (st.want != 0xFF || cam_want(NUNIT))) return 1;
#endif
        attack_step();
#ifdef FFT_FX_BANKS
        // The pool is back and the action's tail (numbers, EXP, JP) runs no search:
        // start rebuilding the graph the effect forgot (QA.md B11), a slice a frame,
        // so the next unit's Move does not pay 2.66M in one frame.
        if (st.mode == M_ACT && !fxb_borrowed && (W->ej == 255 || W->edge_phase)) movement_poll(st.act);
#endif
    } else if (st.mode == M_PICK) {                // the message, then the menu (no undo)
        if (++st.pick_t >= PICK_FRAMES) {
            st.mode=M_MENU;
#ifdef FFT_CHAPTER
            if(W->move_post)movement_settle(W->move_owner);
            if(st.mode==M_MENU){
                W->trap_message=0;
                if(!st.unit[st.act].hp||(st.unit[st.act].status_flags&STATUS_CT_FROZEN)){
                    turn_end(st.moved,st.acted);return 1;
                }
            }
#endif
            if(st.ai&&st.mode==M_MENU)ai_next();
        }
    } else if (st.mode == M_END) {                 // the results: the battle again, or quit
#ifdef FFT_CHAPTER                                 // (a chapter: back to the campaign)
        if(flow_bank&&st.end==END_VICTORY&&st.reward_ready) {
            // the spoils' three pages, then a page per Brave/Faith notice: cold, their keys
            // are MOD_CONFIG's (brave_faith_ui.inc result_keys)
            return RESULT_KEYS();
        }
        if(input_pressed(K_A|K_ENTER|K_ESC))return 0;
#else
        if (input_pressed(K_A | K_ENTER)) game_scenario(0);
        else if (input_pressed(K_ESC)) return 0;
#endif
#ifdef FFT_CHAPTER
    } else if(st.mode==M_EQUIP){
        equipment_control(2);
    } else if(st.mode==M_AREA){
        if(!st.turn)area_control(AREA_INPUT);
#endif
    } else if (st.ai) {                            // an AI unit's turn
        if (!st.turn) ai_step();
    } else if (!st.turn) {
        // [F2]/[F4] from the turn menu: look around, as [ESC] would, and the cursor
        // branch below steps to the unit in this same frame (QA.md B12).
        if (st.mode == M_MENU && input_pressed(K_F2 | K_F4)) st.mode = M_BROWSE;
        // [APPS]: the turn order (turn_order.inc); [right] or [left] over an ability list's
        // entry: the same list previewing that entry (3DS KCK_19:
        // battle_menu_run_scrolling_ability_list_thread starts
        // battle_menu_preview_ability_turn_at_list on LEFT/RIGHT; the Act list has no preview)
        u8 view = (u8)(input_pressed(K_RIGHT | K_LEFT) && st.mode == M_SKILLS);
        if (view || (input_pressed(K_APPS) && (st.mode == M_BROWSE || st.mode == M_MENU || st.mode == M_TARGET
            || st.mode == M_AIM || st.mode == M_CAST_RANGE || st.mode == M_ACTS || st.mode == M_SKILLS)))
            order_turn(20, view);
        else if (st.mode == M_ORDER) { u8 a = (u8)order_turn(21, 0); if (a) order_area(a); }
        else if ((u8)(st.mode - M_QUIT) < 2) {     // Quit?, Auto-battle (modal_input.inc)
            if (modal_keys()) return 0;
        } else if (st.mode == M_MENU) {
            // A graph an effect forgot (QA.md B11) is rebuilt here, a slice a frame
            // (~40k), rather than all at once (2.66M) in the frame that opens Move. Not
            // while the menu's window is still being made: its MOD_RESULTS and the slices'
            // MOD_MOVEMENT took the module zone in turn, two installs a frame (~90-170k).
#ifdef FFT_CHAPTER
            if (!st.moved && (W->ej == 255 || W->edge_phase)
                && W->win_k[0] == M_MENU && W->win_k[2] == st.act && W->win_n == W->win_m)
                movement_poll(st.act);
#endif
            menu_keys();
        } else if (st.mode == M_ACTS || st.mode == M_SKILLS) {
            acts_keys();
        } else if (st.mode == M_FACE) {            // the arrows turn the unit, as the cursor
            Unit *u = &st.unit[st.act];
            if (input_pressed(K_UP)) u->face = face_of(0, -1);
            if (input_pressed(K_DOWN)) u->face = face_of(0, 1);
            if (input_pressed(K_LEFT)) u->face = face_of(-1, 0);
            if (input_pressed(K_RIGHT)) u->face = face_of(1, 0);
            if (input_pressed(K_A | K_ENTER)) turn_end(st.moved, st.acted);
            else if (input_pressed(K_ESC | K_B)) { u->face = st.wface; st.mode = M_MENU; }
        } else if (st.mode == M_STATUS) {
            status_keys();
        } else {                                   // the cursor: looking around, or a tile
            u32 arrows = rt_keys & (K_UP | K_DOWN | K_LEFT | K_RIGHT);
            if (input_pressed(K_UP | K_DOWN | K_LEFT | K_RIGHT)) st.rep = 0;
            if (arrows && (st.rep == 0 || (st.rep >= 8 && !((st.rep - 8) % 3)))) {
                if (arrows & K_UP) move_cursor(0, -1);
                if (arrows & K_DOWN) move_cursor(0, 1);
                if (arrows & K_LEFT) move_cursor(-1, 0);
                if (arrows & K_RIGHT) move_cursor(1, 0);
            }
            st.rep = arrows ? (u8)(st.rep < 255 ? st.rep + 1 : st.rep) : 0;
            if (input_pressed(K_F2 | K_F4)) cursor_place(order_cell(19, input_pressed(K_F4) ? 1 : 0));
            if (input_pressed(K_A | K_ENTER)) {
                u8 o, c = (u8)(CURSOR_CELL);
                reach_force();                   // the player is faster than the spread
                if (
                    (st.mode == M_TARGET || st.mode == M_AIM || st.mode==M_CAST_RANGE) && !pickable(c, st.mode != M_TARGET)) {
                    u16 t = twin(c, st.mode != M_TARGET);
                    if (t) { c = t - 1; cursor_place(c); }
                }
                o = unit_at_cell(CURSOR_CELL);
                if (st.mode == M_TARGET) {
                    Unit *u = &st.unit[st.sel];
                    if (st.reach[c] != 0xFF && st.reach[c] > 0 && make_path_cell(st.sel,c)) {
                        st.mx = u->x; st.mz = u->z; st.mface = u->face;
#ifdef FFT_CHAPTER
                        st.move_cell=UNIT_CELL(u);
#endif
                        st.mode = M_WALK; st.path_i = 0; st.walk_t = 0;
                    } else st.deny = DENY_FRAMES;
                #ifdef FFT_CHAPTER
                } else if(st.mode==M_CAST_RANGE){
                    area_control(AREA_BEGIN);
#endif
                } else if (st.mode == M_AIM) {     // a unit in the weapon's or the ability's reach
                    if (st.reach[c] == 1 && o && aim_ok(o - 1)) {
                        st.acted = 1;
                        if (st.abil == NO_ABIL) attack(st.act, o - 1); else skill(st.act, o - 1, st.abil);
                    } else st.deny = DENY_FRAMES;
                } else if (o) {                    // a unit's numbers
                    st.mode = M_STATUS; W->status_i = 0; st.page = 0; st.sel = o - 1; st.back = M_BROWSE;
                    st.status_col = st.status_row = st.status_info = 0;
                } else to_menu();
            } else if (input_pressed(K_ESC | K_B)) {
                if (st.mode == M_BROWSE && input_pressed(K_ESC)) { st.back=M_BROWSE;st.mode = M_QUIT; st.quit = 1; }
                else if (st.mode == M_AIM || st.mode==M_CAST_RANGE) {            // back to the list it came from
                    st.mode = st.abil == NO_ABIL ? M_ACTS : M_SKILLS;
                    cursor_place(UNIT_CELL(&st.unit[st.act]));
                } else to_menu();
            }
        }
    }
    if (!st.turn) {
        cam_target(&tx, &ty);
        if (!cam_plate_hold()) { st.camx = ease(st.camx, tx); st.camy = ease(st.camy, ty); }
    }
    if (RINGS(st.mode) != RINGS(mode0) || AIMING(st.mode) != AIMING(mode0)) hl_seq++;   // the reach rings
    return 1;
}

// [2nd] / [ENTER] held through an AI turn: AI_FAST steps a frame (its glides, holds, walks and
// blows), not while it thinks (its frames are full), nor after a step with heavy work (W->upd_k),
// nor when the last frame had less than FAST_K left (a step costs ~6k)
#if defined(FFT_CONFIG) || defined(FFT_REACH_CONTOUR)
#include "config.inc"
#endif

static u8 battle_update(void);
// leaving after a victory: the campaign save written (save.inc), then on the TI the buffers
// freed, for AMS to write it as the program exits (rt_save)
u8 game_update(void)
{
#ifdef FFT_CHAPTER
    if(!battle_state){rt_catch_up=0;return !input_pressed(K_ESC);}
#endif
    if (battle_update()) {
        rt_catch_up = W && st.mode == M_WALK;    // a walk keeps real time (B17, rt.h)
        return 1;
    }
    rt_catch_up = 0;
#ifdef FFT_CHAPTER
    if (W && (st.end == END_VICTORY || st.open_handoff)) {
        st.open_handoff = 1;                    // the campaign goes on (fftbat returns it)
#ifdef __m68k__
        // the victory loads the save into a block of its own (save_campaign): the depth
        // buffer, which nothing draws with any more, makes the room for it
        if (vbuf) { free(vbuf); vbuf = RT_NULL; }
#endif
        save_campaign();
#ifdef __m68k__
        release(); W = RT_NULL;
#endif
    }
#endif
    return 0;
}

static u8 battle_update(void)
{
    u8 r, k = st.ai == AI_THINK ? AI_FAST : 1;   // (thinking this frame: its last step too)
    FRAME_BEGIN();
#ifdef FFT_ACTOR_BANK
#ifndef ACTOR_BUDGET
#define ACTOR_BUDGET 1                     // new poses decoded per frame (255: all, the raw-bank look)
#endif
    if(W){W->actor_budget=ACTOR_BUDGET;W->actor_misses=W->actor_mirror=0;W->ac_now++;}
#endif
#ifdef FFT_CHAPTER
    if (st.open_stage || st.open_fade || (st.end == END_VICTORY && !st.banner && story_after&&!st.story_done)) return map_update();
#endif
#if defined(FFT_CONFIG) || defined(FFT_REACH_CONTOUR)
    if (config_update()) return 1;
#endif
#ifdef FFT_CINEMA
    if (st.cphase) { cinema_update(); return 1; }
#ifdef FFT_TEXTURE_PREVIEW
    if (!st.perspective && !st.turn && (st.mode == M_MENU || st.mode == M_BROWSE)
        && input_pressed(K_DIGIT(8))) preview_iso_set((preview_iso_style+1)%3);
#endif
#ifdef FFT_CAMERA_MOTION
    if (!st.perspective && st.mode != M_ACT && input_pressed(K_DIGIT(7))) st.cenabled ^= 1;
#endif
#endif
#ifdef FFT_EXPLORATION
#if defined(FFT_FIXED) && defined(FFT_CAMERA_MOTION)
    if (st.ptrans) {
        st.tick++;
        if (st.ptrans == 1 || st.ptrans == 3) {
            if (++st.ptrans_t > 16) { st.ptrans = st.ptrans_t = st.pfrom = 0; plow = 0; }
        } else if (st.ptrans_t) st.ptrans_t--;
        else {
            st.ptrans = st.ptrans_t = st.pfrom = st.perspective = 0; plow = 0;
            scene_rot = vbuf_rot = 0xFF; W->bg_ok = 0; W->status_i = 0;
        }
        pvalid = 0;
        return 1;
    }
#endif
    if (st.perspective) { perspective_keys(); return 1; }
    if (W && !st.ai && !st.banner && !st.morph_mask && !st.turn && st.want == 0xFF
        && (st.mode == M_MENU || st.mode == M_BROWSE) && input_pressed(K_C)) {
#ifdef FFT_FIXED
        if (input_held(K_MODE)) st.pzoom = 1;
#endif
        perspective_enter(1);
#if defined(FFT_FIXED) && defined(FFT_CAMERA_MOTION)
        st.ptrans = 1; st.ptrans_t = 0;
#endif
        return 1;
    }
#endif
    r = update(0);
#ifdef FFT_CINEMA
    if (r && cinema_eligible()) { cinema_begin(); return r; }
#endif
    for (; r && k < AI_FAST && !st.morph_mask && !st.banner && st.ai && st.ai != AI_THINK && (rt_keys & (K_A | K_ENTER) || st.dbg & DBG_FAST) && !W->upd_k
           && W->left >= FAST_K * k; k++)
    {
        r = update(1);
#ifdef FFT_CINEMA
        if (r && cinema_eligible()) { cinema_begin(); break; }
#endif
    }
    return r;
}

// screen_scene's request: the copy into W->bg (20-byte rows), not the screen
static u8 cv_keep;
// the camera's window of the scene: 100 rows of 160 px from any pixel position, 32 bits at a
// time (a 32-bit word and the next 16 bits shifted)
#ifdef FFT_BAND_LZSA1
// A plane then the other, one body for both (the resident is full): the rows above the scene white,
// or what the view's window cuts there (band_views.py with_head: VIEW_HEAD rows a plane, word 2 of
// the view, read in place), then the scene's (scene_asm.inc: ~70 cycles a long).
static void __attribute__((noinline)) copy_view(void)
{
    const s16 y = st.camy < 0 ? -st.camy : 0, wb = (st.camx >> 4) << 1;
    const u16 sh = st.camx & 15, dp = cv_keep ? RT_W / 8 : RT_PBYTES;
    const u16 above = (u16)((u16)y * RT_PBYTES), n = (u16)y < VIEW_HEAD ? (u16)y : VIEW_HEAD;
    const u8 *s = scene_l + (y ? 0 : st.camy * (s16)SC_BYTES) + wb, *v = views[scene_rot];
    const u8 *h = v + RD16(v, 2) + (u16)((u16)(VIEW_HEAD - n) * 40U) + wb;   // (kept: camy >= 0, no row above)
    u8 *d = cv_keep ? (u8 *)W->bg[0] : rt_light, dark = 0;
    for (;;) {
        if (y) {
            memset(d, 0, above); d += above;
            if (RD16(v, 2)) cv_rows(h, d - (u16)(n * RT_PBYTES), (s16)n, sh, 40, RT_PBYTES);
        }
        cv_rows(s, d, (s16)(RT_H - y), sh, (u16)SC_BYTES, dp);
        if (dark) return;
        dark = 1;
        s += scene_d - scene_l; h += VIEW_HEAD * 40U;
        d = cv_keep ? (u8 *)W->bg[1] : rt_dark;
    }
}
#else
static void __attribute__((noinline)) copy_view(void)   // its own registers (inlined: spilled)
{
    s16 y = st.camy < 0 ? -st.camy : 0, sh = st.camx & 15, rs = 16 - sh;
    const s16 stride=(s16)SC_BYTES; // fixed for this copy; avoid alias-driven reloads each row
    s16 source_y = st.camy < 0 ? 0 : st.camy;
    const u8 *sl = scene_l + source_y * stride + ((st.camx >> 4) << 1);
    const u8 *sd = scene_d + source_y * stride + ((st.camx >> 4) << 1);
    u8 *dl = cv_keep ? (u8 *)W->bg[0] : rt_light, *dd = cv_keep ? (u8 *)W->bg[1] : rt_dark;
    const u16 dp = cv_keep ? RT_W / 8 : RT_PBYTES;   // (kept: from the top, camy >= 0)
    if (y) {
        u16 bytes = (u16)y * RT_PBYTES;
        memset(dl, 0, bytes); memset(dd, 0, bytes);
        dl += bytes; dd += bytes;
    }
#ifdef SCENE_ASM                                // scene_asm.inc: ~70 cycles a long against ~90
    (void)rs;
    cv_rows(sl, dl, (s16)(RT_H - y), (u16)sh, (u16)stride, dp);
    cv_rows(sd, dd, (s16)(RT_H - y), (u16)sh, (u16)stride, dp);
#elif defined(__m68k__)                         // a row: 5 longs, each a long and the next word
    for (; y < RT_H; y++, sl += stride, sd += stride, dl += dp, dd += dp) {
        const u16 *a = (const u16 *)sl, *b = (const u16 *)sd;
        PlaneWord *p = (PlaneWord *)dl, *q = (PlaneWord *)dd;
        if (!sh) {
            const PlaneWord *c = (const PlaneWord *)a, *e = (const PlaneWord *)b;
            p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; p[3] = c[3]; p[4] = c[4];
            q[0] = e[0]; q[1] = e[1]; q[2] = e[2]; q[3] = e[3]; q[4] = e[4];
            continue;
        }
#define CV(k) p[k] = *(const PlaneWord *)(a + 2 * k) << sh | a[2 * k + 2] >> rs; \
              q[k] = *(const PlaneWord *)(b + 2 * k) << sh | b[2 * k + 2] >> rs
        CV(0); CV(1); CV(2); CV(3); CV(4);
#undef CV
    }
#else
    s16 i;
    for (; y < RT_H; y++, sl += stride, sd += stride, dl += dp, dd += dp) {
        if (!sh) {
            for (i = 0; i < RT_W / 16; i += 2) { WR32(dl, i, RD32(sl, i)); WR32(dd, i, RD32(sd, i)); }
        } else {
            for (i = 0; i < RT_W / 16; i += 2) {
                WR32(dl, i, RD32(sl, i) << sh | RD16(sl, i + 2) >> rs);
                WR32(dd, i, RD32(sd, i) << sh | RD16(sd, i + 2) >> rs);
            }
        }
    }
#endif
}
#endif

// the scene on the screen: the camera and the scene standing still, the last copy kept aligned
// to the screen (~25k), else the view copied (~105k), kept once the camera stands still
#ifndef __m68k__
u32 bg_used, bg_bad;                           // the tests: frames from the copy, those wrong
u32 bg_spread;                                 // ...those inside a spread ring pass
#endif
static void screen_scene(void)
{
    u8 *l = rt_light, *d = rt_dark;
    PlaneWord *p = W->bg[0], *q = W->bg[1], *a, *b;
    s16 y;
    // A cache completed below saves work from the next frame only. Optional HUD / cursor
    // work must not force itself into this frame as though it had used the cheap copy.
    W->bg_drawn = bg_usable();
#ifdef FFT_COMBAT_FX
    // A tall effect gets a cut-away: the map is a flat field for the frames it plays on.
    // It is not dimmed afterwards either -- a uniform field has nothing to dim -- and
    // those two together are what pays for the effect's real height (fx_play.inc).
    if (fx_tall()) {
        memset(rt_light, 0xFF, RT_DRAW_BYTES);
        memset(rt_dark, 0x00, RT_DRAW_BYTES);
        W->bg_drawn = 1;
        return;
    }
#endif
    // The player's cursor one step from a unit and the camera moving: the view copied into
    // W->bg, then W->bg to the screen below (~25k more), so the copy is current at once -- the
    // frame that puts the cursor on the unit holds the camera (update, cam_plate_hold) and
    // makes its plate over a still copy. Not for the AI (its glides keep their pace), nor
    // over an effect's picture, nor away from the units (a glide over empty tiles keeps its pace).
    cv_keep = !W->bg_drawn && !st.ai && (st.mode == M_BROWSE || st.mode == M_TARGET) && st.camy >= 0
#ifdef FFT_FX_KEEP
        && !fx_keep_on && !fx_keep_slice
#endif
        ;
    if (cv_keep) {
        copy_view();
        cv_keep = 0;
        W->bg_wait = W->bg_part = 0; W->bg_ok = 1;
        W->bg_x = st.camx; W->bg_y = st.camy; W->bg_ver = scene_ver;
        W->left -= BG_K;                       // (the frame reckoned the copy, not both)
    }
    if (bg_usable()) {
#if defined(__m68k__) && RT_W == 160
        // ExtGraph's movem copy of 20-byte rows into the 30-byte planes: 40k -> ~24k a
        // frame on the datasheet (ti3ds_prof.py, a walk at Orbonne), the C loop below
        // being move.l d(An),d(An) per long word
        (void)a; (void)b; (void)y;
        FastCopyScreen160to240_R(RT_H, p, l);
        FastCopyScreen160to240_R(RT_H, q, d);
#else
        for (y = 0; y < RT_H; y++, l += RT_PBYTES, d += RT_PBYTES) {
            a = (PlaneWord *)l; b = (PlaneWord *)d;
            a[0] = *p++; a[1] = *p++; a[2] = *p++; a[3] = *p++; a[4] = *p++;
            b[0] = *q++; b[1] = *q++; b[2] = *q++; b[3] = *q++; b[4] = *q++;
        }
#endif
#ifndef __m68k__
        {                                      // the tests: the copy is the view's
            static u8 t[2][RT_DRAW_BYTES];
#ifdef FFT_FX_KEEP
            // ...unless W->bg holds the finished picture, WHOLE OR IN PART. The
            // check below calls copy_view() and leaves what it drew, so on a
            // frame where the copy is half baked the PC ended up with the clean
            // scene and the 68000 with the half-baked one. `fx_keep_slice` is
            // non-zero from the first slice, which is the moment it stops being
            // the plain scene.
            if (fx_keep_on || fx_keep_slice) return;
#endif
            memcpy(t[0], rt_light, RT_DRAW_BYTES); memcpy(t[1], rt_dark, RT_DRAW_BYTES);
            copy_view();
            bg_used++;
            if (RINGS(st.mode) && (W->ring_i < MAP_N || W->ring_patch)) {
                // A spread ring pass (an AI's Move, an aim): the scene already holds the rings
                // composed so far, the copy gets them in one patch at the end, on purpose (the
                // rings appear all at once). Their rows only may differ meanwhile.
                s16 y0 = W->ring_y0 - st.camy, y1 = W->ring_y1 - st.camy, y;
                if (y0 < 0) y0 = 0;
                if (y1 > RT_DRAW_ROWS) y1 = RT_DRAW_ROWS;
                bg_spread++;
                for (y = 0; y < RT_DRAW_ROWS; y++) {
                    u16 o = (u16)(y * RT_PBYTES);
                    if (y >= y0 && y < y1) continue;
                    if (memcmp(t[0] + o, (u8 *)rt_light + o, RT_PBYTES) || memcmp(t[1] + o, (u8 *)rt_dark + o, RT_PBYTES)) { bg_bad++; break; }
                }
            } else if (memcmp(t[0], rt_light, RT_DRAW_BYTES) || memcmp(t[1], rt_dark, RT_DRAW_BYTES)) bg_bad++;
        }
#endif
        return;
    }
    copy_view();                               // kept once the camera stands still: a quarter
    if (W->bg_x != st.camx || W->bg_y != st.camy || W->bg_ver != scene_ver) {   // of the rows a frame,
        W->bg_wait = W->bg_part = W->bg_ok = 0;   // with room or anyway after a frame or two (it
        W->bg_x = st.camx; W->bg_y = st.camy; W->bg_ver = scene_ver;   // frees ~80k a frame)
        return;
    }
    if (!W->bg_part && W->left < SAVE_K && ++W->bg_wait <= SAVE_WAIT) return;
    W->left -= SAVE_K; W->bg_wait = 0;
    W->bg_ok = 0;                              // (the copy being remade)
    y = W->bg_part * (RT_H / 4);
    l += y * RT_PBYTES; d += y * RT_PBYTES; p += y * (RT_W / 32); q += y * (RT_W / 32);
    for (y = 0; y < RT_H / 4; y++, l += RT_PBYTES, d += RT_PBYTES) {
        a = (PlaneWord *)l; b = (PlaneWord *)d;
        *p++ = a[0]; *p++ = a[1]; *p++ = a[2]; *p++ = a[3]; *p++ = a[4];
        *q++ = b[0]; *q++ = b[1]; *q++ = b[2]; *q++ = b[3]; *q++ = b[4];
    }
    W->bg_part = (u8)((W->bg_part + 1) & 3); W->bg_ok = !W->bg_part;
}

const char *unit_name(u8 i)
{
#ifdef FFT_CHAPTER
    if(unit_monster(&st.unit[i]))return JOB_NAME(st.unit[i].job);
#endif
#ifdef FFT_CHAPTER
    if (CD(UNIT_NAMES)) return (const char *)(igfx+RD16(igfx+OPENING_NAMES,i));
#endif
    const Unit *u = &st.unit[i];
    if (u->gfx == UG_RAMZA) return "Ramza";
    if (u->gfx == UG_DELITA) return "Delita";
#ifdef FFT_CHAPTER
    if (u->gfx == UG_ALGUS) return "Algus";
#endif
    {
#ifdef FFT_CHAPTER
        return identity_name(pgfx,(u16)u->name+(u->female?255:0));
#else
        const u8 *names = igfx + (u->female ? UI_FEMALE : UI_MALE);
        return (const char *)names + RD16(names, u->name);
#endif
    }
}

// Canonical AMS small glyphs; shift five byte rows while building cached UI parts.
#include "text.inc"

static u8 put_s(char *s, u8 n, const char *t) { while (*t) s[n++] = *t++; return n; }
static u8 put_n(char *s, u8 n, u16 v)
{
    char b[5];
    u8 k = 0;
    do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k) s[n++] = b[--k];
    return n;
}


// AMS text drawn into a HUD buffer (rows of RT_PBYTES), the screen planes put back
static void text_into(u16 *l, u16 *d, s16 x, s16 y, const char *s, u8 color)
{
    void *sl = rt_light, *sd = rt_dark;
    rt_light = l; rt_dark = d;
    ui_text(x, y, s, color, RT_W);
    rt_light = sl; rt_dark = sd;
}

#include "portrait32.inc"
// Original portrait with palette-zero transparency and an offline white silhouette outline.
static void portrait(u8 gfx, s16 x, s16 y)
{
#ifdef FFT_CHAPTER
    gfx = GFX_PORTRAIT(gfx);
#endif
    const u8 *p =
#ifdef FFT_CHAPTER
        identity_portrait(pgfx,pgfx[UI_PORTRAITS+gfx]);
#else
        igfx + UI_PORTRAITS + (u16)gfx * 348;
#endif
    portrait32(p,x,y);
}

static void unit_card_bar(s16 x,s16 y,u16 v,u16 max,u8 width,u8 color,u8 style,u8 *opacity);
static void gauge(s16 x,s16 y,u16 v,u16 max,u8 color,u8 width)
{unit_card_bar(x,y,v,max,width,color,UC_BAR_FLAT,0);}

// Outlined small text built into the transparent panel, never redrawn glyph by glyph on screen.
static void outlined_text(u8 *l, u8 *d, u8 *mask, s16 x, s16 y, const char *s, s16 limit)
{
    void *sl = rt_light, *sd = rt_dark;
    u8 r;
    l += (y - 1) * RT_PBYTES; d += (y - 1) * RT_PBYTES; mask += (y - 1) * RT_PBYTES;
    for (r = 0; r < 7; r++) { u8 *q = HUD_L + r * RT_PBYTES; WR32(q, 0, 0); WR32(q, 2, 0); WR16(q, 4, 0); }
    rt_light = HUD_L; rt_dark = HUD_D;
    ui_text(x, 1, s, C_BLACK, limit);
    rt_light = sl; rt_dark = sd;
    outline_rows(HUD_L, l, d, mask);            // scene_asm.inc
}

#ifdef FFT_PACKED_PANELS
#define PAN_CACHE(side,buffer,plane) ((u16 *)((u8 *)W->pan[side][buffer]+10*(plane)))
#define TAG_CACHE(team,plane) ((u16 *)((u8 *)W->tag[team]+10*(plane)))
#else
#define PAN_CACHE(side,buffer,plane) W->pan[side][buffer][plane]
#define TAG_CACHE(team,plane) W->tag[team][plane]
#endif
#define PAN_MAKE(side,plane) PAN_CACHE(side,W->pan_f[side]^1,plane)   // the panel being made
static void panel_text(u8 side, s16 x, s16 y, const char *s, s16 limit)
{
    outlined_text((u8 *)PAN_MAKE(side,0), (u8 *)PAN_MAKE(side,1), (u8 *)PAN_MAKE(side,2), x, y, s, limit);
}

static u8 ui_width(const char *s)
{
    u8 width = 0;
    while (*s) width += UI_SHARED(ADV)[(u8)*s++ - 32];
    return width;
}

static void battle_card_text(s16 x,s16 y,const char *s,u8 color,s16 limit,u8 context)
{
    if(context<2)panel_text(context,x,y,s,limit);else ui_text(x,y,s,color,limit);
}
#define CARD_TEXT(x,y,s,c,l,context) battle_card_text(x,y,s,c,l,context)
#define CARD_WIDTH(s) ui_width(s)
#include "unit_card.inc"
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#include "choice_menu.inc"
#define US_TEXT(x,y,t,c,l) ui_text(x,y,t,c,l)
#define US_PORTRAIT(p,x,y) portrait32(p,x,y)
#define US_WIDTH(t) ui_width(t)
// With modules the two list pages belong to the screens image, which draws them; in one
// piece they have to be compiled here, since that image's own block is then skipped.
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
#include "campaign/data/slot_icons.h"   // the source's own slot pictograms
#define US_PAGES
#endif
#include "unit_sheet.inc"
#if !defined(FFT_MODULES) && !defined(FFT_MODULE)
#include "status_header.inc"            // with modules: SCREENS' and MASTERY's own copies
#endif


static void unit_card_battle(u8 i,u8 layout,u8 part,u8 context)
{
    const Unit *u=&st.unit[i];UnitCard d;u8 gfx=u->gfx;
    u8 *opacity=layout==UC_BATTLE_LEFT||layout==UC_BATTLE_RIGHT?(u8 *)PAN_MAKE(context,2):0;
#ifdef FFT_CHAPTER
    gfx=GFX_PORTRAIT(gfx);d.job=JOB_NAME(u->job);
#else
    d.job=GFX_CHEMIST(gfx)?"Chemist":"Squire";
#endif
#ifdef FFT_CHAPTER
    d.portrait=identity_portrait(pgfx,pgfx[UI_PORTRAITS+gfx]);
#else
    d.portrait=igfx+UI_PORTRAITS+(u16)gfx*348;
#endif
    d.name=unit_name(i);
    d.hp=u->hp;d.max_hp=u->max_hp;d.mp=u->mp;d.max_mp=u->max_mp;
    d.level=u->level;d.exp=u->exp;d.brave=u->brave;d.faith=u->faith;
    unit_card_draw(&d,layout,0,part,context,opacity);
    if(part==UC_PORTRAIT&&opacity) {
        const u8 *p=d.portrait+232;u8 r;
        for(r=0;r<29;r++) {
            u8 *m=opacity+(u16)r*RT_PBYTES;u32 bits=~RD32(p,r*2);
#ifdef FFT_PACKED_PANELS
            // The right portrait extends beyond its80-pixel displayed crop.
            // Discard its spill into the blank prefix of the next row slot.
            if(context){WR32((u8 *)PAN_MAKE(context,1)+(u16)r*RT_PBYTES,0,0);WR32(m,0,0);}
#endif
            if(context){WR16(m,3,(u16)(bits>>29));WR16(m,4,(u16)(bits>>13));}
            else WR32(m,0,bits);
        }
    }
}



#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define st_names CONTOUR_REF_st_names
#else
static const char *const st_names[4] = { "Defend", "Poison", "Dark", "Silence" };
#endif   // ST_*

#ifdef FFT_MODULES
#ifndef FFT_PRODUCTION_CORE // resident test/tool adapter
u8 forecast_text(u8 a,u8 t,AbId ab,char *s)
{
    ModCtx *c;
    st.formula.actor=a;st.formula.target=t;st.formula.ability=ab;
    mod_call(MOD_PLANNER,3,0);
    mod_call(MOD_NUMBERS,255,0);c=mod_context(MOD_NUMBERS);c->forecast_out=s;
    return (u8)mod_call(MOD_NUMBERS,5,0);
}
#endif
#else
#include "forecast_text.inc"
#endif

#ifdef FFT_MODULES
static void make_forecast(u8 a,u8 t,AbId ab)
{
    st.formula.actor=a;st.formula.target=t;st.formula.ability=ab;mod_call(MOD_PLANNER,4,0);
}
#else
#include "forecast_panel.inc"
#endif

static void make_panel(u8 side, u8 i)
{
    void *sl = rt_light, *sd = rt_dark;
    u8 k = W->pan_n[side]++;
    rt_light = PAN_MAKE(side,0); rt_dark = PAN_MAKE(side,1);
    if(!k)fzero(PAN_MAKE(side,0),sizeof W->pan[side][0]);
    unit_card_battle(i,side?UC_BATTLE_RIGHT:UC_BATTLE_LEFT,k,side);
    if(k==UC_LEVEL) {
        W->pan_f[side] ^= 1; W->pan_ok[side] = 1;  // made: shown from now on
        memcpy(W->pan_fk[side], W->pan_k[side], sizeof W->pan_fk[side]);
    }
    rt_light = sl; rt_dark = sd;
}

#include "forecast_rows.inc"

static void draw_forecast(void)
{
    forecast_draw((const u8 *)W->forecast[0], (u8 *)rt_light + (PANEL_Y - FC_ROWS - 1) * RT_PBYTES,
                  (u8 *)rt_dark + (PANEL_Y - FC_ROWS - 1) * RT_PBYTES);
}

// The cached panel is aligned to ten bytes on either screen side, so its mask needs no shifts.
static void draw_panel(u8 side)
{
    const u8 *l = (const u8 *)PAN_CACHE(side,W->pan_f[side],0), *d = (const u8 *)PAN_CACHE(side,W->pan_f[side],1);
    const u8 *m = (const u8 *)PAN_CACHE(side,W->pan_f[side],2);
    u8 *p = (u8 *)rt_light + PANEL_Y * RT_PBYTES + (side ? 10 : 0);
    u8 *q = (u8 *)rt_dark + PANEL_Y * RT_PBYTES + (side ? 10 : 0), r;
#ifdef FFT_PACKED_PANELS                        // scene_asm.inc: light, dark, mask in one row
    (void)d; (void)m; (void)r;
    panel_rows(l, p, q, PANEL_ROWS);
#else
    for (r = 0; r < PANEL_ROWS; r++, l += RT_PBYTES, d += RT_PBYTES, m += RT_PBYTES, p += RT_PBYTES, q += RT_PBYTES) {
        u32 a = ~RD32(m, 0), b = ~RD32(m, 2);
        u16 c = (u16)~RD16(m, 4);
        WR32(p, 0, (RD32(p, 0) & a) | RD32(l, 0)); WR32(q, 0, (RD32(q, 0) & a) | RD32(d, 0));
        WR32(p, 2, (RD32(p, 2) & b) | RD32(l, 2)); WR32(q, 2, (RD32(q, 2) & b) | RD32(d, 2));
        WR16(p, 4, (u16)((RD16(p, 4) & c) | RD16(l, 4))); WR16(q, 4, (u16)((RD16(q, 4) & c) | RD16(d, 4)));
    }
#endif
}

// Bottom-right command menu and submenus, ability name, turn order or Quit.
#ifdef FFT_MODULES
static void make_window(void){mod_call(MOD_RESULTS,2,0);}
#else
#include "window_cache.inc"
#endif

static void draw_hand(s16 x, s16 y)
{
    #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define sway CONTOUR_REF_sway
#else
static const u8 sway[8] = { 0, 1, 2, 3, 3, 2, 1, 0 };
#endif
    choice_hand_at(x+sway[(st.tick>>2)&7],y);
}

static void copy_box(const u16 *l, const u16 *d, u8 x, u8 y, u8 words, u8 rows)
{
    u8 r;
    u8 *al = (u8 *)rt_light + y * RT_PBYTES + x, *ad = (u8 *)rt_dark + y * RT_PBYTES + x;
    for (r = 0; r < rows; r++, al += RT_PBYTES, ad += RT_PBYTES, l += RT_PBYTES / 2, d += RT_PBYTES / 2) {
        PlaneWord *a = (PlaneWord *)al, *b = (PlaneWord *)ad;
        const PlaneWord *p = (const PlaneWord *)l, *q = (const PlaneWord *)d;
        a[0] = p[0]; b[0] = q[0];
        if (words == 2) continue;
        a[1] = p[1]; b[1] = q[1];
        if (words == 5) { ((u16 *)a)[4] = l[4]; ((u16 *)b)[4] = d[4]; }
        else if (words == 10) { a[2] = p[2]; b[2] = q[2]; a[3] = p[3]; b[3] = q[3]; a[4] = p[4]; b[4] = q[4]; }
    }
}

// "Enemy" and "Guest", outlined, once: drawn above a portrait of that team
static void make_tags(void)
{

#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define team_names CONTOUR_REF_team_names
#else
static const char *const team_names[2] = { "Enemy", "Guest" };
#endif

    u8 t=W->tag_ok==2?1:0;             // 0 empty,2 Enemy ready,1 both ready
    memset(W->tag[t],0,sizeof W->tag[t]);
    outlined_text((u8 *)TAG_CACHE(t,0), (u8 *)TAG_CACHE(t,1), (u8 *)TAG_CACHE(t,2), 1, 1, team_names[t], 31);
    W->tag_w[t] = ui_width(team_names[t]);
    W->tag_ok = t?1:2;                 // one outlined label per HUD quantum
}

// the tag over the outer edge of a side's portrait: left-aligned on the left, right on the right
static void draw_tag(u8 side, u8 t)
{
    u8 r, sh = side ? (u8)(30 - W->tag_w[t]) : 0;
    const u8 *l = (const u8 *)TAG_CACHE(t,0), *d = (const u8 *)TAG_CACHE(t,1), *m = (const u8 *)TAG_CACHE(t,2);
    u8 *p = (u8 *)rt_light + (PANEL_Y - 7) * RT_PBYTES + (side ? 16 : 0);
    u8 *q = (u8 *)rt_dark + (PANEL_Y - 7) * RT_PBYTES + (side ? 16 : 0);
    for (r = 0; r < 7; r++, l += RT_PBYTES, d += RT_PBYTES, m += RT_PBYTES, p += RT_PBYTES, q += RT_PBYTES) {
        u32 k = ~(RD32(m, 0) >> sh);
        WR32(p, 0, (RD32(p, 0) & k) | RD32(l, 0) >> sh);
        WR32(q, 0, (RD32(q, 0) & k) | RD32(d, 0) >> sh);
    }
}

// what a side's panel shows: the unit, its HP, MP, level and maxima
static void panel_keys(u8 who, u16 *keys)
{
    const Unit *u = &st.unit[who - 1];
    keys[0] = who; keys[1] = u->hp; keys[2] = u->mp; keys[3] = u->level;
    keys[4] = u->max_hp; keys[5] = u->max_mp;
}

// a part of a panel to make (the one shown stays until the new one is whole); any?
static u8 panel_part(const u8 *pk)
{
    u8 i, j;
    for (i = 0; i < 2; i++) if (pk[i]) {
        u16 keys[6];
        u8 diff = 0, shown = W->pan_ok[i];
        panel_keys(pk[i], keys);
        for (j = 0; j < 6; j++) { diff |= keys[j] != W->pan_k[i][j]; shown &= keys[j] == W->pan_fk[i][j]; }
        if (diff) {
            for (j = 0; j < 6; j++) W->pan_k[i][j] = keys[j];
            W->pan_n[i] = shown ? 5 : 0;
            if (!i && !shown) W->fc_key = 0;   // the attacker changed: the prediction again
        }
        if (W->pan_n[i] < 5) { ZB(12); make_panel(i, pk[i] - 1); ZE(12); return 1; }
    }
    return 0;
}

// a side's panel shown and up to date?
static u8 panel_shown(u8 side, u8 who)
{
    u16 keys[6];
    panel_keys(who, keys);
    return W->pan_ok[side] && !memcmp(keys, W->pan_fk[side], sizeof keys);
}

#ifdef FFT_CHAPTER
static u8 area_paint(u8 who)
{
    u8 pk[2],side;pk[0]=st.act+1;pk[1]=who;
    if(W->tag_ok!=1)make_tags();else panel_part(pk);
    for(side=0;side<2;side++)if(pk[side]&&panel_shown(side,pk[side])){
        u8 team=st.unit[pk[side]-1].team;draw_panel(side);
        if(team!=TEAM_PLAYER)draw_tag(side,team==TEAM_GUEST);
    }
    if(who&&panel_shown(0,pk[0]))draw_forecast();
    W->hud_ok=panel_shown(0,pk[0])&&(!who||panel_shown(1,who));
    return W->hud_ok;
}
#endif

#ifndef FFT_MODULES
#include "window_blit.inc"
#endif

// The HUD's parts are made one a frame at least (more while the budget has room): a menu, then
// the panels; the active unit (or the attacker) on the left, the unit under the cursor (or the
// target) on the right, during moves and blows too
static void draw_hud(void)
{
#ifdef FFT_CHAPTER
    if(st.mode==M_AREA){
#ifdef FFT_MODULES
        mod_call(MOD_AREA_UI,AREA_DRAW,0);
#else
        area_draw(0);
#endif
        return;
    }
#endif
    // The two unit plates are hidden for the whole wash. Two reasons, and they are
    // the same reason: an effect is what the player is looking at, and `make_panel`
    // is 49,508 cycles -- measured as the single frame that put Night Sword over
    // the budget at 367,254 while its neighbours sat at 317,000. A plate composed
    // behind an effect nobody is reading is the most expensive thing on the frame.
    u8 o, i, pk[2], forecast = 0, note = 0, hidden = (u8)(st.turn
#ifdef FFT_COMBAT_FX
                                               || fx_washing()
#endif
                                               ), parts;
    u16 k[3];
    u8 pre = st.mode == M_WALK && !st.ai, ahead = 0, whole;   // the menu after the walk made during it
    u16 forecast_key;
    o = unit_at_cell(CURSOR_CELL);
    pk[0] = hidden ? 0 : st.mode == M_ACT ? st.atk + 1 : st.act + 1;
    pk[1] = hidden ? 0 : st.mode == M_ACT ? (st.tgt != st.atk ? st.tgt + 1 : 0)
        : o && o - 1 != st.act && (st.mode == M_AIM || st.mode==M_CAST_RANGE || st.mode == M_BROWSE || st.mode==M_CLOCK || st.mode == M_TARGET) ? o : 0;
    // The player looking around the map on their own turn: the acting unit's plate goes, the
    // plate of the unit under the cursor (itself included) stays (3DS f92ca831).
    if (st.mode == M_BROWSE && !st.ai) { pk[1] = hidden ? 0 : o; pk[0] = 0; }
    k[0] = st.mode == M_MENU || st.mode == M_AUTO || st.mode == M_ACTS || st.mode == M_SKILLS
        || st.mode == M_PICK || st.mode == M_ORDER || st.mode == M_QUIT ? st.mode : 0;
#ifdef FFT_CHAPTER
    if (st.status_info & ORDER_AREA && k[0] == M_ORDER) k[0] = 0;   // [diamond] held: the target
#endif                                                               // in view (turn_order.inc)
    if (pre) k[0] = M_MENU;
    k[1] = k[0] == M_MENU ? (u8)(pre | st.moved | st.acted << 1) : k[0] == M_ACTS ? known(st.act, 0) == NO_ABIL
        : k[0] == M_PICK ? st.pick : k[0] == M_ORDER ? W->win_k[1] : k[0] == M_SKILLS ? SKILL_TOP : 0;
#ifdef FFT_CHAPTER
    // The two commands list different abilities under the same mode, scroll and unit, so the
    // cached window has to tell them apart: the Secondary rides the key's top bit.
    if (k[0] == M_SKILLS && st.skill2) k[1] |= 0x80;
#endif
#ifdef FFT_CHAPTER
    if(k[0]==M_MENU)k[1]|=(!unit_can_move(&st.unit[st.act]))|(!unit_can_act(&st.unit[st.act])<<1);
#endif
    k[2] = st.act;
    if ((st.mode == M_AIM||st.mode==M_CAST_RANGE) && o && st.reach[CURSOR_CELL] == 1 && aim_ok(o - 1)) {
        k[0] = M_AIM; k[1] = st.act; k[2] = o - 1;
    }
    // The AI's ability name, on a unit or on the empty centre of an area (3DS ac47a470:
    // Agrias' Stasis Sword aimed at a free tile showed no name).
    if ((st.mode == M_AIM||st.mode==M_CAST_RANGE) && st.ai == AI_AIM && st.abil != NO_ABIL
        && st.ai_t >= AI_PREVIEW && CURSOR_CELL == st.ai_tgt) {
        k[0] = M_ACT; k[1] = st.abil; k[2] = st.act;
    }
    if (k[0] == M_AIM) { forecast = k[2] + 1; k[0] = 0; }
    forecast_key = forecast ? (u16)((u16)(AbId)(st.abil + 1) << 4 | forecast) : 0;
#ifdef FFT_CHAPTER
    if(forecast&&W->fc_key==forecast_key)pk[1]=(u8)(W->preview_target+1);
#endif
    // one part even without room (the budget reckons high), but not in a frame already full,
    // unless it waited WAIT_MAX frames
#ifdef LEFT_TRACE
    BENCH_VALUE((u32)(u16)W->left);
#endif
    if (W->left >= 0 || (++W->hud_wait > WAIT_MAX && W->bg_drawn)) W->hud_wait = 0;
#ifdef FFT_CHAPTER
    if(k[0]==M_SKILLS&&(st.sub&128))W->hud_wait=0; // mandatory first-frame Math feedback
#endif
    // The player's cursor on a unit: its plate whole in this frame, portrait and all, whatever
    // the budget (a part a frame showed it five frames or more later); the AI keeps the schedule
    // but for a new acting unit's own plate (the next turn, AI or player: a part a frame showed
    // it ~5 frames after the turn began, fluidity-check's next unit).
    if ((!st.ai && pk[1]) || (pk[0] && W->pan_fk[0][0] != pk[0])) {
        if (W->tag_ok != 1) make_tags();
        while (panel_part(pk)) W->left -= HUD_K;
    }
    hud_busy = 1;                              // unless the loop below finds nothing left to make
    // The player's Turn window (turn_order.inc, turn_page): every page made whole in its
    // frame whatever the budget -- a part a frame showed each step past the sixth row 6 to 21
    // frames late (3DS 9e8fdc34).
    whole = k[0] == M_ORDER && !st.ai;
    for (parts = W->hud_wait ? 1 : 0; parts == 0 || W->left >= HUD_K || whole; parts++) {
        u8 win = k[0] && (k[0] != W->win_k[0] || k[1] != W->win_k[1] || k[2] != W->win_k[2] || W->win_n < W->win_m);
        if (win && (!pre || ahead)) {              // a menu first; one made ahead after the panels
            if (k[0] != W->win_k[0] || k[1] != W->win_k[1] || k[2] != W->win_k[2]) {
                for (i = 0; i < 3; i++) W->win_k[i] = k[i];
                W->win_n = 0; W->win_m = 1;
                // Separate a cold image load from its first drawing chunk. The
                // portable schedule matches; Math retains immediate feedback.
                if(!(k[0]==M_SKILLS&&(st.sub&128))&&!whole) {
#ifdef FFT_MODULES
                    mod_call(MOD_RESULTS,255,0);
#endif
                    W->left-=HUD_K;break;
                }
            }
            ZB(11); make_window(); ZE(11);
        } else if (W->tag_ok!=1) make_tags();
        else if (panel_part(pk)) ;
        else if (forecast && W->fc_key != forecast_key) {   // its own part
            ZB(13); make_forecast(pk[0] - 1, forecast - 1, (AbId)((forecast_key >> 4) - 1)); ZE(13);
            W->fc_key = forecast_key;
#ifdef FFT_CHAPTER
            pk[1]=(u8)(W->preview_target+1);
#endif
        }
        else if (win) { ahead = 1; continue; }
        else { hud_busy = 0; break; }
        W->left -= HUD_K;
    }
    for (i = 0; i < 2; i++) if (pk[i] && W->pan_ok[i] && W->pan_fk[i][0] == pk[i]) {
        u8 team = st.unit[pk[i] - 1].team;
        draw_panel(i);
        if (team != TEAM_PLAYER) draw_tag(i, team == TEAM_GUEST);
    }
    if (forecast && W->fc_key == forecast_key && W->pan_ok[0] && W->pan_fk[0][0] == pk[0])
        draw_forecast();
    if (forecast && W->fc_key == forecast_key && W->pan_ok[0] && W->pan_ok[1]
        && W->pan_fk[0][0] == pk[0] && W->pan_fk[1][0] == pk[1]) {
        #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define forecast_arrow CONTOUR_REF_forecast_arrow
#else
static const u8 forecast_arrow[11] = { 0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x60, 0 };
#endif
        #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define forecast_mask CONTOUR_REF_forecast_mask
#else
static const u8 forecast_mask[11] = { 0x0F, 0x07, 0x03, 0x81, 0xC0, 0xE0, 0xC0, 0x81, 0x03, 0x07, 0x0F };
#endif
        RtSprite sp = { 8, 11, forecast_arrow, forecast_arrow, forecast_mask };
        draw_sprite(76, PANEL_Y + 9, &sp);
    }
    if (!hidden && !pre && k[0] && W->win_k[0] == k[0] && W->win_k[1] == k[1] && W->win_k[2] == k[2] && W->win_n == W->win_m) {
        u8 y = k[0] == M_ACT ? PANEL_Y - W->win_h : RT_H - W->win_h;
#ifdef FFT_MODULES
        note=(u8)special(0,y,NO_ABIL,CMP_WINDOW);
#else
        window_blit(y);note=window_note();
#endif
        if (k[0] == M_MENU || k[0] == M_AUTO || k[0] == M_ACTS || k[0] == M_SKILLS || k[0] == M_QUIT || k[0] == M_ORDER) {
            u8 e = k[0] == M_MENU ? st.menu : k[0] == M_ACTS || k[0] == M_AUTO ? st.sub : k[0] == M_SKILLS ? st.skill - W->win_k[1]
                : k[0] == M_ORDER ? (u8)(st.status_row - (u8)W->win_k[1]) : st.quit + 1;
#ifdef FFT_CHOICE_LEGACY_WIDTH
            draw_hand(80,y+7+6*e); // historical visual control only
#else
            // The glove follows its own list's text_x (make_window gives the turn list 3,
            // the framed lists 6), so at full sway the finger keeps the one empty pixel
            // CHOICE_MENU.md asks for, whichever list it points at.
            // Every window stands against the right edge, W->win_w wide (64 but a fitted Menu or
            // Act, or the wide Turn window).
            draw_hand((s16)(160-W->win_w+CHOICE_HAND_X(k[0]==M_ORDER?3:6)), y + 7 + 6 * e);
#endif
        }
    }
    W->hud_ok = W->tag_ok==1 && (!pk[0] || panel_shown(0, pk[0])) && (!pk[1] || panel_shown(1, pk[1]))
        && (!forecast || W->fc_key == forecast_key)
        && (hidden || pre || !k[0] || (W->win_k[0] == k[0] && W->win_k[1] == k[1] && W->win_k[2] == k[2] && W->win_n == W->win_m));
#ifdef FFT_CHAPTER
    if(st.mode==M_CAST_RANGE||note){         // note: a charging unit's Act lists (window_blit.inc)
#ifdef FFT_MODULES                         // or [MODE]'s help, drawn by MOD_TURN (menu_help.inc)
        if(W->help)mod_call(MOD_TURN,7,0);else mod_call(MOD_AREA_UI,AREA_HEADER,0);   // (only menus open it)
#else
        if(W->help)menu_help();else area_draw(1);
#endif
    }
#endif
}

#ifndef __m68k__
#ifndef FFT_PRODUCTION_CORE   // test/tool entry, absent from fftbat
u8 hud_ready(void) { return W && W->hud_ok; }
#endif
#endif

#endif
#if MOD_CORE || MOD_PART(MOD_SCREENS) || MOD_PART(MOD_RESULTS)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define help_lines CONTOUR_REF_help_lines
#else
static const char *const help_lines[2] = { "ENTER: stats/equip   SHIFT: back",
#ifdef FFT_CHAPTER          // fftstory returns to the title after a lost battle (original FFT)
    "[ENTER] title"         // (tools/contour_assets.py archives help_lines[1]: this one first)
#else
    "[ENTER] again   [ESC] quit"
#endif
};
#endif

#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define signs CONTOUR_REF_signs
#else
static const char *const signs[12] = { "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo",
    "Libra", "Scorpio", "Sagittarius", "Capricorn", "Aquarius", "Pisces" };
#endif

#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define equip_labels CONTOUR_REF_equip_labels
#else
static const char *const equip_labels[5] = { "Head", "Body", "Accessory", "Weapon", "Shield" };
#endif

#endif
#if MOD_PART(MOD_SCREENS)                  // with modules: the screens module (module.h)
#if !MOD_CORE
#include "status_input.inc"
// The sheet's two list pages live here, beside the screen that draws them: the core keeps
// the plate and the tab bar, which need the portrait bank it owns.
#define US_TEXT(x,y,t,c,l) ui_text(x,y,t,c,l)
#ifdef FFT_CHAPTER
#include "campaign/data/slot_icons.h"   // the source's own slot pictograms
#define US_PAGES
#endif
#include "portrait32.inc"
#define US_PORTRAIT(p,x,y) portrait32(p,x,y)
#define US_WIDTH(t) ui_width(t)
#include "unit_sheet.inc"
#include "status_header.inc"            // the plate and the tab bar (out of the resident)
#endif
#if !MOD_CORE && defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define st_names CONTOUR_REF_st_names
#endif
#include "item_help.inc"
#if defined(FFT_CHAPTER) && MOD_CORE
#include "menu_help.inc"                // the modular build carries it in MOD_TURN
#endif

#ifdef US_PAGES
// An item's 8x8 icon, read in place from ffmg -- the management bank, which already carries
// the source's own icon sheet, so the battle ships nothing of its own for them.
static const u8 *status_icon(u8 id)
{
    static const u8 *mg;
    static u8 looked;
    const u8 *r;
    if (!looked) {
        looked = 1;
        mg = flow_ui ? flow_ui : rt_file("ffmg", RT_NULL);
        if (mg && memcmp(mg, "FMG5", 4)) mg = RT_NULL;
    }
    if (!mg || id == 0xFF) return RT_NULL;
    r = mg + RD16(mg, 3) + (u16)id * 16;        // section 1: the sixteen-byte item records
    return mg + RD16(mg, 6) + (u16)r[12] * 24;  // section 4: the icon sheet itself
}
// The page under the tab bar: the management sheet's own, filled from the tactical unit.
static void status_page(u8 i, u8 tab)
{
    const Unit *u = &st.unit[i];
    u8 k;
    if (!tab) {
        UnitEquip e;
        for (k = 0; k < US_SLOTS; k++) {
            u8 id = u->eq[status_slot_order[k]];
            e.icon[k] = status_icon(id);
            e.name[k] = id == 0xFF ? RT_NULL : items[id].name;
        }
        unit_sheet_equip(&e);
        return;
    }
    {
        UnitSets v;
        // The battle fields one skill command, the job's own (save.inc loads it from the
        // job): the saved roster's Secondary never reaches it, so the row that holds it on
        // the management sheet stays empty here rather than lie.
        v.primary = u->set ? SKILL_NAME(u->set) : RT_NULL;
        v.set[0] = u->set2 ? SKILL_NAME(u->set2) : RT_NULL;
        for (k = 1; k < 4; k++) {
            u16 a = status_set_id(i, k);
            v.set[k] = a ? ABIL_NAME(a) : u->defend && k == 2 ? "Defend" : RT_NULL;
        }
        unit_sheet_sets(&v);
    }
}
#endif

static void status_detail(u8 k)
{
    char s[64];
    u8 n = 0; AbId id =
#ifndef FFT_CHAPTER
        st.status_col ? status_ability() :
#endif
        st.unit[st.sel].eq[status_slot_order[st.status_row]];
    if (!st.status_col) {
        const Item *it;
        // The equipment column: its label and name on one line, its bonuses on two, then
        // FFT's own description on the three the page has left.
        if (k == 3) {
            ui_text(6, 42, equip_labels[status_slot_order[st.status_row]], C_DGRAY, 68);
            ui_text(70, 42, id == 0xFF ? "No item" : items[id].name, C_BLACK, 159);
            return;
        }
        if (id == 0xFF) return;
        it = &items[id];
        if (k == 4) { n = put_s(s, n, "HP +"); n = put_n(s, n, it->hp); n = put_s(s, n, "   MP +"); n = put_n(s, n, it->mp);
                      n = put_s(s, n, "   PA +"); n = put_n(s, n, it->pa); n = put_s(s, n, "   MA +"); n = put_n(s, n, it->ma); }
        else if (k == 5) { n = put_s(s, n, "Speed +"); n = put_n(s, n, it->sp); n = put_s(s, n, "   Move +"); n = put_n(s, n, it->move);
                           n = put_s(s, n, "   Jump +"); n = put_n(s, n, it->jump);
                           if (it->wp) { n = put_s(s, n, "   Power "); n = put_n(s, n, it->wp); } }
        else {                                 // the description, then its effects
            const char *t = item_help((u8)id);
            u8 row = (u8)(k - 6), h = 0;
            while (h <= row && item_detail_line(t, 150, h, s)) h++;
            if (row >= h) { t = item_effect((u8)id); row = (u8)(row - h); }
            item_detail_line(t, 150, row, s); n = (u8)strlen(s);
        }
    } else {
#ifdef FFT_CHAPTER
        // The Abil. page: Secondary names a whole skill set, the three below it name one
        // ability each, which ffid's own text describes.
        const Unit *u = &st.unit[st.sel];
        u8 row = st.status_row;
        u16 a = row ? status_set_id(st.sel, row) : 0;
        const char *what = row == 1 ? "Reaction" : row == 2 ? "Support" : row == 3 ? "Movement" : "Secondary";
        if (k == 3) {
            ui_text(6, 42, what, C_DGRAY, 68);
            ui_text(70, 42, row ? (a ? ABIL_NAME(a) : u->defend && row == 2 ? "Defend" : "None")
                                : u->set2 ? SKILL_NAME(u->set2) : "None", C_BLACK, 159);
            return;
        }
        if (!row) {                            // the Secondary names a whole command: its text
            if (u->set2) {
                item_detail_line(set_help(u->set2), 150, (u8)(k - 4), s);
                ui_text(6, (s16)(51 + 7 * (k - 4)), s, C_BLACK, 159);
            }
            return;
        }
        if (!a) return;
        item_detail_line(ability_help(a), 150, (u8)(k - 4), s); n = (u8)strlen(s);
        s[n] = 0;
        ui_text(6, (s16)(51 + 7 * (k - 4)), s, C_BLACK, 159);
        return;
#else
        const Ability *ab;
        if (k == 3) { ui_text(6, 42, id == NO_ABIL ? "No ability" : id == ABIL_DEFEND ? "Defend" : ABIL_NAME(id), C_BLACK, 159); return; }
        if (id == NO_ABIL) return;
        if (id == ABIL_DEFEND) { if (k == 4) ui_text(6, 51, "Raises evasion until next turn", C_BLACK, 159); return; }
        ab = &abilities[id];
        if (k == 4) {
            n = put_s(s, n, "Range "); n = put_n(s, n,
#ifdef FFT_CHAPTER
                ab->formula==99?st.unit[st.sel].move:
#endif
                ab->range); n = put_s(s, n, "   Height ");
            if (ab->vert == 0xFF) n = put_s(s, n, "Any");
            else { n = put_n(s, n, ab->vert >> 1); if (ab->vert & 1) n = put_s(s, n, ".5"); s[n++] = 'h'; }
        }
        else if (k == 5) { n = put_s(s, n, "JP to learn "); n = put_n(s, n, AB_JP(ab)); }
        else if (k == 6) {
            #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define effects CONTOUR_REF_effects
#else
static const char *const effects[] = { "Physical damage", "Removes status ailments", "Give HP to an ally", "Restores HP", "Revives a KO ally", "Raises evasion" };
#endif
            n = put_s(s, n, ab->kind==AB_MATH_SELECTOR?"Selects targets":effects[ab->kind]);
        } else if (k == 7 && ab->flags & AF_ITEM) { n = put_s(s, n, "In stock "); n =
#ifdef FFT_CHAPTER
            unit_home_team(&st.unit[st.sel])!=TEAM_ENEMY
#else
            st.unit[st.sel].team==TEAM_PLAYER
#endif
            ? put_n(s,n,
#ifdef FFT_CHAPTER
                id>=512?battle_save.inv[ab->bag]:
#endif
                st.bag[ab->bag]):put_s(s,n,"Unlimited"); }
        else if (k == 8) n = put_s(s, n, ab->flags & AF_EVADE ? "Can be evaded" : "Cannot be evaded");
#endif
    }
    s[n] = 0;
    ui_text(6, k < 6 ? (s16)(42 + 8 * (k - 3)) : (s16)(68 + 7 * (k - 6)), s, C_BLACK, 159);
}

#ifndef STATUS_BLIT
#define STATUS_BLIT() ((void)0)
#endif
#ifndef STATUS_BAND
#define STATUS_BAND() ((void)0)
#endif
static u8 status_rows(void)
{
#ifdef FFT_CHAPTER
    return st.page == 2 ? 0 : (u8)(5 - (st.page == 1));
#else
    return st.page == 0 ? 5 : st.page == 1 ? status_ability_count() : 0;
#endif
}

// Full-screen Status: the campaign's unit plate, the sheet's own tab bar and one page under
// it -- the unit's equipment, the abilities it fights with, or what it is and what ails it.
// Building a line per frame keeps even entry and paging within the ordinary frame budget.
static u8 status_settled;      // hidden planes already carrying the finished page
static u8 status_hand_y, status_hand_live;   // where its glove last stood
// The page under the glove, restored a band at a time: 5 words by 14 rows instead of the
// whole screen, which is all the sway and the sprite can reach.
static void status_band(u8 y)
{
    const u8 *l, *d;
    u8 rows;
    // `RT_H - y` is unsigned: a glove below the screen wrapped it past 200 rows and
    // copy_box wrote clean off the end of the planes, over whatever the runtime kept
    // behind them. The Abil. page reaches that when a unit has five abilities and
    // Defend, which makes a sixth row the layout has no room for.
    if (y >= RT_H) return;
    l = (const u8 *)W->status[0] + (u16)y * RT_PBYTES;
    d = (const u8 *)W->status[1] + (u16)y * RT_PBYTES;
    rows = (u8)(y + 14 > RT_H ? RT_H - y : 14);
    copy_box((const u16 *)l, (const u16 *)d, 0, y, 5, rows);
}
static u8 status_hand_row(void)
{ return (u8)(st.page ? US_SET_HAND_Y(st.status_row) : US_EQ_HAND_Y(st.status_row)); }
static s16 status_hand_x(void) { return st.page ? US_SET_HAND_X : US_EQ_HAND_X; }
#if defined(FFT_CHAPTER) && MOD_CORE
#include "mastery.inc"                  // the job mastery: with modules, MOD_MASTERY's image
#include "campaign/brave_faith_ui.inc"  // the Brave/Faith notices and recruits: MOD_CONFIG's
#endif

static void draw_status(void)
{
    void *sl = rt_light, *sd = rt_dark;
    const Unit *u = &st.unit[st.sel];
    u8 k, n = 0, i;
    char s[64];
#if defined(FFT_CHAPTER) && MOD_CORE
    if (st.page > 2) { mastery_draw(); return; }
#endif
    if (W->status_i != st.sel + 1 || W->status_page != st.page || W->status_info != st.status_info ||
        (st.status_info && (W->status_col != st.status_col || W->status_row != st.status_row))) {
        W->status_i = st.sel + 1; W->status_page = st.page; W->status_n = 0;
        W->status_info = st.status_info; W->status_col = st.status_col; W->status_row = st.status_row;
    }
    rt_light = W->status[0]; rt_dark = W->status[1];
    ZB(10);
    k = W->status_n;
    if (k < 9) {
        W->status_n++; status_settled = 0;
        if (!k) {
            memset(W->status, 0, sizeof W->status);
            status_header(st.sel, st.page, (u8)(!st.status_info));   // the sheet's tab bar
        } else if (k == 1) {
#ifdef US_PAGES
            // ... then the page itself: Eqp. and Abil. are the management sheet's own
            if (!st.status_info && st.page < 2) status_page(st.sel, st.page);
#endif
        } else if (k == 2) {
            status_header(st.sel, st.page, (u8)(!st.status_info));   // the campaign's plate
        } else if (st.status_info) status_detail(k);
        else if (st.page == 2) {                // Status: who it is and what ails it
            s16 y = (s16)(STATUS_ROW0 + (k - 3) * STATUS_PITCH);
            if (k == 3) { n = put_s(s, 0, "Zodiac "); n = put_s(s, n, signs[u->zodiac]); }
            else if (k == 4) { n = put_s(s, 0, "JP "); n = put_n(s, n, u->jp); }
            else if (k == 5) { n = put_s(s, 0, "Status "); if (!u->hp) n = put_s(s, n, "KO"); else if (!u->status) n = put_s(s, n, "Normal"); else for (i = 0; i < 4; i++) if (u->status & (1 << i)) { n = put_s(s, n, st_names[i]); s[n++] = ' '; } }
            if (k <= 5) { s[n] = 0; ui_text(6, (s16)(y + 3), s, C_BLACK, 159); }
        }
    }
    ZE(10);
    rt_light = sl; rt_dark = sd;
#ifndef FFT_NO_SETTLE
    // A finished page with nothing live on it has to reach the hidden planes once each and
    // no more: the TI alternates two of them (GrayDBufToggleSync), so once both carry the
    // picture the screen is already right and the frame can cost nothing.
    if (W->status_n == 9 && (st.status_info || !status_rows())) {
        if (status_settled >= 2) return;
        status_settled++;
    } else status_settled = 0;
    // A page with a glove never settles, but only the glove changes: the page comes back a
    // band at a time -- the band it stands on, and the one it has just left.
    if (W->status_n == 9 && !st.status_info && status_rows() && status_hand_live) {
        u8 hy = status_hand_row();
        STATUS_BAND();
        if (status_hand_y != hy) status_band(status_hand_y);
        status_band(hy);
        status_hand_y = hy;
        draw_hand(status_hand_x(), hy);
        return;
    }
#endif
    STATUS_BLIT();
    copy_box(W->status[0], W->status[1], 0, 0, 10, RT_H);
    if (!st.status_info && status_rows() && W->status_n == 9) {
        status_hand_y = status_hand_row();
        status_hand_live = 1;
        draw_hand(status_hand_x(), status_hand_y);
    } else status_hand_live = 0;
}
#if !MOD_CORE
#include "menu_input.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==10)return ai_shown();
    if(op==5)return menu_keys();if(op==6)return acts_keys();
    if(op==13)return modal_keys();
    if(op==7){auto_control(a);return 0;}
    if(op==8){move_cursor((s8)M.cast_actor,(s8)M.cast_ref);return 0;}
    if(op==9)return face_of((s8)M.cast_actor,(s8)M.cast_ref);
#if defined(FFT_CHAPTER) && defined(FFT_REACH_CONTOUR)
    if(op==4){status_keys();return 0;}
#endif
    draw_status();return 0;
}
#endif
#endif
// The settings and the DEBUG page (MOD_CONFIG, 2026-12-14): their own image, so SCREENS can
// carry the Status sheet's plate and tab bar instead of the resident (campaign/SURFACE_FX.md)
#if !MOD_CORE && MOD_PART(MOD_CONFIG)
#if defined(FFT_CHAPTER) && defined(FFT_REACH_CONTOUR)
#include "config.inc"
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define hand_gfx CONTOUR_REF_hand_gfx
#endif
#include "choice_menu.inc"
#include "campaign/brave_faith_ui.inc"       // the Brave/Faith notices and recruits: cold, and room here
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
    if (op == 0) { bf_notice_draw(); return 0; }  // draw_end's notice page
    if (op == 6) return result_keys();            // the results' keys (update, M_END)
    if (op == 2) return config_update();
    if (op == 3) { config_draw(); return 0; }
    debug_hit(); return 0;                       // 14
}
#else
u16 mod_entry(u8 op, u8 a) { (void)op; (void)a; return 0; }
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_SCENARIO)        // a battle's cold load (scenario_load.inc)
#ifdef FFT_CHAPTER
#include "scenario_load.inc"
#else
u16 mod_entry(u8 op, u8 a) { (void)op; (void)a; return 0; }
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_MASTERY)         // the job mastery's image (mastery.inc)
#ifdef FFT_CHAPTER
#include "mastery.inc"
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
    if (op == 2) return mastery_keys();
    mastery_draw(); return 0;
}
#else
u16 mod_entry(u8 op, u8 a) { (void)op; (void)a; return 0; }
#endif
#endif
#if MOD_CORE

static void draw_active(const Feet *f)
{
    #if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define bob CONTOUR_REF_bob
#else
static const u8 bob[8] = { 0, 1, 2, 3, 3, 2, 1, 0 };
#endif   // up and down as the glove sways
    RtSprite sp = { 16, ACTIVE_H, active_gfx[0], active_gfx[1], active_gfx[2] };
#ifdef FFT_STATUS_PICTO
    // A charging unit's own turn (3DS KCK_04): its pointer and its charge star share the slot,
    // a second each (a full sway, which the star rides too); pointer, pointer, star, pointer,
    // pointer, star, pointer, star over st.tick's eight seconds: no division, and the star is
    // never gone for more than two. Charging, Jump and Perform wear it (picto_of_sid).
    if (core_status_current(&st.unit[st.act].statuses, 0) & 0x0D && (0xA4 >> (st.tick >> 5)) & 1
        && !(st.scenery & SCENERY_NO_PICTO)) {
        const u16 *g = picto_blob + (u16)(PICTO_COUNT + charge_cycle[(st.tick >> 3) & 15]) * PICTO_STRIDE;
        sp.h = PICTO_H; sp.light = g; sp.dark = g + PICTO_H; sp.mask = g + 2 * PICTO_H;
    }
#endif
    draw_sprite(f->x - st.camx - 8, f->y - st.camy - UNIT_FOOT + 1 - sp.h - bob[(st.tick >> 2) & 7], &sp);
}

// A number rising NUM_RISE pixels above a unit (k: 0 the target's, 1 the EXP, 2 the JP): AMS
// text written once into the strip's spare rows, then a 32-pixel sprite with a white outline
#ifdef FFT_MODULES
static void draw_number(void)
{
    if(area_impact_root()&&W->cast.phase==CAST_BATCH_READY)return;
    mod_call(MOD_AREA_UI,AREA_RESULTS,0);
}
#else
#include "numbers.inc"
static void draw_number(void){numbers_draw();}
#endif

#ifdef FFT_MODULES
// ORDER is never needed while the Wait facing is chosen: no image ping-pong.
static void draw_arrows(void){mod_call(MOD_ORDER,2,0);}
#else
#include "facing_arrows.inc"
#endif

// Lato Black's exact former vector fill is sampled offline into four small text strips
// in ffti. Reveal those packed rows at runtime: no glyph rasterization can overrun the
// banner timer, and the same four greys/white outline remain. No full-screen images.
#define BN_K 20                         // packed masked strips (measured with ti-cycles)


static void __attribute__((noinline)) bn_start(u8 kind)
{
#ifdef FFT_MODULES
    // Once per objective/result, after any battle/scene image has returned.
    mod_call(MOD_PARTY,7,kind);
#else
    banner_setup(kind);
#endif
}

#ifdef FFT_MODULES
static void bn_shade(void){mod_call(MOD_ORDER,6,0);}
static void bn_draw(void){mod_call(MOD_ORDER,7,0);}
#else
#include "banners.inc"
#endif

#endif
#if MOD_PART(MOD_RESULTS)
#if !MOD_CORE

#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define hand_gfx CONTOUR_REF_hand_gfx
#endif
#include "choice_menu.inc"
#include "window_cache.inc"
#endif
#ifdef FFT_CHAPTER
#include "campaign/result_ui.inc"
#endif
// a label and its number at x, y of the results' picture (draw_end): one call for its five
// (the bytes go to the zone, the largest image's size: MOD_RESULTS is it)
static void end_num(s16 x, s16 y, const char *t, u16 v)
{
    char s[16];
    u8 n = put_n(s, put_s(s, 0, t), v);
    s[n] = 0; text_into((u16 *)scene_l, (u16 *)(scene_l + RT_PSIZE), x, y, s, C_BLACK);
}
// the results (M_END): the outcome, then each of the player's units with its level (before >
// after), the EXP and JP it earned, and the keys; drawn into the scene buffer one line a frame
// (AMS text), copied to the screen
static void draw_end(void)
{
#ifdef FFT_CHAPTER
#ifdef RESULT_KEYS                               // one build: the notices are drawn here too
    if(flow_bank&&st.end==END_VICTORY&&st.reward_ready&&st.reward_page>=3){bf_notice_draw();return;}
#endif
    if(flow_bank&&st.end==END_VICTORY&&st.reward_ready){result_draw();return;}
#endif
    u8 *l = scene_l, *d = scene_l + RT_PSIZE, k = W->end_n, i, j = 0, n;
    char s[16];
    if (k < 9) {
        W->end_n++;
        if (!k) { memset(l, 0, RT_PSIZE); memset(d, 0, RT_PSIZE); }
        else if (k == 1) {
            void *sl = rt_light, *sd = rt_dark;
            rt_light = l; rt_dark = d;
            draw_text(8, 4, st.end == END_VICTORY ? "Victory!" : "Game Over", F_MEDIUM, C_BLACK);
            rt_light = sl; rt_dark = sd;
        } else if (k < 7) {                        // the (k - 2)-th unit of the player's side
            const Unit *u = st.unit;
            for (i = 0; i < NUNIT; i++, u++) if (u->team == TEAM_PLAYER && j++ == k - 2) break;
            if (i < NUNIT) {
                s16 y = 10 + 10 * k;
                text_into((u16 *)l, (u16 *)d, 4, y, unit_name(i), C_BLACK);
                n = put_s(s, 0, "Lv "); n = put_n(s, n, u->lv0);
                if (u->level != u->lv0) { s[n++] = '>'; n = put_n(s, n, u->level); }
                s[n] = 0; text_into((u16 *)l, (u16 *)d, 52, y, s, C_BLACK);
                end_num(82, y, "EXP ", u->gexp);
                end_num(120, y, "JP ", u->gjp);
            }
        } else if (k == 7) {                       // the battle: Ramza's turns, the player's
            u8 ko = 0, left = 0;                   // side's KOs, crystals and chests left
            const Unit *u = st.unit;
            for (i = 0; i < NUNIT; i++, u++) {
                if (u->team == TEAM_PLAYER) ko += u->kos;
                if (u->dc == DC_CRYSTAL || u->dc == DC_CHEST) left++;
            }
            end_num(4, 78, "Rounds ", st.rounds);
            end_num(52, 78, "Fallen ", ko);
            end_num(92, 78, "Loot left ", left);
        } else text_into((u16 *)l, (u16 *)d, 8, 90, help_lines[1], C_BLACK);
    }
    memcpy(rt_light, l, RT_H*RT_PBYTES); memcpy(rt_dark, d, RT_H*RT_PBYTES);
}
#if !MOD_CORE
#include "reaction_live.h"

#include "reaction_select.inc"
u16 mod_entry(u8 op, u8 a)
{
    (void)a;if(op==3)return reaction_select();if(op==1)return window_label(M.window_out);if(op==2){make_window();return 0;}draw_end();return 0;
}
#endif
#endif
#if defined(FFT_FX_IMAGE) && defined(FFT_COMBAT_FX)
// THE SHAPES RUN FROM THE EXECUTION ZONE.
//
// Not from the companion block and not from a block of their own: measured in
// TiEmu on a live Gariland battle, the heap keeps about 1.4 KB free once the
// battle has its buffers, so there is no new block to take and the companion's
// envelope cannot grow either. The zone is already allocated, is MOD_ZONE
// (9,510) against this image's ~6,200, and is idle for exactly the frames a
// wash lasts -- which is also why the effect pool borrows it, and why a
// recorded program now unpacks into the companion block instead
// (fx_baked.inc).
//
// NOT through `mod_call`. That walks five pending-request masks after the call
// and each one can load another image, which would evict this one from under
// the next frame and cost a 48,612-cycle reinstall inside the budget. This
// binds and calls, the way `companion_body` does.
static void fx_dark(void);              // fx_focus.inc, below: the asm dimming
// The decompressor is `zx0_asm`, which the image cannot name (no relocation, no
// undefined symbol), so it travels as an ordinary pointer like `__divsi3` does.
static void fx_unpack(const u8 *s,u8 *d){zx0_unpack(s,d);}
// ...and what the preparation leaves behind when it gives the pool back: pool
// block 0 IS the companion's block, so whatever image was loaded there is gone.
static void fx_pool_dropped(void){comp_id=0;comp_ctx=RT_NULL;}
static u16 fx_zone_call(u8 op,const FxArgs *A)
{
    const u8 *m=mod_images[MOD_FX];
    ModCtx *x;
    if(!mod_zone||!m)return 0;
    if(mod_id!=MOD_FX+1){mod_install(MOD_FX,(u8 *)mod_zone);mod_id=(u8)(MOD_FX+1);}
    x=(ModCtx *)((u8 *)mod_zone+RD16(m,4));
    // Bound here and not in `mod_defaults`, which is assembled long before any
    // of the three exists in this file. Four stores a call, against a frame.
    x->fx_args=A;
#ifdef FFT_FX_KEEP
    x->fx_keep=&fx_keep_s;
#endif
    x->ctx_fx_dark=fx_dark;
    x->ctx_draw_weapon=draw_weapon;
    x->fx_baked=&fxb_s;
    fxb_s.unpack=fx_unpack; fxb_s.comp=&comp_block;
    fxb_s.nav=&navbuf; fxb_s.navcap=&nav_capacity;
    return ((u16 (*)(u8,u8))((u8 *)mod_zone+RD16(m,2)))(op,0);
}
#define FX_IMAGE(a) fx_zone_call(250,(a))
// 251 resolve the ability, 252 borrow the pool, 253 give it back (fx_prep.inc).
// They answer whether the pool went back, which is what `fx_pool_dropped()`
// needs to know; `fx_zone_args` only stands in for an argument none of them
// takes, because the image's door refuses a null one.
#define FX_PREP(op) fx_zone_call((op),&fx_zone_args)
// The three the keep and the dimming ask for. ONE shared `FxArgs` and not one
// per thunk: a fresh struct on the stack at each of the three call sites is the
// same fields written three times, in code.
//
// `scene_ver` is the resident's, and the copy stamps it into `W->bg_ver`, so it
// travels with the rest of the keep's state.
static FxArgs fx_zone_args;
static u16 fx_zone_do(u8 op,const Feet *f,const u8 *vis,u8 lit)
{
    fx_zone_args.f=f; fx_zone_args.vis=vis; fx_zone_args.lit=lit;
#ifdef FFT_FX_KEEP
    fx_keep_s.ver=scene_ver;
#endif
    return fx_zone_call(op,&fx_zone_args);
}
#define FX_APPLY(f,vis,lit) ((u8)fx_zone_do(247,(f),(vis),(lit)))
#ifdef FFT_FX_KEEP
static void fx_slide_bg(void){fx_zone_do(248,RT_NULL,RT_NULL,0);}
static void fx_keep_save(const Feet *f,const u8 *vis){fx_zone_do(249,f,vis,0);}
#endif
#endif
#ifndef FX_APPLY
#define FX_APPLY(f,vis,lit) fx_apply_lit((f),(vis),(lit))
#endif
// The effect layer. `fx_play.inc` carries two halves and compiles whichever this
// build asks for (its own header says which): the resident keeps the schedule,
// MOD_FX keeps the shapes.
#if (MOD_CORE || MOD_PART(MOD_FX)) && defined(FFT_COMBAT_FX)
#ifdef FFT_FX_KEEP
static void fx_keep_save(const Feet *f, const u8 *vis);   // fx_keep.inc, after the unit pass
#endif
#include "fx_focus.inc"      // combat-effect focus: campaign/COMBAT_FX.md
#include "fx_play.inc"       // and its schedule and primitives
#ifdef FFT_FX_KEEP
#include "fx_keep.inc"       // ...and the finished picture kept across its frames
#endif
// THE IMAGE'S DOOR, once all three files are in: it draws, it dims, it keeps,
// and it reads nothing of the battle that `ModCtx` does not already carry.
#if !MOD_CORE && MOD_PART(MOD_FX)
u16 mod_entry(u8 op,u8 a)
{
    const FxArgs *A=M.fx_args;
    (void)a;
    if(!A)return 0;
    if(op==250){fx_image(A);return 0;}
    if(op==247)return fx_apply_lit(A->f,A->vis,A->lit);
#ifdef FFT_FX_BAKED
    // The preparation, and whether it released the pool (fx_prep.inc).
    if(op>=251&&op<=253){
        u8 was=fxb_borrowed;
        if(op==251)fx_baked_for(st.abil);
        else if(op==252)fx_bank_borrow();
        else fx_bank_return();
        return (u16)(was&&!fxb_borrowed);
    }
#endif
#ifdef FFT_FX_KEEP
    if(op==249){fx_keep_save(A->f,A->vis);return 0;}
    if(op==248){fx_slide_bg();return 0;}
#endif
    return 0;
}
#endif
#endif
#if MOD_CORE

// The battle cannot start: the RAM its buffers need (RESOURCES op 12 says how much), else a
// missing bank
static void missing_message(void)
{
    draw_rect(0,0,RT_W,RT_H,C_WHITE);
#if defined(FFT_MODULES) && defined(__m68k__)
    if (mod_images[MOD_RESOURCES]) {             // AMS's free RAM in 16-byte units (no ROM calls there)
        mod_call(MOD_RESOURCES, 255, 0); mod_context(MOD_RESOURCES)->desc_size = (u16)(HeapAvail() >> 4);
        if (mod_call(MOD_RESOURCES, 12, (u8)((battle_state ? 1 : 0) | (sbuf ? 2 : 0) | (navbuf ? 4 : 0) | (comp_block ? 8 : 0)))) return;
    }
#endif
    draw_text(4,40,"Missing data",F_SMALL,C_BLACK);
}

void game_render(void)
{
#if defined(FFT_CHAPTER) && defined(FFT_COMPACT_UI)
    if(!battle_state) { missing_message(); return; }
#endif
#ifndef FFT_COMPACT_UI
    u8 ord[UNIT_CAPACITY], vis[UNIT_CAPACITY], i, j, cached, tg;
#ifdef FFT_FX_KEEP
    u8 served = 0;                      // W->bg holds this frame's finished picture
#endif
    s16 n;
    Feet f[UNIT_CAPACITY];
    s16 u, v;
    if(
#ifdef FFT_CHAPTER
       !battle_state||
#endif
       !W||!ugfx||!wgfx||!igfx||!views[st.rot]) {
        missing_message();
#ifdef FFT_CHAPTER
        if(battle_state)
#endif
        { FRAME_END(); }
        return;
    }
#ifdef FFT_CONFIG
    pidle_interrupt();
#endif
#if defined(FFT_CONFIG) || defined(FFT_REACH_CONTOUR)
    if (st.config) {
        config_draw();
#ifdef FFT_CONFIG
        pidle_tick(PIDLE_BUDGET);
#endif
        FRAME_END(); return;
    }
#endif
    if (W &&
#ifdef FFT_CINEMA
        !st.cphase &&
#endif
        (!st.morph_mask && W->hold)) {              // the frame an AI's plan starts keeps the
        W->hold = 0;                                // picture; thinking draws every frame (its
        FRAME_END(); return;                        // steps are spread, AI_THINK_STEPS)
    }
#ifdef FFT_EXPLORATION
#ifdef FFT_CINEMA
    if (st.cphase && st.perspective) { cinema_render(); FRAME_END(); return; }
#endif
    if (st.perspective) { perspective_render(); FRAME_END(); return; }
#endif
#ifdef FFT_CHAPTER
    if (st.open_stage || st.open_fade) { map_render(); FRAME_END(); return; }
#endif
    if (st.mode == M_END && !st.banner && !st.morph_mask
#ifdef FFT_CHAPTER
        &&!(flow_bank&&st.end==END_VICTORY&&st.reward_ready)
#endif
    ) {
#ifdef FFT_CHAPTER
        // The kill's first rendered frame precedes map_update's scene entry.
        // Keep the battlefield visible until the post-battle dialogue has run.
        if(!(flow_bank&&st.end==END_VICTORY&&story_after&&!st.story_done))
#endif
        { draw_end(); FRAME_END(); return; }
    }
    #ifdef FFT_CHAPTER
    if(st.mode==M_EQUIP){equipment_control(3);FRAME_END();return;}
#endif
    if (st.mode == M_STATUS) { draw_status(); FRAME_END(); return; }
    if (st.turn) {                                 // the view it turns to, unpacked meanwhile
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
        frame_stall = 1;
#endif
#ifdef FFT_CONFIG
        ZB(7); render_turn(); ZE(7);
#elif defined(FFT_TEXTURE_PREVIEW)
        ZB(7); if (pbank && preview_ready) preview_turn(); else copy_view(); ZE(7);
#elif defined(FFT_FIXED) && !defined(FFT_TURN_HOLD)
        ZB(7); render_turn(); ZE(7);     // native rotation, independent of perspective cuts
#elif defined(FFT_EXPLORATION)
        copy_view();                            // exploration fits one TI variable: retain the
                                                // old view while the next one unpacks
#else
#ifdef FFT_ROT_IN_BG
        W->bg_ok = W->bg_part = 0;              // draw_turn's scratch is W->bg (RotScratch)
#ifdef FFT_FX_KEEP
        fx_keep_on = 0;
#endif
#endif
        ZB(7); draw_turn(); ZE(7);
#endif
        ZB(8); unpack_view((st.rot + st.turn) & 3); ZE(8);
        FRAME_END(); return;
    }
    for (i = 0, n = 0; i < NUNIT; i++) {           // units back to front, those on screen and
        s16 bx, by;u8 span=16;                     // the frame's cost without the optional work
        u16 fk=unit_feet_key(i,st.rot);
        if (st.unit[i].x >= MAP_W || st.unit[i].z >= MAP_H) {
            f[i].x = f[i].y = 0; f[i].depth = 0;   // removed unit / test injection: no map access
        } else if (st.mode == M_WALK && i == st.sel) f[i] = unit_feet(st.rot, i), W->feet_k[i] = 0;
        else if (W->feet_k[i] == fk) f[i] = W->feet[i];   // kept while it stands
        else { f[i] = W->feet[i] = unit_feet(st.rot, i); W->feet_k[i] = fk; }
        if (st.mode == M_ACT) {                    // visual recoil, or a dodge sideways
            static const s8 dx[4] = { -1, -1, 1, 1 }, dy[4] = { 1, -1, 1, -1 };
            u8 t = (u8)(st.act_t - ACT_HIT), step, up = 0;
            if (hit_flash(i)) { step = t < 6 ? 2 : t < 10 ? 1 : 0; up = step != 0; }
            else step = dodge_slide(i);
            if (step != 255) {
                u8 dir = unit_direction(st.rot, st.atk);
                f[i].x += dx[dir] * step; if (up) f[i].y += dy[dir];
            }
        }
#ifdef FFT_CHAPTER
        if(ko_gfx&&!st.unit[i].hp)span=32;
#endif
        bx = f[i].x - st.camx - (span>>1); by = f[i].y - st.camy - UNIT_FOOT;
        vis[i] = st.unit[i].x < MAP_W &&
#ifdef FFT_CHAPTER
            !unit_airborne(&st.unit[i]) &&
#endif
            bx > -(s16)span && bx < RT_W && by > -UNIT_SH && by - FOE_H < RT_H;
#ifdef FFT_CHAPTER
        if(flow_bank&&st.scene_hide&(1U<<i))vis[i]=0;
#endif
#ifndef __m68k__
        if (!i) { dbg_unit_drawn = dbg_unit_vis = 0; dbg_frame_excused = 0; }
        if (vis[i]) dbg_unit_vis |= 1UL << i;
#endif
        if (vis[i]) {
            const Cover *c = &W->cover[i];
            n += UNIT_K;
#ifdef FFT_CHAPTER
            if(c->bvalid)n-=HUMAN_CACHE_K;    // composed, outlined or plain
#endif
            if (unit_flash(i)) n += 7;
            if (st.mode == M_ACT) {
                if (i == st.atk && blade_pose(i) >= 2) n += 45;
            }
            if (c->x != f[i].x || c->y != f[i].y || c->depth != f[i].depth || c->rot != st.rot) n += COVER_K;
        }
    }
    {   // back to front by depth, then index: an insertion sort from the last frame's order,
        // which rarely changes, makes one pass (from the index order every frame it was ~15k a
        // frame, 2026-12-14); the order is total, so the drawing is the same whatever the start
        u8 a, k;
        if (W->ord_n != NUNIT) { for (k = 0; k < NUNIT; k++) W->ord[k] = k; W->ord_n = (u8)NUNIT; }
        for (i = 0; i < NUNIT; i++) {
            u8 d;
            a = W->ord[i]; d = f[a].depth;
            for (j = i; j > 0; j--) {
                k = W->ord[j - 1];
                if (f[k].depth < d || (f[k].depth == d && k < a)) break;
                W->ord[j] = k;
            }
            W->ord[j] = a;
        }
        for (i = 0; i < NUNIT; i++) ord[i] = W->ord[i];
    }
    if (AIMING(st.mode) && st.tick & 8 && (tg = unit_at_cell(CURSOR_CELL)) && vis[tg - 1]) n += UNIT_K;
    else tg = 0;
#ifdef FFT_FX_KEEP
    // The focus is settled here rather than after the scene, because whether this
    // frame rebuilds the picture at all depends on it -- and so does what it costs.
    fx_schedule(f, vis);
    served = fx_keep_serve(vis);
    if (served == 1) n = UNIT_K;               // the focused unit, and nothing else
    else if (served == 2) {                    // ...or the picture travels, and only the units
        u8 k;                                  // the band reaches have to be drawn again
        n = UNIT_K + SLIDE_K + SAVE_K;
        for (k = 0; k < NUNIT; k++)
            if (vis[k] && !FX_KEEP_LIVE(k) && fx_slide_touches(&f[k])) n += UNIT_K;
    }
    else if (W->fx_sel && !fx_tall()) n += 4 * SAVE_K;   // ...or this frame keeps the picture
#endif
    if (st.morph_mask) n += 20;
    if (st.banner) n += BN_K + DK_K - HUD_K;   // the banner and its shade instead of the HUD
    n += W->upd_k;
#ifdef FFT_REACH_CONTOUR
    if (W->ring_i >= MAP_N) n += W->dov_n;     // the dots drawn again over
                                           // the units (dots_over_units), ~1k each
#endif
    cached = bg_usable()
#ifdef FFT_FX_KEEP
        || served == 2                     // the copy is a memmove away from being current
#endif
        ;
    W->left = (s16)(FRAME_K - BASE_K - n - (cached ? BG_K : VIEW_K));
    // The pending Move spread, a slice a frame. Leaving M_TARGET drops it: `from_who` is
    // already 0, so whatever reads `st.reach` next rebuilds it from scratch.
    // The player's Move: the whole reach now, and its rings in this same frame (ensure_scene
    // does not spread them either), so the frame after the menu already shows them.
    if (W->reach_wait) {
        if (st.mode != M_TARGET) W->reach_wait = 0;
        else reach_force();
    } else if (st.mode == M_MENU) reach_prepare();
#ifdef MOVE_CAM
    else if (move_cam) move_cam = move_step();   // the Move camera, once its reach stands
#endif
    if (st.mode != M_MENU && st.mode != M_TARGET) W->reach_pre = W->pre_idle = 0;
    ZB(6);
    ensure_scene(st.rot);
    ZE(6);
#ifdef FFT_FX_KEEP
    // The scene may have been rebuilt under the slide (another orientation unpacked):
    // what the slide would move is then a picture of the scene before, and the frame has
    // to make the whole thing after all -- units the band test would have skipped and all.
    if (served == 2 && (!W->bg_ok || W->bg_ver != scene_ver || W->bg_x != st.camx)) {
        served = 0; fx_slide_d = 0;
    }
    // ...otherwise the picture travels with the camera, and `screen_scene` below finds a
    // copy that is current again and blits it back for the price of a still frame.
    if (served == 2) fx_slide_bg();
#endif
    if (cached && !bg_usable()) W->left -= VIEW_K - BG_K;
    ZB(3); screen_scene();
#ifdef FFT_SURFACE
    // The map's water and terrain effects, over the scene and under the glints and the
    // units; a kept picture holds them as it holds the glints (surface.inc).
#ifdef FFT_FX_KEEP
    if (!served)
#endif
        surf_frame();
#endif
    // The glints go on whatever the camera does: the cursor pans it at every step, and with
    // them skipped while it moves (and until the kept copy was rebuilt) the water froze
    // as soon as the player moved the cursor (3DS bug 6651b142). They are written after the
    // scene, a few pixels each, within BASE_K.
#ifndef SURF_DARK_WATER
#define SURF_DARK_WATER() 0
#endif
#ifdef FFT_FX_KEEP
    if (!served)              // the glints are IN the kept picture, and stay where they were:
                              // a wash lasts a second or two and the water holding still for it
                              // is what "the picture does not change" means
#endif
    if (!SURF_DARK_WATER())   // a night water effect's dark water carries only its moon/clouds
        draw_glints();
    if (st.banner && !st.morph_mask) bn_shade();                 // (the scenery only: the units stay bright)
    ZE(3);
    ZB(4);
#ifdef FFT_ACTOR_BANK
    render_poses=0;
#ifdef FFT_FX_KEEP
    // Only the focused unit's pose is wanted while the picture is kept: the others
    // hold theirs, so decoding a new one for them would be work thrown away.
    // ...and ALSO on the frames the picture cannot be kept. Meteor's camera pans,
    // which invalidates the kept picture every frame it moves, and those frames
    // were then paying for thirteen new poses on top of the full rebuild. The
    // concession is the one the kept picture already makes and the one the wash
    // makes bearable: during a wash the units that are not in the action hold
    // their pose. The two the action concerns keep animating.
    if (served || W->fx_sel) {
        actor_show(vis, st.atk); actor_show(vis, st.tgt); W->actor_budget = 0;
        pose_go = (u16)(1U << st.atk | 1U << st.tgt | 1U << st.act);
    }
    else
#endif
    actor_animate(vis, f);
#endif
#if defined(FFT_COMBAT_FX) && !defined(FFT_FX_KEEP)
    // The focus has to be settled before the units are drawn, because on a cut-away only
    // the two the action concerns are drawn at all.
    fx_schedule(f, vis);
#endif
#ifdef FFT_FX_KEEP
    // Whether fx_keep_draw will draw the action's two units after this pass
    // (the same test as its call below). Only then may the pass leave them out:
    // skipped on every frame, the last attacker and target were never drawn
    // between actions -- Ramza, unit 0, from the first frame of the battle
    // (st.atk = st.tgt = 0), then whoever acted last (QA.md B16).
    u8 keep_draws_live = (u8)(fx_keep_wants() && !fx_tall());
#ifndef __m68k__
    dbg_frame_excused = (u8)(served != 0);
#endif
#endif
#if defined(FFT_COMBAT_FX) && !defined(__m68k__)
    if (W->fx_sel && fx_tall()) dbg_frame_excused = 1;
#endif
    for (i = 0; i < NUNIT; i++) {
        u8 k = ord[i];
        Cover *c = &W->cover[k];
        if (!vis[k]) continue;                     // off screen
        if (c->x != f[k].x || c->y != f[k].y || c->depth != f[k].depth || c->rot != st.rot
#ifdef FFT_CHAPTER
            ||((c->r0&128)&&(!ko_gfx||!monster_ko_active(k)))
#endif
        ) {
#ifdef FFT_CHAPTER
            if(c->bvalid)c->bvalid=0;           // the human's composed rows used the old cover
#endif
            c->x = f[k].x; c->y = f[k].y; c->depth = f[k].depth; c->rot = st.rot;
            cover(c->cm, f[k].x, f[k].y, f[k].depth);
            c->wet = unit_in_water(k);
            for (c->r0 = 2; c->r0 <= UNIT_SH - 3 && !c->cm[c->r0]; c->r0++) ;
            for (c->r1 = UNIT_SH - 3; c->r1 >= c->r0 && !c->cm[c->r1]; c->r1--) ;
        }
#ifdef FFT_COMBAT_FX
        if (W->fx_sel && fx_tall() && k != st.atk && k != st.tgt) continue;
#endif
#ifdef FFT_FX_KEEP
        // Served: the kept picture has them all. Composing: all but the focused one,
        // which fx_apply draws after the dimming and which must not be baked.
        // Sliding: the picture carries them all too, except where the band came in.
        if (served == 1 || (keep_draws_live && FX_KEEP_LIVE(k))) continue;
        if (served == 2 && !fx_slide_touches(&f[k])) continue;
#endif
        if (st.mode == M_ACT && k == st.atk) draw_weapon(f[k].x, f[k].y, k, f[k].depth);
        draw_unit_covered(f[k].x - st.camx, f[k].y - st.camy, st.rot, k, c);
    }
    if (tg) {                                  // the aimed unit over the others, every other 8
        tg--;                                  // frames: it blinks when one stands in front
        draw_unit_covered(f[tg].x - st.camx, f[tg].y - st.camy, st.rot, tg, &W->cover[tg]);
    }
#ifdef FFT_ACTOR_BANK
    render_poses=0;
    // 32 for every miss priced a flipped pose and a plain one the same. Measured under
    // ti-cycles: 19,083 cycles plain, 45,016 flipped (campaign/RENDER_OPTIMIZATION.md).
    // A flat 32 withheld ~13k of optional HUD work on the 95.7% of battle decodes that
    // are plain, and under-reserved by 13k on the rest.
    W->left-=(s16)(W->actor_misses*ACTOR_MISS_K+W->actor_mirror*ACTOR_FLIP_K);
#endif
#ifdef FFT_FX_KEEP
    if (fx_keep_wants() && !fx_tall()) {
        if (served != 1) fx_keep_save(f, vis);   // every unit but the two in the action
        fx_keep_draw(f, vis);                // ...which are drawn here, then dimmed
    }
#endif
#ifdef FFT_COMBAT_FX
    {                                      // the picture is finished: it is dimmed unless
        if (fx_apply(f, vis)) W->left -= FX_DARK_K;   // the cut-away made that pointless,
        if (W->fx_sel) fx_play(f, vis);    // the focus kept bright and the primitive drawn.
#if defined(FFT_FX_BAKED) && defined(FFT_FX_KEEP)
        // ...and the victim once more, ON TOP of it. A baked effect is a solid
        // shape that covers the unit it is happening to -- Stasis Sword's pillar
        // left a one-pixel sliver of the soldier showing beside it, which read as
        // a stray rod. The rows are already composed in the blit cache, so this
        // is one more cached blit and nothing else.
#ifdef FFT_FX_FRONT
        // The victim drawn ON TOP of the effect. It was added so that no sliver of
        // the soldier showed beside the pillar, and it reads worse than the sliver
        // did: a grey silhouette with its own outline punched through the middle of
        // the ice. Off by default; the effect covers what it covers.
        if (W->fx_sel) fx_keep_draw_focus(f, vis);
#endif
#endif
    }
#endif
    ZE(4); ZB(5);
#ifdef FFT_CHAPTER
#ifndef SURF_RAINING
#define SURF_RAINING() 0
#endif
#ifndef SURF_ACTIVE
#define SURF_ACTIVE() 0
#endif
    // the surface effects' draw decides (surface_pick.inc: the scenario's rain is its forced
    // weather, rain.inc only without a falling effect of its own); without the layer, the
    // scenario's rain unless the Settings force another weather. Over the units, under the
    // menus. The picture only: State.weather stays the scenario's for the rules
    if (SURF_ACTIVE() ? SURF_RAINING() : RAIN_ON() && !FX_OPT_WEATHER(st.fx_opt)) rain_draw(st.tick);
    if(st.mode==M_END&&flow_bank&&st.end==END_VICTORY&&st.reward_ready&&st.story_done) {
        draw_end();ZE(5);FRAME_END();return;
    }
#endif
#ifdef FFT_CHAPTER
    weapon_effect();
#endif
    // the cursor, above everything (blinking), dashed behind the scenery
    dst_screen(st.camx, st.camy);
#ifdef FFT_REACH_CONTOUR
    dots_over_units();                  // the Move's dots a unit stands in front of
#endif
    view_of(st.rot, st.cx, st.cz, &u, &v);
#ifdef FFT_CHAPTER
    if(area_impact_root()&&W->area_impact.centre<MAP_N&&
       st.act_t>=ACT_BLOW&&st.act_t<ACT_HIT+FLASH_FRAMES){
        Marker mk;u16 centre=W->area_impact.centre;u8 white=(st.act_t&4)!=0;
        marker(st.rot,(u8)centre,white,&mk);
        blit24(mk.x,mk.y,mk.rows,mk.l,mk.d,cursor_mask(&mk,centre|(white?0:0x1000)));
    }
#endif
    if (st.mode == M_ACT && st.act_t >= ACT_HIT) draw_number();
    if (st.mode == M_FACE) draw_arrows();
    // During AI thinking the active-unit pointer identifies the actor. The
    // tile cursor returns when the plan is shown; a new turn already spends
    // its frame on the clock, camera and unit covers.
    else if (!st.banner && !st.morph_mask && st.ai != AI_THINK && st.mode != M_ACT && (st.tick & 8 || RINGS(st.mode)) && !(st.deny & 4)
#ifdef FFT_SOURCE_CAMERA
        && map_tiles[CURSOR_CELL].walk
#endif
    ) {
        Marker mk;
        u32 fl[24];                            // alive through blit24, including return from inspection
        u8 c = (u8)(CURSOR_CELL), ring = RINGS(st.mode);
        // Off a Move reach's tiles it is the free cursor again, white and blinking, so a tile
        // Move cannot reach reads at a glance (3DS KCK_01).
        if (st.mode == M_TARGET && st.reach[c] == 0xFF) { if (!(st.tick & 8)) goto no_cursor; ring = 0; }
        marker(st.rot, c, !ring, &mk);
        if (ring && !AIMING(st.mode)) {         // over the rings: the tile as their inverse
                                                // (the user's pick over a checkerboard): black,
            for (n = 0; n < mk.rows; n++)       // a white edge; when aiming the plain ring
                fl[n] = mk.m[n] & ~mk.l[n];     // (white, a black edge) over the black ones
            mk.l = mk.d = fl;
        }
        blit24(mk.x, mk.y, mk.rows, mk.l, mk.d, cursor_mask(&mk, (u16)(c | ring << 12)));
    }
no_cursor:
    if (vis[st.act] && ACTIVE_UP()) draw_active(&f[st.act]);
    if (st.banner && !st.morph_mask) bn_draw(); else if (!st.morph_mask) draw_hud();
    ZE(5);
    // Prepare at most one swing phase after ordinary UI work during each wind-up
    // frame. Fast-forward may expose any of the three phases first.
    if (st.mode == M_ACT && st.act_t < ACT_BLOW && blade_pose(st.atk) == 1 && W->left >= 0) {
        u8 slot;
        for (slot = 0; slot < 3; slot++) {
            u8 pose = weapon_pose(st.atk, slot + 2);
            if (W->blade_k[slot] != wgfx[WEAPON_INDEX + pose] + 1) {
                weapon_frame(pose, slot); W->left -= 25; break;
            }
        }
    }
    if (st.ai == AI_THINK && !st.banner && !st.morph_mask) {      // the camera settled: thinking may
        s16 tx, ty;                                                  // take the frames (game_render
        cam_target(&tx, &ty);                                        // draws one in four)
        if (tx == st.camx && ty == st.camy) W->frz = 1;
    }
#ifdef FFT_CONFIG
    if(W->left>=60) pidle_tick(48);
#endif
    FRAME_END();
#endif
}

#ifdef FFT_CHAPTER
#include "rules.inc"
#endif
#ifdef FFT_CHAPTER
#include "opening/opening.inc"
#endif
#endif
#if !MOD_CORE && (MOD_PART(MOD_BEATS) || MOD_PART(MOD_STAGE)) && defined(FFT_CHAPTER)
#include "opening/opening.inc"                  // its beats only (MOD_PART there)
#endif
#if (MOD_PART(MOD_SAVE) || MOD_PART(MOD_PARTY)) && defined(FFT_CHAPTER)
#include "save.inc"
#endif

#if !MOD_CORE && MOD_PART(MOD_MOVEMENT)
static const s8 dir_x[4]={1,-1,0,0},dir_z[4]={0,0,1,-1};
#define EDGE_ROW(id) (W->eg+((u16)(id)<<W->edge_shift))
#include "movement_runtime.inc"
#include "movement_edges.inc"
#include "tactical_path.h"
#include "reach_menu.inc"
#include "path_menu.inc"
#include "skill_range.inc"
#include "aim_menu.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==10)return aim(M.cast_ability);
    if(op==9){movement_profile();return 0;}
    if(op==12){movement_ready(a);return 0;}
    if(op==13)return movement_poll(a);
    if(op==8){compute_reach(M.cast_actor);return 0;}
    if(op==14)return compute_reach_begin(M.cast_actor);
    if(op==15)return compute_reach_step(M.cast_actor,a);
    if(op==7)return make_path_cell(M.cast_actor,M.cast_ref);
    if(op==5){skill_range(st.formula.actor,st.formula.ability);return 0;}
    if(!op){W->move_kind=0;edges((u8)M.cast_ability);return 0;}
    movement_prepare(a);return 0;
}
#endif

#if defined(FFT_CHAPTER) && (MOD_PART(MOD_EQUIPMENT))
#if !MOD_CORE
#include "rewards.inc"
#include "equipment_runtime.inc"
#include "combat_response.inc"
#include "reaction_self.inc"
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#include "choice_menu.inc"
#endif
#include "equipment_ui.inc"
static void equipment_local_control(u8 op)
{
    if(op==1){if(equipment_ready(st.act)){if(W->edge_phase){W->edge_phase=0;W->ej=255;}memcpy(W->ai_tt,st.unit[st.act].eq,5);W->status_i=0;W->pan_ok[0]=W->pan_ok[1]=W->pan_n[0]=W->pan_n[1]=0;st.mode=M_EQUIP;st.status_col=st.sub=0;}}
    if(op==2)equipment_input();
    if(op==3)equipment_draw();
}
#if MOD_CORE
static void equipment_control(u8 op){equipment_local_control(op);}
#else
u16 mod_entry(u8 op,u8 a)
{
    if(!op){equipment_rebuild_pending();return 0;}
    if(op==4)return movement_post(a);
    if(op==5)return equipment_commit(a,W->ai_tt);
    if(op==6){combat_response_launch();return 0;}
    if(op==7){reaction_self_launch(6);return 0;}
    equipment_local_control(op);return 0;
}
#endif
#endif

#if !MOD_CORE && MOD_PART(MOD_COMBAT)
#include "magic_prepare.inc"
#include "hamedo.inc"
#include "command_effect.inc"
u16 mod_entry(u8 op,u8 a)
{
    (void)op;(void)a;
    return command_effect(st.formula.actor,st.formula.target,st.formula.ability);
}
#endif

#if !MOD_CORE && MOD_PART(MOD_NATURE)
#include "nature_runtime.inc"
#include "discovery_move.inc"
#include "reaction_live.h"
#include "traps.inc"
#include "mime_runtime.inc"
u16 mod_entry(u8 op,u8 a)
{
 u8 i;
 if(op==9)return mime_next();
 if(op==0){nature_hit_commit();W->nature_pending&=(u16)~3;return 0;}
 if(op==1){monster_refresh();return 0;}
 if(op==3)return discovery_find(a,(u8)st.formula.roll);
 if(op==4)return trap_apply(a,(u8)CD(SOURCE_MAP));
 if(op==6)return (u16)math_targets(st.formula.actor,(u8)st.formula.roll);
 if(op==5){AreaAi *q=&W->area_ai;memset(q,0,sizeof *q);q->next=1;
  for(i=0;i<16;i++)q->math_mask[i]=math_filters(st.act,i)?(u16)math_targets(st.act,i):0;
  W->ai_k=7;return 0;}
 return 0;
}
#endif

#if !MOD_CORE && MOD_PART(MOD_RESOURCES)
#include "chapter_validate.h"
#define ugfx (M.chapter_ugfx)
#include "chapter_files.inc"
#undef ugfx
#include "bootstrap_files.inc"
#include "scene_buffer.inc"
#include "objective_load.inc"
#include "guest_load.inc"
#include "reward_prepare.inc"
// The battle could not start (op 12; held: 1 State, 2 the view/scene/cache blocks, 4 the map
// envelope, 8 the companion's block; M.desc_size: AMS's free RAM / 16, read by the resident): "Not enough RAM" when that
// free RAM and the blocks held are less than the battle allocates (BATTLE_RAM_BYTES), so a user
// knows how much to free. 0: a bank is missing instead.
static u8 ram_message(u8 held)
{
    u32 have = ((u32)M.desc_size << 4) + (held & 1 ? BATTLE_STORAGE_BYTES : 0)
        + (held & 4 ? NAV_ENVELOPE : 0) + (held & 8 ? COMPANION_RAM : 0)
        + (held & 2 ? BATTLE_RAM_BYTES - BATTLE_STORAGE_BYTES - NAV_ENVELOPE - COMPANION_RAM : 0);
    char s[32];                                 // (no initializer: a module has no memcpy)
    const char *t = "need ";
    u8 n = 0, i;
    if (have >= BATTLE_RAM_BYTES) return 0;
    for (i = 0; i < 2; i++) {                   // "need N KB, free N KB"
        u16 v = i ? (u16)(have >> 10) : (u16)((BATTLE_RAM_BYTES + 1023) >> 10), d = 10000;
        while (*t) s[n++] = *t++;
        while (d > v && d > 1) d /= 10;
        for (; d; d /= 10) s[n++] = (char)('0' + v / d % 10);
        t = i ? " KB" : " KB, free ";
    }
    while (*t) s[n++] = *t++;
    s[n] = 0;
    draw_text(4, 34, "Not enough RAM", F_SMALL, C_BLACK);
    draw_text(4, 44, s, F_SMALL, C_BLACK);
    return 1;
}
u16 mod_entry(u8 op,u8 a)
{
    if(op==12)return ram_message(a);
    if(op==13)return bootstrap_files();         // cold start: allocations, shared banks
    if(op==14)return cj_valid(common,M.desc_size);
    if(op==17){prepare_rewards();return 0;}
    if(op==18){setup_glyphs();return 0;}
    if(op==19){grid_tables();return 0;}
    if(op==20){chapter_grid();return 0;}
    if(op==16)return guest_load(a);
    if(op==15)return objective_load(a);
    if(op==11)return (u8)chapter_route(a);
    if(op==10){const SceneBuffer *request=M.scene_request;char letter=chapter_route(a);
        u16 offset=letter?chapter_files(letter):0;
        return offset&&scene_replace(request,2U*SC_PLANE,monster_shift_slots())?offset:0;}
    return 0;
}
#endif
