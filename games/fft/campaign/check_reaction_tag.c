// THE TARGET'S REACTION SHOWS UNDER THE FORECAST (user 2026-12-22: "Counter, Counter
// Tackle... quand on vise un ennemi", choice B: a black tag with the name in white).
//
// Built with the shipping effect flags, on the real battles (Orbonne door 101, Gariland 261).
// The acting unit opens Act > Attack, an enemy is put on a cell it reaches and the cursor on
// it; the HUD then prepares the forecast. Read on the state, not on the pixels:
//  - an enemy with a live reaction (Counter, Counter Tackle, Hamedo) shows the tag: the
//    forecast buffer's tag byte is set (forecast_panel.inc) and the name is its ability's;
//  - the same enemy without a reaction shows none;
//  - nor does one that cannot react now (Stop: reaction_live is false);
//  - the area UI's box never carries one (forecast_panel_text clears it).
// OUT OF REACH, IT SAYS SO (user 2027-01-01, a Potion one tile too short of Algus, 3DS 6eb07da4):
// the cursor on a unit the action cannot reach reads "Too far", with no tag; the acting unit's
// own tile says nothing.
// THE REACTION THAT FIRES IS NAMED (user 2026-12-31, choice A; FFT announces it before it
// plays): the same tag, for either side, the first REACT_T ticks of the reaction's action and
// never outside it; a passive guard (Weapon Guard, MP Switch...) names nothing, as in FFT.
#include <stdio.h>
#include <string.h>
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
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void press(u32 k) { step(k); step(0); step(0); step(0); }
static void check(const char *map, const char *what, unsigned got, unsigned want)
{
    checks++;
    if (got != want) { failures++; printf("FAIL %s: %s: %u, expected %u\n", map, what, got, want); }
}
static u8 tag_shown(void) { return ((const u8 *)W->forecast[1])[0] != 0; }
static u8 tag_pixels(void)              // the tag's mask has a pixel somewhere (it was drawn)
{
    const u8 *m = (const u8 *)W->forecast[2] + FC_TAG;
    u8 r, k, any = 0;
    for (r = 0; r < FC_ROWS; r++, m += RT_PBYTES) for (k = 0; k < 10; k++) any |= m[k];
    return any != 0;
}
// The forecast for the cursor's unit, prepared again from scratch (the cache keys on the
// target and the ability, not on the reaction this check changes under it).
static void stop(u8 who, u8 add)               // the source bit itself: reaction_live reads it
{
    u8 *b = &st.unit[who].statuses.inflicted[SID_STOP >> 3], bit = (u8)(0x80 >> (SID_STOP & 7));
    *b = add ? (u8)(*b | bit) : (u8)(*b & ~bit);
}
static void forecast_again(void)
{
    u8 g;
    W->fc_key = 0;
    for (g = 0; g < 12; g++) step(0);
}

static void battle(u16 door, const char *map)
{
    u8 e, c, g;
    sw_init(door);
    if (st.mode != M_MENU) { printf("FAIL %s: door %u does not open on a turn menu\n", map, door); failures++; return; }
    st.menu = MN_ACT; press(K_ENTER);
    st.sub = 0; press(K_ENTER);                     // Act's first entry: Attack
    check(map, "Attack opens the aim", st.mode, M_AIM);
    if (st.mode != M_AIM) return;
    for (e = 0; e < NUNIT; e++) if (st.unit[e].team == TEAM_ENEMY && st.unit[e].hp) break;
    for (c = 0; c < MAP_N; c++) if (st.reach[c] == 1 && !unit_at_cell(c)) break;
    if (e >= NUNIT || c >= MAP_N) { printf("FAIL %s: no enemy (%u) or no free cell in reach (%u)\n", map, e, c); failures++; return; }
    unit_place(&st.unit[e], c); cursor_place(c);
    for (g = 0; g < 12; g++) step(0);
    check(map, "the cursor's unit is aimable", aim_ok(e), 1);

    {
        static const u16 ids[3] = { REACTION_COUNTER, REACTION_TACKLE, REACTION_HAMEDO };
        u8 k;
        for (k = 0; k < 3; k++) {
            st.reaction[e] = ids[k]; forecast_again();
            check(map, "forecast prepared for the enemy", W->fc_key != 0 && W->preview_target == e, 1);
            check(map, "a live reaction: tag shown", tag_shown(), 1);
            check(map, "a live reaction: tag drawn", tag_pixels(), 1);
            check(map, "the tag names the target's reaction", ABIL_NAME(st.reaction[W->preview_target]) != 0, 1);
            check(map, "the tag stays in the free bytes", (unsigned)(((const u8 *)W->forecast[1])[0] - 1) <= 10, 1);
            if (getenv("REACTION_TAG_PNG")) {   // the look, for a review only
                char name[256]; step(0);
                sprintf(name, "%s/%s-%u.png", getenv("REACTION_TAG_PNG"), map, k); sw_write_png(name, 4);
            }
        }
        check(map, "Counter's name", !strcmp(ABIL_NAME(REACTION_COUNTER), "Counter"), 1);
    }
    st.reaction[e] = 0; forecast_again();
    check(map, "no reaction: no tag", tag_shown(), 0);
    st.reaction[e] = REACTION_COUNTER; stop(e, 1); forecast_again();
    check(map, "Stop: the reaction cannot fire, no tag", reaction_live(e) ? 2 : tag_shown(), 0);
    stop(e, 0); forecast_again();
    check(map, "Stop gone: tag back", tag_shown(), 1);
    for (c = 0; c < MAP_N; c++) if (st.reach[c] != 1 && map_tiles[c].walk && !unit_at_cell(c)) break;
    if (c < MAP_N) {
        u8 was = (u8)CURSOR_CELL; char s[28];
        unit_place(&st.unit[e], c); cursor_place(c); forecast_again();
        check(map, "out of reach: its own line", W->fc_key, (u16)((FORECAST_FAR + 1) << 4 | (e + 1)));
        check(map, "out of reach: the plate is the cursor's unit", W->preview_target, e);
        check(map, "out of reach: no tag", tag_shown(), 0);
        forecast_text(st.act, e, FORECAST_FAR, s); check(map, "out of reach: Too far", !strcmp(s, "Too far"), 1);
        cursor_place(UNIT_CELL(&st.unit[st.act])); forecast_again();
        if (st.reach[CURSOR_CELL] != 1) check(map, "the acting unit's own tile: nothing", W->fc_key, 0);
        unit_place(&st.unit[e], was); cursor_place(was); forecast_again();
    }
    forecast_panel_text("area");                    // the area UI's line
    check(map, "the area box carries no tag", tag_shown(), 0);
}

