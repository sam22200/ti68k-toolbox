// The level-up cheer (battle_unit_set_level_up_animation: SEQ 0x1c, the user's "hourra",
// 2026-12-20): the user of an action that levelled it up plays, from the "LvUp" on
// (CHEER_T), idle 11 / 16 for 6 frames, the wind-up P_WIND 6, the blow frame P_BLOW 22 frames
// lifted 1-8 rows, P_WIND 4, then the action ends (ACT_LVUP_END). In the air its body is
// drawn lifted, without the shadow its record carries, and the shadow stays on the ground
// (the user: "ombre au sol"). A unit that did not level up, a monster, a unit in water: no
// cheer. Built at the shipping flags (probe-ship), run from x/qa/fxdata.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s: %s\n", where, what); } } while (0)
static const char *where;

// unit u's frame at act_t t, as its pose key
static u16 key_at(u8 u, u8 t)
{
    st.act_t = t;
    render_poses = 0;
    unit_frame(st.rot, u);
    return W->actor_key[u];
}

// unit u's bank frame k (0-4 idle, P_*), as it faces now, as its pose key
static u16 bank_key(u8 u, u8 k)
{
    u8 dir = unit_direction(st.rot, u);
    if (k < 5 && (dir & 1)) k += 5; else if (k >= 5) k += dir & 1;
    actor_frame((u16)(st.unit[u].gfx * (2 * UNIT_FRAMES) + k + (dir & 2 ? UNIT_FRAMES : 0)), u);
    return W->actor_key[u];
}

static void run(u16 scenario, const char *name)
{
    static const u8 lift[CHEER_DOWN - CHEER_UP] = { 1, 1, 4, 4, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8,
                                                    7, 7, 7, 7, 4, 4, 1, 1 };
    u8 u, t, ok = 1, x, y, mirror;
    u16 pat[3] = { 0x0FF8, 0x1FFC, 0x0FF8 };
    char msg[96];
    where = name;
    sw_init(scenario);
    for (u = 0; u < NUNIT; u++) {
        const Unit *x = &st.unit[u];
        if (x->hp && !DC_OBJ(x->dc) && !unit_monster(x) && !unit_in_water(u) && (u16)(x->hp * 5) > x->max_hp) break;
    }
    CHECK(u < NUNIT, "a standing human");
    if (u == NUNIT) return;
    st.mode = M_ACT; st.atk = u; st.tgt = u; st.gain = 5; st.lvup = 1; st.abil = NO_ABIL;
    CHECK(ACT_REWARD_END == ACT_LVUP_END && ACT_LVUP_END == CHEER_T + CHEER_N, "a level up ends after the cheer");
    for (t = 0; t < CHEER_N; t++) {
        u8 want = t < 6 ? 2 : t < CHEER_UP || t >= CHEER_DOWN ? P_WIND : P_BLOW;
        if (key_at(u, (u8)(CHEER_T + t)) != bank_key(u, want)) ok = 0;
        if (cheer_t(u) != t) ok = 0;
        if (t >= CHEER_UP && t < CHEER_DOWN && cheer_lift[t - CHEER_UP] != lift[t - CHEER_UP]) ok = 0;
    }
    CHECK(ok, "idle 6, wind-up 6, the blow lifted 22, wind-up 4 (SEQ 0x1c)");
    st.act_t = CHEER_T + CHEER_N; CHECK(cheer_t(u) == 255, "once, then the action ends");
    st.act_t = CHEER_T - 1; CHECK(cheer_t(u) == 255, "not before the LvUp");
    st.act_t = CHEER_T; st.lvup = 0; CHECK(cheer_t(u) == 255, "no level up, no cheer");
    CHECK(ACT_REWARD_END == ACT_GAIN_END, "no level up: the action's end is ACT_GAIN_END");
    st.lvup = 1; st.atk = (u8)(u + 1); CHECK(cheer_t(u) == 255, "only the user cheers");
    st.atk = u;
    // in the air, lifted 8 rows: the ground shows the shadow alone, in its record's columns
    st.act_t = CHEER_T + CHEER_UP + 8;
    render_poses = 0; unit_frame(st.rot, u);
    CHECK(cheer_air == u + 1, "unit_frame marks the unit in the air");
    mirror = (u8)(W->actor_key[u] >> 15);
    if (mirror) { pat[0] = pat[2] = 0x1FF0; pat[1] = 0x3FF8; }
    memset(sw_planes, 0, sizeof sw_planes);
    draw_unit_covered(80, 70, st.rot, u, RT_NULL);
    CHECK(!cheer_air, "the drawing takes the mark: never left for a later frame");
    for (y = 0; y < 3; y++)
        for (x = 0; x < 16; x++)
            if (sw_level((s16)(72 + x), (s16)(69 + y)) != (pat[y] >> (15 - x) & 1 ? 2 : 0)) ok = 0;
    CHECK(ok, "the shadow on the ground, nothing else there");
    {   // the lifted body: the record's rows above the shadow, 8 rows higher, exactly
        const u8 *g = unit_frame(st.rot, u);
        u8 r, lvl, same = 1, gone = 0, kept = 0;
        for (r = 0; r < UNIT_SH; r++)
            for (x = 0; x < 16; x++) {
                u16 b = (u16)(0x8000 >> x);
                lvl = (RD16(g, 2 * UNIT_SH + r) & b) ? 0 : (u8)((RD16(g, r) & b ? 1 : 0) | (RD16(g, UNIT_SH + r) & b ? 2 : 0));
                if (r < UNIT_FOOT - 1) { if (sw_level((s16)(72 + x), (s16)(70 - UNIT_FOOT - 8 + r)) != lvl) same = 0; }
                else if (r <= UNIT_FOOT + 1 && lvl == 2 && (pat[r - UNIT_FOOT + 1] & b)) {
                    // a pixel kept is the body's: never beside a transparent one (its outline)
                    u16 t = (u16)(RD16(g, 2 * UNIT_SH + r) << 1 | RD16(g, 2 * UNIT_SH + r) >> 1
                                  | RD16(g, 2 * UNIT_SH + r - 1) | RD16(g, 2 * UNIT_SH + r + 1));
                    if (sw_level((s16)(72 + x), (s16)(70 - UNIT_FOOT - 8 + r)) == 0) gone++;
                    else if (t & b) kept++;
                }
            }
        CHECK(same, "the body above its feet, lifted 8 rows");
        if (getenv("CHEER_PNG")) {          // the record at the ground beside it, for a look
            static u16 pl[3 * UNIT_SH];
            RtSprite sp;
            for (r = 0; r < 3 * UNIT_SH; r++) pl[r] = RD16(g, r);
            sp.w = 16; sp.h = UNIT_SH; sp.light = pl; sp.dark = pl + UNIT_SH; sp.mask = pl + 2 * UNIT_SH;
            draw_sprite(100, 70 - UNIT_FOOT, &sp);
            sprintf(msg, "%s-%s.png", getenv("CHEER_PNG"), name);
            sw_write_png(msg, 6);
        }
        sprintf(msg, "the record's shadow taken out of the lifted feet (%u pixels, %u left at its edge)", gone, kept);
        CHECK(gone && !kept, msg);
    }
}

int main(void)
{
    run(101, "orbonne");
    run(261, "gariland");
    printf("cheer: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
