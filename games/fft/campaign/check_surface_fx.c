// THE SURFACE EFFECTS DRAW, ON THE MASKS THE DEPTH GIVES (campaign/SURFACE_FX.md).
//
// Gariland, from its door to the board; then each catalogue effect forced (the DEBUG page's
// way) for FRAMES frames with the camera still, then panned. Read from the state: the water
// tiles kept, the window's water pixels, the zone's, the frames each effect drew; every
// effect but the baked ones must change the screen against the plain frame.
//   surface                 all effects, a line each
//   surface ID DIR          effect ID only ("24d"), its masks and screens written to DIR (PBM / PGM);
//                           SURF_ROT=n turns the view n times first, SURF_ZONE=z forces zone z
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
static unsigned surf_drawn;
#define FFT_SURFACE
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"

#define FRAMES 48u

static unsigned bits(const u8 *p)
{
    unsigned n = 0, i;
    if (!p) return 0;
    for (i = 0; i < SURF_PLANE; i++) { u8 v = p[i]; while (v) { n += v & 1; v >>= 1; } }
    return n;
}
static void pbm(const char *dir, const char *name, const u8 *p)
{
    char path[256]; FILE *f;
    if (!p) return;
    snprintf(path, sizeof path, "%s/%s.pbm", dir, name);
    f = fopen(path, "wb");
    fprintf(f, "P4\n%d %d\n", RT_W, RT_H); fwrite(p, 1, SURF_PLANE, f); fclose(f);
}
static void pgm(const char *dir, const char *name)
{
    char path[256]; FILE *f; unsigned y, x;
    snprintf(path, sizeof path, "%s/%s.pgm", dir, name);
    f = fopen(path, "wb");
    fprintf(f, "P5\n%d %d\n255\n", RT_W, RT_H);
    for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++) {
        unsigned o = y * RT_PBYTES + x / 8, b = 0x80 >> (x & 7);
        unsigned v = ((sw_planes[0][o] & b) ? 1 : 0) + ((sw_planes[1][o] & b) ? 2 : 0);
        fputc(255 - v * 85, f);
    }
    fclose(f);
}
static u32 screen_sum(void)
{
    u32 h = 2166136261UL; unsigned i;
    for (i = 0; i < RT_DRAW_BYTES; i++) { h = (h ^ sw_planes[0][i]) * 16777619UL; h = (h ^ sw_planes[1][i]) * 16777619UL; }
    return h;
}

// Screen pixel (x, y) is one the map drew, by the view's depth masks (the shadows' rule)
static u8 on_map(s16 x, s16 y)
{
    x = (s16)(x + st.camx); y = (s16)(y + st.camy);
    if ((u16)y >= SC_H || (u16)x >= SC_W) return 0;
    return (u8)(((depth_byte(1, y, (u16)(x >> 3)) | depth_byte(3, y, (u16)(x >> 3))) >> (7 - (x & 7))) & 1);
}

// The catalogue's and the DEBUG row's board carries no effect of its own: Gariland's set is
// the Studio's (manifest/maps/022.json, which the user edits), so its SURF_FX block is hidden
// for them -- the descriptor's offset zeroed in the loaded file, given back for the draws.
static u8 bare_board;
static u16 own_surf = 0xFFFF;
static void board_set(void)
{
    u8 *d = (u8 *)cdesc;
    if (own_surf == 0xFFFF) own_surf = CD(SURF_FX);
    d[2 * CD_SURF_FX] = bare_board ? 0 : (u8)(own_surf >> 8); d[2 * CD_SURF_FX + 1] = bare_board ? 0 : (u8)own_surf;
}
static u8 board(void)
{
    unsigned f, battle = 0;
    sw_init(261);
    for (f = 0; f < 6000; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && st.mode == M_MENU && !st.ai) battle = f + 1;
        if (!battle) keys = f % 8 == 0 ? K_ENTER : 0;
        else if (st.mode == M_MENU) keys = (f - battle) % 4 == 0 ? K_B : 0;
        else if (st.mode == M_BROWSE && f - battle > 40) {
            // Design "the map's own" (Settings): Gariland's, hidden on the bare board (above),
            // so the plain board draws no effect; not the battle-start draw (check_fxpick.py)
            st.scenery = (u8)((st.scenery & ~SCENERY_DESIGN) | 1 << SCENERY_DESIGN_SHIFT);
            board_set(); surf_free();
            return 1;
        }
        if (!sw_step(keys)) return 0;
    }
    return 0;
}

