// The camera that turns by itself (Settings' Camera row), for the AI's turns only: on the player's
// own turns nothing but [F1] / [F5] turns the view, not their opening, not Move, not an action
// (the user, 2027-01-01). Every action is framed even when both units are on screen, "still" keeps
// the camera then. An AI plan that only walks (3DS report 33ec1740) turns before the walk to the
// view hiding the unit least on its tile; "actions only" and "still" keep the view, and a plan
// that acts after its walk waits for it. The view an AI turned stays turned.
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

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void press(u32 k) { step(k); step(0); step(0); step(0); }

// A free standable cell where unit a is more than half hidden and another view shows it better,
// with a free neighbour for its target; MAP_N: none
static u16 hidden_cell(u8 a, u8 *view, u16 *beside)
{
    static const s8 dx[4] = { 1, -1, 0, 0 }, dz[4] = { 0, 0, 1, -1 };
    u16 home = UNIT_CELL(&st.unit[a]), c;
    for (c = 0; c < MAP_N; c++) {
        u8 q, k;
        if (!map_tiles[c].walk || unit_at_cell((u8)c)) continue;
        unit_place(&st.unit[a], (u8)c);
        q = view_pick(a, NUNIT);
        unit_place(&st.unit[a], (u8)home);
        if (q == 0xFF) continue;
        for (k = 0; k < 4; k++) {
            s16 x = (s16)TILE_X[c] + dx[k], z = (s16)TILE_Z[c] + dz[k];
            u16 n;
            if (x < 0 || z < 0 || x >= MAP_W || z >= MAP_H) continue;
            n = (u16)(z * MAP_W + x);
            if (map_tiles[n].walk && !unit_at_cell((u8)n)) { *view = q; *beside = n; return c; }
        }
    }
    return MAP_N;
}

// Ramza acts on the first enemy, moved next to him; returns the frames until the action runs
static u16 act_from(u16 cell, u16 beside, u8 still, u8 *rot_after)
{
    u8 a = st.act, t = 0, i;
    u16 n = 0;
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY && st.unit[i].hp) { t = i; break; }
    unit_place(&st.unit[a], (u8)cell); unit_place(&st.unit[t], (u8)beside);
    st.scenery = (u8)((st.scenery & ~SCENERY_CAM_STILL) | (still ? SCENERY_CAM_STILL : 0));
    st.ai = AI_OFF; st.want = 0xFF; st.turn = 0;
    act_start(a, t);
    while (st.mode == M_ACT && !st.act_t && n < 60) { step(0); n++; }
    *rot_after = st.rot;
    return n;
}

// An AI plan for the unit on turn: walk to cell, then ab (AI_NONE: nothing); ai_camera and the
// first step of the plan, then the frames of a turn; returns the view the walk starts in
static u8 ai_walk(u16 cell, AbId ab, u8 nomove, u8 still)
{
    u8 n = 0;
    st.dbg = (u8)((st.dbg & ~CAM_NO_MOVE) | (nomove ? CAM_NO_MOVE : 0));
    st.scenery = (u8)((st.scenery & ~SCENERY_CAM_STILL) | (still ? SCENERY_CAM_STILL : 0));
    st.want = st.ai_view = 0xFF; st.turn = 0;
    st.acted = st.moved = 0; st.ai_ab = ab; st.ai_o = (u8)cell; st.ai_tgt = (u8)cell;
    ai_camera(); ai_next();
    while ((st.turn || st.want != 0xFF) && n++ < 3 * TURN_FRAMES) step(0);
    return st.rot;
}

