// THE GAME OVER'S CLIMB (../over.inc) on every battle of Chapter I, four views, with the shipping
// effect flags: a defeat takes the camera above the scenery into a black sky, then the battle
// returns why it was lost and leaves the campaign's save as it was.
// over FRAMES_DIR SCENARIO PERSON: that battle's defeat as PNGs instead (a film for a review).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif
#include "../objective_bank.h"

static unsigned checks, failures, longest;
#define CHECK(v, want, what) do { long v_ = (long)(v), w_ = (long)(want); checks++; if (v_ != w_) { \
    failures++; printf("FAIL %u view %u %s: %ld, expected %ld\n", scenario, view, what, v_, w_); } } while (0)

enum { PARTY, RAMZA, GOAL };            // who falls
static const char *speaker(u8 code)
{
    const u8 *p = pgfx + 7;
    if (code < OVER_WHO || code - OVER_WHO >= pgfx[6]) return "";
    for (code -= OVER_WHO; code; code--) { p++; while (*p++) ; }
    return (const char *)p + 1;
}
static u8 all_black(void)
{
    u8 x, y;
    for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W / 8; x++)
        if ((((u8 *)rt_light)[y * RT_PBYTES + x] & ((u8 *)rt_dark)[y * RT_PBYTES + x]) != 0xFF) return 0;
    return 1;
}
// 0: the battle has no such person
static u8 lose(u16 scenario, u8 view, u8 who, u8 skip, const char *dir)
{
    unsigned f; u8 i, k = 0, climbed = 0, black = 0; s16 camy; u16 goal = 0; char want[24] = "", png[256];
    sw_init(scenario);
    for (f = 0; f < 4000 && (st.open_stage || st.open_fade || st.banner); f++) sw_step(f % 4 ? 0 : K_ENTER);
    CHECK(W != NULL, 1, "the battle loads"); if (!W) return 0;
    if (!views[view]) return 1;
    st.ai = AI_OFF; st.mode = M_BROWSE; st.want = 0xFF; st.rot = view;
    for (f = 0; f < 12; f++) sw_step(0);
    if (W->goal) goal = GO_PROTECT(W->goal);
    for (i = 0; i < NUNIT; i++) {
        Unit *u = &st.unit[i];
        if (who == PARTY && u->team != TEAM_ENEMY) u->hp = 0;
        if (who == RAMZA && i == U_RAMZA) { u->hp = 0; u->dc = DC_CRYSTAL; k = 1; }
        if (who == GOAL && goal & 1U << i) { u->hp = 0; k = 1; snprintf(want, sizeof want, "%s", unit_name(i)); }
    }
    if (who == RAMZA) strcpy(want, "Ramza");
    if (who == PARTY && goal) for (i = 0; i < NUNIT; i++) if (goal & 1U << i) snprintf(want, sizeof want, "%s", unit_name(i));
    if (who != PARTY && !k) return 0;
    end_battle(END_DEFEAT);
    CHECK(st.banner, 0, "no banner"); CHECK(st.open_handoff, 0, "nothing returned yet");
    camy = st.camy;
    for (f = 0; f < 400; f++) {
        if (!sw_step(skip && f == 20 ? K_ENTER : f < 5 ? K_ENTER : 0)) break;
        if (dir) { snprintf(png, sizeof png, "%s/b%04u.png", dir, f); sw_write_png(png, 1); }
        if (st.camy > camy) CHECK(st.camy, camy, "the view never comes back down");
        if (st.camy < camy) climbed = 1;
        camy = st.camy; black = all_black();
    }
    CHECK(f < 400, 1, "the climb ends"); CHECK(climbed, 1, "the view climbs"); CHECK(black, 1, "the last frame is black");
    if (skip) CHECK(f < 24, 1, "a key skips it"); else if (f > longest) longest = f;
    CHECK(*want ? st.open_handoff >= OVER_WHO : st.open_handoff == OVER_PARTY, 1, "why it was lost");
    checks++;
    if (strcmp(speaker(st.open_handoff), want)) {
        failures++; printf("FAIL %u: \"%s\" fell, the battle says \"%s\"\n", scenario, want, speaker(st.open_handoff));
    }
    return 1;
}

int main(int argc, char **argv)
{
    // (not 4, Mandalia's first battle: it ships views 2 and 3 only, a door on view 0 reads none;
    // 10 and 11 are the same map)
    static const u16 bands[] = { 1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18 };
    unsigned i, v, goals = 0;
    if (argc == 4) return !lose((u16)atoi(argv[2]), 0, (u8)atoi(argv[3]), 0, argv[1]);
    for (i = 0; i < sizeof bands / sizeof *bands; i++) {
        u16 scenario = (u16)(bands[i] * 100 + 1);
        for (v = 0; v < 4; v++) lose(scenario, (u8)v, PARTY, 0, NULL);
        lose(scenario, 0, RAMZA, 1, NULL);
        goals += lose(scenario, 0, GOAL, 0, NULL);
    }
    { u16 scenario = 0; u8 view = 0; CHECK(goals > 0, 1, "a battle protects someone"); }
    printf("over checks %u failures %u, %u battles, %u protect someone, longest climb %u frames\n",
           checks, failures, i, goals, longest);
    return failures != 0;
}
