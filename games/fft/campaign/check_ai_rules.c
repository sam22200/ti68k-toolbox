// WHAT THE AI KNOWS AND WHAT IT IS TOLD, as the original (ORIGINAL_RULES.md): a sprung trap is
// left alone, a spell or a Charge under way is kept while it is worth something, a Raise that
// would fall on a crystal is not cast, nobody stops on a tile too steep, and Auto-battle's four
// orders, given through the menu. Jump and Charge aimed at an empty tile, by the player's keys.
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>

static unsigned failures, checks;
#define CHECK(got, want) do { long g = (long)(got), w = (long)(want); checks++; \
    if (g != w) { printf("  FAIL line %d: %s = %ld, expected %ld\n", __LINE__, #got, g, w); failures++; } } while (0)
enum { CURE = 1, RAISE = 5, FIRE = 16, CHARGE_5 = 0x19A };
static u8 foe, foe2, ally;
static void arena(void)
{
    u8 i;
    sw_init(0); game_init(); game_scenario(26); battle_traits();
    foe = foe2 = ally = 255;
    for (i = 0; i < NUNIT; i++) {
        Unit *u = &st.unit[i];
        u->ct = 0; u->hp = u->max_hp = 200; u->mp = u->max_mp = 90; u->sp = 8;
        memset(&st.pending[i], 0, sizeof st.pending[i]);
        if (u->team == TEAM_ENEMY) { if (foe == 255) foe = i; else if (foe2 == 255) foe2 = i; }
        else if (i != U_RAMZA && ally == 255) ally = i;
    }
    W->ai_memo = 0; memset(W->ai_orders, 0, sizeof W->ai_orders);
}
static void teach(u8 a, AbId ab)        // the one ability of its set it knows
{
    u8 s, k;
    for (s = 1; s < 0x40; s++) for (k = 0; k < SET_N; k++) if (SET_ABILITY(s, k) == ab) {
        st.unit[a].set = s; st.unit[a].learned = (LearnBits)1 << k; st.unit[a].set2 = 0; return; }
    CHECK(0, 1);
}
static void plan(u8 a)
{
    unsigned n = 0;
    st.act = st.sel = a; st.acted = st.moved = 0; st.ai = AI_THINK; W->ai_k = 0; rand_seed(5);
    while (!ai_think() && ++n < 20000);
    CHECK(n < 20000, 1);
}
static u8 beside(u8 t, u8 d)            // a free tile d steps away from unit t
{
    u16 c;
    for (c = 0; c < MAP_N; c++) {
        s16 dx = (s16)TILE_X[c] - st.unit[t].x, dz = (s16)TILE_Z[c] - st.unit[t].z;
        if (map_tiles[c].walk == 1 && !unit_at_cell((u8)c) && (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) == d) return (u8)c;
    }
    CHECK(0, 1); return 0;
}

static void traps(void)
{
    // four Move-Find tiles in reach, in place of the map's own (the bank is ours in memory)
    u8 *row, c[4], n = 0, i, k; u16 j;
    arena(); row = (u8 *)cj_section(common, CJ_BATTLE) + CJ_DISCOVERY + 96 + ((u16)(u8)CD(SOURCE_MAP) << 4);
    plan(U_RAMZA);
    for (j = 0; j < MAP_N && n < 4; j++) if (W->ai_m[j] && j != UNIT_CELL(&st.unit[U_RAMZA])) {
        c[n] = (u8)j; row[4*n] = (u8)(TILE_X[j] << 4 | TILE_Z[j]); row[4*n+1] = (u8)(node_layer((u8)j) << 7); n++; }
    CHECK(n, 4);
    for (k = 0; k < 16; k++) {
        W->ai_memo = k; plan(U_RAMZA);
        for (i = 0; i < 4; i++) CHECK(W->ai_m[c[i]] != 0, !(k >> i & 1));
    }
    st.unit[U_RAMZA].statuses.inflicted[1] |= 16; unit_status_refresh(&st.unit[U_RAMZA]);          // Confusion forgets
    plan(U_RAMZA); for (i = 0; i < 4; i++) CHECK(W->ai_m[c[i]] != 0, 1);
    arena(); CHECK(W->ai_memo, 0);
}
static void kept(void)
{
    u8 c, k;
    // a spell under way on an enemy: kept, whatever else it could do; on nobody: forgotten
    for (k = 0; k < 5; k++) {
        arena(); teach(U_RAMZA, FIRE); unit_place(&st.unit[U_RAMZA], beside(foe, 3));
        st.pending[U_RAMZA].ability = FIRE; st.pending[U_RAMZA].state = k < 3 ? DEFER_CAST_UNIT : DEFER_CAST_TILE;
        st.pending[U_RAMZA].ticks = 2;
        st.pending[U_RAMZA].tile = k == 0 ? foe : k == 1 ? ally : k == 2 ? foe : k == 3 ? UNIT_CELL(&st.unit[foe]) : beside(foe2, 4);
        if (k == 2) { st.unit[foe].hp = 0; st.unit[foe].dc = 3; }
        plan(U_RAMZA);
        CHECK((W->ai_memo & AI_MEMO_KEPT) != 0, k == 0 || k == 3);
        if (k == 0 || k == 3) CHECK(st.ai_ab, AI_NONE);
    }
    // a Charge: it stands still
    arena(); unit_place(&st.unit[U_RAMZA], beside(foe, 1));
    st.pending[U_RAMZA].ability = CHARGE_5; st.pending[U_RAMZA].state = DEFER_CHARGING;
    st.pending[U_RAMZA].tile = UNIT_CELL(&st.unit[foe]); st.pending[U_RAMZA].origin = UNIT_CELL(&st.unit[U_RAMZA]);
    teach(U_RAMZA, CHARGE_5); st.pending[U_RAMZA].ticks = 3; c = UNIT_CELL(&st.unit[U_RAMZA]);
    plan(U_RAMZA); CHECK((W->ai_memo & AI_MEMO_KEPT) != 0, 1); CHECK(st.ai_ab, AI_NONE); CHECK(st.ai_o, c);
}
static void raise(void)
{
    u8 dc;
    CHECK(abilities[RAISE].flags & (AF_CAST | AF_AREA), AF_CAST | AF_AREA);     // (area_ai_before)
    CHECK(abilities[RAISE + 1].flags & (AF_CAST | AF_AREA), AF_CAST | AF_AREA);
    for (dc = 0; dc < 4; dc += 3) {
        arena(); teach(U_RAMZA, RAISE); unit_place(&st.unit[U_RAMZA], beside(ally, 2));
        st.unit[ally].hp = 0; st.unit[ally].dc = dc; st.unit[ally].ct = 95; status_knockout(ally); st.unit[ally].dc = dc;
        st.unit[ally].team = TEAM_PLAYER; st.auto_units = 1U << U_RAMZA; W->ai_orders[U_RAMZA] = AI_ORDER_SAVE;
        st.unit[U_RAMZA].faith = 90; st.unit[ally].faith = 90;
        plan(U_RAMZA);
        CHECK(st.ai_ab == RAISE, dc == 3);
    }
}
static void press(u32 keys) { CHECK(sw_step(keys), 1); CHECK(sw_step(0), 1); }
static void order_menu(u8 row)          // the turn menu, the entry, its [ENTER]
{
    u8 i;
    st.act = st.sel = U_RAMZA; st.ai = AI_OFF; st.moved = st.acted = 0; st.mode = M_MENU;
    cursor_place(UNIT_CELL(&st.unit[U_RAMZA])); sw_step(0);
    st.menu = MN_AUTO; press(K_ENTER); CHECK(st.mode, M_AUTO); CHECK(st.sub, 1);
    for (i = 1; i < row; i++) press(K_DOWN);
    CHECK(st.sub, row); sw_step(0); CHECK(W->win_k[1], row < SKILL_ROWS ? 0 : row - SKILL_ROWS + 1);
    press(K_ENTER);
}
static void orders(void)
{
    u8 first, second, t;
    arena(); order_menu(3); CHECK(st.sub, AUTO_PICK | 3); CHECK(st.mode, M_AUTO);
    first = (u8)(unit_at_cell(CURSOR_CELL) - 1); CHECK(st.unit[first].team, TEAM_ENEMY);
    press(K_RIGHT); second = (u8)(unit_at_cell(CURSOR_CELL) - 1);
    CHECK(st.unit[second].team, TEAM_ENEMY); CHECK(second != first, 1);
    press(K_LEFT); CHECK(unit_at_cell(CURSOR_CELL) - 1, first);
    press(K_ESC); CHECK(st.sub, 3); CHECK(CURSOR_CELL, UNIT_CELL(&st.unit[U_RAMZA])); CHECK(st.auto_units, 0);
    press(K_ENTER); press(K_RIGHT); t = (u8)(unit_at_cell(CURSOR_CELL) - 1); press(K_ENTER);
    CHECK(W->ai_orders[U_RAMZA], (t + 1) | AI_ORDER_FIRST); CHECK(st.auto_units, 1U << U_RAMZA); CHECK(st.ai != 0, 1);
    plan(U_RAMZA); CHECK(W->ai_focus, t);

    arena(); order_menu(4); t = (u8)(unit_at_cell(CURSOR_CELL) - 1);
    CHECK(st.unit[t].team != TEAM_ENEMY && t != U_RAMZA, 1); press(K_ENTER);
    CHECK(W->ai_orders[U_RAMZA], (t + 1) | AI_ORDER_ALLY);
    teach(U_RAMZA, CURE); st.unit[t].hp = 60; unit_place(&st.unit[U_RAMZA], beside(t, 2));
    plan(U_RAMZA); CHECK(W->ai_focus, t); CHECK(st.ai_ab, CURE); CHECK(cast_targets(U_RAMZA, st.ai_tgt, CURE, 0) >> t & 1, 1);
    st.unit[t].hp = 0; st.unit[t].dc = 3; plan(U_RAMZA); CHECK(W->ai_focus != t, 1);           // fallen: whoever is in need

    arena(); order_menu(5); CHECK(W->ai_orders[U_RAMZA], AI_ORDER_SAVE);
    teach(U_RAMZA, CURE); st.unit[ally].hp = 30; unit_place(&st.unit[U_RAMZA], beside(ally, 2));
    plan(U_RAMZA); CHECK(st.ai_ab, CURE); CHECK(cast_targets(U_RAMZA, st.ai_tgt, CURE, 0) >> ally & 1, 1);
    st.unit[ally].hp = 200; teach(U_RAMZA, FIRE);
    unit_place(&st.unit[U_RAMZA], beside(foe, 3)); plan(U_RAMZA); CHECK(st.ai_ab != AI_NONE && st.ai_ab != CURE, 1);   // nobody in need: it fights

    arena(); order_menu(6); CHECK(W->ai_orders[U_RAMZA], AI_ORDER_FLEE); plan(U_RAMZA); CHECK(W->ai_retreat, 1);
    order_menu(1); CHECK(W->ai_orders[U_RAMZA], 0);
    st.auto_units = 0; order_menu(2); CHECK(st.auto_units != 0, 1);
}
static void steep(void)
{
    static const u8 slope[6][3] = { {2,1,0}, {3,1,1}, {3,4,1}, {3,5,0}, {3,0,0}, {4,0,1} }; u8 k;
    for (k = 0; k < 6; k++) { u8 s[4] = { 9, slope[k][0], slope[k][1], 0 }; CHECK(movement_steep(s), slope[k][2]); s[1] |= 0x40; CHECK(movement_steep(s), slope[k][2]); }
    // one on this map: the full table is used, the tile is crossed and never an end
    arena();
    {
        u16 c = beside(U_RAMZA, 1), col = (u16)(W->grid_row[TILE_Z[c]] + TILE_X[c]); u8 *s = (u8 *)W->surface + (col << 3), old = s[1];
        s[1] = (u8)((old & 0xE0) | 4); movement_profile(); W->ej = 255; W->move_kind = W->move_who = 0;
        st.unit[U_RAMZA].jump = 20; movement_ready(U_RAMZA); bfs(U_RAMZA, RT_NULL);
        CHECK(W->hw[c] & 65, 65); CHECK(st.reach[c] != 0xFF, 1); compute_reach(U_RAMZA); CHECK(st.reach[c], 0xFF); CHECK(make_path_cell(U_RAMZA, (u8)c), 0);
        plan(U_RAMZA); CHECK(W->ai_m[c], 0);
        s[1] = old; movement_profile();
    }
}
static void empty(void)
{
    u8 k, c, home; unsigned n;
    for (k = 0; k < 2; k++) {
        arena(); teach(U_RAMZA, k ? CHARGE_5 : JUMP_FIRST); st.unit[U_RAMZA].learned |= 0xFFF;
        unit_place(&st.unit[U_RAMZA], beside(foe, 2)); home = UNIT_CELL(&st.unit[U_RAMZA]);
        for (n = 0; n < NUNIT; n++) if (n != U_RAMZA) st.unit[n].sp = 1;
        st.act = st.sel = U_RAMZA; st.ai = AI_OFF; st.moved = st.acted = 0; st.mode = M_MENU; sw_step(0);
        aim(k ? CHARGE_5 : JUMP_FIRST); CHECK(st.mode, M_AIM);
        for (c = 0; c < MAP_N; c++) if (st.reach[c] == 1 && !unit_at_cell(c)) break;
        CHECK(c < MAP_N, 1); cursor_place(c); CHECK(pickable(c, 1), 1);
        CHECK(sw_step(K_ENTER), 1);
        CHECK(st.pending[U_RAMZA].state, k ? DEFER_CHARGING : DEFER_AIRBORNE); CHECK(st.pending[U_RAMZA].tile, c);
        CHECK(st.acted, 1); CHECK(st.deny, 0);
        // it falls on nobody: no blow, the unit back on its tile, the battle goes on
        sw_step(0); st.unit[U_RAMZA].sp = 1; turn_end(0, 0);
        for (n = 0; n < 4000 && st.pending[U_RAMZA].state; n++) CHECK(sw_step(0), 1);
        printf("  %s on an empty tile: over after %u frames\n", k ? "Charge" : "Jump", n);
        CHECK(st.pending[U_RAMZA].state, DEFER_NONE); CHECK(UNIT_CELL(&st.unit[U_RAMZA]), home);
        CHECK(unit_airborne(&st.unit[U_RAMZA]), 0);
        for (n = 0; n < NUNIT; n++) if (st.unit[n].team == TEAM_ENEMY) CHECK(st.unit[n].hp, 200);
    }
    // an ordinary attack still needs somebody
    arena(); unit_place(&st.unit[U_RAMZA], beside(foe, 2)); st.act = st.sel = U_RAMZA; st.ai = AI_OFF; st.moved = st.acted = 0;
    aim(NO_ABIL); for (c = 0; c < MAP_N; c++) if (st.reach[c] == 1 && !unit_at_cell(c)) { CHECK(pickable(c, 1), 0); cursor_place(c); break; }
    sw_step(0); CHECK(sw_step(K_ENTER), 1); CHECK(st.acted, 0);
}
int main(void)
{
    traps(); kept(); raise(); orders(); steep(); empty();
    printf("ai-rules failures %u checks %u\n", failures, checks);
    return failures != 0;
}
