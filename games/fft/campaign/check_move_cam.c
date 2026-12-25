// THE MOVE CAMERA (Settings' Camera row, "dynamic", the default; 3DS report 6e0c6cf3: "the
// unit fully hidden"): the player's Move, its reach whole, turns to the view showing the most
// of its markers (ai_camera.inc move_step), counted from the map descriptor's MOVE_SEEN table
// (water_dump.c computes it at extraction).
//
// On Orbonne (door 101) and Gariland (door 261):
//  - the table: every tile's bit in every view it ships is the rings' own rule (ring_marker's
//    dot, ring_most_hidden) on that view's scene as the game composes it (ensure_scene);
//  - the acting unit on every free standable tile with its own Move reach, from every
//    starting view: move_step keeps the view unless another shows MOVE_GAIN markers more,
//    and then turns to the view showing the most (ties: a quarter turn before a half one),
//    in one call, without touching the depth on screen (vbuf).
// Then the game itself: Ramza's first Move at Orbonne does not turn to the tower's view (the
// map's heights alone picked it); Move opened on a tile where another view shows more turns
// the camera there and draws the rings in it; "Camera: actions only" and "still" keep the
// view. Images: SHOT=prefix writes before/after PNGs.
#include <stdio.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }

#define POS_MAX 256
static u8 reach_of[POS_MAX][MAP_NMAX], seen[POS_MAX][4];
static u16 pos_cell[POS_MAX];
static u8 depth_copy[VIEW_BYTES];

static u8 count_view(u16 p, u8 q)
{
    u16 c;
    u8 n = 0;
    for (c = 0; c < MAP_N; c++) {
        Marker mk;
        if (reach_of[p][c] == 0xFF || unit_at_cell((u8)c)) continue;
        if (ring_marker(q, (u8)c, &mk) && !ring_most_hidden(&mk)) n++;
    }
    return n;
}

static u16 tc_cell = 0xFFFF; static u8 tc_from, tc_to;
static u16 hc_cell = 0xFFFF, hc_door; static u8 hc_from, hc_to;   // and one where it is a half turn
static s8 turn_max; static u8 turn_frames;               // open_move: the turn it played   // a Gariland tile and view where Move turns

