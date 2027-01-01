// The JP a battle spreads to its side, as battle_action_apply_jp_and_exp does: a quarter of the
// actor's, before Gained JP Up, in the ACTOR's job for every living human of its side, whatever
// its own job; Bard's to men only, Dancer's to women only; 9,999 at most; written by a victory
// only, read live by the job mastery. And the JP a new unit starts with (campaign/start_jp.h).
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned checks, failures;
static void check(long a, long b, int line)
{
    checks++;
    if (a != b && ++failures < 30) printf("line %d: %ld, expected %ld\n", line, a, b);
}
#define CHECK(a, b) check((long)(a), (long)(b), __LINE__)
enum { SQUIRE, CHEMIST, KNIGHT, ARCHER, MONK, BARD = 17, DANCER = 18 };
static Save base, back;
static u8 who[5];                       // the battle unit of each party slot

static void put(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static u16 share_of(const Unit *u) { return (u16)((8 + 2 * job_level(u) + (u->level >> 2)) >> 2); }
// A victory's save, read back.
static void win(void) { save_campaign(); CHECK(rt_load(SAVE_NAME, &back, sizeof back), 1); }
// A battle entered with five saved units in these careers and sexes, 100 JP in every job.
static void enter(const u8 *career, const u8 *sex)
{
    u8 i, c;
    remove("ffsave.sav"); sw_init(61); save_campaign();
    CHECK(rt_load(SAVE_NAME, &base, sizeof base), 1); CHECK(base.n, 5);
    for (i = 0; i < 5; i++) {
        SaveUnit *s = &base.unit[i];
        if (s->type != 2) { s->job = (u8)(0x4A + career[i]); s->type = sex[i]; }
        for (c = 0; c < CAREER_N; c++) { put(s->jp[c], 100); put(s->tjp[c], 100); }
    }
    CHECK(rt_save(SAVE_NAME, &base, sizeof base), 1);
    party_load(); CHECK(st.party_in, 1);
    memset(who, 255, sizeof who);
    for (i = 0; i < NUNIT; i++) if (st.unit[i].slot < 5) who[st.unit[i].slot] = i;
    for (i = 0; i < 5; i++) CHECK(who[i] < NUNIT, 1);
}
// Every JP of the party against base, slot by slot: `got[slot]` more in career c, `own` the actor's.
static void expect(u8 c, const u16 *got)
{
    u8 i, k;
    for (i = 0; i < 5; i++) for (k = 0; k < CAREER_N; k++) {
        u16 more = k == c ? got[i] : 0;
        CHECK(qword(back.unit[i].jp[k]), qword(base.unit[i].jp[k]) + more);
        CHECK(qword(back.unit[i].tjp[k]), qword(base.unit[i].tjp[k]) + more);
    }
}

static void starting_jp(void)
{
    u8 i, c, differ = 0; u32 seed; Save again;
    remove("ffsave.sav"); sw_init(61); seed = rng32; win();
    CHECK(rng32, seed);                 // the battle's random sequence has not moved
    CHECK(back.n, 5);
    for (i = 0; i < back.n; i++) {
        const SaveUnit *s = &back.unit[i];
        for (c = 0; c < CAREER_N; c++) {
            u16 jp = qword(s->tjp[c]), closed = c == (s->type == 1 ? BARD : DANCER);
            CHECK(jp >= 100 && jp < 200, !closed);
            // (the job it fights in and the Squire's have paid for what it knows)
            if (c && c != jm_career(s)) CHECK(qword(s->jp[c]), jp);
            if (i && jp != qword(back.unit[0].tjp[c])) differ++;
        }
    }
    CHECK(differ > 40, 1);
    again = back; win(); CHECK(memcmp(&again, &back, sizeof back), 0);
    // An older save's units keep their zeros.
    memset(back.unit[1].jp[MONK], 0, 2); memset(back.unit[1].tjp[MONK], 0, 2);
    CHECK(rt_save(SAVE_NAME, &back, sizeof back), 1); party_load(); win();
    CHECK(qword(back.unit[1].jp[MONK]), 0); CHECK(qword(back.unit[1].tjp[MONK]), 0);
}

static void shares(void)
{
    static const u8 career[5] = { SQUIRE, KNIGHT, KNIGHT, ARCHER, CHEMIST }, sex[5] = { 2, 0, 1, 0, 1 };
    u16 got[5], n; u8 i; Unit *a; u32 seed;
    // Generic careers only: the table's row is the job's own.
    enter(career, sex);
    for (i = 0; i < CAREER_N; i++) CHECK(jobs[0x4A + i].row, i);
    // A Knight acts with Gained JP Up: the other Knight and the three other jobs get the plain quarter.
    a = &st.unit[who[1]]; st.support[who[1]] = 463; n = share_of(a); CHECK(n > 0, 1); seed = rng32;
    award_rewards(who[1], 10); CHECK(rng32, seed);
    for (i = 0; i < 5; i++) got[i] = n;
    got[1] = (u16)((8 + 2 + (base.unit[1].level >> 2)) * 3 >> 1);
    CHECK(st.unit[who[2]].jp, 100 + n);                     // live: the job it fights in
    CHECK(st.unit[who[3]].jp, 100); CHECK(st.unit[who[3]].gjp, 0);   // another: only its record
    win(); expect(KNIGHT, got);
    save_campaign(); CHECK(rt_load(SAVE_NAME, &back, sizeof back), 1); expect(KNIGHT, got);   // once
    // Two actions of two jobs add up; a KO ally and a monster ally get nothing.
    enter(career, sex);
    st.unit[who[3]].hp = 0;
    award_rewards(who[1], 10); award_rewards(who[1], 10); award_rewards(who[4], 10);
    win();
    CHECK(qword(back.unit[3].tjp[KNIGHT]), 100); CHECK(qword(back.unit[3].tjp[CHEMIST]), 100);
    CHECK(qword(back.unit[0].tjp[KNIGHT]), 100 + 2 * n); CHECK(qword(back.unit[0].tjp[CHEMIST]), 100 + n);
    enter(career, sex);
    st.unit[who[3]].job = 94; award_rewards(who[1], 10); award_rewards(who[0], 10);
    for (i = 0; i < SHARE_JOBS; i++) CHECK(battle_save.share[who[3]][i], 0);
    CHECK(st.unit[who[3]].jp, 100);
    // A monster acts: nobody gets a share.
    enter(career, sex);
    st.unit[who[3]].job = 94; award_rewards(who[3], 10); CHECK(battle_save.share_job[0], 0);
    CHECK(st.unit[who[0]].jp, 100);
    // An enemy acts: the party gets nothing, and nothing is kept for its own side.
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY && st.unit[i].hp) break;
    CHECK(i < NUNIT, 1); award_rewards(i, 10); CHECK(battle_save.share_job[0], 0);
    // A petrified ally is no dead one.
    enter(career, sex);
    st.unit[who[3]].statuses.inflicted[1] |= 128; award_rewards(who[1], 10); win();
    CHECK(qword(back.unit[3].tjp[KNIGHT]), 100 + n);
}

