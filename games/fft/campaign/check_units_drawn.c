// EVERY UNIT ON SCREEN IS DRAWN, ON EVERY FRAME (QA.md B16).
//
// Built with the SHIPPING effect flags, which is the point: the bug this guards against
// lived only behind FFT_FX_KEEP -- the pass that draws the units left out the last
// attacker and target on every frame, expecting the effect's own pass to draw them, and
// that pass only runs during an action. Ramza (unit 0, the default st.atk/st.tgt) was
// invisible from the battle's first frame, then whoever acted last. A PC or 68000 film
// built without the flags showed nothing wrong at all.
//
// Two battles are played to the end or for a long while by the AI on both sides (the
// player's units on Auto-battle): Orbonne from the story start, the opening beats skipped
// with ENTER, and Orbonne from its battle door. After every frame, each unit the renderer
// found on screen must have reached draw_unit_covered, unless the frame was entitled to
// leave units out: a kept effect picture served whole or slid, or an effect's cut-away.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checked, failures;

static void play(u16 scenario, const char *name, unsigned frames)
{
    unsigned f, battle = 0, shown = 0;
    sw_init(scenario);
    for (f = 0; f < frames; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && (st.mode == M_MENU || st.mode == M_BROWSE || st.ai)) {
            u8 i;
            battle = f + 1;
            for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER) st.auto_units |= (u16)(1U << i);
            if (st.mode == M_MENU && !st.ai) { st.ai = AI_THINK; st.mode = M_BROWSE; W->ai_k = 0; }
        }
        if (!battle && f % 8 == 0) keys = K_ENTER;    // the opening's beats
        if (!sw_step(keys)) break;
        if (!battle || st.end || st.mode == M_END || dbg_frame_excused) continue;
        checked++;
        if (dbg_unit_vis & ~dbg_unit_drawn) {
            failures++;
            if (shown++ < 5)
                printf("FAIL %s frame %u (battle frame %u) mode %u act u%u atk u%u tgt u%u: on screen, not drawn: %08lX\n",
                       name, f, f - battle, st.mode, st.act, st.atk, st.tgt,
                       (unsigned long)(dbg_unit_vis & ~dbg_unit_drawn));
        }
    }
    printf("%s: rounds %u act u%u mode %u ai %u; %u battle frames checked, battle %s\n", name, st.rounds, st.act, st.mode, st.ai, f - battle,
           st.end ? (st.end == END_VICTORY ? "won" : "lost") : "still on");
}

int main(void)
{
    play(100, "orbonne-story", 9000);
    play(101, "orbonne-door", 9000);
    printf("units-drawn failures %u frames %u\n", failures, checked);
    return failures != 0 || !checked;
}
