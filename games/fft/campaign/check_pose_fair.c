// EVERY UNIT ON SCREEN BREATHES (bug 89dc10ddad38cf75, 2026-12-19: a unit in full view
// "did not move for 3 to 5 s", a half-cropped Agrias neither).
//
// actor_animate gave rings 1-3 one composition a frame, nearest ring first, and the
// frame's one new-pose decode (ACTOR_BUDGET) to the nearest units too: an idle pose
// changes every 3 to 5 frames (idle_seq), so the far and cropped units waited up to 15 s.
// Now its odd frames go round the units (fft.c, "THE ANIMATION GOES WHERE THE PLAYER LOOKS").
// Two AI-played battles; after every frame, each unit on screen standing idle (no fixed
// pose; not of the turn or the action, always animated; not a monster; not held still by
// Stop, Petrify or Defend, unit_still) counts the frames
// since the pose it was drawn with last changed (dbg_unit_key: its cached rows' Cover.bd,
// or the decoded pose for a unit composed on every frame: cropped by the left edge, in
// water). None may wait longer than POSE_WAIT_MAX frames (about 2 s).
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif
#ifndef POSE_WAIT_MAX
#define POSE_WAIT_MAX 60
#endif

static unsigned worst, failures, samples, over30, stale_key, pend_comp;

static void fair_play(u16 scenario, const char *bname, unsigned frames)
{
    unsigned f, battle = 0, shown = 0, bworst = 0;
    u16 last[32], wait[32];      // NUNIT is the encounter's, set by sw_init
    u8 i;
    sw_init(scenario);
    for (i = 0; i < NUNIT; i++) { last[i] = 0xFFFF; wait[i] = 0; }
    for (f = 0; f < frames; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && (st.mode == M_MENU || st.mode == M_BROWSE || st.ai)) {
            battle = f + 1;
            for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER) st.auto_units |= (u16)(1U << i);
            if (st.mode == M_MENU && !st.ai) { st.ai = AI_THINK; st.mode = M_BROWSE; W->ai_k = 0; }
        }
        if (!battle && f % 8 == 0) keys = K_ENTER;    // the opening's beats
        if (!sw_step(keys)) break;
        if (!battle || st.end || st.mode == M_END) continue;
        for (i = 0; i < NUNIT; i++) {
            u16 bd;
            if (!(dbg_unit_vis & (1UL << i)) || !(dbg_unit_drawn & (1UL << i)) || unit_pose(i) || unit_still(&st.unit[i]) || DC_OBJ(st.unit[i].dc) || POSE_NOW(i) || unit_monster(&st.unit[i])
                || unit_feet(st.rot, i).y - st.camy - UNIT_FOOT >= RT_H        // only its mark shows, the body is below
                || dbg_frame_excused) { last[i] = 0xFFFF; wait[i] = 0; continue; }
            bd = dbg_unit_key[i];
            if (bd != last[i]) { last[i] = bd; wait[i] = 0; continue; }
            wait[i]++; samples++;
            if (wait[i] > 30) { over30++; if (W->actor_key[i] == bd) stale_key++; else pend_comp++; }
            if (wait[i] > bworst) bworst = wait[i];
            if (wait[i] == POSE_WAIT_MAX + 1) {
                failures++;
                if (shown++ < 5) printf("FAIL %s frame %u mode %u: u%u idle on screen, same pose for %u frames\n",
                                        bname, f - battle, st.mode, i, POSE_WAIT_MAX + 1);
            }
        }
    }
    if (bworst > worst) worst = bworst;
    printf("%s: %u battle frames, longest wait %u frames\n", bname, f - battle, bworst);
}

int main(void)
{
    fair_play(101, "orbonne-door", 6000);
    fair_play(261, "gariland-door", 6000);
    printf("pose-fair: longest wait %u frames (max %u), %u waits over %u, %.2f%% of idle unit-frames over 30\n",
           worst, POSE_WAIT_MAX, failures, POSE_WAIT_MAX, samples ? 100.0 * over30 / samples : 0.0);
    printf("over 30: wanted pose = shown %u, composition pending %u\n", stale_key, pend_comp);
    return failures != 0;
}