static void sexes(void)
{
    static const u8 bard[5] = { SQUIRE, BARD, ARCHER, ARCHER, CHEMIST }, dancer[5] = { SQUIRE, DANCER, ARCHER, ARCHER, CHEMIST };
    static const u8 man[5] = { 2, 0, 1, 0, 1 }, woman[5] = { 2, 1, 1, 0, 1 };
    u16 n; u8 i;
    enter(bard, man); n = share_of(&st.unit[who[1]]); award_rewards(who[1], 10); win();
    for (i = 0; i < 5; i++) if (i != 1) CHECK(qword(back.unit[i].tjp[BARD]), 100 + (man[i] == 1 ? 0 : n));
    enter(dancer, woman); n = share_of(&st.unit[who[1]]); award_rewards(who[1], 10); win();
    for (i = 0; i < 5; i++) if (i != 1) CHECK(qword(back.unit[i].tjp[DANCER]), 100 + (woman[i] == 1 ? n : 0));
}

static void cap(void)
{
    static const u8 career[5] = { SQUIRE, KNIGHT, KNIGHT, ARCHER, CHEMIST }, sex[5] = { 2, 0, 0, 0, 1 };
    enter(career, sex);
    put(base.unit[3].jp[KNIGHT], 50); put(base.unit[3].tjp[KNIGHT], 9998); put(base.unit[4].jp[KNIGHT], 9999);
    put(base.unit[4].tjp[KNIGHT], 9999);
    CHECK(rt_save(SAVE_NAME, &base, sizeof base), 1); party_load();
    award_rewards(who[1], 10); win();
    CHECK(qword(back.unit[3].jp[KNIGHT]), 50 + share_of(&st.unit[who[3]])); CHECK(qword(back.unit[3].tjp[KNIGHT]), 9999);
    CHECK(qword(back.unit[4].jp[KNIGHT]), 9999); CHECK(qword(back.unit[4].tjp[KNIGHT]), 9999);
}

