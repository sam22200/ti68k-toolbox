// The battle's read-only job mastery (3DS lot 6; the source's JOBSTTS overlay, mastery.inc):
// the Status sheet's fourth tab, Jobs, for Ramza and a guest (Delita) at Gariland and at Orbonne,
// never for an enemy or a monster; its rows are the record's JP, levels and learned bits;
// [ENTER] opens a job's abilities, F1/F5, F2/F4 and left/right turn the four kinds, [MODE] or
// [ENTER] shows the detail; [shift] goes back to the jobs, then closes the sheet; nothing it does changes JP,
// learned bits or the save, and it leaves no allocation. Asserted on state (the rows through
// mastery.inc's hooks). SHOT_LOT6=<dir> writes the review PNGs there.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
static int live_blocks;                 // allocations not yet freed
static void *counted_malloc(unsigned long n) { void *p = malloc(n); if (p) live_blocks++; return p; }
static void counted_free(void *p) { if (p) live_blocks--; free(p); }
#define malloc counted_malloc
#define free counted_free
typedef struct { unsigned char seen, career, lv, master; unsigned short jp, next; } JobSeen;
typedef struct { unsigned char seen, entry, learned, ink; unsigned short ability, cost; } AbilitySeen;
static JobSeen job_seen[20];
static AbilitySeen ability_seen[22];
#define MASTERY_JOB_HOOK(i, c, r) (job_seen[i].seen = 1, job_seen[i].career = (c), job_seen[i].lv = (r)->lv, \
    job_seen[i].master = (r)->master, job_seen[i].jp = (r)->jp, job_seen[i].next = (r)->next)
