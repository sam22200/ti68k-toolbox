// THE KEY SCRIPT FOR ONE ACTION, WRITTEN BY THE GAME ITSELF.
//
// An effect is filmed by driving the hidden DEBUG page's Cast action
// (debug_battle.inc) with a `<frame> <keys>` script, which `ti-cycles --keys`
// replays on the real TI binary and `ti-play` replays in TiEmu. Counting those
// frames by hand does not work: a reach may want one confirmation or three, and
// a single-target ability refuses every tile until the cursor stands on a unit
// the reach accepts -- six of eleven Sword Arts never fired from a hand-written
// script and the films came back empty for a reason that was not the effect's.
//
// So the PC build is driven to the cast instead, the cursor is WALKED onto a
// target the battle itself says is legal, confirmations are pressed only while
// the action has not started, and every press is written out as it is made. The
// two builds then replay exactly the same keys, which is the whole point: the
// script is correct by construction on both.
//
//   gen-cast-keys ENTRY OUT.txt [SCENARIO]      default scenario 261 (Gariland)
//
// It prints the ability it reached and the frame the action starts on, and
// exits non-zero when the cast did not fire -- so a loop over the index finds
// the entry it wants without a film per guess.
#include <stdio.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"

static FILE *out;
static int fr;
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; fr++; }
static void idle(int n) { while (n--) step(0); }
// One frame held, one released: the edge the game reads, and the shortest press
// a script can carry.
static void tap(u32 k, const char *n)
{ fprintf(out, "%d %s\n", fr, n); step(k); fprintf(out, "%d\n", fr); step(0); }
static void press(u32 k, const char *n) { tap(k, n); idle(4); }

// The cursor moves in VIEW steps whose world direction depends on the camera,
// so the walk is greedy and undoes a step that did not help: no camera
// arithmetic to get wrong, and it survives a rotation or a map change.
static const struct { u32 k; const char *n; int opp; } ARROW[4] = {
    { K_UP, "UP", 1 }, { K_DOWN, "DOWN", 0 }, { K_LEFT, "LEFT", 3 }, { K_RIGHT, "RIGHT", 2 } };
static int dist(const Unit *u) { return abs((int)st.cx - (int)u->x) + abs((int)st.cz - (int)u->z); }
static void walk_to(const Unit *u)
{
    int guard, i;
    for (guard = 0; guard < 40 && dist(u); guard++) {
        int d0 = dist(u), moved = 0;
        for (i = 0; i < 4; i++) {
            tap(ARROW[i].k, ARROW[i].n); idle(1);
            if (dist(u) < d0) { moved = 1; break; }
            if (dist(u) != d0) { tap(ARROW[ARROW[i].opp].k, ARROW[ARROW[i].opp].n); idle(1); }
        }
        if (!moved) break;
    }
    idle(4);
}

// A unit the CURRENT reach accepts -- an enemy first, because that is what an
// effect is for, and `aim_ok` is the same test the confirmation will apply.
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

int main(int argc, char **argv)
{
    int entry, i, guard, scen;
    const Unit *tgt;
    if (argc < 3) { fprintf(stderr, "usage: gen-cast-keys ENTRY OUT.txt [SCENARIO]\n"); return 2; }
    entry = atoi(argv[1]);
    scen = argc > 3 ? atoi(argv[3]) : 261;
    if (!(out = fopen(argv[2], "w"))) { perror(argv[2]); return 2; }
    sw_init(scen);
    press(K_CATALOG, "CATALOG"); press(K_D, "D");          /* Settings, then [alpha] */
    press(K_DOWN, "DOWN"); press(K_DOWN, "DOWN"); press(K_ENTER, "ENTER");
    press(K_DOWN, "DOWN");                                 /* the Action row */
    for (i = 0; i < entry; i++) press(K_RIGHT, "RIGHT");
    if (st.config != 4 || st.dbg_row != entry) {
        printf("entry %d not reached (page %u row %u)\n", entry, st.config, st.dbg_row);
        return 1;
    }
    printf("entry %2d abil 0x%03X caster u%u", entry, st.dbg_abil, st.dbg_act);
    press(K_ENTER, "ENTER");                               /* the reach opens */
    reach_force();
    tgt = reach_target();
    printf(" mode %u target %s", st.mode, tgt ? "yes" : "NONE");
    if (tgt) walk_to(tgt);
    for (guard = 0; guard < 6 && st.mode != M_ACT && st.config == 0 && st.mode != M_MENU; guard++) {
        press(K_ENTER, "ENTER"); idle(6);
    }
    printf(" -> mode %u at frame %d", st.mode, fr);
    idle(300);                                             /* the action, then the recovery */
    printf(" | end mode %u acted %u frames %d\n", st.mode, st.acted, fr);
    fprintf(out, "%d\n", fr);
    fclose(out);
    return st.acted ? 0 : 1;
}
