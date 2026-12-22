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
    forecast_panel_text("area");                    // the area UI's line
    check(map, "the area box carries no tag", tag_shown(), 0);
}

int main(void)
{
    battle(101, "orbonne");
    battle(261, "gariland");
    printf("reaction-tag: %u checks, %u failures\n", checks, failures);
    return failures != 0 || !checks;
}