#define MASTERY_ABILITY_HOOK(i, k, a, r) (ability_seen[i].seen = 1, ability_seen[i].entry = (k), \
    ability_seen[i].ability = (a), ability_seen[i].learned = (r)->learned, ability_seen[i].ink = (r)->ink, \
    ability_seen[i].cost = (r)->cost)
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"
#undef malloc
#undef free

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
// A key, its rows captured afresh: the page they open composes in the frames that follow.
static void press(u32 k)
{
    memset(job_seen, 0, sizeof job_seen); memset(ability_seen, 0, sizeof ability_seen);
    step(k); step(0); step(0); step(0);
}
static void settle(void) { u8 f; for (f = 0; f < 20; f++) step(0); }
static void shot(const char *name)
{
    char p[256];
    if (!getenv("SHOT_LOT6")) return;
    snprintf(p, sizeof p, "%s/%s.png", getenv("SHOT_LOT6"), name);
    sw_write_png(p, 3);
}
// FFT's job level and what the next one needs, computed here apart from job_mastery.h.
static u16 be(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u8 level_of(u16 tjp)
{
    static const u16 need[7] = { 200, 350, 550, 800, 1150, 1550, 2100 };
    u8 k = 0;
    while (k < 7 && tjp >= need[k]) k++;
    return (u8)(k + 1);
}
static void put_be(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
// Opens unit i's Status sheet on its Status tab, as the turn menu's Status and [right] do.
static void status_of(u8 i)
{
    st.mode = M_STATUS; W->status_i = 0; st.page = 2; st.sel = i; st.back = M_MENU;
    st.status_col = st.status_row = st.status_info = 0;
    settle();
}

enum { RAMZA = 6, DELITA = 0, ENEMY = 1, KEITH = 7, GUEST_KEY = 0x0123 };

int main(void)
{
    static Save before, rec;
    Unit ramza;
    u8 i, chemist_row = 255, rows, any_learned = 0, any_unlearned = 0;
    int blocks;

    sw_init(201);                                  // Gariland: Ramza's turn, Delita a guest
    settle();
    // The campaign records the battle would have taken from the save: Ramza's (his Squire
    // levelled, a Chemist career with two of its abilities learned), Keith's, and Delita's as
    // a guest found by its stable key.
    memset(&rec, 0, sizeof rec);
    battle_save.view = &rec;                       // what the battle reads in place
    battle_save.victory = &rec;                    // save_new_unit writes the victory's save
    st.party_in = 1;
    for (i = 0; i < NUNIT; i++) st.unit[i].slot = 0xFF;
    save_new_unit(&rec.unit[0], &st.unit[RAMZA], RAMZA, 0);
    save_new_unit(&rec.unit[1], &st.unit[KEITH], KEITH, 1);
    rec.n = 2;
    put_be(rec.unit[0].jp[1], 150); put_be(rec.unit[0].tjp[1], 400);
    rec.unit[0].learned[1][0] = 0xA0;      // the Chemist's entries 0 and 2
    st.unit[RAMZA].slot = 0; st.unit[KEITH].slot = 1;
    st.unit[RAMZA].jp = 120; st.unit[RAMZA].tjp = 300;   // the Squire's live JP: level 2
    save_new_unit(&rec.guest[0], &st.unit[DELITA], DELITA, PARTY_MAX);
    put_be(rec.guest_id[0], GUEST_KEY);
    W->guest_key[DELITA] = GUEST_KEY; st.unit[DELITA].slot = PARTY_MAX;
    battle_save.victory = RT_NULL;
    memcpy(&before, &rec, sizeof before);
    ramza = st.unit[RAMZA];
    blocks = live_blocks;

    // Ramza: the turn menu's Status, then [left] to its Status tab, then [ENTER].
    st.menu = MN_STATUS; press(K_ENTER); settle();
    check("the turn menu's Status opens the sheet", st.mode == M_STATUS && st.sel == RAMZA && st.page == 0);
    press(K_RIGHT); press(K_RIGHT); settle();
    check("...[right] twice: its Status tab", st.page == 2);
    shot("mastery-1-status");
    press(K_RIGHT); settle();
    check("[right] of Status: the Jobs tab, Ramza's jobs",
          st.mode == M_STATUS && st.page == 3 && st.sel == RAMZA && W->status_page == 3 && W->status_n == 9);
    check("...the glove on his current job (the Squire, row 0)", st.status_row == 0 && job_seen[0].career == 0);
    for (i = 0, rows = 0; i < 20; i++) if (job_seen[i].seen) {
        const SaveUnit *s = &rec.unit[0];
        u8 c = job_seen[i].career;
        u16 jp = c == 0 ? st.unit[RAMZA].jp : be(s->jp[c]), tjp = c == 0 ? st.unit[RAMZA].tjp : be(s->tjp[c]);
        u8 lv = level_of(tjp);
        static const u16 need[7] = { 200, 350, 550, 800, 1150, 1550, 2100 };
        rows++;
        if (c == 1) chemist_row = i;
        check("a job row: the record's JP (the live one for the current job)", job_seen[i].jp == jp);
        check("...its level from the JP earned", job_seen[i].lv == lv);
        check("...what the next level needs", job_seen[i].master || job_seen[i].next == (lv < 8 ? need[lv - 1] - tjp : jp));
    }
    check("the Squire at level 2 and the Chemist at 3 in the table", job_seen[0].lv == 2 && chemist_row < 5
          && job_seen[chemist_row].lv == 3 && job_seen[chemist_row].jp == 150);
    check("...then Knight and Archer (Squire 2), Priest (Chemist 2): five rows shown", rows == 5
          && job_seen[2].career == 2 && job_seen[3].career == 3 && job_seen[4].career == 5);
    shot("mastery-2-jobs");
    for (i = 0; i < 5; i++) press(K_DOWN);
    settle();
    check("[down] past the fifth row scrolls: the Wizard (Chemist 2) below", st.status_row == 5
          && (st.status_info >> 1) == 1 && job_seen[5].seen && job_seen[5].career == 6 && !job_seen[0].seen);
    press(K_DOWN); settle();
    check("...and wraps to the top", st.status_row == 0 && !(st.status_info >> 1));

    // [ENTER] on the Chemist: its abilities, of the first kind, learned and not.
    for (i = 0; i < 20 && st.status_row != chemist_row; i++) press(K_DOWN);
    press(K_ENTER); settle();
    check("[ENTER] on a job opens its abilities (Act.)", st.page == 4 && (st.status_col & 31) == 1 && (st.status_col >> 5) == 0
          && st.status_row == 0);
    for (i = 0; i < 22; i++) if (ability_seen[i].seen) {
        const SaveUnit *s = &rec.unit[0];
        u8 k = ability_seen[i].entry;
        u8 bit = (s->learned[1][k >> 3] >> (7 - (k & 7))) & 1;
        check("an ability row: learned as the record says", ability_seen[i].learned == bit);
        check("...its JP cost, none once learned", ability_seen[i].learned ? ability_seen[i].cost == JM_NO_COST : ability_seen[i].cost && ability_seen[i].cost < 10000);
        check("...greyed when not learned, name included", ability_seen[i].ink == (bit ? C_BLACK : C_LGRAY));
        if (bit) any_learned = 1; else any_unlearned = 1;
    }
    check("...both learned and unlearned abilities listed", any_learned && any_unlearned && ability_seen[0].seen);
    shot("mastery-3-abilities");

    // The four kinds: F4 and [right] forward, F2 and [left] back, wrapping (the source's
    // jobstts_menu_update_wrapped_horizontal_selection(4, ..)).
    press(K_F4); check("F4: React.", (st.status_col >> 5) == 1 && (st.status_col & 31) == 1);
    press(K_F2); check("F2: Act. again", (st.status_col >> 5) == 0);
    press(K_LEFT); check("[left] from Act.: Move", (st.status_col >> 5) == 3);
    press(K_RIGHT); check("[right]: Act.", (st.status_col >> 5) == 0);
    press(K_F5); check("F5: React.", (st.status_col >> 5) == 1 && st.page == 4);
    press(K_F1); check("F1: Act. again", (st.status_col >> 5) == 0 && st.page == 4);

    // [MODE]: the ability's own panel; again: closed.
    press(K_MODE); settle();
    check("[MODE] on an ability opens its detail", st.mode == M_STATUS && st.page == 4 && (st.status_info & 1) && W->status_n == 9);
    shot("mastery-4-detail");
    press(K_MODE); settle();
    check("...[MODE] closes it", st.page == 4 && !(st.status_info & 1));
    press(K_ENTER); settle();
    check("[ENTER] on an ability opens it too", st.page == 4 && (st.status_info & 1));
    press(K_ENTER); settle();
    check("...and closes it", st.page == 4 && !(st.status_info & 1));

    // [shift]: the jobs on the Chemist's row, then the Status sheet on the same unit and tab.
    press(K_B); settle();
    check("[shift] goes back to the jobs, on that job's row", st.page == 3 && st.status_row == chemist_row);
    press(K_MODE); settle();
    check("[MODE] on a job opens its help", (st.status_info & 1) && W->status_n == 9);
    press(K_B); settle();
    check("...[shift] closes the help only", st.page == 3 && !(st.status_info & 1));
    press(K_LEFT); settle();
    check("[left]: the Status tab, same unit, recomposed",
          st.mode == M_STATUS && st.sel == RAMZA && st.page == 2 && W->status_page == 2);
    press(K_RIGHT); press(K_RIGHT); settle();
    check("[right] of Jobs: Eqp.", st.mode == M_STATUS && st.page == 0 && W->status_page == 0);
    press(K_LEFT); settle();
    check("[left] of Eqp.: Jobs", st.page == 3 && !st.status_row);
    for (i = 0; i < 5; i++) press(K_DOWN);
    check("...its list scrolled", st.status_info >> 1);
    while (st.status_row) press(K_UP);
    for (i = 0; i < 8; i++) step(K_DOWN);
    check("[down] held: one step on the press", st.status_row == 1);
    step(K_DOWN);
    check("...one more after 8 frames", st.status_row == 2);
    for (i = 0; i < 9; i++) step(K_DOWN);
    check("...then one every 3, the list scrolled", st.status_row == 5 && st.status_info >> 1);
    check("...drawn again at once, never blank", W->status_n == 9);
    step(0);
    press(K_B); settle();
    check("[shift]: the sheet closed from there", st.mode == M_MENU);

    check("nothing changed the save", !memcmp(&before, &rec, sizeof before));
    check("...nor Ramza's JP or learned bits", st.unit[RAMZA].jp == ramza.jp && st.unit[RAMZA].tjp == ramza.tjp
          && st.unit[RAMZA].learned == ramza.learned && st.unit[RAMZA].sq_jp == ramza.sq_jp);
    check("...and no allocation is left", live_blocks == blocks);

    // Delita, a guest: his record by its key.
    status_of(DELITA);
    press(K_RIGHT); settle();
    check("a guest's (Delita's) job mastery opens", st.mode == M_STATUS && st.page == 3 && st.sel == DELITA
          && job_seen[0].seen);
    shot("mastery-5-delita");
    press(K_B); settle();
    check("...and closes", st.mode == M_MENU && st.sel == DELITA);

    // An enemy, and a monster of the party: no fourth tab.
    status_of(ENEMY);
    press(K_RIGHT); settle();
    check("an enemy has none: Eqp. after Status", st.mode == M_STATUS && st.page == 0);
    press(K_LEFT); settle();
    check("...and Status before it", st.page == 2);
    st.unit[KEITH].job = 94;                       // a generic monster's job
    status_of(KEITH);
    press(K_RIGHT); settle();
    check("a monster has none either", st.mode == M_STATUS && st.page == 0);
    check("the save still untouched", !memcmp(&before, &rec, sizeof before));

    // A guest's first battle: no record of his yet, his careers from the unit itself.
    rec.guest_id[0][0] = rec.guest_id[0][1] = 0;
    status_of(DELITA);
    press(K_RIGHT); settle();
    check("a guest the save does not know yet opens too", st.page == 3 && st.sel == DELITA && job_seen[0].seen
          && job_seen[0].jp == st.unit[DELITA].jp);

    // Orbonne: nobody has a record. The jobs and the levels are the original's, read in its
    // memory at this battle (opening-units.json's state: unlocked_jobs, job_levels).
    {
        static const struct { u8 unit; u32 jobs; u8 career, level, second, slevel; } ps1[6] = {
            { 0, 0xF00000, 0, 3, 1, 1 }, { 1, 0xC61000, 1, 2, 5, 3 }, { 2, 0xC70000, 1, 2, 6, 2 },
            { 3, 0xF80000, 0, 2, 4, 2 }, { 4, 0xF80000, 2, 2, 4, 2 }, { 10, 0xC61000, 1, 2, 5, 2 } };
        u8 c, k;
        sw_init(101); settle();
        check("Orbonne: no party from the save", !st.party_in);
        for (i = 0; i < 6; i++) {
            SaveUnit s;
            u32 jobs = 0;
            status_of(ps1[i].unit);
            memset(job_seen, 0, sizeof job_seen);
            press(K_RIGHT); settle();
            check("Orbonne: an ally's jobs open", st.mode == M_STATUS && st.page == 3 && job_seen[0].seen);
            check("...and the plate's level is the table's", mastery_unit(&s) && job_level(&st.unit[ps1[i].unit]) == jm_level(&s, jm_career(&s)));
            for (k = 0; (c = jm_job_entry(&s, k)) < JM_CAREERS; k++) jobs |= 0x800000UL >> c;
            check("...the original's jobs", jobs == ps1[i].jobs);
            check("...at its levels", jm_level(&s, ps1[i].career) == ps1[i].level && jm_level(&s, ps1[i].second) == ps1[i].slevel);
            for (k = 0; k < SET_N; k++) if (st.unit[ps1[i].unit].learned >> k & 1)
                check("...what the unit can do is learned", jm_learned(&s, jm_career(&s), k));
            if (getenv("SHOT_LOT6")) printf("unit %d: %s, JP %d of %d\n", ps1[i].unit, mastery_job_name(&s, 0), jm_jp(&s, 0), jm_tjp(&s, 0));
            if (i == 1) {
                check("Agrias's own job heads her table, with its own set", !strcmp(mastery_job_name(&s, 0), JOB_NAME(52))
                      && JM_JOB(0)[JM_SET] == st.unit[1].set);
                shot("mastery-6-agrias");
                while (st.status_row) press(K_UP);
                press(K_ENTER); settle();
                check("...[ENTER]: her Stasis Sword learned", st.page == 4 && ability_seen[0].learned);
                shot("mastery-7-agrias-holy");
                press(K_F4); settle();
                check("...F4: the next kind", (st.status_col >> 5) == 1);
                press(K_MODE); settle(); press(K_MODE); settle();
            }
            if (!i) shot("mastery-8-orbonne-ramza");
        }
        status_of(5);
        press(K_RIGHT); settle();
        check("Orbonne: an enemy has none", st.mode == M_STATUS && st.page == 0);
        shot("mastery-9-enemy");
        {   // a bow's page says its range, the PS1's Help box's (the user, 2027-01-01)
            u8 bow = 0, k;
            for (k = 0; k < NUNIT && !bow; k++) if (!strncmp(item_effect(st.unit[k].eq[status_slot_order[0]]), "Range:", 6)) bow = k;
            check("Orbonne: an archer's bow has a range", bow && !strncmp(item_effect(st.unit[bow].eq[status_slot_order[0]]), "Range:5", 7));
            status_of(bow); st.page = 0; settle(); press(K_ENTER); settle();
            check("...its description is open", st.status_info && !st.status_row);
            shot("mastery-10-bow");
            press(K_RIGHT); settle();
            check("...[right]: who may wear it", st.status_info == 2 && st.page == 0
                  && !strcmp(item_jobs(st.unit[bow].eq[status_slot_order[0]]), "2 hands only\nJobs: Archer"));
            shot("mastery-11-bow-jobs");
            press(K_F2); settle(); check("...[F2]: back", st.status_info == 1);
            press(K_ENTER); settle(); check("...closed", !st.status_info && st.mode == M_STATUS);
            press(K_F4); settle(); check("[F4]: the next tab", st.page == 1);
            press(K_F2); settle(); check("[F2]: the one before", st.page == 0);
        }
    }

    printf("job-mastery failures %u checks %u\n", failures, checks);
    return failures != 0;
}