static void map_sweep(u16 door, const char *map)
{
    static const u8 turn_of[4] = { 0, 1, 3, 2 };
    const u8 *t;
    u8 a, q;
    u16 home, c, n = 0, p, turns = 0, gained = 0, kept = 0, gap = 0, bits = 0, wrong = 0;
    sw_init(door);
    check("the battle opens on a turn menu", st.mode == M_MENU);
    check("the map has its Move camera table", CD(MOVE_SEEN) != 0);
    t = cdesc + CD(MOVE_SEEN);
    st.mode = M_TARGET; st.reach_contour = REACH_DOTS;   // the Move's dots (water_dump.c)
    a = st.act; home = UNIT_CELL(&st.unit[a]);
    for (c = 0; c < MAP_N && n < POS_MAX; c++) {    // every free standable tile, its reach
        if (!map_tiles[c].walk || (unit_at_cell((u8)c) && c != home)) continue;
        unit_place(&st.unit[a], (u8)c);
        compute_reach(a);
        memcpy(reach_of[n], st.reach, MAP_N); pos_cell[n++] = c;
    }
    for (q = 0; q < 4; q++) {                      // each view's scene as the game composes it
        if (!views[q]) continue;
        st.rot = q; ensure_scene(q);
        if (vbuf_rot != q) { check("the view's depth unpacked", 0); return; }
        for (c = 0; c < MAP_N; c++) {              // the table against the rings' rule
            Marker mk;
            u8 truth = ring_marker(q, (u8)c, &mk) && !ring_most_hidden(&mk);
            u8 bit = (u8)((c & 1 ? t[c >> 1] >> 4 : t[c >> 1]) >> q & 1);
            checks++; bits += truth;
            if (bit != truth) { wrong++; failures++; if (wrong < 6) printf("FAIL %s tile %u view %u: table %u, the depth says %u\n", map, c, q, bit, truth); }
        }
        for (p = 0; p < n; p++) { unit_place(&st.unit[a], (u8)pos_cell[p]); seen[p][q] = count_view(p, q); }
    }
    for (p = 0; p < n; p++) {
        u8 r0;
        unit_place(&st.unit[a], (u8)pos_cell[p]);
        memcpy(st.reach, reach_of[p], MAP_N);
        for (r0 = 0; r0 < 4; r0++) {               // every view the Move may open in
            u8 best = r0, r, want, m = 0;
            u16 used;
            if (!views[r0]) continue;
            for (r = 1; r < 4; r++) {
                u8 v = (u8)((r0 + turn_of[r]) & 3);
                if (views[v] && seen[p][v] > seen[p][best]) best = v;
            }
            if (seen[p][best] < seen[p][r0] + MOVE_GAIN) best = r0;
            if (door == 261 && tc_cell == 0xFFFF && ((best - r0) & 3) % 2 && seen[p][best] >= seen[p][r0] + 4)
                { tc_cell = pos_cell[p]; tc_from = r0; tc_to = best; }   // the game's case below
            if (hc_cell == 0xFFFF && ((best - r0) & 3) == 2)
                { hc_cell = pos_cell[p]; hc_door = door; hc_from = r0; hc_to = best; }
            st.rot = r0; ensure_scene(r0);
            used = (u16)(SC_H * sizeof(DepthRow) + 4UL * vplane);   // the depth's own bytes
            memcpy(depth_copy, vbuf, used);
            st.want = 0xFF; st.ai = AI_OFF;
            W->reach_wait = 0; W->ring_i = MAP_N;  // the reach stands (reach_open, render)
            checks += 2;
            if (move_step()) { failures++; printf("FAIL %s tile %u view %u: not done in one call\n", map, pos_cell[p], r0); }
            if (vbuf_rot != r0 || memcmp(depth_copy, vbuf, used)) { failures++; printf("FAIL %s tile %u view %u: the depth on screen touched\n", map, pos_cell[p], r0); }
            want = (u8)((r0 + st.turn) & 3);           // the turn move_step started (or none)
            check("move_step: a turn of its own, st.want untouched", st.want == 0xFF);
            st.want = 0xFF; st.turn = 0; st.turn_t = 0;
            checks++;
            if (want != best) {
                failures++;
                if (failures < 10) printf("FAIL %s tile %u view %u: move_step %u, the depth says %u (%u %u %u %u)\n",
                    map, pos_cell[p], r0, want, best, seen[p][0], seen[p][1], seen[p][2], seen[p][3]);
            }
            if (want != r0) { turns++; gained += seen[p][want] - seen[p][r0]; continue; }
            kept++;
            for (r = 0; r < 4; r++) if (views[r] && seen[p][r] > m) m = seen[p][r];
            if (m - seen[p][r0] > gap) gap = (u16)(m - seen[p][r0]);
        }
    }
    unit_place(&st.unit[a], (u8)home);
    printf("move-cam %s: table %u tiles x views, %u dots seen, %u wrong; %u tiles, every view: %u turns (+%u markers seen in all), %u kept (at most %u fewer than the best)\n",
        map, MAP_N, bits, wrong, n, turns, gained, kept, gap);
}

// The game itself on door's battle: Move opened from cell (MAP_N: where the unit stands) in view
// from (0xFF: the battle's), the Camera row at v (0 dynamic, 1 actions only, 2 still); the view
// once the rings stand in it, 0xFF: no rings
static u8 open_move(u16 door, u16 cell, u8 from, u8 v, const char *shot)
{
    u16 g;
    char f[256];
    sw_init(door);
    if (cell < MAP_N) { unit_place(&st.unit[st.act], (u8)cell); cursor_place((u8)cell); }
    if (from != 0xFF) { st.rot = from; hl_seq++; }
    st.want = st.prot = 0xFF;
    st.scenery = (u8)((st.scenery & ~SCENERY_CAM_STILL) | (v == 2 ? SCENERY_CAM_STILL : 0));
    st.dbg = (u8)((st.dbg & ~CAM_NO_MOVE) | (v == 1 ? CAM_NO_MOVE : 0));
    for (g = 0; g < 4; g++) step(0);
    st.menu = MN_MOVE; step(K_ENTER); step(0);
    if (shot) { sprintf(f, "%s-before.png", shot); sw_write_png(f, 2); }
    turn_max = 0; turn_frames = 0;
    for (g = 0; g < 120 && (move_cam == MOVE_CAM_ASK || st.turn || st.want != 0xFF || W->ring_i < MAP_N || g < 2); g++) {
        step(0);
        if (st.turn) { turn_frames++; if (st.turn > turn_max || -st.turn > turn_max) turn_max = st.turn < 0 ? (s8)-st.turn : st.turn; }
    }
    if (shot) { sprintf(f, "%s-after.png", shot); sw_write_png(f, 2); }
    return st.mode == M_TARGET && W->ring_i >= MAP_N && !st.turn ? st.rot : 0xFF;
}

