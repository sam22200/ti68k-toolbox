// THE STATES A JOB OR AN ITEM GIVES FOR GOOD (unit_traits.inc). A Skeleton or a Ghoul is Undead
// on the disc: potions, Cure and the rest hurt it, Raise kills it, drains turn round. The
// formulas knew it since the beginning and every test set the status by hand, so nobody saw
// that no battle ever set it (the user, 2026-12-31). Here the units are loaded as a battle
// loads them, never touched by hand.
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
#include <stdio.h>

static unsigned failures, checks;
#define CHECK(got, want) do { long g = (long)(got), w = (long)(want); checks++; \
    if (g != w) { printf("  FAIL line %d: %s = %ld, expected %ld\n", __LINE__, #got, g, w); failures++; } } while (0)
enum { CURE = 1, RAISE = 5, POTION = 0x170, HI_POTION = 0x171, ELIXIR = 0x175, PHOENIX = 0x17D,
       GHOST = 0x6a, SKELETON = 0x6d, GHOUL = 0x70, GOBLIN = 0x61, CURSED_RING = 0xde, ANGEL_RING = 0xdf,
       SAFE = 0xe2 /* immune Undead, Blood Suck, Frog, Poison */ };
static u8 now(u8 i, u8 sid) { return (core_status_current(&st.unit[i].statuses, sid >> 3) & (128 >> (sid & 7))) != 0; }
static u8 never(u8 i, u8 sid) { return (st.unit[i].statuses.immune[sid >> 3] & (128 >> (sid & 7))) != 0; }

int main(void)
{
    UnitDef *defs; SaveUnit s; u8 i, k, foe = 255, old; u16 seed;
    static const u8 monsters[] = { GOBLIN, GHOST, SKELETON, SKELETON + 1, SKELETON + 2, GHOUL, GHOUL + 1, GHOUL + 2 };

    sw_init(0); game_init(); game_scenario(26);
    defs = (UnitDef *)unit_defs;
    for (i = 0; i < NUNIT && foe == 255; i++) if (defs[i].team == TEAM_ENEMY && defs[i].type != 2) foe = i;
    CHECK(foe != 255, 1);

    // 1. an encounter's monster, as a battle loads it
    old = defs[foe].job;
    for (k = 0; k < sizeof monsters; k++) {
        u8 dead = monsters[k] >= SKELETON;
        defs[foe].job = monsters[k];
        for (seed = 1; seed <= 5; seed++) {
            rand_seed(seed); battle_units(); battle_traits();
            for (i = 0; i < EQ_N; i++) st.unit[foe].eq[i] = 255;
            CHECK(now(foe, SID_UNDEAD), dead);
            CHECK(never(foe, SID_POISON), dead);
            CHECK(skill_kind(U_RAMZA, foe, POTION), dead ? AB_DAMAGE : AB_HEAL);
            CHECK(skill_kind(U_RAMZA, foe, HI_POTION), dead ? AB_DAMAGE : AB_HEAL);
            CHECK(skill_kind(U_RAMZA, foe, CURE), dead ? AB_DAMAGE : AB_HEAL);
            CHECK(skill_kind(U_RAMZA, foe, ELIXIR), dead ? AB_HP_DAMAGE_MP_HEAL : AB_HP_MP_HEAL);
            CHECK(skill_amount(U_RAMZA, foe, POTION, 0), 30);
            if (dead) {                                 // a Phoenix Down or Raise on one that stands
                CHECK(skill_kind(U_RAMZA, foe, PHOENIX), AB_DAMAGE);
                CHECK(skill_kind(U_RAMZA, foe, RAISE), AB_DAMAGE);
            }
        }
    }

    // ... struck down, its counter run out: it stands again half the time, with 1 to all its HP,
    // else a crystal or a chest (battle_status_build_upkeep_action); a living monster never does
    for (k = 0; k < 2; k++) {
        u16 up = 0, crystal = 0, chest = 0, n; u32 sum = 0;
        defs[foe].job = k ? GOBLIN : SKELETON;
        for (n = 0; n < 2000; n++) {
            Unit *u = &st.unit[foe]; u8 t;
            rand_seed(1); battle_units(); battle_traits(); rand_seed((u16)(n * 31 + 7));
            u->hp = 0; status_knockout(foe); CHECK(now(foe, SID_UNDEAD), !k);
            for (t = 0; t < 3; t++) { CHECK(status_dead_turn(foe), 0); CHECK(u->hp, 0); }     // 3, 2, 1
            status_dead_turn(foe);
            if (u->hp) { up++; sum += u->hp; CHECK(u->hp <= u->max_hp && u->dc == 3 && now(foe, SID_UNDEAD), 1); }
            else if (u->dc == DC_CRYSTAL) crystal++; else { chest++; CHECK(u->dc, DC_CHEST); }
        }
        printf("  %s: %u of 2000 rise, %u crystals, %u chests\n", k ? "Goblin" : "Skeleton", up, crystal, chest);
        if (k) CHECK(up, 0); else { CHECK(up > 900 && up < 1100, 1); CHECK(crystal > 400 && chest > 400, 1);
            CHECK(sum / up * 10 > st.unit[foe].max_hp * 4u && sum / up * 10 < st.unit[foe].max_hp * 6u, 1); }
    }
    defs[foe].job = old;

    // 2. a saved unit: its job, then what it wears; changed in the battle, done again
    memset(&s, 0, sizeof s);
    s.job = 0x4A; s.level = 5; s.brave = s.faith = 70; s.gfx = 0xFF;
    for (k = 0; k < 5; k++) s.raw[k][1] = 0x20;
    saved_unit_load(foe, &s, 0); battle_traits();
    CHECK(now(foe, SID_UNDEAD), 0); CHECK(never(foe, SID_POISON), 0);
    s.eq[EQ_ACC] = CURSED_RING; saved_unit_load(foe, &s, 0); battle_traits();
    CHECK(now(foe, SID_UNDEAD), 1); CHECK(skill_kind(U_RAMZA, foe, POTION), AB_DAMAGE);
    s.eq[EQ_ACC] = ANGEL_RING; saved_unit_load(foe, &s, 0); battle_traits();
    CHECK(now(foe, SID_UNDEAD), 0); CHECK(never(foe, SID_DEAD), 1);
    CHECK(st.unit[foe].statuses.inflicted[2] & 0x20, 0x20);         // it starts with Reraise
    st.unit[foe].eq[EQ_ACC] = SAFE; st.unit[foe].statuses.inflicted[1] |= 0x20;
    equipment_rebuild(foe);
    CHECK(never(foe, SID_POISON), 1); CHECK(never(foe, SID_DEAD), 0);
    CHECK(now(foe, SID_DARK), 1);                                   // what was inflicted stays
    CHECK(st.unit[foe].status & ST_DARK, ST_DARK);

    printf("permanent-states failures %u checks %u\n", failures, checks);
    return failures != 0;
}
