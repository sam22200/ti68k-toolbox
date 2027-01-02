// THE MOVE'S DOTS READ ON THE FINISHED SCREEN, in every view (user 2026-12-14, Orbonne).
//
// Ramza's Move at Orbonne showed three faults on the 3DS, all from what is drawn after or
// over a dot: tiles behind Agrias and Gafgarion carried no mark at all (the units, drawn
// after the scene, covered their dots), one of them under Gafgarion's head; and a terrace
// in plain sight carried inverted dots, because a hidden tile below it lands in the same
// screen column and its inverted dot, drawn later in map order, covered the visible one.
//
// Built with the shipping effect flags. For every view of Orbonne (door 101) and Gariland
// (door 261), the player's Move is opened and every reach dot is read on the screen, on
// the pixels it owns (the dots overlap in a screen column: the nearest one is the one to
// see), outside the bottom-left plate, the unit tiles, the cursor and the active pointer:
//  - each owned pixel is the dot, plain or inverted, never something else (a mark seen);
//  - a dot the scenery hides is inverted (ring_most_hidden, the rings' own depth rule);
//  - a dot the scenery leaves visible, with no unit's box over it, is plain.
// A dot with a unit in front of it may be either, by how much of it the unit covers.
// The diamond above an enemy, the status and the countdown stay whole over the dots (the user's
// report 9c46f374, 2027-01-01): drawn once more, they change nothing on the screen.
// The list of dots drawn again over the units (fft.c dot_under_units) must not fill up.
// The rain (Settings' weather, the picture only) and the water's glints are turned off: their
// streaks and dashes cross the dots, on purpose.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, dots, marks, failures;
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void press(u32 k) { step(k); step(0); step(0); step(0); }
static void fail(const char *map, u8 rot, u16 i, const char *why, unsigned a, unsigned b)
{
    failures++;
    if (failures <= 20) printf("FAIL %s view %u tile %u (%u,%u): %s (%u, %u)\n", map, rot, i, TILE_X[i], TILE_Z[i], why, a, b);
}

static u16 own[RT_H][RT_W];

// The pixels of unit k's markers: what drawing them on a white and on a black screen leaves alike.
static u8 mark[RT_H][RT_W];
static u8 markers_of(u8 k)
{
    static u8 kept[2][(RT_PBYTES * RT_H)], got[2][RT_H][RT_W];
    const Cover *c = &W->cover[k];
    u8 pass, x, y, any = 0;
    if (c->up == UP_NONE) return 0;
    memcpy(kept[0], rt_light, (RT_PBYTES * RT_H)); memcpy(kept[1], rt_dark, (RT_PBYTES * RT_H));
    for (pass = 0; pass < 2; pass++) {
        memset(rt_light, pass ? 255 : 0, (RT_PBYTES * RT_H)); memset(rt_dark, pass ? 255 : 0, (RT_PBYTES * RT_H));
        draw_unit_markers(c->x - st.camx, c->up, k);
        for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++) got[pass][y][x] = sw_level(x, y);
    }
    memcpy(rt_light, kept[0], (RT_PBYTES * RT_H)); memcpy(rt_dark, kept[1], (RT_PBYTES * RT_H));
    for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++) {
        mark[y][x] = got[0][y][x] == got[1][y][x] ? got[0][y][x] + 1 : 0;
        any |= mark[y][x];
    }
    return any;
}

