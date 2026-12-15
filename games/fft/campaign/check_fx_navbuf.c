// QA.md B11: a combat effect's second part is unpacked into `navbuf` (pool block 1,
// fx_baked.inc), and `navbuf` is where the terrain graph lives (`W->eg`, `W->via`).
// After such a wash every reach spread over whatever the effect left there --
// Ramza down to two tiles, a roof tile every unit could reach, the AI stalled --
// because `edge_sig` and `ej` still named a graph that was gone.
//
// Built WITH banks (`-DFFT_FX_BANKS`), which no other PC check is: the PC's block 1
// is the live `navbuf` like the calculator's, so a two-part bank really lands on the
// graph. Every indexed effect is cast at Orbonne from the DEBUG page; for each one
// that wrote into `navbuf`, Ramza's reach right after the action must be the reach a
// graph built from scratch gives.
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

static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void idle(int n) { while (n--) step(0); }
static void press(u32 k) { step(k); step(0); idle(4); }

static const struct { u32 k; int opp; } ARROW[4] = { { K_UP, 1 }, { K_DOWN, 0 }, { K_LEFT, 3 }, { K_RIGHT, 2 } };
static int dist(const Unit *u) { return abs((int)st.cx - (int)u->x) + abs((int)st.cz - (int)u->z); }
static void walk_to(const Unit *u)
{
    int guard, i;
    for (guard = 0; guard < 40 && dist(u); guard++) {
        int d0 = dist(u), moved = 0;
        for (i = 0; i < 4; i++) {
            step(ARROW[i].k); step(0); idle(1);
            if (dist(u) < d0) { moved = 1; break; }
            if (dist(u) != d0) { step(ARROW[ARROW[i].opp].k); step(0); idle(1); }
        }
        if (!moved) break;
    }
    idle(4);
}
static const Unit *reach_target(void)
{
    const Unit *best = 0;
    u8 i;
    for (i = 0; i < NUNIT; i++) {
        const Unit *u = &st.unit[i];
        if (!u->max_hp || !u->hp || i == st.act) continue;
        if (st.reach[UNIT_CELL(u)] != 1) continue;
        if (st.mode == M_AIM && !aim_ok(i)) continue;
        if (!best || u->team == TEAM_ENEMY) best = u;
        if (u->team == TEAM_ENEMY) break;
    }
    return best;
}

static u8 graph_before[4096];

int main(void)
{
    unsigned entry, count = 0, washed = 0, failures = 0;
    u8 n, got[256], want[256];
    sw_init(101);
    debug_action(st.act, 0, &n);
    count = n;
    for (entry = 1; entry < count; entry++) {
        const Unit *tgt;
        int guard;
        u16 cap;
        sw_init(101);
        press(K_CATALOG); press(K_D);                     /* Settings, then [alpha] */
        press(K_DOWN); press(K_DOWN); press(K_ENTER);     /* Cast action */
        press(K_DOWN);                                    /* the Action row */
        while (st.dbg_row != entry && st.dbg_row < count) press(K_RIGHT);
        if (st.config != 4 || st.dbg_row != entry) continue;
        cap = nav_capacity < sizeof graph_before ? nav_capacity : sizeof graph_before;
        memcpy(graph_before, navbuf, cap);
        press(K_ENTER);
        reach_force();
        if (!(tgt = reach_target())) continue;
        walk_to(tgt);
        for (guard = 0; guard < 6 && st.mode != M_ACT && st.config == 0 && st.mode != M_MENU; guard++) {
            press(K_ENTER); idle(6);
        }
        idle(300);                                        /* the action, then the recovery */
        if (!memcmp(graph_before, navbuf, cap)) continue; /* this one left the graph alone */
        washed++;
        compute_reach(U_RAMZA); memcpy(got, st.reach, MAP_N);
        W->ej = 255; W->edge_sig = 0; W->edge_phase = 0;  /* the graph from scratch */
        compute_reach(U_RAMZA); memcpy(want, st.reach, MAP_N);
        if (memcmp(got, want, MAP_N)) {
            unsigned i, a = 0, b = 0;
            for (i = 0; i < MAP_N; i++) { a += got[i] != 0xFF; b += want[i] != 0xFF; }
            failures++;
            printf("FAIL entry %u abil 0x%03X: Ramza reaches %u tiles after the wash, %u from a fresh graph\n",
                   entry, st.dbg_abil, a, b);
        }
    }
    if (!washed) { printf("FAIL no indexed effect wrote into navbuf: the check tests nothing\n"); failures++; }
    printf("fx-navbuf failures %u effects-over-navbuf %u entries %u\n", failures, washed, count);
    return failures != 0;
}
