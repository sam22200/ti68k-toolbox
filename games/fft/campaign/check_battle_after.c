// What follows a won battle on its own field, at the shipping flags (probe-ship), from x/qa/fxdata:
// - nobody moves, the enemies stay where the fight left them, lying or standing, until the source's
//   event takes them away (CALL_FUNCTION 4: map_cue.inc ENEMIES_GO), all together, before the next line;
// - an event that never calls it keeps them to the end;
// - no word before the source's own pause is over (map_cue.inc QUIET), nothing drawn above the heads meanwhile
//   nor later: no stars over the KO;
// - never a black frame between the victory and the rewards;
// - everyone stands still; those with little HP left and those the script raises (MS_MORE) are crouched;
// - Orbonne goes on with the abduction's first two lines (event 6), then hands over to the scene player.
// SHOT_LOT6=<dir> writes its PNGs.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s\n", what); } } while (0)
static void shot(const char *name);
static u16 film = 0xFFFF;                       // FILM=1: every other step a picture, from the victory on
static void step(u32 k)
{
    char p[16];
    rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++;
    if (film == 0xFFFF || film++ & 1) return;
    snprintf(p, sizeof p, "f%04u", film >> 1); shot(p);
}
static void shot(const char *name)
{
    char p[512];
    if (!getenv("SHOT_LOT6")) return;
    snprintf(p, sizeof p, "%s/%s.png", getenv("SHOT_LOT6"), name);
    sw_write_png(p, 3);
}
static void idle(int n) { while (n--) step(0); }

// Gariland, won with Delita KO, Ramza KO, one recruit at the last of his HP and another KO.
static void gariland(void)
{
    static u8 l[RT_PBYTES * RT_DRAW_ROWS], d[RT_PBYTES * RT_DRAW_ROWS];
    u16 t, k, black = 0, moved = 0, still = 0, early = 0, quiet = 0;
    u8 i;
    sw_init(201); idle(30);
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY || !i || i == 6 || i == 8) { st.unit[i].hp = 0; st.unit[i].dc = 3; }
    st.unit[7].hp = 1;
    end_battle(END_VICTORY);
    for (t = 0; t < 1200 && st.open_stage != OPEN_DONE && !st.open_handoff; t++) {
        step(0);
        if (st.open_stage == OPEN_AFTER && !map_line() && map_going(map_seq(st.open_stage)) == QUIET_ON) { quiet++; early += st.open_reveal; }
        for (k = 0; k < sizeof l && (((u8 *)rt_light)[k] & ((u8 *)rt_dark)[k]) == 255; k++) ;
        black += k == sizeof l;
        if (st.open_stage == OPEN_AFTER && map_going(map_seq(st.open_stage)) == 255 && st.open_reveal >= W->dialog_total && st.open_reveal) {
            if (still++ > 4) moved += memcmp(l, rt_light, 50 * RT_PBYTES) || memcmp(d, rt_dark, 50 * RT_PBYTES);
            memcpy(l, rt_light, sizeof l); memcpy(d, rt_dark, sizeof d);
            if (still == 40) break;
        }
    }
    CHECK(still == 40, "Ramza's line is said");
    CHECK(quiet > 30 && !early, "the field stays quiet before the first line (00C: 2.1 s, the enemies' leaving in it)");
    memcpy(l, rt_light, sizeof l); memcpy(d, rt_dark, sizeof d);
    draw_unit_markers(80, 60, 8); draw_unit_markers(80, 60, 6);
    CHECK(!memcmp(l, rt_light, sizeof l) && !memcmp(d, rt_dark, sizeof d), "nothing above the heads in a dialogue");
    CHECK(!black, "no black frame after the victory");
    CHECK(!moved, "nobody marches on the spot");
    CHECK(st.unit[0].hp == 1 && st.unit[6].hp == 1 && !st.unit[8].hp, "the script raises Ramza and Delita, not a recruit");
    CHECK(map_pose(0) == P_KNEEL && map_pose(6) == P_KNEEL && map_pose(7) == P_KNEEL, "raised or at his last HP: crouched");
    CHECK(map_pose(8) == P_KO && !map_pose(9), "the KO lie, the others stand");
    shot("gariland");
}

int main(void)
{
    s16 x[UNIT_CAPACITY], z[UNIT_CAPACITY];
    u8 i, rot, same, n;
    u16 t;
    gariland();
    sw_init(101); idle(30);
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY) { st.unit[i].hp = 0; st.unit[i].dc = 3; }
    st.unit[6].x = 5; st.unit[6].z = 9; st.unit[7].x = 6; st.unit[7].z = 10;     // two of them in the picture
    idle(30); shot("after-0");
    rot = st.rot;
    for (i = 0; i < NUNIT; i++) { x[i] = st.unit[i].x; z[i] = st.unit[i].z; }
    if (getenv("FILM")) film = 0;
    end_battle(END_VICTORY);
    for (t = 0; t < 400 && st.open_stage != OPEN_AFTER; t++) step(0);
    CHECK(t < 400, "the victory goes on with the abduction on the same field");
    printf("stage 4 after %u steps, clock %u, rot %u->%u\n", t, st.open_clock, rot, st.rot);
    CHECK(st.rot == rot, "the view the battle ended on");
    CHECK(map_going(map_seq(st.open_stage)), "Orbonne's enemies leave before the first line");
    for (t = 0; t < 200 && st.open_clock < GO_T / 2; t++) { step(0); CHECK(!st.open_reveal, "no word while they leave"); }
    shot("after-1");
    for (t = 0; t < 200 && st.open_clock < GO_T; t++) step(0);
    CHECK(map_going(map_seq(st.open_stage)) == 255 && !map_line(), "gone before the first line");
    idle(40); shot("after-2");
    for (t = 0; t < 400 && !map_line(); t++) step(t & 1 ? K_A : 0);
    printf("second line after %u: beat %u line %u reveal %u/%u clock %u fade %u\n", t, st.open_beat, map_line(), st.open_reveal, W->dialog_total, st.open_clock, st.open_fade);
    CHECK(t < 400 && map_line() == 1, "the second line");
    idle(120); shot("after-3");
    for (same = 1, n = i = 0; i < NUNIT; i++) {
        if (st.unit[i].x != x[i] || st.unit[i].z != z[i]) same = 0;
        if (st.unit[i].hp && st.unit[i].face != 2) n++;
    }
    CHECK(same, "everyone where the fight left them");
    CHECK(!n, "all turned to the chapel's back door");
    for (t = 0; t < 400 && !st.open_handoff; t++) step(t & 1 ? K_A : 0);
    CHECK(t < 400 && st.open_stage == OPEN_DONE, "handed over to the scene player");
    printf("battle-after: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