int main(void)
{
    const char *shot = getenv("SHOT");
    char f[256];
    u8 r, r0;
    map_sweep(101, "orbonne");
    map_sweep(261, "gariland");

    sw_init(101); r0 = st.rot;
    if (shot) sprintf(f, "%s-orbonne", shot);
    r = open_move(101, MAP_N, 0xFF, 0, shot ? f : RT_NULL);
    printf("move-cam game: Orbonne, Ramza's first Move in view %u: view %u\n", r0, r);
    check("Orbonne's first Move: not the tower's view", r != 0);
    check("...and the rings drawn in the view it stands in", r != 0xFF);

    check("Gariland has a tile where a quarter turn shows 4 markers more", tc_cell != 0xFFFF);
    if (tc_cell != 0xFFFF) {
        if (shot) sprintf(f, "%s-gariland", shot);
        r = open_move(261, tc_cell, tc_from, 0, shot ? f : RT_NULL);
        printf("move-cam game: Gariland tile %u, Move opened in view %u: view %u (the depth's best %u)\n", tc_cell, tc_from, r, tc_to);
        check("dynamic: Move turns to the best view, its rings drawn there", r == tc_to);
        check("...and the view stays turned", st.want == 0xFF && st.prot == 0xFF);
        {                                          // and the cursor answers the arrows there
            static const u32 arrow[4] = { K_UP, K_RIGHT, K_DOWN, K_LEFT };
            u8 c0 = st.cursor_cell, k, moved = 0, g;
            for (k = 0; k < 4 && !moved; k++) {
                step(arrow[k]); for (g = 0; g < 8; g++) step(0);
                moved = st.cursor_cell != c0;
                printf("move-cam game: arrow %u: cursor %u -> %u, mode %u turn %u want %u\n", k, c0, st.cursor_cell, st.mode, st.turn, st.want);
            }
            check("...where the arrows move the cursor", moved);
        }
        {   // the player's own rotation wins (3DS report 3a0d79f3): the view turned by hand to
            // tc_from, Move opened at once keeps it, and so does a Move reopened; the next
            // turn's Move has its camera again
            u8 g, back;
            sw_init(261); unit_place(&st.unit[st.act], (u8)tc_cell); cursor_place((u8)tc_cell);
            st.rot = (u8)((tc_from + 3) & 3); hl_seq++; st.want = st.prot = 0xFF;
            for (g = 0; g < 4; g++) step(0);
            step(K_F1); for (g = 0; g < 12; g++) step(0);
            check("by hand: [F1] turned the view", st.rot == tc_from && !st.turn);
            for (back = 0; back < 2; back++) {
                st.menu = MN_MOVE; step(K_ENTER);
                for (g = 0; g < 60; g++) step(0);
                check("by hand: Move keeps the player's view", st.mode == M_TARGET && st.rot == tc_from);
                step(K_ESC); for (g = 0; g < 4; g++) step(0);
            }
            turn_start();
            check("by hand: the next turn's Move has its camera again", move_cam == 0);
        }
        check("actions only: Move keeps the view", open_move(261, tc_cell, tc_from, 1, RT_NULL) == tc_from);
        check("still: Move keeps the view", open_move(261, tc_cell, tc_from, 2, RT_NULL) == tc_from);
    }
    // A half turn is ONE animated pass, as long as an [F1] quarter turn (2026-12-20: the
    // user's cheaper Move turn): one view decoded, not the side view on the way.
    check("a map with a tile where Move turns a half turn", hc_cell != 0xFFFF);
    if (hc_cell != 0xFFFF) {
        u8 f1 = 0, g;
        r = open_move(hc_door, hc_cell, hc_from, 0, RT_NULL);
        printf("move-cam game: half turn on door %u tile %u, view %u -> %u (best %u), turn %d over %u frames\n", hc_door, hc_cell, hc_from, r, hc_to, turn_max, turn_frames);
        check("half turn: the best view, its rings drawn there", r == hc_to);
        check("...in one pass (st.turn 2)", turn_max == 2);
        st.mode = M_BROWSE; step(K_F1);
        for (g = 0; g < 30 && st.turn; g++) { f1++; step(0); }
        printf("move-cam game: an [F1] quarter turn: %u frames\n", f1);
        check("...no more frames than an [F1] quarter turn", turn_frames <= f1 + 1 && f1 > 0);
    }
    printf("move-cam failures %u checks %u\n", failures, checks);
    return failures != 0;
}
