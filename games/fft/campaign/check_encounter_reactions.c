// AN ENCOUNTER UNIT'S REACTION, AS THE SOURCE LOADS IT (unit_setup.inc unit_reaction).
//
// st.reaction was only ever written from the campaign save, so no enemy reacted and the
// aiming reaction tag never showed. FFT (main_unit_calculate_abilities, _rsm, enable_rsm_flags):
// an ENTD reaction below 0x1FE is equipped as is; 0x1FE draws one of those the unit learned
// (at Gariland only the Squire's Counter Tackle can be: u->rsm bit 0), none for a monster;
// the job's innate reaction is active besides (every monster job: Counter).
// Checked on the state battle_units leaves, on Gariland's own descriptor (every ENTD unit
// 0x1FE), then with the fixed reactions of Chapter I's four encounters that carry one put in
// a unit's record, a monster job, and the save path. Then a saved soldier's body (job_bodies.inc).
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
#include <stdio.h>

static unsigned failures, checks;
#define CHECK(got, want) do { long g = (long)(got), w = (long)(want); checks++; \
    if (g != w) { printf("  FAIL line %d: %s = %ld, expected %ld\n", __LINE__, #got, g, w); failures++; } } while (0)

// Chapter I's fixed ENTD reactions (tools/test_battle_reactions.py reads them from the disc)
static const struct { u16 encounter; u8 slot; u16 id; } fixed[] = {
    { 395, 2, 0x1BF },      // map 91 Knight: Weapon Guard
    { 399, 1, 0x1BA },      // map 77 Knight: Counter
    { 400, 1, 0x1BA },      // map 103 Wiegraf: Counter
    { 401, 0, 0x1B9 },      // map 49 Knight: Auto Potion
};

static void units(u16 seed)
{
    rand_seed(seed);
    battle_units();
}

int main(void)
{
    UnitDef *defs;
    SaveUnit s, out;
    u16 seed, tackles = 0, k;
    u8 i, j, enemy = 255;

    sw_init(0); game_init(); game_scenario(26);
    defs = (UnitDef *)unit_defs;
    CHECK(sizeof(UnitDef), 28);                      // the descriptor's record: the pad byte used

    // 1. Gariland's descriptor: every ENTD unit 0x1FE, the generated Ramza none
    for (i = 0; i < NUNIT; i++) CHECK(defs[i].reaction, defs[i].type == 2 ? 0 : UNIT_REACTION_RANDOM);
    for (i = 0; i < NUNIT && enemy == 255; i++) if (defs[i].team == TEAM_ENEMY && defs[i].type != 2) enemy = i;
    CHECK(enemy != 255, 1);

    // 2. the drawn units: Counter Tackle exactly when learned, nothing else; some do
    for (seed = 1; seed <= 400; seed++) {
        units(seed);
        for (i = 0; i < NUNIT; i++) {
            const Unit *u = &st.unit[i];
            u16 want = defs[i].type != 2 && (u->rsm & 1) && !unit_monster(u) ? REACTION_TACKLE : 0;
            CHECK(st.reaction[i], want);
            tackles += st.reaction[i] == REACTION_TACKLE;
        }
    }
    CHECK(tackles > 0, 1);
    printf("  Counter Tackle drawn on %u of %u Gariland units (400 draws)\n", tackles, 400 * NUNIT);

    // 3. a fixed ENTD reaction is equipped as is, learned or not
    for (k = 0; k < sizeof fixed / sizeof *fixed; k++) {
        u8 old = defs[enemy].reaction;
        defs[enemy].reaction = (u8)(fixed[k].id - 0x1A5);
        for (seed = 1; seed <= 20; seed++) { units(seed); CHECK(st.reaction[enemy], fixed[k].id); }
        defs[enemy].reaction = old;
    }

    // 4. no ENTD reaction: none, whatever was learned
    { u8 old = defs[enemy].reaction; defs[enemy].reaction = 0;
      for (seed = 1; seed <= 40; seed++) { units(seed); CHECK(st.reaction[enemy], 0); }
      defs[enemy].reaction = old; }

    // 5. the job's innate reaction: Counter for every monster job, none for a human one
    for (j = 94; j < 142; j++) {
        u16 want = (j >= 0x8E && j <= 0x8F) || (j >= 0x92 && j <= 0x95) || j == 0x98 ? 0 : REACTION_COUNTER;
        CHECK(cj_innate_reaction(common, j), want);
    }
    for (j = 0x4A; j < 0x5E; j++) CHECK(cj_innate_reaction(common, j), 0);
    CHECK(cj_innate_reaction(common, 0x49), REACTION_FAITH_UP);     // Arch Angel: Face Up

    // 6. a saved monster (a recruit, an egg): Counter at its load; saving it back writes its
    //    Counter (MOD_SAVE, the zone's largest image, stays as it was; Formation shows a
    //    monster's abilities as "-"), loaded again the same; an equipped reaction as before
    memset(&s, 0, sizeof s);
    s.job = 0x61; s.type = 3; s.level = 5; s.brave = 70; s.faith = 70; s.gfx = 0xFF;
    for (k = 0; k < 5; k++) s.raw[k][1] = 0x20;
    saved_unit_load(enemy, &s, 0);
    CHECK(st.reaction[enemy], REACTION_COUNTER);
    { static Save rec; memset(&rec, 0, sizeof rec);
      battle_save.view = battle_save.victory = &rec; }    // save_new_unit writes the victory's save
    st.party_in = 1;
    save_new_unit(&out, &st.unit[enemy], enemy, 0);
    saved_unit_load(enemy, &out, 0);
    CHECK(st.reaction[enemy], REACTION_COUNTER);
    s.job = 0x4A; s.type = 0; s.reaction[0] = 0x01; s.reaction[1] = 0xB4;
    saved_unit_load(enemy, &s, 0);
    CHECK(st.reaction[enemy], REACTION_TACKLE);
    save_new_unit(&out, &st.unit[enemy], enemy, 0);
    CHECK(out.reaction[0] << 8 | out.reaction[1], REACTION_TACKLE);

    // 7. a saved soldier wears his job's body, whatever an older save kept (a Squire's 2..5); no
    //    two jobs share one; saved again he keeps none, and Ramza keeps his own whatever his job
    { static const u8 old[] = {2, 3, 4, 5, 255}, body[CAREER_N][2] = UNIT_JOB_BODIES; u8 seen[64] = {0}, f;
      for (j = 0; j < CAREER_N; j++) for (f = 0; f < 2; f++) {
          s.job = (u8)(0x4A + j); s.type = f;
          for (k = 0; k < sizeof old; k++) {
              s.gfx = old[k]; saved_unit_load(enemy, &s, 0); job_bodies();
              CHECK(st.unit[enemy].gfx, body[j][f]);
          }
          if (!f || body[j][1] != body[j][0]) CHECK(seen[body[j][f]]++, 0);   // (Bard, Dancer: one body)
          save_new_unit(&out, &st.unit[enemy], enemy, 0);
          CHECK(out.gfx, 255);
      }
      s.gfx = 0; saved_unit_load(enemy, &s, 0); job_bodies(); CHECK(st.unit[enemy].gfx, 0);
      s.gfx = 255; s.job = 0x61; s.type = 3; saved_unit_load(enemy, &s, 0); job_bodies();
      CHECK(st.unit[enemy].gfx, 255); }                             // a monster: none
    battle_save.view = battle_save.victory = RT_NULL;

    printf("encounter-reactions failures %u checks %u\n", failures, checks);
    return failures != 0;
}