// A defeat writes no save, and the battle tried again starts with no share and no poached item.
static void defeat(void)
{
    static const u8 career[5] = { SQUIRE, KNIGHT, KNIGHT, ARCHER, CHEMIST }, sex[5] = { 2, 0, 0, 0, 1 };
    static const u16 none[5];
    u16 f;
    enter(career, sex);
    award_rewards(who[1], 10); battle_save.poached[battle_save.npoached++] = 17;
    CHECK(battle_save.share_job[0], KNIGHT + 1);
    st.end = END_DEFEAT; st.banner = 0;
    for (f = 0; f < 2000; f++) { rt_prev = rt_keys; rt_keys = f & 1 ? K_ENTER : 0; if (!game_update()) break; }
    CHECK(rt_load(SAVE_NAME, &back, sizeof back), 1); CHECK(memcmp(&back, &base, sizeof back), 0);
    award_rewards(who[1], 10); CHECK(battle_save.share_job[0], KNIGHT + 1);
    party_load();                       // tried again in the same program: the save read anew
    CHECK(battle_save.share_job[0], 0); CHECK(battle_save.npoached, 0);
    win(); expect(KNIGHT, none); CHECK(back.poach[17], base.poach[17]);
}

// The job mastery during the battle, then the saved record: the new level and the jobs it opens.
static void screens(void)
{
    static const u8 career[5] = { SQUIRE, CHEMIST, KNIGHT, ARCHER, MONK }, sex[5] = { 2, 0, 0, 0, 1 };
    enum { PRIEST = 5, WIZARD = 6 };
    SaveUnit live;
    enter(career, sex);
    put(base.unit[3].tjp[CHEMIST], 199); CHECK(rt_save(SAVE_NAME, &base, sizeof base), 1); party_load();
    st.sel = who[3];
    CHECK(mastery_unit(&live), 1); CHECK(jm_level(&live, CHEMIST), 1);
    CHECK(jm_unlocked(&live, PRIEST, RT_NULL), 0); CHECK(jm_unlocked(&live, WIZARD, RT_NULL), 0);
    award_rewards(who[1], 10);
    CHECK(mastery_unit(&live), 1); CHECK(jm_level(&live, CHEMIST), 2); CHECK(jm_jp(&live, CHEMIST), 100 + (qword(live.tjp[CHEMIST]) - 199));
    CHECK(jm_unlocked(&live, PRIEST, RT_NULL), 1); CHECK(jm_unlocked(&live, WIZARD, RT_NULL), 1);
    win(); CHECK(memcmp(back.unit[3].tjp, live.tjp, sizeof live.tjp), 0); CHECK(memcmp(back.unit[3].jp, live.jp, sizeof live.jp), 0);
    CHECK(jm_unlocked(&back.unit[3], PRIEST, RT_NULL), 1);
}

// A guest the save keeps (Delita) receives shares on the battle it joins in and on the next.
static void guest(void)
{
    static const u8 career[5] = { SQUIRE, KNIGHT, KNIGHT, ARCHER, CHEMIST }, sex[5] = { 2, 0, 0, 0, 1 };
    u16 first, n; u8 g, i;
    enter(career, sex);
    for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY && st.unit[i].hp && !unit_monster(&st.unit[i])) break;
    CHECK(i < NUNIT, 1);
    st.unit[i].team = TEAM_GUEST; st.unit[i].female = 0; W->guest_key[i] = 0x0123;
    n = share_of(&st.unit[who[1]]); award_rewards(who[1], 10); win();
    g = save_guest_find(&back, 0x0123); CHECK(g < GUEST_MAX, 1);
    first = qword(back.guest[g].tjp[KNIGHT]); CHECK(first >= 100 + n && first < 200 + n, 1);
    n = share_of(&st.unit[who[1]]); award_rewards(who[1], 10); win();
    CHECK(qword(back.guest[g].tjp[KNIGHT]), first + n);
}

int main(void)
{
    starting_jp(); shares(); sexes(); cap(); defeat(); screens(); guest();
    printf("job share: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
