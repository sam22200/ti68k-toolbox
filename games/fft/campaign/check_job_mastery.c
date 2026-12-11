// The battle's read-only job mastery (3DS lot 6; the source's JOBSTTS overlay, mastery.inc):
// it opens from the Status sheet's Status tab for Ramza and a guest (Delita) at Gariland and
// never for an enemy or a monster; its rows are the record's JP, levels and learned bits;
// [ENTER] opens a job's abilities, F2/F4 and left/right turn the four kinds, [MODE] shows the
// detail; [shift] goes back a level to the same Status sheet; nothing it does changes JP,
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
    press(K_LEFT); settle();
    check("...[left]: its Status tab", st.page == 2);
    shot("mastery-1-status");
    press(K_ENTER); settle();
    check("[ENTER] on the Status tab opens Ramza's job mastery, replacing the sheet",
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
        check("...no JP cost: nothing is bought here", ability_seen[i].cost == JM_NO_COST);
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

    // [MODE]: the ability's own panel; again: closed.
    press(K_MODE); settle();
    check("[MODE] on an ability opens its detail", st.mode == M_STATUS && st.page == 4 && (st.status_info & 1) && W->status_n == 9);
    shot("mastery-4-detail");
    press(K_MODE); settle();
    check("...[MODE] closes it", st.page == 4 && !(st.status_info & 1));

    // [shift]: the jobs on the Chemist's row, then the Status sheet on the same unit and tab.
    press(K_B); settle();
    check("[shift] goes back to the jobs, on that job's row", st.page == 3 && st.status_row == chemist_row);
    press(K_MODE); settle();
    check("[MODE] on a job opens its help", (st.status_info & 1) && W->status_n == 9);
    press(K_B); settle();
    check("...[shift] closes the help only", st.page == 3 && !(st.status_info & 1));
    press(K_B); settle();
    check("[shift] again: the Status sheet, same unit, same tab, recomposed",
          st.mode == M_STATUS && st.sel == RAMZA && st.page == 2 && W->status_page == 2);

    check("nothing changed the save", !memcmp(&before, &rec, sizeof before));
    check("...nor Ramza's JP or learned bits", st.unit[RAMZA].jp == ramza.jp && st.unit[RAMZA].tjp == ramza.tjp
          && st.unit[RAMZA].learned == ramza.learned && st.unit[RAMZA].sq_jp == ramza.sq_jp);
    check("...and no allocation is left", live_blocks == blocks);

    // Delita, a guest: his record by its key.
    status_of(DELITA);
    press(K_ENTER); settle();
    check("a guest's (Delita's) job mastery opens", st.mode == M_STATUS && st.page == 3 && st.sel == DELITA
          && job_seen[0].seen);
    shot("mastery-5-delita");
    press(K_B); settle();
    check("...and closes back to his sheet", st.page == 2 && st.sel == DELITA);

    // An enemy, and a monster of the party: [ENTER] closes the sheet as before.
    status_of(ENEMY);
    press(K_ENTER); settle();
    check("an enemy has none: [ENTER] closes the sheet", st.mode == M_MENU && st.page == 2);
    st.unit[KEITH].job = 94;                       // a generic monster's job
    status_of(KEITH);
    press(K_ENTER); settle();
    check("a monster has none either", st.mode == M_MENU && st.page == 2);
    check("the save still untouched", !memcmp(&before, &rec, sizeof before));

    printf("job-mastery failures %u checks %u\n", failures, checks);
    return failures != 0;
}