// SURF_ROT=n (a dump): the view turned n times with [F5] first, both passes, the camera left to settle
static void turn_view(void)
{
    const char *e = getenv("SURF_ROT");
    unsigned n = e ? (unsigned)atoi(e) : 0, f;
    for (; n; n--) { sw_step(K_F1); for (f = 0; f < 90; f++) sw_step(0); }
}

// An effect cut by its own tiles (SN_TILE: no plane; SN_PAN: while the camera moves, here at
// full count and every row) draws the plane's pixels: drawn both ways over the same screen in
// the four views, cameras around the board's and a clock run long enough for every fish's
// trip, the plane lent for the test when the effect has none; the pixels that differ.
static unsigned tile_cut(unsigned id)
{
    static u8 l0[RT_DRAW_BYTES], d0[RT_DRAW_BYTES], l1[RT_DRAW_BYTES], d1[RT_DRAW_BYTES];
    static u8 plane[SURF_PLANE];
    unsigned r, f, bad = 0, i;
    u8 lent = 0;
    s16 cx = st.camx, cy = st.camy, dx, dy;
    for (r = 0; r < 4; r++) {
        if (r) { sw_step(K_F1); for (f = 0; f < 90; f++) sw_step(0); cx = st.camx; cy = st.camy; }
        if (!surf || !surf->npts) return 1000000;
        if (!surf->wet) { surf->wet = plane; lent = 1; }
        memcpy(l0, rt_light, RT_DRAW_BYTES); memcpy(d0, rt_dark, RT_DRAW_BYTES);
        for (dy = -32; dy <= 32; dy = (s16)(dy + 16)) for (dx = -48; dx <= 48; dx = (s16)(dx + 12)) {
            u16 t;
            st.camx = (s16)(cx + dx); st.camy = (s16)(cy + dy);
            surf_cut(st.camx, st.camy);
            for (t = 0; t < 400; t = (u16)(t + 5)) {
                surf->t = t;
                memcpy(rt_light, l0, RT_DRAW_BYTES); memcpy(rt_dark, d0, RT_DRAW_BYTES);
                surf_draw((u8)id, 0, 0);
                memcpy(l1, rt_light, RT_DRAW_BYTES); memcpy(d1, rt_dark, RT_DRAW_BYTES);
                memcpy(rt_light, l0, RT_DRAW_BYTES); memcpy(rt_dark, d0, RT_DRAW_BYTES);
                surf_tc = 1; surf_draw((u8)id, 0, 0); surf_tc = 0;
                for (i = 0; i < RT_DRAW_BYTES; i++) {
                    u8 v = (u8)((l1[i] ^ ((u8 *)rt_light)[i]) | (d1[i] ^ ((u8 *)rt_dark)[i]));
                    while (v) { bad += v & 1; v >>= 1; }
                }
            }
        }
        st.camx = cx; st.camy = cy;
        memcpy(rt_light, l0, RT_DRAW_BYTES); memcpy(rt_dark, d0, RT_DRAW_BYTES);
        surf->wet_ok = 0;
        if (lent) surf->wet = RT_NULL;
    }
    return bad;
}

