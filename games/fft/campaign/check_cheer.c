// The level-up cheer (battle_unit_set_level_up_animation: SEQ 0x1c, the user's "hourra",
// 2026-12-20): the user of an action that levelled it up plays, from the "LvUp" on
// (CHEER_T), idle 11 / 16 for 6 frames, the wind-up P_WIND 6, the blow frame P_BLOW 22 frames
// lifted 1-8 rows, P_WIND 4, then the action ends (ACT_LVUP_END). In the air its body is
// drawn lifted, nothing left on the ground (no shadow since 2026-12-26). A unit that did not level up, a monster, a unit in water: no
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
    u8 u, t, ok = 1, x, y;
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
    // in the air, lifted 8 rows: nothing on the ground
    st.act_t = CHEER_T + CHEER_UP + 8;
    render_poses = 0; unit_frame(st.rot, u);
    CHECK(cheer_air == u + 1, "unit_frame marks the unit in the air");
    memset(sw_planes, 0, sizeof sw_planes);
    draw_unit_covered(80, 70, st.rot, u, RT_NULL);
    CHECK(!cheer_air, "the drawing takes the mark: never left for a later frame");
    for (y = 0; y < 3; y++)
        for (x = 0; x < 16; x++)
            if (sw_level((s16)(72 + x), (s16)(69 + y)) != 0) ok = 0;
    CHECK(ok, "nothing left on the ground");
    {   // the lifted body: the record's rows, 8 rows higher, exactly
        const u8 *g = unit_frame(st.rot, u);
        u8 r, lvl, same = 1;
        for (r = 0; r < UNIT_SH; r++)
            for (x = 0; x < 16; x++) {
                u16 b = (u16)(0x8000 >> x);
                lvl = (RD16(g, 2 * UNIT_SH + r) & b) ? 0 : (u8)((RD16(g, r) & b ? 1 : 0) | (RD16(g, UNIT_SH + r) & b ? 2 : 0));
                if (sw_level((s16)(72 + x), (s16)(70 - UNIT_FOOT - 8 + r)) != lvl) same = 0;
            }
        CHECK(same, "the body, lifted 8 rows");
        if (getenv("CHEER_PNG")) {          // the record at the ground beside it, for a look
            static u16 pl[3 * UNIT_SH];
            RtSprite sp;
            for (r = 0; r < 3 * UNIT_SH; r++) pl[r] = RD16(g, r);
            sp.w = 16; sp.h = UNIT_SH; sp.light = pl; sp.dark = pl + UNIT_SH; sp.mask = pl + 2 * UNIT_SH;
            draw_sprite(100, 70 - UNIT_FOOT, &sp);
            sprintf(msg, "%s-%s.png", getenv("CHEER_PNG"), name);
            sw_write_png(msg, 6);
        }
    }
}

int main(void)
{
    run(101, "orbonne");
    run(261, "gariland");
    printf("cheer: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
