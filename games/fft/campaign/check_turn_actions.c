// The Turn window's deferred actions (3DS KCK_19): FFT's AT list mixes the units' turns with
// the charged and pending actions (battle_action_calculate_at_list), [diamond] held on an
// action's row shows where it lands, and [right]/[left] over an ability list's entry previews
// where the action would land (battle_menu_build_ability_preview_at_list). The window is
// fitted to its whole list (CHOICE_MENU.md rule 2). Asserted on state.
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

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void press(u32 k) { step(k); step(0); step(0); step(0); }
static void settle(void) { u8 f; for (f = 0; f < 40; f++) step(0); }
static void shot(const char *name)
{
    char p[256];
    if (!getenv("SHOT_KCK19")) return;
    snprintf(p, sizeof p, "%s/%s.png", getenv("SHOT_KCK19"), name);
    sw_write_png(p, 3);
}
// Where the list puts the caster's action: in the deep list, its row's index, or 255.
static u8 action_row(u8 a)
{
    u8 deep[ORDER_DEEP], n = turn_forecast(deep, ORDER_DEEP), i;
    for (i = 0; i < n; i++) if (deep[i] == (u8)(ORDER_ACT | a)) return i;
    return 255;
}
// The units' turns coming before tick t, counted from their CT alone (one turn each: the
// ticks checked here are shorter than any unit's second turn). An action at tick t resolves
// before the turns reached at that same tick (pending_next runs before the CT gain).
static u8 turns_before(u8 t)
{
    u8 i, n = 0;
    for (i = 0; i < NUNIT; i++) {
        const Unit *u = &st.unit[i];
        u8 sp = u->sp ? u->sp : 1;
        if (i == st.act || !u->hp || !unit_on_field(u)) continue;
        if ((u->ct >= 100 ? 0 : (100 - u->ct + sp - 1) / sp) < t) n++;
    }
    return n;
}
// Opens the window's row r and returns the code under the glove.
static u8 order_row(u8 r)
{
    u8 i;
    for (i = 0; i < r; i++) press(K_DOWN);
    settle();
    return st.turns[st.status_row - (u8)W->win_k[1]];
}
// The Turn window's width, from its own labels: every row of the whole list ("NN name", an
// action's "NN Ability [Caster]"), measured in the window's font, + 13 (one free pixel before
// the scroll triangle; + 17 for an enemy's diamond), ORDER_WIDE at most -- composed here by snprintf, apart from turn_page's sums.
static u8 fitted_width(void)
{
    u8 deep[ORDER_DEEP], n = turn_forecast(deep, ORDER_DEEP), i, w = 0;
    char s[64];
    for (i = 0; i < n; i++) {
        u8 a = deep[i] & 0x7F, v;
        if (deep[i] & ORDER_ACT) snprintf(s, sizeof s, "%02u %s [%s]", i + 1, ABIL_NAME(order_ability(deep[i])), unit_name(a));
        else snprintf(s, sizeof s, "%02u %s", i + 1, unit_name(a));
        v = (u8)(ui_width(s) + (st.unit[a].team == TEAM_ENEMY ? 17 : 13));
        if (v > w) w = v;
    }
    return w < ORDER_WIDE ? w : ORDER_WIDE;
}
// The title tab ("Turn order") stays inside the body: the body is never widened to it.
static int tab_inside(void) { return W->win_w >= ui_width("Turn order") + 6; }
typedef struct { u8 pending[sizeof st.pending]; u8 ct[UNIT_CAPACITY]; u8 mode, menu, sub, skill, act; u16 cell; } Snap;
static void snap(Snap *s)
{
    u8 i;
    memset(s, 0, sizeof *s);
    memcpy(s->pending, st.pending, sizeof s->pending);
    for (i = 0; i < NUNIT; i++) s->ct[i] = st.unit[i].ct;
    s->mode = st.mode; s->menu = st.menu; s->sub = st.sub; s->skill = st.skill; s->act = st.act;
    s->cell = CURSOR_CELL;
}
static int same(const Snap *s)
{
    Snap now;
    snap(&now);
    return !memcmp(s, &now, sizeof now);
}