int main(int argc, char **argv)
{
    const char *only = argc > 2 ? argv[1] : RT_NULL;
    const char *dir = argc > 2 ? argv[2] : RT_NULL;
    unsigned id, failures = 0;
    static const char labels[] = SURF_LABELS;
    const char *lab = labels;
    // a save keeps every Settings value: Weather 0-8, Scroll 0-2, Moment 0-2, nothing else
    for (id = 0; id < 256; id++)
        if (!WORLD_FX_OPT_VALID(id) != (FX_OPT_WEATHER(id) > 8 || FX_OPT_SCROLL(id) > 2 || FX_OPT_MOMENT(id) > 2)) {
            printf("FAIL fx_opt 0x%02X: the save's validation disagrees with the Settings\n", id); failures++; }
    bare_board = 1;
    for (id = 0; id < SURF_COUNT; id++, lab += strlen(lab) + 1) {
        unsigned f, changed = 0, drawn = 0, wet = 0, edge = 0, nearp = 0, zone = 0;
        static u32 plain[FRAMES];
        u8 baked = id == SURF_2 || id == SURF_4 || id == SURF_8 || id == SURF_30, quiet;
        if (only && strcmp(only, lab)) continue;
        if (!board()) { printf("FAIL: Gariland's board not reached\n"); return 1; }
        surf_force = 0; surf_free(); turn_view();
        for (f = 0; f < FRAMES; f++) { sw_step(0); plain[f] = screen_sum(); }
        if (dir) pgm(dir, "plain");
        board();
        surf_force = (u8)(id + 1); surf_force_zone = id >= SURF_WATER_COUNT ? (getenv("SURF_ZONE") ? (u8)atoi(getenv("SURF_ZONE")) : 1) : 0;
        surf_free(); turn_view();
        for (f = 0; f < FRAMES; f++) {
            u16 t0 = surf ? surf->t : 0;
            sw_step(0);
            if (surf && surf->t != t0) drawn++;
            changed += screen_sum() != plain[f];
            if (dir && f % 8 == 7) { char n[16]; snprintf(n, sizeof n, "f%02u", f); pgm(dir, n); }
        }
        // the Settings' list of the effects shown (config.inc CONFIG_SHOWN) is the set kept
        if (surf && (!(W->surf_seen[2] & 0x80) || W->surf_seen[0] != surf->n
                     || memcmp(W->surf_seen + 3, surf->fx, surf->n))) {
            printf("FAIL %s: the Settings' list is not the set drawn\n", lab); failures++;
        }
        if (surf) {
            wet = bits(surf->wet); edge = bits(surf->edge); nearp = bits(surf->near);
            zone = bits(surf->zp[0]) + bits(surf->zp[1]) + bits(surf->zp[2]);
            if (dir) {
                pbm(dir, "wet", surf->wet); pbm(dir, "edge", surf->edge); pbm(dir, "near", surf->near);
                pbm(dir, "zone0", surf->zp[0]); pbm(dir, "zone1", surf->zp[1]); pbm(dir, "zone2", surf->zp[2]);
            }
        }
        printf("%-4s cam %d,%d rot %u  tiles %u anchors %u/%u  wet %u edge %u near %u zone %u  "
               "block %u  frames drawn %u changed %u\n",
               lab, st.camx, st.camy, st.rot, surf ? surf->nwt : 0, surf ? surf->npts : 0,
               surf ? surf->nzpts[0] + surf->nzpts[1] + surf->nzpts[2] : 0, wet, edge, nearp, zone,
               surf ? surf->bytes : 0, drawn, changed);
        if (surf && ((surf_needs((u8)id) & SN_TILE)
                     || (surf_needs((u8)id) & (SN_PAN | SN_WET)) == (SN_PAN | SN_WET))) {
            unsigned bad = tile_cut(id);
            printf("%-4s cut by its tiles while panning: %u pixels differ from the plane's\n", lab, bad);
            // (the frog's hop crosses a tile edge: 6 pixels over the 3,600 draws, 2026-12-12)
            if (bad > (id == SURF_55 ? 16u : 0u)) { printf("FAIL %s: its tiles do not cut it as the plane does\n", lab); failures++; }
        }
        // Drawn but nothing on this window in FRAMES frames (2026-12-12): the frog, the
        // dragonflies and the branch sit on anchors off Gariland's board window, the cloud
        // crosses the map every 30 s, the birds every 20 s from its left corner (off this window
        // in these frames: their own block below sees them), ripples and dust rise only under
        // a walking unit
        quiet = id == SURF_55 || id == SURF_56E || id == SURF_58 || id == SURF_62 || id == SURF_62B
             || id == SURF_63 || id == SURF_65 || id == SURF_65B;
        // a baked bottom draws nothing of its own (the glints go on over it, user 2026-12-18);
        // an effect drawn on plain water takes the map's glints away (SURF_NOGLINT, surf_dark)
        if (!surf || drawn < FRAMES / 2 || (!baked && !quiet && changed < 4)
            || SURF_NOGLINT(id) != !!SURF_DARK_WATER()) {
            printf("FAIL %s: %s\n", lab, !surf ? "no block" : drawn < FRAMES / 2 ? "not drawn"
                   : SURF_NOGLINT(id) && !SURF_DARK_WATER() ? "a plain-water effect left the glints"
                   : !SURF_NOGLINT(id) && SURF_DARK_WATER() ? "an effect over the glints took them away" : "the screen does not change");
            failures++;
        }
    }
    if (!only) {                         // the DEBUG page's Surface row, by its real keys
        static const u32 open[] = { K_CATALOG, K_D, K_DOWN, K_DOWN, K_DOWN, K_DOWN };
        unsigned k, f;
        board(); surf_force = 0; surf_force_zone = 0;
        for (k = 0; k < 6; k++) { sw_step(open[k]); sw_step(0); }
        for (k = 0; k <= SURF_5; k++) { sw_step(K_RIGHT); sw_step(0); }
        sw_step(K_ENTER); sw_step(0);         // (nothing on this row: not the Skip question)
        k = st.config == 2 && st.config_row == 4 && st.dbg_surf == SURF_5 + 1;
        sw_step(K_ESC); sw_step(0);
        for (f = 0; f < 8; f++) sw_step(0);
        if (!k || !surf || surf->n != 1 || surf->fx[0] != SURF_5) { printf("FAIL the DEBUG page's Surface row does not force effect 5\n"); failures++; }
        for (k = 0; k < 6; k++) { sw_step(open[k]); sw_step(0); }
        for (k = 0; k <= SURF_5; k++) { sw_step(K_LEFT); sw_step(0); }
        sw_step(K_ESC); sw_step(0);
        for (f = 0; f < 8; f++) sw_step(0);
        if (st.dbg_surf || surf) { printf("FAIL the Surface row back on \"map\" keeps a block (%u)\n", st.dbg_surf); failures++; }
        else printf("DEBUG page: Surface forces an effect and gives it back\n");
        // the Settings' read-only row (3DS report b4c9d6a4): ENTER opens the list, ESC back on it
        board(); surf_force = SURF_9 + 1; surf_force_zone = 0; surf_free();
        for (f = 0; f < 8; f++) sw_step(0);
        sw_step(K_CATALOG); sw_step(0);
        for (k = 0; k < CONFIG_SHOWN; k++) { sw_step(K_DOWN); sw_step(0); }
        k = config_shown() == 1 && st.config_row == CONFIG_SHOWN;
        sw_step(K_ENTER); sw_step(0); k = k && st.config == CONFIG_LIST;
        sw_step(K_ESC); sw_step(0); k = k && st.config == 1 && st.config_row == CONFIG_SHOWN;
        sw_step(K_ESC); sw_step(0); k = k && !st.config;
        surf_force = 0; surf_free();
        if (!k) { printf("FAIL the Settings' effects row does not open its list\n"); failures++; }
        else printf("Settings: the effects row counts the set and opens its list\n");
    }
    if (!only) {                         // a pan slides the water plane (surface.inc surf_slide):
        // the slid plane and its rows equal a cut for the new window, from cameras around the
        // board's, steps of every size and parity up to past the window, in the four views
        static u8 slid[SURF_PLANE];
        unsigned r, f, steps = 0, bad = 0;
        s16 cx, cy, ox, oy, dx, dy;
        board(); surf_force = SURF_9 + 1; surf_force_zone = 0; surf_free();
        for (f = 0; f < 8; f++) sw_step(0);
        for (r = 0; r < 4 && surf && surf->wet; r++) {
            if (r) { sw_step(K_F1); for (f = 0; f < 90; f++) sw_step(0); }
            cx = st.camx; cy = st.camy;
            for (oy = -24; oy <= 24; oy = (s16)(oy + 24)) for (ox = -40; ox <= 40; ox = (s16)(ox + 40))
                for (dy = -103; dy <= 103; dy = (s16)(dy + (dy > -9 && dy < 9 ? 1 : 17)))
                    for (dx = -163; dx <= 163; dx = (s16)(dx + (dx > -18 && dx < 18 ? 1 : 29))) {
                        u8 a0, a1;
                        surf_cut((s16)(cx + ox), (s16)(cy + oy));
                        surf->nvis = 255;    // the slide itself, not the cut it may pick
                        surf_slide((s16)(cx + ox + dx), (s16)(cy + oy + dy));
                        memcpy(slid, surf->wet, SURF_PLANE); a0 = surf->wy0; a1 = surf->wy1;
                        surf_cut((s16)(cx + ox + dx), (s16)(cy + oy + dy));
                        steps++;
                        if (memcmp(slid, surf->wet, SURF_PLANE) || a0 != surf->wy0 || a1 != surf->wy1) {
                            if (!bad) printf("  first: view %u camera %d,%d step %d,%d rows %u-%u / %u-%u\n",
                                             r, cx + ox, cy + oy, dx, dy, a0, a1, surf->wy0, surf->wy1);
                            bad++;
                        }
                    }
            // chains of small steps, as a pan makes them: each window compared with its cut
            for (f = 0; f < 40; f++) {
                unsigned k;
                s16 x = (s16)(cx - 40 + (s16)(f * 37 % 80)), y = (s16)(cy - 30 + (s16)(f * 23 % 60));
                surf_cut(x, y);
                for (k = 0; k < 30; k++) {
                    u8 a0, a1;
                    x = (s16)(x + (s16)((f * 7 + k * 13) % 9) - 4); y = (s16)(y + (s16)((f * 5 + k * 11) % 7) - 3);
                    surf->nvis = 255;
                    surf_slide(x, y);
                    memcpy(slid, surf->wet, SURF_PLANE); a0 = surf->wy0; a1 = surf->wy1;
                    surf_cut(x, y);
                    steps++;
                    if (memcmp(slid, surf->wet, SURF_PLANE) || a0 != surf->wy0 || a1 != surf->wy1) {
                        if (!bad) printf("  first: view %u chain %u step %u camera %d,%d\n", r, f, k, x, y);
                        bad++;
                    }
                    memcpy(surf->wet, slid, SURF_PLANE); surf->wy0 = a0; surf->wy1 = a1;   // the chain goes on from the slid one
                }
            }
            surf->wet_ok = 0;
        }
        if (!surf || !surf->wet || bad) { printf("FAIL the slid water plane differs from a cut in %u of %u steps\n", bad, steps); failures++; }
        else printf("pan: the slid water plane equals a cut in %u steps over the four views\n", steps);
        surf_force = 0; surf_free();
    }
    if (!only) {                         // 58: one branch at a time, A to B along a channel, then 30 s
        // of nothing (user 2026-12-15), read from its state: the first one within ~2 s of the
        // view, at least three anchors long, its ends apart, each later one after the gap
        unsigned f, on = 0, shows = 0, first = 0, gap = 0, run = 0, minrun = 0xFFFF, bad = 0, n0 = 0;
        u8 was = 0, a = 0, b = 0;
        board(); surf_force = SURF_58 + 1; surf_force_zone = 0; surf_free(); turn_view(); sw_step(0);
        for (f = 0; f < 3000 && surf; f++) {
            u8 now;
            sw_step(0);
            now = br_rot == surf->rot && br_np == surf->npts && br_n >= 2 && (u16)(surf->t - br_t0) < br_len;   // (until it runs: the last view's)
            if (now && !was) {
                shows++; if (shows == 1) first = f;
                if (shows > 1 && run < minrun) minrun = run;
                if (br_n < 3 || br_path[0] == br_path[br_n - 1]) bad++;
                if (shows == 1) { a = br_path[0]; b = br_path[br_n - 1]; n0 = br_n; }
                run = 0;
            }
            if (!now) run++;
            on += now; was = now;
        }
        gap = minrun == 0xFFFF ? 0 : minrun;
        if (!surf || !shows || first > 70 || bad || (shows > 1 && gap < BR_GAP - 2) || shows > 3) {
            printf("FAIL 58: %u branches in 3000 frames, the first at frame %u, %u too short, shortest gap %u\n",
                   shows, first, bad, gap); failures++;
        } else printf("58: %u branches in 3000 frames, the first at frame %u (%u anchors, %u to %u), "
                      "%u frames shown, gap %u\n", shows, first, n0, a, b, on, gap);
        surf_force = 0; surf_free();
    }
    bare_board = 0;                      // the draws read Gariland's whole block
    if (!only) {                         // the battle-start draw (surface_pick.inc), in the engine
        // Each fixed Design gives the Studio's set for this map (check_fxpick.py --engine reads
        // surface-draw.txt), drawn again at once when the Settings change (SURF_KEY); the
        // Weather row by its real keys; a forced weather's rain turns rain.inc on.
        static const u8 opts[][3] = { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 }, { 4, 0, 0 }, { 8, 0, 0 },
                                      { 0, 0, 1 }, { 0, 0, 2 }, { 2, 0, 0 }, { 2, 0, 2 }, { 6, 0, 0 } };   // weather, scroll, moment (6: fog)
        FILE *log = fopen("surface-draw.txt", "w");
        unsigned d, o, f, i, n = 0;
        board();
        for (o = 0; o < sizeof opts / sizeof *opts; o++)
            for (d = 2; d < 8; d++) {
                st.fx_opt = (u8)(opts[o][0] | opts[o][1] << 4 | opts[o][2] << 6);
                st.scenery = (u8)((st.scenery & ~SCENERY_DESIGN) | d << SCENERY_DESIGN_SHIFT);
                for (f = 0; f < 4; f++) sw_step(0);
                fprintf(log, "map %u original %u weather %u scroll %u moment %u design %u drew %u rain %u night %u fx",
                        (unsigned)(CD(SOURCE_MAP) & 0xFF), (unsigned)(CD(SOURCE_MAP) >> 8), opts[o][0], opts[o][1], opts[o][2], d,
                        surf ? surf->sky : 255, surf ? surf->rain : 0, surf ? surf->night : 0);
                if (surf) for (i = 0; i < surf->n; i++) fprintf(log, " %u", surf->fx[i]);
                fputc('\n', log);
                n++;
            }
        fclose(log);
        st.fx_opt = 0;
        st.scenery = (u8)((st.scenery & ~SCENERY_DESIGN) | 2 << SCENERY_DESIGN_SHIFT);
        for (f = 0; f < 4; f++) sw_step(0);
        sw_step(K_CATALOG); sw_step(0);
        for (f = 0; f < CONFIG_WEATHER; f++) { sw_step(K_DOWN); sw_step(0); }
        for (f = 0; f < 4; f++) { sw_step(K_RIGHT); sw_step(0); }   // auto, clear, sun, cloud, rain
        sw_step(K_ESC); sw_step(0);
        for (f = 0; f < 4; f++) sw_step(0);
        for (i = 0, d = 0; surf && i < surf->n; i++) d |= SURF_OWN_RAIN(surf->fx[i]);   // (its own drops)
        if (st.config || FX_OPT_WEATHER(st.fx_opt) != 4 || !surf || surf->sky != SURF_RAIN || !(SURF_RAINING() || d)) {
            printf("FAIL the Settings' Weather row does not force the rain (option %u, drawn %u, rain %u)\n",
                   FX_OPT_WEATHER(st.fx_opt), surf ? surf->sky : 255, surf ? surf->rain : 0);
            failures++;
        } else printf("battle-start draw: %u sets written, the Settings' Weather row forces the rain\n", n);
        st.fx_opt = 0;
    }
    if (!only) {                         // the water tiles lent the pose cache's tail (surface.inc surf_begin)
        // What the door asks on its second try: room for effect 9's 38 tiles (2,356 bytes) in
        // the last 12 entries, out of `ac_live`; once a view's tiles are made (those under 10 %
        // shown left out, SURF_TILE_MIN) the entries they leave go back. Their keys free and
        // left alone while the battle animates (an AI turn on both sides); all given back.
        unsigned f, e, bad = 0, ok, r, views = 0;
        u8 want = (u8)((38u * sizeof(SurfTile) + UNIT_FB - 1) / UNIT_FB), rot0;
        u16 bytes0;
        board(); surf_force = SURF_9 + 1; surf_free();
        for (f = 0; f < 8; f++) sw_step(0);
        bytes0 = surf ? surf->bytes : 0;
        surf_lend = 1; surf_free();
        ok = 1; rot0 = st.rot;
        for (r = 0; r < 4 && ok; r++) {      // each view: its tiles kept, the entries they need
            u8 need;
            st.rot = (u8)((rot0 + r) & 3);
            for (f = 0; f < 120 && (f < 8 || (surf && surf->wi < MAP_N)); f++) sw_step(0);   // (spread over frames)
            need = surf ? (u8)((surf->nwt * sizeof(SurfTile) + UNIT_FB - 1) / UNIT_FB) : 0;
            ok = surf && surf->lmax == want && surf->nwt > 0 && surf->nwt < 38 && surf->lent == need
                 && ac_live == AC_N - need && surf->wt == (SurfTile *)acache[AC_N - need]
                 && (r || surf->bytes == bytes0 - 38u * sizeof(SurfTile));
            if (ok) printf("  view %u: %u of 38 tiles shown, %u entries lent\n", st.rot, surf->nwt, need);
            else if (surf) printf("  view %u: nwt %u lent %u lmax %u live %u need %u wt %d bytes %u/%u rot %u\n", st.rot, surf->nwt,
                   surf->lent, surf->lmax, ac_live, need, (int)((u8 *)surf->wt - (u8 *)acache[0]) / UNIT_FB, surf->bytes, bytes0, surf->rot);
            else printf("  view %u: no layer\n", st.rot);
            views += ok;
        }
        st.rot = rot0;
        st.auto_units = 0xFFFF;              // the AI plays: poses change, the cache works
        for (f = 0; f < 600; f++) {
            sw_step(0);
            for (e = ac_live; e < AC_N; e++) bad += ac_key[e] != 0xFFFF;
        }
        ok = ok && surf->nwt > 0 && surf->t > 300;
        st.auto_units = 0;
        surf_force = 0; surf_free();
        if (!ok || bad || ac_live != AC_N) {
            printf("FAIL the tiles lent the pose cache's tail (%u views right, lent %u of %u, live %u, %u keys written past it)\n",
                   views, surf ? surf->lent : 0, want, ac_live, bad);
            failures++;
        } else printf("pose cache: up to %u entries lent to the water tiles, the hidden ones' given back in 4 views, untouched over 600 AI frames, given back\n", want);
        surf_lend = 0;
    }
    if (!only) {                         // a spell freezes the layer (user 2026-12-13): held, still shown
        // Effect 9 forced, then an action fired (the CAP_FX_LIVE way): while its effect plays
        // (W->fx_sel) the layer's clock stands and its block stays; the pixels it drew the
        // frame before stay on screen (the kept picture), not the plain scene's.
        static u8 pl[RT_DRAW_BYTES], pd[RT_DRAW_BYTES], rl[RT_DRAW_BYTES], rd[RT_DRAW_BYTES];
        unsigned f, i, b, sel = 0, moved = 0, worst = 0, n = 0;
        u16 t0 = 0;
        board(); surf_force = 0; surf_free();
        for (f = 0; f < 60; f++) sw_step(0);
        memcpy(pl, rt_light, RT_DRAW_BYTES); memcpy(pd, rt_dark, RT_DRAW_BYTES);
        surf_force = SURF_9 + 1; surf_free();
        for (f = 0; f < 120; f++) sw_step(0);
        st.ai = AI_OFF; act_start(8, 10); st.abil = 0x09b; st.effect_kind = AB_DAMAGE; st.hit = 1; st.dmg = 48;
        for (f = 0; f < 400 && st.mode == M_ACT; f++) {
            u8 was = W->fx_sel;
            if (!was) { memcpy(rl, rt_light, RT_DRAW_BYTES); memcpy(rd, rt_dark, RT_DRAW_BYTES); }
            t0 = surf ? surf->t : 0;
            sw_step(0);
            if (!was || !W->fx_sel) continue;   // (a frame between two of the action's effects draws it)
            sel++;
            if (!surf || surf->t != t0) moved++;
            for (i = n = 0, b = 0; i < RT_DRAW_BYTES; i++) {
                u8 layer = (u8)((pl[i] ^ rl[i]) | (pd[i] ^ rd[i]));
                u8 gone = (u8)(layer & ~((pl[i] ^ ((u8 *)rt_light)[i]) | (pd[i] ^ ((u8 *)rt_dark)[i])));
                for (; layer; layer >>= 1) n += layer & 1;
                for (; gone; gone >>= 1) b += gone & 1;
            }
            if (n && b * 100 / n > worst) worst = b * 100 / n;
        }
        if (!sel || moved || worst >= 50) {
            printf("FAIL a spell does not freeze the layer (%u wash frames, %u with its clock moving, %u %% of its pixels gone)\n", sel, moved, worst);
            failures++;
        } else printf("spell: the layer frozen and shown over %u wash frames (at worst %u %% of its pixels covered)\n", sel, worst);
    }
