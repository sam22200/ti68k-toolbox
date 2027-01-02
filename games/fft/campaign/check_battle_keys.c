// The campaign battle's keys, as the README's Controls table states them.
// QA.md B12: [F2]/[F4] did nothing from the turn menu -- the state a player's turn
// spends most of its time in -- because only the cursor branch read them.
#include <stdio.h>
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
static u8 cursor_at_unit(void) { return unit_at_cell(CURSOR_CELL); }
static u8 cursor_on(void) { u8 i; for (i = 0; i < NUNIT; i++)
    if (st.unit[i].max_hp && st.unit[i].hp && st.unit[i].x == st.cx && st.unit[i].z == st.cz) return (u8)(i + 1);
    return 0; }

int main(void)
{
    u8 first, second;
    sw_init(101);                                  // Orbonne, Ramza's turn menu
    check("the battle starts on the turn menu", st.mode == M_MENU);

    press(K_F4);
    first = cursor_on();
    check("[F4] from the turn menu looks around", st.mode == M_BROWSE);
    check("...with the cursor on another unit", first && first - 1 != st.act);
    press(K_F4);
    second = cursor_on();
    check("[F4] again steps on to a third unit", second && second != first);
    press(K_F2);
    check("[F2] steps back", cursor_on() == first);

    sw_init(101);
    press(K_F2);
    check("[F2] from the turn menu looks around too", st.mode == M_BROWSE && cursor_on() && cursor_on() - 1 != st.act);

    // [diamond] held looking around: the Move reach of the unit under the cursor (QA 2026-12-05,
    // the source's free cursor), never walked; letting it go hides it (KCK_03); [shift] goes
    // back to the turn menu.
    sw_init(101);
    press(K_F4);
    first = cursor_on();
    {
        u8 who = first - 1, ux = st.unit[who].x, uz = st.unit[who].z, act = st.act, c, n = 0, far = 0xFF, i;
        for (i = 0; i < 4; i++) step(K_C);
        check("[diamond] held on a unit opens its Move reach", st.mode == M_TARGET && st.sel == who && st.act == act);
        for (c = 0; c < MAP_N; c++) if (st.reach[c] != 0xFF && st.reach[c] > 0) { n++; if (far == 0xFF) far = c; }
        check("...its reach is spread", n > 0 && !W->reach_wait);
        step(0);
        check("...letting [diamond] go hides it, the cursor still on that unit",
              st.mode == M_BROWSE && cursor_on() == first && st.sel == act);
        for (i = 0; i < 4; i++) step(K_C);
        if (far != 0xFF) cursor_place(far);
        step(K_C | K_ENTER); step(K_C);
        check("...[ENTER] never walks that unit", st.mode == M_TARGET && st.unit[who].x == ux && st.unit[who].z == uz);
        step(K_C | K_B); step(0);
        check("...[shift] goes back to the active unit's turn menu", st.mode == M_MENU && st.act == act);
        press(K_ESC); cursor_place(UNIT_CELL(&st.unit[act])); press(K_C);
        check("[diamond] on the active unit opens nothing", st.mode == M_BROWSE);
        press(K_B); st.menu = MN_MOVE; press(K_ENTER);
        check("Move then opens the active unit's own reach", st.mode == M_TARGET && st.sel == act);
    }

    // A charging unit's Act lists carry the source's note 0x8001 (QA 2026-12-05 B3), the turn
    // menu does not, and a new action still cancels the charge.
    sw_init(101);
    st.pending[st.act].state = DEFER_CAST_TILE; st.pending[st.act].ability = 0x10;
    st.menu = MN_ACT; press(K_ENTER);
    { u8 f; for (f = 0; f < 40; f++) step(0); }      // the Act window composed, then blitted
    check("a charging unit's Act list asks for the note", st.mode == M_ACTS && window_note());
    if (getenv("SHOT_B3")) sw_write_png(getenv("SHOT_B3"), 3);
    press(K_B);
    check("...its turn menu does not", st.mode == M_MENU && !window_note());
    st.pending[st.act].state = DEFER_NONE;
    check("...nor a unit that does not charge", !window_note());

    // A charging unit wears the charge star above its head (3DS KCK_04: the report came from a
    // state that set the deferred action by RAM and not the Charging bit the real order sets).
    // On its own turn the star shares the pointer's slot, turn about, and leaves the list of
    // statuses drawn beside it.
    sw_init(101);
    {
        u8 a = st.act, c, r = 0;
        const u16 *pic;
        check("no star before the order", !unit_picto(a));
        for (c = 0; c < MAP_N && !r; c++) r = command_cast(a, c, 0x10, 0);   // Fire, on a tile
        pic = unit_picto(a);
        check("on its own turn a charged spell puts the star in its pointer's slot, not beside it",
              r == 2 && st.mode == M_MENU && !pic && (core_status_current(&st.unit[a].statuses, 0) & 0x0D));
        st.act = (u8)(a + 1);                       // another unit's turn
        pic = unit_picto(a);
        check("...on another's turn the star stands above it", pic &&
              pic >= picto_blob + PICTO_COUNT * PICTO_STRIDE && pic < picto_blob + PICTO_N * PICTO_STRIDE);
        st.act = a;
        st.unit[a].statuses.inflicted[3] |= 0x80;   // and Poison: beside the pointer
        pic = unit_picto(a);
        check("...a status stands beside its pointer, not the star", pic &&
              (pic < picto_blob + PICTO_COUNT * PICTO_STRIDE || pic >= picto_blob + PICTO_N * PICTO_STRIDE));
    }

    // Float by nature shows no arrow over the head (3DS 2d0752f3: a Bomb, whose page says Normal; the
    // original has no Float bubble at all); the one cast on a unit keeps it.
    sw_init(101);
    {
        Unit *u = &st.unit[st.act];
        u->statuses.innate[2] |= 0x40;
        check("Float by nature: nothing above the head", !unit_picto(st.act));
        u->statuses.innate[2] = 0; u->statuses.inflicted[2] |= 0x40;
        check("...Float cast on it: its arrow", unit_picto(st.act) != 0);
    }

    // The treetops (walk 2: crossed, never stopped on) are not marked as a blow's or a single
    // target's tiles (3DS 84409791), but an area spell may be centred on one: the original's rule.
    sw_init(101);
    {
        static Tile wood[MAP_NMAX];
        const Tile *real = map_tiles;
        u8 a = st.act;
        u16 c, o = UNIT_CELL(&st.unit[a]);
        memcpy(wood, real, (u16)(MAP_N * sizeof *wood));
        map_tiles = wood;
        st.unit[a].eq[EQ_WEAPON] = 83;              // a bow
        attack_range(a);
        for (c = 0; c < MAP_N && st.reach[c] != 1; c++) ;
        check("a bow marks tiles", c < MAP_N);
        if (c < MAP_N) { wood[c].walk = 2; attack_range(a); check("...never a treetop", st.reach[c] != 1); wood[c].walk = 1; }
        skill_range(a, 0x93);                       // Throw Stone: one target
        for (c = 0; c < MAP_N && (st.reach[c] != 1 || c == o); c++) ;
        check("Throw Stone marks tiles", c < MAP_N);
        if (c < MAP_N) {
            wood[c].walk = 2; skill_range(a, 0x93);
            check("...never a treetop", st.reach[c] != 1);
            skill_range(a, 0x10);                   // Fire: an area
            check("...where Fire may be centred", st.reach[c] == 1);
        }
        map_tiles = real;
    }

    // A straight walk on Orbonne's flat forecourt passes through the guest standing in the way
    // (3DS bug a43bd925: Ramza leapt over it). FFT traces a path back trying adjacent tiles
    // before a horizontal jump, so an equal-cost walk wins.
    sw_init(101);
    {
        u8 a = st.act, n = 0, i, leap = 0;
        u16 c = node_at(st.unit[a].x, (s16)st.unit[a].z - 3, 0);
        if (c < MAP_N) n = make_path_cell(a, (u8)c);
        for (i = 0; i + 1 < n; i++)
            if ((u8)(PATH_X(i) - PATH_X(i + 1) + 1) > 2 || (u8)(PATH_Z(i) - PATH_Z(i + 1) + 1) > 2) leap = 1;
        check("a flat walk through an ally is walked, never leapt", n == 4 && !leap);
    }

    sw_init(101);
    press(K_APPS);
    check("[APPS] opens the turn order", st.mode == M_ORDER);

    sw_init(101);
    press(K_CATALOG | K_APPS);                     // the calculator's CATALOG sets both bits
    check("[CATALOG] opens the settings, not the turn order", st.config == 1 && st.mode != M_ORDER);
    press(K_CATALOG | K_APPS);
    check("[CATALOG] closes them", st.config == 0);
    press(K_MODE);
    check("[MODE] closes them too", st.config == 0);

    // [MODE] in the turn menus describes the entry the glove points at (CHOICE_MENU.md rule
    // 10, 3DS KCK_09), in the charge note's strip; [CATALOG] alone opens the settings there.
    sw_init(101);
    { u8 f; for (f = 0; f < 40; f++) step(0); }
    press(K_MODE);
    { u8 f; for (f = 0; f < 4; f++) step(0); }
    check("[MODE] on the turn menu shows the entry's help, not the settings",
          W->help && !st.config && st.mode == M_MENU && window_note());
    if (getenv("SHOT_HELP")) { char n[256]; sprintf(n, "%s-menu.png", getenv("SHOT_HELP")); sw_write_png(n, 3); }
    {
        u8 m = st.menu;
        press(K_DOWN);
        check("...up and down move under it, the help kept", W->help && st.menu != m && st.mode == M_MENU);
    }
    press(K_MODE);
    check("...[MODE] again closes it and does nothing else", !W->help && !st.config && st.mode == M_MENU && !window_note());
    press(K_MODE); press(K_B);
    check("...[shift] closes it and stays on the menu", !W->help && st.mode == M_MENU);
    st.menu = MN_ACT; press(K_ENTER);
    { u8 f; for (f = 0; f < 40; f++) step(0); }
    press(K_MODE);
    { u8 f; for (f = 0; f < 4; f++) step(0); }
    check("[MODE] on the Act list shows its help", W->help && st.mode == M_ACTS && window_note());
    if (getenv("SHOT_HELP")) { char n[256]; sprintf(n, "%s-act.png", getenv("SHOT_HELP")); sw_write_png(n, 3); }
    press(K_DOWN);
    { u8 f; for (f = 0; f < 4; f++) step(0); }
    check("...the job command's own text from the disc", W->help && st.sub == 1 && *set_help(st.unit[st.act].set));
    if (getenv("SHOT_HELP")) { char n[256]; sprintf(n, "%s-set.png", getenv("SHOT_HELP")); sw_write_png(n, 3); }
    press(K_ENTER);
    { u8 f; for (f = 0; f < 40; f++) step(0); }
    check("...[ENTER] closes it and opens the command's list", !W->help && st.mode == M_SKILLS);
    press(K_MODE);
    { u8 f; for (f = 0; f < 4; f++) step(0); }
    check("[MODE] on an ability shows the disc's own text for it", W->help && st.mode == M_SKILLS && window_note()
          && *ability_help(known_cmd(st.act, st.skill)));
    if (getenv("SHOT_HELP")) { char n[256]; sprintf(n, "%s-skill.png", getenv("SHOT_HELP")); sw_write_png(n, 3); }
    press(K_ESC);
    check("...[ESC] closes it and stays on the list", !W->help && st.mode == M_SKILLS);
    press(K_B);
    { u8 f; for (f = 0; f < 40; f++) step(0); }
    press(K_MODE); press(K_UP); press(K_ENTER);
    check("...[ENTER] closes it and acts: Attack aims", !W->help && st.mode == M_AIM);
    press(K_B); press(K_B);
    press(K_CATALOG | K_APPS);
    check("[CATALOG] on the turn menu still opens the settings", st.config == 1 && !W->help);
    press(K_CATALOG | K_APPS);

    // Settings: [F2]/[F4] over living units only (3DS bug d6919090), kept in the save's prefs.
    sw_init(101);
    press(K_CATALOG | K_APPS);
    {
        u8 i, ko = 0xFF, met = 0, rows = 0;
        while (st.config_row != CONFIG_CYCLE && rows++ < CONFIG_ROWS) press(K_DOWN);
        check("the settings list the F2/F4 row", st.config_row == CONFIG_CYCLE);
        press(K_ENTER);
        check("...which toggles living units only", (st.scenery & SCENERY_CYCLE_LIVE) != 0);
        if (getenv("SHOT")) sw_write_png(getenv("SHOT"), 2);
        press(K_MODE);
        for (i = 0; i < NUNIT; i++) if (i != st.act && st.unit[i].team == TEAM_ENEMY && st.unit[i].hp) { ko = i; break; }
        check("an enemy to knock out", ko != 0xFF);
        st.unit[ko].hp = 0;
        for (i = 0; i < 2 * NUNIT; i++) { press(K_F4); if (cursor_at_unit() == ko + 1) met = 1; }
        check("[F4] never stops on a KO unit", !met);
        st.scenery &= (u8)~SCENERY_CYCLE_LIVE;
        for (i = 0; i < 2 * NUNIT; i++) { press(K_F4); if (cursor_at_unit() == ko + 1) met = 1; }
        check("...and does again with every unit", met);
    }

    // Moved and acted, the facing opens by itself and [ENTER] there ends the turn (the user,
    // 2027-01-01); Settings' Facing row gives the menu back.
    {
        u8 hand, f, a, rows;
        for (hand = 0; hand < 2; hand++) {
            sw_init(101);
            for (f = 0; f < 40; f++) step(0);
            a = st.act;
            if (hand) {
                press(K_CATALOG | K_APPS);
                for (rows = 0; st.config_row != CONFIG_FACE && rows < CONFIG_ROWS; rows++) press(K_DOWN);
                check("the settings list the Facing row", st.config_row == CONFIG_FACE);
                if (getenv("SHOT_FACE")) sw_write_png(getenv("SHOT_FACE"), 3);
                press(K_ENTER); press(K_MODE);
                check("...which [ENTER] sets by hand", (st.dbg & FACE_BY_HAND) && !st.config);
            }
            st.moved = 1; step(0); step(0);
            check("moved only: the menu stays", st.mode == M_MENU);
            st.moved = 0; st.acted = 1; step(0); step(0);
            check("acted only: the menu stays", st.mode == M_MENU);
            st.moved = 1; step(0);
            check(hand ? "by hand: the menu stays" : "moved and acted: the facing opens", st.mode == (hand ? M_MENU : M_FACE));
            if (hand) continue;
            press(K_ENTER);
            check("a key meant for the last message does not end the turn", st.mode == M_FACE && st.act == a);
            press(K_ESC);
            check("[ESC] gives the menu, on Wait", st.mode == M_MENU && st.menu == MN_WAIT);
            for (f = 0; f < 30; f++) step(0);
            check("...which stays", st.mode == M_MENU);
            press(K_ENTER);
            for (f = 0; f < FACE_HOLD; f++) step(0);
            press(K_LEFT);
            check("the arrows turn the unit", st.mode == M_FACE && st.unit[a].face == face_of(-1, 0));
            press(K_ENTER);
            check("[ENTER] ends the turn", st.mode != M_FACE && !st.moved && !st.acted);
        }
    }

    // What a unit finds: the top bar, at least 2 s (60 frames at 30 a second), a movement gain 1 s.
    {
        static const struct { u8 pick, trap; u16 abil; } found[] = {
            { 240, 0, NO_ABIL }, { 1, 0, NO_ABIL }, { 0xFF, 0, NO_ABIL }, { PICK_TAUGHT, 0, NO_ABIL }, { 254, 1, NO_ABIL }, { 254, 0, 493 } };
        u8 k, n, bar;
        for (k = 0; k < sizeof found / sizeof *found; k++) {
            char name[256];
            sw_init(101);
            for (n = 0; n < 40; n++) step(0);
            st.moved = 1; st.mode = M_PICK; st.pick = found[k].pick; st.abil = found[k].abil; st.dmg = 12;
            W->trap_message = found[k].trap; W->move_post = 0; st.pick_t = 0;
            for (n = 0; n < 20; n++) step(0);
            for (n = bar = 0; n < 20; n++) bar |= ((const u8 *)rt_light)[n] & ((const u8 *)rt_dark)[n];
            check("the bar is on screen", bar == 0xFF);
            check("no Found window beside it", W->win_k[0] != M_PICK);
            if (getenv("SHOT_FOUND")) { sprintf(name, "%s-%u.png", getenv("SHOT_FOUND"), k); sw_write_png(name, 3); }
            while (st.mode == M_PICK && n < 200) { step(0); n++; }
            check("found: 2 s at least, a gain 1 s", k == 5 ? n <= 31 : n >= 60);
        }
    }

    printf("battle-keys failures %u checks %u\n", failures, checks);
    return failures != 0;
}
