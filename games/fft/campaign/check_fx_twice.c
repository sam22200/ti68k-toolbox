// EVERY EFFECT DRAWS EVERY TIME IT IS CAST, NOT ONLY THE FIRST (QA.md B13).
//
// The effect layer resolves an ability's file once and keeps it while the same ability
// comes back; state cleared at the end of a wash but not re-read at the next one made
// Gafgarion's second Night Sword draw nothing. Built with the shipping flags and banks,
// so a bank really unpacks into the pool. Every indexed effect is cast at Orbonne from
// the DEBUG page, twice in the same battle (the AI plays the turns in between), and the
// frames that draw its pictures (a bank or a recorded program in place) must be there
// both times, the same number.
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

static unsigned drawing;
static void step(u32 k)
{
    rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++;
    if (fxb_bank || fxb_prog) drawing++;
}
static void idle(int n) { while (n--) step(0); }
static void press(u32 k) { step(k); step(0); idle(4); }
static const u32 AR[4] = { K_UP, K_DOWN, K_LEFT, K_RIGHT };
static const int OPP[4] = { 1, 0, 3, 2 };
static int dist(const Unit *u) { return abs((int)st.cx - (int)u->x) + abs((int)st.cz - (int)u->z); }
static void walk_to(const Unit *u)
{
    int g, i;
    for (g = 0; g < 40 && dist(u); g++) {
        int d0 = dist(u), m = 0;
        for (i = 0; i < 4; i++) {
            step(AR[i]); step(0); step(0);
            if (dist(u) < d0) { m = 1; break; }
            if (dist(u) != d0) { step(AR[OPP[i]]); step(0); step(0); }
        }
        if (!m) break;
    }
    idle(4);
}
static const Unit *reach_target(void)
{
    const Unit *b = 0;
    u8 i;
    for (i = 0; i < NUNIT; i++) {
        const Unit *u = &st.unit[i];
        if (!u->max_hp || !u->hp || i == st.act) continue;
        if (st.reach[UNIT_CELL(u)] != 1) continue;
        if (st.mode == M_AIM && !aim_ok(i)) continue;
        if (!b || u->team == TEAM_ENEMY) b = u;
        if (u->team == TEAM_ENEMY) break;
    }
    return b;
}
// A blow (Dash) needs a neighbour: with nobody in reach, an enemy is put on a free tile of it.
static void bring_target(void)
{
    unsigned c;
    u8 i, k;
    for (i = 0; i < NUNIT && (i == st.act || st.unit[i].team != TEAM_ENEMY || !st.unit[i].hp); i++) ;
    if (i == NUNIT) return;
    for (c = 0; c < (unsigned)MAP_N; c++) {
        for (k = 0; k < NUNIT && UNIT_CELL(&st.unit[k]) != c; k++) ;
        if (st.reach[c] == 1 && map_tiles[c].walk == 1 && k == NUNIT) {
            st.unit[i].x = (u8)(c % MAP_W); st.unit[i].z = (u8)(c / MAP_W);
            st.unit[i].cell = (u8)c;
            return;
        }
    }
}
// One cast of `entry` by whoever has the turn; -1 when it could not be cast at all.
static int cast(unsigned entry)
{
    const Unit *t;
    int g;
    for (g = 0; g < BAG_MAX; g++) st.bag[g] = 9;   // Orbonne's bag holds one Eye Drop: the second cast had none
    press(K_CATALOG); press(K_D); press(K_DOWN); press(K_DOWN); press(K_ENTER); press(K_DOWN);
    while (st.config == 4 && st.dbg_row != entry && st.dbg_row < 60) press(K_RIGHT);
    if (st.config != 4 || st.dbg_row != entry) { while (st.config) press(K_ESC); return -1; }
    press(K_ENTER); reach_force();
    if (!reach_target()) bring_target();
    if (!(t = reach_target())) { press(K_ESC); press(K_ESC); return -1; }
    walk_to(t);
    drawing = 0;
    for (g = 0; g < 6 && st.mode != M_ACT && st.config == 0 && st.mode != M_MENU; g++) { press(K_ENTER); idle(6); }
    for (g = 0; g < 900 && st.mode == M_ACT; g++) step(0);
    idle(20);
    return (int)drawing;
}
// AI turns (the player's units on Auto-battle) until a player's turn menu comes back.
static int next_player_turn(void)
{
    u8 i;
    int g;
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER) st.auto_units |= (u16)(1U << i);
    for (g = 0; g < 6000 && !st.end; g++) {
        step(0);
        if (st.mode == M_MENU && !st.ai && !st.turn) break;
        if (st.ai && st.unit[st.act].team == TEAM_PLAYER && st.mode == M_BROWSE) {
            st.auto_units = 0; st.ai = 0; st.mode = M_MENU;   // hand the next player turn back
        }
    }
    st.auto_units = 0;
    idle(10);
    return st.mode == M_MENU && !st.end;
}

int main(void)
{
    unsigned entry, count, failures = 0, checked = 0;
    u8 n;
    sw_init(101);
    debug_action(st.act, 0, &n);
    count = n;
    for (entry = 1; entry < count; entry++) {
        int a, b;
        sw_init(101);
        a = cast(entry);
        if (a <= 0) continue;                    // no picture of its own (a primitive) or not castable here
        if (!next_player_turn()) { printf("FAIL entry %u: the battle never gave a player turn back\n", entry); failures++; continue; }
        b = cast(entry);
        checked++;
        if (b != a) {
            failures++;
            printf("FAIL entry %u abil 0x%03X: %d drawing frames the first time, %d the second\n", entry, st.dbg_abil, a, b);
        }
    }
    if (!checked) { printf("FAIL no effect with pictures was cast twice\n"); failures++; }
    printf("fx-twice failures %u effects %u\n", failures, checked);
    return failures != 0;
}
