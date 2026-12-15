// A WHOLE BATTLE, PLAYED BY THE AI ON BOTH SIDES, WITH THE SHIPPING FLAGS, MUST STAY SOUND.
//
// The rules a player notices, checked on every turn and every frame of real battles
// rather than on a staged fixture -- each one was broken on 2026-12-03 without any test
// failing (campaign/QA.md):
//   reach   every unit's Move reach at the start of its turn is the reach a terrain graph
//           built from scratch gives (B11: an effect unpacked over the graph, Ramza down
//           to two tiles, a roof tile every unit could reach);
//   stall   no turn lasts more than STALL frames and the battle ends (B14: an area cast
//           paraded its two victims forever, the battle stood still);
//   pace    every step of a walk takes its own WALK_FRAMES or CLIMB_FRAMES game frames
//           (FFT's 14 at 60 Hz), so a unit crosses the board at the original's speed;
//   area    an AI area cast marks the tiles it will hit while it aims (3DS bugs 49726c77,
//           0076c2d7: Agrias's Holy Sword hit an Archer with no tile shown), and Orbonne
//           has at least one such cast.
// Units being drawn on every frame is check_units_drawn.c; effects drawing on every cast,
// check_fx_twice.c. Orbonne from its door and from the story start, then Gariland.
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

#define STALL 2500u
#define LIMIT 20000u
static unsigned failures, turns, reach_checks, steps, steps_off, step_hist[32], area_aims;

static void fail(const char *name, unsigned f, const char *what)
{
    if (++failures <= 12) printf("FAIL %s frame %u act u%u mode %u: %s\n", name, f, st.act, st.mode, what);
}

static void reach_matches(const char *name, unsigned f)
{
    u8 got[256], want[256];
    u8 a = st.act;
    if (!unit_can_move(&st.unit[a]) || !st.unit[a].hp) return;
    compute_reach(a); memcpy(got, st.reach, MAP_N);
    W->ej = 255; W->edge_sig = 0; W->edge_phase = 0;
    compute_reach(a); memcpy(want, st.reach, MAP_N);
    reach_checks++;
    if (memcmp(got, want, MAP_N)) fail(name, f, "the Move reach differs from a fresh graph's");
}

static void play(u16 scenario, const char *name)
{
    unsigned f, battle = 0, turn_at = 0, step_at = 0;
    u8 last_act = 255, walking = 0, pi = 0, i;
    unsigned aims = 0;
    sw_init(scenario);
    for (f = 0; f < LIMIT; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && (st.mode == M_MENU || st.mode == M_BROWSE || st.ai)) {
            battle = f + 1;
            for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER) st.auto_units |= (u16)(1U << i);
            if (st.mode == M_MENU && !st.ai) { st.ai = AI_THINK; st.mode = M_BROWSE; W->ai_k = 0; }
        }
        if (!battle && f % 8 == 0) keys = K_ENTER;     // the opening's beats
        if (!sw_step(keys)) break;
        if (!battle) continue;
        if (st.end || st.mode == M_END) break;
        if (st.act != last_act) {                      // a new turn
            last_act = st.act; turn_at = f; turns++;
            reach_matches(name, f);
        } else if (f - turn_at > STALL) {
            fail(name, f, "a turn that never ends"); turn_at = f;
        }
        if (st.mode == M_WALK) {                       // each step of a path: its own frames
            if (!walking || st.path_i != pi) {
                if (walking) {
                    unsigned d = f - step_at, want = step_frames(pi);
                    steps++; step_hist[d < 31 ? d : 31]++;
                    if (d != want) steps_off++;
                }
                walking = 1; pi = st.path_i; step_at = f;
            }
        } else walking = 0;
        if (st.ai == AI_AIM && st.ai_t == 1 && st.ai_ab < 512 && CURSOR_CELL == st.ai_tgt && W->hud_ok &&
            (abilities[st.ai_ab].flags & (AF_CAST | AF_AREA)) == (AF_CAST | AF_AREA) &&
            st.unit[st.act].set != 21) {                       // (Math binds to units)
            const u8 *r = cj_range(common, st.ai_ab);
            u16 c, n = 0, off = 0;
            for (c = 0; c < MAP_N; c++) {
                u8 hit = area_cell(st.act, st.ai_tgt, r, (u8)c) != 0;
                n += st.reach[c] == 1; off += (st.reach[c] == 1) != hit;
            }
            aims++;
            if (!n || off) fail(name, f, "an AI area cast's marked tiles are not the tiles it hits");
        }
    }
    area_aims += aims;
    if (!strncmp(name, "orbonne", 7) && !aims) fail(name, f, "no AI area cast to check its tiles");
    if (!battle) fail(name, f, "the battle never started");
    else if (!st.end && st.mode != M_END) fail(name, f, "the battle did not end");
    printf("%s: %u frames, %s\n", name, f - battle,
           st.end == END_VICTORY ? "victory" : st.end ? "defeat" : "no end");
}

int main(void)
{
    play(101, "orbonne-door");
    play(100, "orbonne-story");
    play(261, "gariland");
    {
        unsigned d;
        printf("pace: %u path steps, %u not lasting their own frames; durations:", steps, steps_off);
        for (d = 0; d < 32; d++) if (step_hist[d]) printf(" %u:%u", d, step_hist[d]);
        printf(" (WALK_FRAMES %d, CLIMB_FRAMES %d)\n", WALK_FRAMES, CLIMB_FRAMES);
    }
    if (!steps || steps_off) fail("pace", 0, "a path step does not last its WALK_FRAMES/CLIMB_FRAMES");
    printf("battle-live failures %u turns %u reach checks %u AI area aims %u\n", failures, turns, reach_checks, area_aims);
    return failures != 0;
}
