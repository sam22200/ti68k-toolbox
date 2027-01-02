// A MONSTER'S TECHNIQUE PLAYS ITS EFFECT WHEN THE AI CASTS IT (2027-01-01, Choco Attack).
//
// The effect index is walked for the abilities a monster job carries. For each one Orbonne's
// enemies become that monster, the AI plays both sides, and the first cast must have the
// effect's pictures in place, begun DURING the gesture on the tick the bank names and with the
// gesture going on under it (the original starts both together), the map dimmed once; a gesture
// over before the action's own ten ticks (the skeletons') has its effect right behind it. Built with the shipping flags and banks.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif
#define LIMIT 12000
#define MONSTER_JOB0 94                 // the chocobo: monster jobs run to the last family's third
#define MONSTER_JOBN 142
#define SELF_DESTRUCT 0x115             // deals the HP it has lost: the AI blows up only a hurt Bomb that kills

// The frames that had the effect in place during the first cast of `ab`; -1: never cast.
static unsigned dims;                    // how many times the map went dark during it
static u8 begun, struck, ended;          // the gesture's tick at the effect's first and last frames, its strike
static int first_cast(u8 job, u16 ab)
{
    unsigned f;
    int drawn = 0;
    u8 i, k, acting = 0, dim = 0;
    dims = begun = struck = ended = 0;
    for (k = 0; SET_ABILITY(job_sets[job], k) != ab; k++) ;   // its only technique: the AI would choose another
    sw_init(101);
    for (i = 0; i < NUNIT; i++) {
        Unit *u = &st.unit[i];
        if (u->team != TEAM_ENEMY) { u->hp = u->max_hp = ab == SELF_DESTRUCT ? 150 : 900; st.auto_units |= (u16)(1U << i); continue; }
        u->job = job; u->set = job_sets[job]; u->learned = (u8)(1U << k); u->gfx = 255;
        memset(u->eq, 255, EQ_N);
        if (ab == SELF_DESTRUCT) { u->max_hp = 600; u->hp = 60; }
    }
    for (f = 0; f < LIMIT && !st.end; f++) {
        if (st.mode == M_MENU && !st.ai && !st.turn) { st.ai = AI_THINK; st.mode = M_BROWSE; W->ai_k = 0; }
        if (!sw_step(0)) break;
        if (st.mode == M_ACT && st.abil == ab && st.unit[st.atk].job == job) {
            acting = 1;
            if (W->fx_sel && !dim) dims++;
            dim = W->fx_sel;
            if (fx_wash_t && (fxb_bank || fxb_prog)) {
                if (!drawn++) { begun = W->body_t; struck = W->gest_wrap; }
                if (st.act_t < ACT_HIT) ended = W->body_t;
            }
        } else if (acting) return drawn;
    }
    return -1;
}

int main(void)
{
    u16 n = 0, i, ab;
    unsigned checked = 0, failures = 0;
    u8 job, k;
    const u8 *e;
    sw_init(101);
    e = fx_index(&n);
    for (i = 0; i < n; i++) {
        ab = (u16)((u16)e[FXI_ENTRY * i] << 8 | e[FXI_ENTRY * i + 1]);
        for (job = MONSTER_JOB0; job < MONSTER_JOBN; job++) {
            for (k = 0; k < 3 && SET_ABILITY(job_sets[job], k) != ab; k++) ;
            if (k < 3) break;
        }
        if (job == MONSTER_JOBN) continue;
        {
            int d = first_cast(job, ab);
            checked++;
            printf("ability 0x%03X, job %u: %d frames of effect\n", ab, job, d);
            if (dims > 1) { failures++; printf("FAIL 0x%03X: the map went dark %u times\n", ab, dims); }
            k = body_gfx[MB_BANKS][MG_BEGINS + (ab < MB_ABILITY0 ? MB_SMALL_BOMB : ab - MB_ABILITY0)];
            if (d > 0 && (!k || begun < k || begun > k + 2 || (struck > 10 && (k >= struck || ended <= begun)))) {
                failures++;
                printf("FAIL 0x%03X: begun at %u for %u, gesture at %u of %u when it ended\n", ab, begun, k, ended, struck);
            }
            if (d <= 0) { failures++; printf("FAIL 0x%03X: %s\n", ab, d ? "never cast" : "cast with no effect"); }
            sw_init(101); e = fx_index(&n);
        }
    }
    if (!checked) { failures++; printf("FAIL no monster technique in the index\n"); }
    printf("monster-fx failures %u techniques %u\n", failures, checked);
    return failures != 0;
}