#if SURF_USE(SURF_63)
    if (!only) {                         // 3DS 2bfbc13d, the windmill (2026-12-28): the cloud's shadow crosses the
                                         // map, not the screen, and never falls on the void around it
        static u8 a[RT_H][RT_W], b[RT_H][RT_W];
        unsigned r, t, x, y, f, drawn = 0, off = 0, slid = 0, high;
        s16 cx, cy;
        Tile *mid;
        u8 stand;
        board();
        mid = (Tile *)&map_tiles[node_at((s16)(MAP_W / 2), (s16)(MAP_H / 2), 0)]; stand = mid->stand;
        for (r = 0; r < 4; r++) {
            if (r) { sw_step(K_F1); for (f = 0; f < 90; f++) sw_step(0); }
            cx = st.camx; cy = st.camy;
            // the board as it is, then its centre tile up on a wall, as the windmill's is
            for (high = 0; high < 2; high++) for (t = 0; t < 900; t += 45) {
                mid->stand = (u8)(stand + high * 7);
                s16 lx = scene_x(st.rot, 0, view_h(st.rot)), rx = scene_x(st.rot, view_w(st.rot), 0);
                if (lx > rx) { s16 z = lx; lx = rx; rx = z; }
                // the same scene point shaded whatever the camera (odd steps: the dither's parity)
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = cx; st.camy = cy; fx_cloud((u16)t);
                for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++)
                    drawn += a[y][x] = (u8)((((u8 *)rt_light)[y * RT_PBYTES + x / 8] | ((u8 *)rt_dark)[y * RT_PBYTES + x / 8]) >> (7 - (x & 7)) & 1);
                for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++) off += a[y][x] && !on_map((s16)x, (s16)y);
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = (s16)(cx + 13); st.camy = (s16)(cy + 7); fx_cloud((u16)t);
                for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++)
                    b[y][x] = (u8)((((u8 *)rt_light)[y * RT_PBYTES + x / 8] | ((u8 *)rt_dark)[y * RT_PBYTES + x / 8]) >> (7 - (x & 7)) & 1);
                for (y = 7; y < RT_H; y++) for (x = 13; x < RT_W; x++) slid += a[y][x] != b[y - 7][x - 13];
                // a camera past the map's right corner sees only the void: no shadow there
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = (s16)(rx + 4); st.camy = cy; fx_cloud((u16)t);
                for (y = 0; y < RT_H * RT_PBYTES; y++) off += ((u8 *)rt_light)[y] | ((u8 *)rt_dark)[y];
            }
            st.camx = cx; st.camy = cy; mid->stand = stand;
        }
        if (!drawn || slid || off) {
            printf("FAIL cloud: %u shaded pixels, %u moved with the camera, %u pixels shaded off the map\n", drawn, slid, off);
            failures++;
        } else printf("cloud: its shadow stays on the map's ground as the camera pans (%u pixels over 4 views)\n", drawn);
    }