// `a` strikes `t`, whose Brave is 100: is the reaction named while it plays, and only then?
static void fires(u8 enemy_strikes, u16 id, u8 named)
{
    u8 a, t, c, i, k, wrong = 0, late = 0, want[sizeof W->forecast];
    u16 ran = 0, shown = 0;
    const char *name = ABIL_NAME(id);
    sw_init(261);
    for (a = 0; a < NUNIT; a++) if ((st.unit[a].team == TEAM_ENEMY) == enemy_strikes && st.unit[a].hp) break;
    for (t = 0; t < NUNIT; t++) if ((st.unit[t].team == TEAM_ENEMY) != enemy_strikes && st.unit[t].hp) break;
    if (a >= NUNIT || t >= NUNIT) { printf("FAIL %s: no pair\n", name); failures++; return; }
    for (c = 0; c + 1 < MAP_N; c++)             // two free level cells side by side
        if (TILE_Z[c] == TILE_Z[c + 1] && !unit_at_cell(c) && !unit_at_cell(c + 1) && map_tiles[c].walk
            && map_tiles[c + 1].walk && map_tiles[c].stand == map_tiles[c + 1].stand) break;
    unit_place(&st.unit[a], c); unit_place(&st.unit[t], (u8)(c + 1));
    st.unit[a].hp = st.unit[a].max_hp = 400; st.unit[t].max_hp = 400;
    st.unit[t].hp = reaction_critical(id) ? 60 : 400;
    st.unit[t].brave = 100; st.reaction[a] = 0; st.reaction[t] = id;
    for (i = 0; i < 16; i++) st.bag[i] = 9;
    st.act = a; rt_seed = 5;
    attack(a, t);
    for (i = 0; i < 250 && st.mode == M_ACT; i++) {
        u8 run;
        step(0);
        run = st.mode == M_ACT && st.primary.running && !fx_washing();
        k = W->fc_key == FC_REACT && tag_shown() && tag_pixels();
        if (run && st.act_t < REACT_T) {
            ran++; shown += k;
            if (shown == 1 && k) {              // the same picture as this name's own tag
                memcpy(want, W->forecast, sizeof want);
                memset(W->forecast, 0, sizeof W->forecast); reaction_tag(id);
                wrong += memcmp(want, W->forecast, sizeof want) != 0;
            }
        } else if (st.mode == M_ACT && !st.primary.running) late += k;
    }
    check(name, enemy_strikes ? "fires for us" : "fires for the enemy", ran != 0, named);
    check(name, "named on every frame of its first second", shown, ran);
    check(name, "by its own name", wrong, 0);
    check(name, "not over the blow it answers", late, 0);
}

int main(void)
{
    static const u16 fire[] = { REACTION_COUNTER, REACTION_TACKLE, REACTION_CAUTION, REACTION_PA_SAVE,
                                REACTION_HP_RESTORE, REACTION_SPLIT, REACTION_HAMEDO };
    static const u16 quiet[] = { REACTION_WEAPON_GUARD, REACTION_MP_SWITCH, REACTION_BLADE_GRASP };
    u8 k;
    battle(101, "orbonne");
    battle(261, "gariland");
    for (k = 0; k < 2 * sizeof fire / sizeof *fire; k++) fires(k & 1, fire[k >> 1], 1);
    fires(1, REACTION_POTION, 1);               // (the enemy has no stock: reaction_potion)
    for (k = 0; k < sizeof quiet / sizeof *quiet; k++) fires(1, quiet[k], 0);
    printf("reaction-tag: %u checks, %u failures\n", checks, failures);
    return failures != 0 || !checks;
}