static void view(const char *map)
{
    static u16 tiles[256];
    static Marker mks[256];
    u16 n = 0, i, a, b;
    Feet f[UNIT_CAPACITY];
    u8 k;
    for (k = 0; k < NUNIT; k++) f[k] = unit_feet(st.rot, k);
    for (i = 0; i < MAP_N; i++) {
        if (st.reach[i] == 0xFF || unit_at_cell((u8)i)) continue;
        ring_marker(st.rot, (u8)i, &mks[n]);
        tiles[n++] = i;
    }
    for (a = 1; a < n; a++)                         // nearest last: depth order, by insertion
        for (b = a; b > 0 && mks[b - 1].depth > mks[b].depth; b--) {
            Marker m = mks[b]; u16 t = tiles[b];
            mks[b] = mks[b - 1]; tiles[b] = tiles[b - 1]; mks[b - 1] = m; tiles[b - 1] = t;
        }
    for (a = 0; a < RT_H; a++) for (b = 0; b < RT_W; b++) own[a][b] = 0xFFFF;
    for (a = 0; a < n; a++) {
        s16 r, c;
        for (r = 0; r < 4; r++) for (c = 0; c < 8; c++) {
            s16 x = mks[a].x + 8 + c - st.camx, y = mks[a].y + r - st.camy;
            if ((dot[r] & (0x00800000UL >> c)) && x >= 0 && y >= 0 && x < RT_W && y < RT_H) own[y][x] = a;
        }
    }
    {                                               // the cursor, drawn over everything
        Marker cm; s16 r, c;
        marker(st.rot, (u8)CURSOR_CELL, 0, &cm);
        for (r = 0; r < cm.rows; r++) for (c = 0; c < 24; c++) {
            s16 x = cm.x + c - st.camx, y = cm.y + r - st.camy;
            if ((cm.m[r] & (0x80000000UL >> c)) && x >= 0 && y >= 0 && x < RT_W && y < RT_H) own[y][x] = 0xFFFE;
        }
    }
    {                                               // ...and the active unit's pointer
        s16 x0 = f[st.act].x - 8 - st.camx, y1 = f[st.act].y - UNIT_FOOT + 1 - st.camy, x, y;
        for (y = y1 - ACTIVE_H - 3; y < y1; y++) for (x = x0; x < x0 + 16; x++)
            if (x >= 0 && y >= 0 && x < RT_W && y < RT_H) own[y][x] = 0xFFFE;
    }
    for (k = NUNIT; k--;) {                         // ...and what stands above the heads, the
        unsigned x, y, over = 0, lost = 0;          // last one drawn first (not under the plate)
        if (!markers_of(k)) continue;
        for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++)
            if (mark[y][x] && own[y][x] < n && (y < PANEL_Y - 7 || x >= 80)) { over++; lost += sw_level(x, y) != mark[y][x] - 1; own[y][x] = 0xFFFD; }
        if (!over) continue;
        marks++; checks++;
        if (lost) fail(map, st.rot, k, "a dot over the signs above this unit: pixels shared, lost", over, lost);
    }
    for (a = 0; a < n; a++) {
        const Marker *mk = &mks[a];
        s16 r, c;
        unsigned owned = 0, plain = 0, inverted = 0;
        u8 hidden = ring_most_hidden(mk), unit_over = 0;
        for (k = 0; k < NUNIT; k++) {
            s16 dx = mk->x + 8 - f[k].x, dy = mk->y - f[k].y;
            if (st.unit[k].x < MAP_W && dx > -17 && dx < 9 && dy > -UNIT_FOOT - FOE_H - 5 && dy < UNIT_SH - UNIT_FOOT + 1)
                unit_over = 1;
#ifdef DOTS_DEBUG
            if (tiles[a] == DOTS_DEBUG && st.unit[k].x < MAP_W && dx > -17 && dx < 9 && dy > -UNIT_FOOT - FOE_H - 5 && dy < UNIT_SH - UNIT_FOOT + 1)
                printf("  unit %u dx %d dy %d depth %u (dot %u) team %u water %u act %u\n", k, dx, dy, f[k].depth, mk->depth, st.unit[k].team, map_tiles[UNIT_CELL(&st.unit[k])].water, st.act);
#endif
        }
        for (r = 0; r < 4; r++) for (c = 0; c < 8; c++) {
            s16 x = mk->x + 8 + c - st.camx, y = mk->y + r - st.camy;
            u32 bit = 0x00800000UL >> c;
            u8 black, lv;
            if (!(dot[r] & bit) || x < 0 || y < 0 || x >= RT_W || y >= RT_H || own[y][x] != a) continue;
            if (y >= PANEL_Y - 7 && x < 80) continue;   // the active unit's plate
            black = (dot[3 + r] & bit) != 0; lv = sw_level(x, y);
            owned++;
            if (lv == (black ? 3 : 0)) plain++;
            else if (lv == (black ? 0 : 3)) inverted++;
        }
        if (!owned) continue;
#ifdef DOTS_DEBUG
        if (tiles[a] == DOTS_DEBUG) { s16 X = mk->x + 8 - st.camx, Y = mk->y - st.camy, p, q;
            printf("tile %u view %u scr %d,%d depth %u hidden %u unit %u cursor %u,%u\n", tiles[a], st.rot, X, Y, mk->depth, hidden, unit_over, st.cx, st.cz);
            for (q = Y - 2; q < Y + 6; q++) { for (p = X - 2; p < X + 10; p++) putchar(p < 0 || q < 0 || p >= RT_W || q >= RT_H ? ' ' : own[q][p] == a ? "abcd"[sw_level(p, q)] : ".:+#"[sw_level(p, q)]); putchar('\n'); } }
#endif
        dots++; checks += 2;
        if (plain + inverted < owned) fail(map, st.rot, tiles[a], "no mark on some of its pixels: owned, shown", owned, plain + inverted);
        else if (hidden && plain) fail(map, st.rot, tiles[a], "hidden by the scenery, not inverted: plain, inverted", plain, inverted);
        else if (!hidden && !unit_over && inverted) fail(map, st.rot, tiles[a], "in plain sight, inverted: plain, inverted", plain, inverted);
    }
}