#endif
#if SURF_USE(SURF_62B)
    if (!only) {                         // 3DS 3aa78d4f: the birds cross the map's sky, not the screen
        static u8 a[RT_H][RT_W], b[RT_H][RT_W];
        unsigned r, t, x, y, f, drawn = 0, slid = 0, off = 0;
        s16 cx, cy;
        board();
        for (r = 0; r < 4; r++) {
            if (r) { sw_step(K_F1); for (f = 0; f < 90; f++) sw_step(0); }
            cx = st.camx; cy = st.camy;
            for (t = 0; t < 240; t += 12) {
                s16 rx = scene_x(st.rot, view_w(st.rot), 0), lx = scene_x(st.rot, 0, view_h(st.rot));
                if (lx > rx) rx = lx;
                // the same scene pixels at the battle's camera and one panned by (+13, +7)
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = cx; st.camy = cy; fx_birds((u16)t, 1);
                for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++)
                    drawn += a[y][x] = (u8)((((u8 *)rt_light)[y * RT_PBYTES + x / 8] | ((u8 *)rt_dark)[y * RT_PBYTES + x / 8]) >> (7 - (x & 7)) & 1);
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = (s16)(cx + 13); st.camy = (s16)(cy + 7); fx_birds((u16)t, 1);
                for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++)
                    b[y][x] = (u8)((((u8 *)rt_light)[y * RT_PBYTES + x / 8] | ((u8 *)rt_dark)[y * RT_PBYTES + x / 8]) >> (7 - (x & 7)) & 1);
                for (y = 7; y < RT_H; y++) for (x = 13; x < RT_W; x++) slid += a[y][x] != b[y - 7][x - 13];
                // a camera well past the map's right corner: no bird, no shadow on the void
                memset(rt_light, 0, RT_H * RT_PBYTES); memset(rt_dark, 0, RT_H * RT_PBYTES);
                st.camx = (s16)(rx + 60); st.camy = cy; fx_birds((u16)t, 1);
                for (y = 0; y < RT_H * RT_PBYTES; y++) off += ((u8 *)rt_light)[y] | ((u8 *)rt_dark)[y];
            }
            st.camx = cx; st.camy = cy;
        }
        if (!drawn || slid || off) {
            printf("FAIL birds: %u pixels at the battle's camera, %u moved with the camera, %u bytes off the map\n", drawn, slid, off);
            failures++;
        } else printf("birds: they cross the map's sky as the camera pans (%u pixels over 4 views)\n", drawn);
    }