int main(void)
{
    u8 view = 0, rot0, rot;
    u16 beside = 0, cell, waited;

    sw_init(101);                                  // Orbonne, Ramza's turn menu
    check("the battle starts on the turn menu", st.mode == M_MENU);
    check("the camera is dynamic by default",
          !(st.scenery & SCENERY_CAM_STILL) && !(st.dbg & CAM_NO_MOVE));
    cell = hidden_cell(st.act, &view, &beside);
    check("Orbonne has a tile where Ramza is more than half hidden", cell < MAP_N);
    rot0 = st.rot;

    waited = act_from(cell, beside, 0, &rot);
    check("the player's action, its actor hidden: no turn, it starts at once", waited <= 1 && rot == rot0);

    for (rot0 = 0; rot0 < 4; rot0++) {             // the player's turn opens and Move opens, in any view
        u8 f, a;
        if (!views[rot0]) continue;
        sw_init(101);
        a = st.act;
        unit_place(&st.unit[a], (u8)cell); cursor_place((u8)cell);
        st.rot = rot0; hl_seq++;
        turn_start();                              // whoever comes: run to the player's menu
        for (f = 0; st.ai && f < 2; f++) { st.ai = AI_OFF; st.mode = M_MENU; }
        st.act = st.sel = a; st.want = 0xFF; rot = st.rot;
        for (f = 0; f < 40; f++) step(0);
        check("the player's turn opens without turning", st.rot == rot && !st.turn);
        st.mode = M_MENU; st.menu = MN_MOVE; step(K_ENTER);
        for (f = 0; f < 90; f++) step(0);
        check("Move opens without turning", st.mode == M_TARGET && st.rot == rot && !st.turn && st.want == 0xFF);
    }
    sw_init(101); rot0 = st.rot;

    // framing: both units on screen, the camera off their midpoint
    {
        s16 tx, ty;
        u8 a, t;
        sw_init(101);
        a = st.act; t = (u8)(a == 0 ? 1 : 0);
        st.mode = M_ACT; st.atk = a; st.tgt = t; st.act_t = 0;
        {
            Feet fa = unit_feet(st.rot, a), ft = unit_feet(st.rot, t);
            st.camx = (s16)(((fa.x + ft.x) >> 1) - RT_W / 2 + 6); st.camy = (s16)(((fa.y + ft.y) >> 1) - RT_H / 2);
            cam_clamp(&st.camx, &st.camy);
            if (cam_sees(fa.x, fa.y) && cam_sees(ft.x, ft.y)) {
                st.scenery |= SCENERY_CAM_STILL; cam_target(&tx, &ty);
                check("still: both seen, the camera stays", tx == st.camx && ty == st.camy);
                st.scenery &= (u8)~SCENERY_CAM_STILL; cam_target(&tx, &ty);
                check("dynamic: the action is framed anyway", tx != st.camx || ty != st.camy);
            } else check("the framing fixture sees both units", 0);
        }
        st.mode = M_MENU;
    }

    // Settings: the Camera row cycles dynamic -> actions only -> still and names it
    sw_init(101);
    press(K_CATALOG | K_APPS);
    check("Settings open", st.config == 1);
    {
        u8 rows = 0;
        while (st.config_row != CONFIG_CAMERA && rows++ < CONFIG_ROWS) press(K_DOWN);
        check("Settings list the Camera row", st.config_row == CONFIG_CAMERA);
        press(K_ENTER);
        check("ENTER: the camera for the actions only",
              !(st.scenery & SCENERY_CAM_STILL) && (st.dbg & CAM_NO_MOVE));
        press(K_ENTER);
        check("ENTER again: the camera still", (st.scenery & SCENERY_CAM_STILL) && !(st.dbg & CAM_NO_MOVE));
        press(K_ENTER);
        check("ENTER a third time: dynamic", !(st.scenery & SCENERY_CAM_STILL) && !(st.dbg & CAM_NO_MOVE));
        press(K_LEFT);
        check("LEFT: back to still", (st.scenery & SCENERY_CAM_STILL) != 0);
        press(K_RIGHT);
        if (getenv("SHOT")) sw_write_png(getenv("SHOT"), 2);
    }

    // an AI plan that only walks, to a tile that hides its unit (3DS report 33ec1740)
    sw_init(101);
    cell = hidden_cell(st.act, &view, &beside);
    rot0 = st.rot;
    rot = ai_walk(cell, AI_NONE, 0, 0);
    check("dynamic: an AI move alone walks", st.ai == AI_MOVE);
    check("...in the view hiding its unit least, turned before the walk", rot == view && rot != rot0);
    sw_init(101);
    check("actions only: an AI move alone keeps the view", ai_walk(cell, AI_NONE, 1, 0) == rot0);
    sw_init(101);
    check("still: an AI move alone keeps the view", ai_walk(cell, AI_NONE, 0, 1) == rot0);
    sw_init(101);
    rot = ai_walk(cell, NO_ABIL, 0, 0);
    check("an AI plan that acts after its walk turns after it, not before",
          rot == rot0 && st.want == 0xFF && st.ai_view == view);

    printf("cam-dynamic failures %u checks %u\n", failures, checks);
    return failures != 0;
}