static void battle(u16 door, const char *map)
{
    u8 t;
    sw_init(door);
    if (st.mode != M_MENU) { printf("FAIL %s: door %u does not open on a turn menu\n", map, door); failures++; return; }
    st.fx_opt = (u8)((st.fx_opt & ~15) | 1);   // Settings' weather: no rain streaks over the dots
    st.menu = MN_MOVE; press(K_ENTER);
    for (t = 0; t < 4; t++) {
        u8 g;
        if (t) { press(K_F5); for (g = 0; g < 40; g++) step(0); }
        for (g = 0; g < 20; g++) step(0);
        memset(W->glints, 0, sizeof W->glints);    // the canal's glints: 2-pixel dashes over the dots
        for (g = 0; g < NUNIT; g++) {              // a charged spell, then Poison, above everyone
            st.unit[g].statuses.inflicted[0] = t & 1 ? 8 : 0; st.unit[g].statuses.inflicted[3] = t & 1 ? 0 : 0x80;
        }
        for (g = 0; g < 2; g++) step(0);
        if (st.mode != M_TARGET || W->ring_i < MAP_N) { printf("FAIL %s: no Move reach shown\n", map); failures++; return; }
        // The dots redrawn over the units (fft.c dot_under_units): a full list dropped the nearest
        if (W->dov_n >= DOV_N) { printf("FAIL %s view %u: %u dots under units, the list is full\n", map, st.rot, W->dov_n); failures++; }
#ifdef DOTS_LIST
        { u8 q; printf("%s view %u: dov_n %u\n", map, st.rot, W->dov_n); for (q = 0; q < W->dov_n; q++) printf("  %d,%d f%x\n", (W->dov[q].x & ~1) + 8 - st.camx, W->dov[q].y - st.camy, (unsigned)(W->dov[q].x & 1)); }
#endif
        view(map);
    }
}

int main(void)
{
    battle(101, "orbonne");
    battle(261, "gariland");
    printf("move-dots: %u dots and %u signs above units read in 8 views, %u checks, %u failures\n", dots, marks, checks, failures);
    return failures != 0 || !dots || !marks;
}
