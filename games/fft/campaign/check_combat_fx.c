// The combat-effect layer draws and decides nothing (campaign/COMBAT_FX.md).
// The spec's acceptance test is that HP, MP and CT are identical whether the animation
// plays normally, fast or not at all. The engine already applies the result in the combat
// core at ACT_HIT, so what has to be proven here is the other half: that presenting the
// effect never touches battle state, whatever frame of the timeline it is asked for.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#include "gariland.c"

static u16 checks, failures;
static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}
static void frame(void) { W->frz = W->hold = 0; W->actor_budget = 255; game_render(); }

int main(void)
{
    static Unit before[UNIT_CAPACITY];
    u32 seed;
    u16 t;
    u8 atk = 8, tgt = 10;

    sw_init(201);
    st.ai = 0; st.banner = 0; st.tick = 0;
    st.cx = st.unit[atk].x; st.cz = st.unit[atk].z;
    cam_target(&st.camx, &st.camy);

    for (t = 0; t < ACT_GAIN_END; t++) {
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt; st.act_t = (u8)t;
        st.abil = 0x098;                             // Wish: measured, dims 3.03 s
        // The wash has its OWN clock now (fx_play.inc): `attack_step` holds the
        // action at ACT_HIT - 1 while it runs, and the focus follows that clock,
        // not `act_t`. This walk sets `act_t` by hand and never runs the action,
        // so it has to tick the same clock -- otherwise `fx_wash_t` stays zero
        // and the caster keeps the focus for the whole sweep.
        fx_wash_hold();
        memcpy(before, st.unit, sizeof before);
        seed = rng32;
        frame();
        // Battle state: untouched, every frame of the timeline.
        check("units unchanged", !memcmp(before, st.unit, sizeof before));
        check("rng unchanged", seed == rng32);
        // The schedule, read back from the one byte that holds it. The focus only
        // engages for a category the original stages: measured with
        // tools/effect_watch.py, Heal plays in full light and Potion does not.
        // The wash starts at the BLOW, not the wind-up: measured on the original, the
        // preparation plays in full light. Wish holds 3.03 s = 91 ticks from the blow, so
        // its action runs to 104 and the wash covers this whole sweep (COMBAT_FX.md).
        // The hand-over is the WASH's, not act_t's: the caster is lit while the blade
        // travels and the target takes over on the first tick of the wash, which the
        // held clock starts at ACT_HIT - 1. Past the window the focus is released --
        // the action ends at ACT_END now that the hold no longer stretches it.
        if (t < ACT_BLOW)             check("no focus before the blow", W->fx_sel == 0);
        else if (t >= fx_act_end())   check("focus released after the action",
                                            W->fx_sel == 0);
        else if (t < ACT_HIT - 1)     check("caster in focus", W->fx_sel == (u8)(atk + 1));
        else                          check("target in focus", W->fx_sel == (u8)(tgt + 1));
        // Pixel stability across frames is deliberately NOT asserted here. The engine
        // spreads its HUD and screen copy over several frames and keeps animating the
        // damage number on its own clock, so consecutive frames differ for reasons that
        // have nothing to do with this layer. PC/68000 equality covers that ground, in
        // check_capacity_render.py's battle-fx case.
    }

    // An ability the original leaves in full light never takes the focus, whatever
    // the phase. Dash and Wish carry identical flags and the same outcome category
    // and are staged oppositely, which is why the table holds the fact per ability.
    for (t = 0; t < ACT_END; t++) {
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt; st.act_t = (u8)t;
        st.abil = 0x093;                             // Dash: measured, plays in full light
        frame();
        check("an ability that does not stage never focuses", W->fx_sel == 0);
    }

    // Leaving the action restores by itself: one frame, no repair pass.
    st.mode = M_BROWSE;
    frame();
    check("focus released on leaving the action", W->fx_sel == 0);

    // Skipping the animation must land on the same state as playing it.
    {
        static Unit played[UNIT_CAPACITY];
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt;
        memcpy(before, st.unit, sizeof before);
        for (t = 0; t < ACT_END; t++) { st.act_t = (u8)t; frame(); }
        memcpy(played, st.unit, sizeof played);
        memcpy(st.unit, before, sizeof before);
        st.act_t = ACT_END - 1; frame();                 // straight to the end
        check("skipped animation lands on the played state", !memcmp(played, st.unit, sizeof played));
    }

    // A measured hold, on its OWN clock. The action no longer stretches: `attack_step`
    // holds it at ACT_HIT - 1 and `fx_wash_t` counts the wash out underneath, which is
    // why this walk ticks that clock itself. The focus is therefore engaged from the
    // blow until the wash is spent or the window closes, whichever comes first.
    fx_wash_t = 0;
    for (t = 0; t < 80; t++) {
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt; st.act_t = (u8)t;
        st.abil = 0x0a5;                             // Night Sword: measured, holds 1.83 s
        fx_wash_hold();
        frame();
        if (t < ACT_BLOW || t >= fx_act_end()) check("hold released", W->fx_sel == 0);
        else                                   check("hold engaged", W->fx_sel != 0);
    }

    // The action's own end is UNTOUCHED: the hold carries the extra frames instead of
    // stretching the window, so a staged ability runs the same timeline as any other and
    // the damage number -- which measures its rise from ACT_HIT -- is not moved.
    st.abil = 0x098; check("Wish keeps the ordinary length", fx_act_end() == ACT_END);
    st.abil = 0x0a5; check("Night Sword keeps it too", fx_act_end() == ACT_END);
    st.abil = 0x093; check("an unstaged ability keeps its length", fx_act_end() == ACT_END);
    // ...and what a staged ability does carry is a wash to hold for.
    st.abil = 0x098; check("Wish has a wash", fx_washes() && fx_wash_len() > 0);
    st.abil = 0x0a5; check("Night Sword has a wash", fx_washes() && fx_wash_len() > 0);
    st.abil = 0x093; check("Dash has none", !fx_washes());

    // Every staged ability carries a measured hold. Without this the table could stage an
    // ability and silently give it the full window, which is the saturation the
    // proportional mapping exists to avoid.
    {
        u16 a;
        u8 i, all_held = 1;
        for (a = 0; a < FX_ABILITIES; a++) {
            if (!FX_STAGES(a)) continue;
            for (i = 0; i < FX_HOLDS && fx_hold_abil[i] != a; i++) {}
            if (i == FX_HOLDS) all_held = 0;
        }
        check("every staged ability carries a hold", all_held);
    }

    // fx_known records which bits were watched on the original. Every bit of
    // fx_staged has to be one of them: a staged bit it does not cover would be a
    // guess spending 55 kilocycles a frame, which is exactly what the second map
    // exists to make impossible to write by accident.
    {
        u8 i, all_measured = 1;
        for (i = 0; i < FX_ABILITIES / 8; i++)
            if (fx_staged[i] & (u8)~fx_known[i]) all_measured = 0;
        check("every staged ability is a measured one", all_measured);
    }

    printf("combat-fx failures %u checks %u\n", failures, checks);
    return failures != 0;
}