int main(void)
{
    u8 a, c, r = 0, row, code, units_w;
    u16 frames;

    // Units only: the window is as narrow as their longest name allows, the same on every page.
    sw_init(101);                                  // Orbonne, Ramza's turn menu
    a = st.act;
    settle();
    press(K_APPS);
    settle();
    units_w = W->win_w;
    check("[APPS] with units only: fitted to the longest name", st.mode == M_ORDER && units_w == fitted_width()
          && units_w < 64 && tab_inside());
    printf("turn window: units only %u px\n", units_w);
    shot("turn-width-units");
    for (c = 0; c < 8; c++) press(K_DOWN);
    settle();
    check("...the same width on the next page", (u8)W->win_k[1] > 0 && W->win_w == units_w);
    press(K_B);
    settle();
    check("...[shift] closes it", st.mode == M_MENU);

    // A charged Fire: its row, at the tick it resolves, with its ability and caster.
    for (c = 0; c < MAP_N && !r; c++) r = command_cast(a, c, 0x10, 0);
    check("Fire is cast on a tile and charges", r == 2 && st.pending[a].state == DEFER_CAST_TILE
          && st.pending[a].ability == 0x10 && st.pending[a].ticks);
    row = action_row(a);
    check("the list carries its row", row != 255);
    check("...after the active turn and the turns before its tick, before the ones at it",
          row == 1 + turns_before((u8)(st.pending[a].ticks + st.open_ct_phase)));
    settle();
    press(K_APPS);
    settle();
    check("[APPS] with a Fire row: wider, fitted to that row", st.mode == M_ORDER && W->win_w == fitted_width()
          && W->win_w > units_w && tab_inside());
    printf("turn window: with Fire %u px\n", W->win_w);
    code = order_row(row);
    check("...the glove on the action's row", code == (u8)(ORDER_ACT | a) && st.status_row == row);
    check("...which stands for Fire", order_ability(code) == 0x10 && !strcmp(ABIL_NAME(0x10), "Fire"));
    check("...the cursor on its caster", CURSOR_CELL == UNIT_CELL(&st.unit[a]));
    shot("turn-fire-row");

    // [MODE] describes the row (CHOICE_MENU.md rule 10).
    press(K_MODE);
    { u8 f; for (f = 0; f < 4; f++) step(0); }
    check("[MODE] on the action's row shows its help", W->help && st.mode == M_ORDER && window_note());
    shot("turn-fire-help");
    press(K_MODE);
    check("...[MODE] again closes it", !W->help && st.mode == M_ORDER);

    // [diamond] held: the cursor on the target, the area ringed; let go, back on the list.
    {
        u16 t = st.pending[a].tile, cell;
        u8 i, in = 0;
        for (i = 0; i < 4; i++) step(K_C);
        for (cell = 0; cell < MAP_N; cell++) if (st.reach[cell] == 1) in++;
        check("[diamond] held on the row puts the cursor on Fire's target", CURSOR_CELL == t);
        check("...ringed as an aim, its area in", st.mode == M_ORDER && st.back == M_AIM && st.reach[t] == 1 && in >= 1);
        step(K_C | K_MODE); step(K_C); step(K_C);
        check("...[MODE] opens no help while it is held", !W->help && CURSOR_CELL == t);
        { u8 f; for (f = 0; f < 60; f++) step(K_C); }
        shot("turn-fire-target");
        settle();
        check("...letting it go returns to the list", st.mode == M_ORDER && st.back == M_MENU
              && !(st.status_info & ORDER_AREA) && st.status_row == row);
        check("...the cursor back on the caster", CURSOR_CELL == UNIT_CELL(&st.unit[a]));
    }
    press(K_B);
    check("[shift] closes the list, back to the turn menu", st.mode == M_MENU && st.pending[a].state == DEFER_CAST_TILE);

    // The row goes with the charge: cancelled (the caster KO, or the deferral dropped) ...
    {
        u8 hp = st.unit[a].hp;
        st.unit[a].hp = 0;
        check("a KO caster's action has no row", action_row(a) == 255);
        st.unit[a].hp = hp;
        check("...back with the caster", action_row(a) != 255);
        st.pending[a].state = DEFER_NONE;
        check("a cancelled charge has no row", action_row(a) == 255);
        st.pending[a].state = DEFER_CAST_TILE;
    }
    // ... or resolved: the clock runs (the AI plays its turns) until Fire goes off.
    st.dbg |= DBG_FAST;
    st.menu = MN_WAIT; press(K_ENTER); press(K_ENTER);
    for (frames = 0; frames < 30000 && st.pending[a].state != DEFER_NONE; frames++) step(0);
    check("the charge resolves: Fire goes off", st.pending[a].state == DEFER_NONE && st.unit[a].hp && st.abil == 0x10);
    check("...and its row is gone", action_row(a) == 255);

    // The Act list has no preview (the source's Act menu has none; only
    // battle_menu_run_scrolling_ability_list_thread starts battle_menu_preview_ability_turn_at_list):
    // [right] and [left] do nothing there, on Attack or on a command set.
    sw_init(101);
    a = st.act;
    st.menu = MN_ACT; press(K_ENTER); settle();
    {
        Snap s;
        snap(&s);
        check("the Act list opens on Attack", st.mode == M_ACTS && st.sub == 0);
        press(K_RIGHT); settle();
        check("[right] on Attack does nothing", st.mode == M_ACTS && st.sub == 0 && same(&s));
        press(K_LEFT); settle();
        check("[left] on Attack does nothing", st.mode == M_ACTS && st.sub == 0 && same(&s));
        press(K_DOWN); settle();
        snap(&s);
        press(K_RIGHT); settle();
        press(K_LEFT); settle();
        check("[right]/[left] on a command set do nothing", st.mode == M_ACTS && st.sub == 1 && same(&s));

        // An ability list: a one-turn entry lands at once, a charged one at its tick.
        press(K_ENTER); settle();
        check("the set's ability list opens", st.mode == M_SKILLS);
        snap(&s);
        press(K_RIGHT); settle();
        check("[right] on a one-turn ability previews it first", st.mode == M_ORDER && st.back == M_SKILLS
              && (st.status_info & ORDER_PREVIEW) && st.status_row == 0 && st.turns[0] == (u8)(ORDER_ACT | a)
              && order_ability(st.turns[0]) == known_cmd(a, st.skill) && order_ticks(a, known_cmd(a, st.skill)) == 0);
        shot("turn-preview-ability");
        press(K_LEFT); settle();
        check("...[left] closes it with nothing changed", st.mode == M_SKILLS && same(&s));
        press(K_LEFT); settle();
        check("[left] previews it too", st.mode == M_ORDER && st.back == M_SKILLS && (st.status_info & ORDER_PREVIEW)
              && st.turns[0] == (u8)(ORDER_ACT | a));
        press(K_B); settle();
        check("...[shift] closes it with nothing changed", st.mode == M_SKILLS && same(&s));
    }
    // A charged entry (the Archer's Aim, check_charge_hands.c): its row at the charge's tick.
    sw_init(101);
    a = st.act;
    st.unit[a].set = 8; st.unit[a].learned = 1;
    st.menu = MN_ACT; press(K_ENTER); settle();
    press(K_DOWN); press(K_ENTER); settle();
    {
        Snap s;
        AbId ab = known_cmd(a, st.skill);
        u8 t = order_ticks(a, ab);
        snap(&s);
        check("an Aim list on a charged entry", st.mode == M_SKILLS && ab != NO_ABIL && t > 0 && t < 15);
        press(K_RIGHT); settle();
        code = st.turns[st.status_row - (u8)W->win_k[1]];
        check("[right] on it previews the charge at its tick", st.mode == M_ORDER && code == (u8)(ORDER_ACT | a)
              && st.status_row == turns_before(t) && order_ability(code) == ab);
        check("...the window fitted to its Charge +1 row", W->win_w == fitted_width() && W->win_w > units_w
              && !strcmp(ABIL_NAME(ab), "Charge +1"));
        printf("turn window: with Charge +1 %u px\n", W->win_w);
        check("...the cursor on the unit, no charge made", CURSOR_CELL == UNIT_CELL(&st.unit[a])
              && st.pending[a].state == DEFER_NONE);
        shot("turn-preview-charge");
        press(K_LEFT); settle();
        check("...[left] closes it with nothing changed", st.mode == M_SKILLS && same(&s));
    }

    printf("turn-actions failures %u checks %u\n", failures, checks);
    return failures != 0;
}