#endif
#if SURF_USE(SURF_55B)
    if (!only) {                         // 3DS a240b666: the reeds are the map's, whatever the view
        static u8 chosen[4][256], seen[4][256];
        Surf *s;
        unsigned r, f, a, b, q, moved = 0, both = 0, clumps = 0;
        board(); surf_force = SURF_55B + 1; surf_force_zone = 0; surf_free();
        for (r = 0; r < 4; r++) {
            u8 k;
            if (r) sw_step(K_F1);
            for (f = 0; f < 120; f++) sw_step(0);
            if (!(s = surf)) break;
            for (k = 0; k < surf->npts; k++)
                if (SURF_SHORE(k) && (q = reed_tile(surf, k)) < 256) seen[r][q] = 1;
            for (k = 0; k < reed_n; k++)
                if ((q = reed_tile(surf, reed[k].k)) < 256) { chosen[r][q] = 1; clumps++; }
        }
        for (a = 0; a < 4; a++) for (b = 0; b < 4; b++) if (a != b)
            for (q = 0; q < 256; q++) if (seen[a][q] && seen[b][q]) {
                both++; moved += chosen[a][q] != chosen[b][q];
            }
        surf_force = 0; surf_free();
        if (r < 4 || !clumps || !both || moved) {
            printf("FAIL reeds: %u bank tiles seen in two views, %u with a clump in one only (%u clumps)\n", both, moved, clumps);
            failures++;
        } else printf("reeds: the same clumps on the %u bank tiles two views share (%u clumps over 4 views)\n", both, clumps);
    }
#endif
    surf_force = 0;
    return failures != 0;
}
