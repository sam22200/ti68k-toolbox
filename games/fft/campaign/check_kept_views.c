// A MAP MAY SHIP ONLY SOME OF ITS FOUR VIEWS: THE CAMERA NEVER GOES TO ONE IT DOES NOT SHIP.
//
// The Studio's orientations decision (user 2026-12-10: Fovoham keeps views 2 and 3): a view
// not shipped has no variable, so views[rot] is null. Gariland played with its views taken
// away after the load, as if they had never been shipped:
//   2+3   the battle moved onto a shipped view; [F5] and [F1] toggle between the two; the AI
//         plays both sides (its camera turns) and never asks for a missing view
//   0+2   two opposite views: one half turn each press, through no missing view
//   2     a single view: [F5] / [F1] do not turn
// Every frame drawn while a view is missing would show the "missing data" screen instead.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif
static unsigned failures, turns_ai, frames, cam_ai;
static const u8 *all[4];
static void fail(const char *k, const char *m) { failures++; printf("kept views %s: %s (rot %d, frame %u)\n", k, m, st.rot, frames); }
static void keep(u8 mask) { u8 r; for (r = 0; r < 4; r++) views[r] = mask >> r & 1 ? all[r] : RT_NULL; }
static int frame(u32 keys, u8 mask, const char *k)
{
    int ok;
    keep(mask);                                    // a reload would bring them back: not shipped
    ok = sw_step(keys); frames++;
    if (!(mask >> st.rot & 1)) fail(k, "the camera on a view not shipped");
    if (st.turn && !(mask >> ((st.rot + st.turn) & 3) & 1)) fail(k, "a turn toward a view not shipped");
    return ok;
}
static void presses(u8 mask, const char *k, u8 expect_turn)
{
    int t, f;
    for (t = 0; t < 8; t++) {
        u8 r0 = st.rot;
        frame(t < 4 ? K_F1 : K_F5, mask, k); frame(0, mask, k);
        for (f = 0; f < 20 && st.turn; f++) frame(0, mask, k);
        if (expect_turn && st.rot == r0) fail(k, "[F5]/[F1] did not turn");
        if (!expect_turn && st.rot != r0) fail(k, "a single view turned");
    }
}
int main(void)
{
    unsigned f, battle = 0;
    u8 i, last = 255;
    sw_init(261);
    for (i = 0; i < 4; i++) all[i] = views[i];
    if (!all[0] || !all[1] || !all[2] || !all[3]) { printf("kept views: Gariland's views not loaded\n"); return 1; }
    for (f = 0; f < 4000 && !battle; f++) {        // the scripted start (it moves in view 0), all four
        frame(f % 8 == 0 ? K_ENTER : 0, 0xF, "all");
        // (the Move's reach counts: ENTER on Ramza's own tile is refused since 3DS bug e5dd976b,
        // it used to walk him to the tile drawn under his)
        if (st.open_stage == 0 && W && (st.mode == M_MENU || st.mode == M_BROWSE || st.mode == M_TARGET || st.ai)) battle = 1;
    }
    if (!battle) { fail("2+3", "no battle"); return 1; }
    for (f = 0; f < 8 && st.mode == M_TARGET; f++) frame(f & 1 ? 0 : K_ESC, 0xF, "all");   // back to the menu
    frame(0, 0xC, "2+3");                          // views 0 and 1 gone: the camera moves to 2
    presses(0xC, "2+3", 1);
    presses(0x5, "0+2", 1);
    presses(0x4, "2", 0);
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER) st.auto_units |= (u16)(1U << i);
    if (st.mode == M_MENU && !st.ai) { st.ai = AI_THINK; st.mode = M_BROWSE; W->ai_k = 0; }
    for (f = 0; f < 6000 && !st.end && st.mode != M_END; f++) {   // the AI on both sides, its camera
        if (!frame(0, 0xC, "2+3 AI")) break;
        if (st.act != last) { last = st.act; turns_ai++; }
        if (st.turn && st.turn_t == 0) cam_ai++;
    }
    if (turns_ai < 8) fail("2+3 AI", "fewer than 8 turns played");
    if (!cam_ai) fail("2+3 AI", "the AI never turned the camera: nothing checked");
    printf("kept views: %u frames, %u AI turns, %u camera turns of the AI, %u failures\n", frames, turns_ai, cam_ai, failures);
    return failures != 0;
}
