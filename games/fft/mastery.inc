// The battle's read-only job mastery (3DS lot 6): the source's JOBSTTS companion overlay. In
// the source, CIRCLE on a unit's status panel (battle_menu_run_unit_editor_panel_thread) builds
// its status list, whose rows open JOBSTTS (action 0x1015) -- nothing (0x7D0) for a generic
// monster or team_kind 1, the enemy; battle_menu_run_jobstts_thread loads companion overlay 7.
// jobstts_entrypoint shows the unit's job list (jobstts_menu_update_job_list: CIRCLE picks a
// job, CROSS closes), then that job's abilities (jobstts_update_ability_list_menu: LEFT/RIGHT
// turn the four kinds through jobstts_menu_update_wrapped_horizontal_selection(4,..), CROSS
// goes back to the jobs, CIRCLE closes the whole overlay); SELECT opens the help. Nothing is
// learned there and no job changes.
//
// Here it is the Status sheet's fourth tab, Jobs, right of Status (the user, 2027-01-01), for a
// blue-team unit and never for an enemy or a monster (allegiance.h unit_shows_jobs): from its campaign record -- the party (JM_SAVE->unit) or a guest
// (JM_SAVE->guest, by its stable key) -- or, when it has none (Orbonne's units, a guest's first
// battle), from the unit itself (unit_career.inc), as the source always does.
// [ENTER] on a job opens its abilities, which REPLACE the table (CHOICE_MENU.md rule 11), and on
// an ability its text; F1/F5 (F2/F4 too, management's keys) turn the four kinds.
// It draws into the sheet's own planes (W->status) and keeps only what redraws it, the sheet's
// own fields: st.page 3 (the job table) or 4 (one job's abilities), st.status_row (the row),
// st.status_col (the job's career | its kind << 5), st.status_info (bit 0: [MODE]'s detail,
// the rest: the list's first row shown). [shift] or [ESC] goes back from the abilities to the
// jobs, and closes the sheet from there as from its other tabs. Both pages are
// management's own Learn pages (job_mastery.inc, fed from the record), composed once a part a
// frame. MOD_MASTERY's image with modules; in one piece, the resident's.
// An unlearned entry is greyed, light grey, name included (the source's
// ABILITY_LIST_ENTRY_DISABLED), with its JP cost (the user, 2027-01-01; no price before, 2026-12-09).
// Not modelled: the source's dashes for an ability that JP cannot buy
// (jobstts_ability_get_jp_cost_display_value).
#define US_TEXT(x,y,t,c,l) ui_text(x,y,t,c,l)
#define US_WIDTH(t) ui_width(t)
#include "portrait32.inc"
#define US_PORTRAIT(p,x,y) portrait32(p,x,y)
#include "unit_sheet.inc"
#include "status_header.inc"            // the plate and the tab bar, this image's own copy
#include "item_help.inc"
static const u8 *jm_mg;                 // ffmg, read in place (the battle's status_icon does too)
#define JM_BANK_JOB(c) (jm_mg + RD16(jm_mg, 2) + (u16)(c) * 32)
// A special job the bank has no record of (Agrias's, Orbonne's Ramza) stands for the Squire's:
// that record with the unit's own command set, and its name from the battle's table.
static u8 jm_own[32], jm_own_job;       // jm_own_job 0: none
#define JM_JOB(c) (jm_own_job && (!(c) || (c) >= JM_RAMZA_JOB) ? jm_own : JM_BANK_JOB(c))
#include "job_mastery.h"
#include "job_mastery.inc"
#include "job_share.inc"
#include "unit_career.inc"
#define JM_SAVE battle_save.view       // the campaign save, read in place (funds_load)
enum { MASTERY_TOP = 52, MASTERY_ROWS = 5 };   // management's list under its floating plate

// Unit i can have a mastery: the bank is there, and it is no monster nor an enemy.
static u8 mastery_open(u8 i)
{
    const Unit *u = &st.unit[i];
    if (!jm_mg) {
        jm_mg = flow_ui ? flow_ui : rt_file("ffmg", RT_NULL);
        if (jm_mg && memcmp(jm_mg, "FMG5", 4)) jm_mg = RT_NULL;
    }
    return jm_mg && unit_shows_jobs(u);
}
// Unit i's record in the campaign save, or 0: no bank, a monster, an enemy, no record.
static const SaveUnit *unit_record(u8 i)
{
    const Unit *u = &st.unit[i];
    const SaveUnit *r;
    u8 g = (u8)(u->slot - PARTY_MAX);
    jm_own_job = 0;
    if (!mastery_open(i)) return RT_NULL;
    if (!battle_save.view) return RT_NULL;    // no campaign save: no record to show
    if (W->guest_key[i]) {
        if (g >= GUEST_MAX || (u16)(JM_SAVE->guest_id[g][0] << 8 | JM_SAVE->guest_id[g][1]) != W->guest_key[i])
            return RT_NULL;
        r = &JM_SAVE->guest[g];
    } else if (st.party_in && u->slot < JM_SAVE->n && u->slot < PARTY_MAX) r = &JM_SAVE->unit[u->slot];
    else return RT_NULL;
    return r->type == 3 ? RT_NULL : r;
}
// A unit without a record, from the unit itself. Orbonne's are the original's, with no JP drawn:
// their ENTD job level (UnitDef.day: the job unlocked, its level) makes the JP of that job and of
// those it needs, as main_unit_calculate_jobs_and_skillsets_from_entd does; what the unit knows
// is paid, and what it earned in the battle added.
static void mastery_live(SaveUnit *out, u8 i)
{
    Unit u;                             // (memcpy: a struct's `=` calls libc's, no relocation here)
    const u8 *def = (const u8 *)&unit_defs[i];
    u16 level = CD(UNIT_RAW) ? (u16)((def[6] & 31) << 8 | def[7]) : 0;
    u8 c, k;
    memcpy(&u, &st.unit[i], sizeof u);
    if (level) u.jp = u.tjp = 0;
    memset(out, 0, sizeof *out);
    unit_career(out, &u, i);
    if (!level) return;
    for (c = 0; c < JM_CAREERS; c++) {
        u8 need = (u8)(JM_BANK_JOB(level >> 8)[JM_REQ + (c >> 1)] >> (c & 1 ? 0 : 4) & 15);
        if (c == level >> 8) need = (u8)level;
        if (need > 1) {
            share_add(out->jp[c], (u16)(jm_need[need - 2] - 100));
            share_add(out->tjp[c], (u16)(jm_need[need - 2] - 100));
        }
    }
    c = jm_career(out);
    for (k = 0; k < SET_N; k++) if (u.learned & (1U << k)) {
        u16 left = jm_jp(out, c), cost = jm_cost(cj_set_ability(common, u.set, k));
        if (left >= cost) be16(out->jp[c], (u16)(left - cost));
    }
    share_add(out->jp[c], st.unit[i].jp); share_add(out->tjp[c], st.unit[i].jp);
}
// The selected unit's careers: its saved ones, with the battle's own JP for the one it fights in
// (what save_unit_progress writes at the end), or the unit's own; 0: it has none to show.
static u8 mastery_unit(SaveUnit *out)
{
    const Unit *u = &st.unit[st.sel];
    const SaveUnit *r = unit_record(st.sel);
    const u8 *j;
    u8 c;
    if (r) {
        memcpy(out, r, sizeof *out);
        c = jm_career(out);
        be16(out->jp[c], u->jp); be16(out->tjp[c], u->tjp);
    } else {
        if (!mastery_open(st.sel)) return 0;
        mastery_live(out, st.sel);
    }
    share_apply(out, st.sel);           // and what it received in the other jobs
    j = JM_BANK_JOB(jm_record(out, 0));
    if (u->job < 0x4A && u->set != j[JM_SET]) {
        memcpy(jm_own, j, sizeof jm_own);
        jm_own[JM_SET] = u->set; jm_own_job = u->job;
    }
    return 1;
}
#include "crystal.inc"
// The job on row r of the table.
static u8 __attribute__((noinline)) mastery_job(const SaveUnit *s, u8 r) { return jm_job_entry(s, r); }
// The rows of the page: the jobs shown, or the open job's abilities of the open kind.
static u8 mastery_count(const SaveUnit *s)
{
    u8 n = 0;
    if (st.page == 3) while (mastery_job(s, n) < JM_CAREERS) n++;
    else while (jm_entry(JM_JOB(jm_record(s, st.status_col & 31)), (u8)(st.status_col >> 5), n) < JM_NONE) n++;
    return n;
}
// The glove on row r, the list scrolled so that it shows.
static void mastery_row(u8 r)
{
    u8 top = (u8)(st.status_info >> 1);
    if (r < top) top = r;
    if (r >= top + MASTERY_ROWS) top = (u8)(r - MASTERY_ROWS + 1);
    st.status_row = r; st.status_info = (u8)(top << 1);
}
// The job table on career c's row.
static void mastery_jobs(const SaveUnit *s, u8 c)
{
    u8 r = 0, k;
    st.page = 3; st.status_info = 0;
    while ((k = mastery_job(s, r)) < JM_CAREERS && k != c) r++;
    mastery_row(k == c ? r : 0);
}
// Its keys (op 2), asked on every frame of pages 3 and 4; 1: they are used up, 0: the sheet's own
// (status_input.inc), which change tab or close it. [MODE] is MOD_TURN's help_key, which toggles
// the detail.
static u8 mastery_keys(void)
{
    SaveUnit s;
    u8 n;
    if (!mastery_unit(&s)) {
        st.page = 2; st.status_row = st.status_col = st.status_info = 0;
        return 1;
    }
    if (st.status_info & 1) {               // the detail: any of these closes it
        if (input_pressed(K_A | K_ENTER | K_ESC | K_B)) st.status_info &= (u8)~1;
        return 1;
    }
    if (st.page == 3 && input_pressed(K_LEFT | K_RIGHT | K_F2 | K_F4 | K_ESC | K_B)) {
        st.status_row = st.status_info = 0;
        return 0;
    }
    if (st.page == 4 && input_pressed(K_LEFT | K_RIGHT | K_F1 | K_F2 | K_F4 | K_F5)) {
        u8 kind = (u8)(st.status_col >> 5);
        kind = (u8)((kind + (input_pressed(K_LEFT | K_F1 | K_F2) ? 3 : 1)) & 3);
        st.status_col = (u8)((st.status_col & 31) | kind << 5);
        st.status_row = st.status_info = 0;
        return 1;
    }
    n = mastery_count(&s);
    if (n) {
        if (input_pressed(K_UP)) mastery_row(st.status_row ? (u8)(st.status_row - 1) : (u8)(n - 1));
        if (input_pressed(K_DOWN)) mastery_row(st.status_row + 1 < n ? (u8)(st.status_row + 1) : 0);
    }
    if (input_pressed(K_ESC | K_B)) mastery_jobs(&s, (u8)(st.status_col & 31));
    else if (n && input_pressed(K_A | K_ENTER)) {
        if (st.page == 3) {
            st.status_col = mastery_job(&s, st.status_row);
            st.page = 4; st.status_row = st.status_info = 0;
        } else st.status_info |= 1;         // the ability's own text, as on the sheet's other pages
    }
    return 1;
}

// A job's name, as management's job_name reads it.
static const char *mastery_job_name(const SaveUnit *s, u8 c)
{
    const u8 *j = JM_JOB(jm_record(s, c));
    u16 at = jm_b16(j);
    if (j == jm_own) return JOB_NAME(jm_own_job);
    return at ? (const char *)jm_mg + at : "";
}
// The page under the tab bar: the job table, or one job's abilities.
static void mastery_list(const SaveUnit *s)
{
    u8 i, top = (u8)(st.status_info >> 1), n = mastery_count(s);
    u8 c = (u8)(st.status_col & 31), kind = (u8)(st.status_col >> 5);
    const u8 *j = JM_JOB(jm_record(s, c));
    for (i = top; i < n && i < top + MASTERY_ROWS; i++) {
        s16 y = (s16)(MASTERY_TOP + (i - top) * JM_LIST_H);
        if (st.page == 3) {
            JmJob r;
            u8 k = mastery_job(s, i);
            r.name = mastery_job_name(s, k); r.lv = jm_level(s, k); r.jp = jm_jp(s, k);
            r.next = jm_next(s, k); r.master = jm_mastered(s, k);
#ifdef MASTERY_JOB_HOOK
            MASTERY_JOB_HOOK(i, k, &r);         // check_job_mastery.c: the rows drawn
#endif
            jm_job_row(&r, y);
        } else {
            JmAbility r;
            u8 k = jm_entry(j, kind, i);
            u16 a = jm_ability(j, k);
            r.name = cj_ability_name(common, a);
            r.learned = jm_learned(s, c, k); r.cost = r.learned ? JM_NO_COST : jm_cost(a);
            r.ink = r.learned ? C_BLACK : C_LGRAY;   // every unlearned entry greyed, the user's light grey
#ifdef MASTERY_ABILITY_HOOK
            MASTERY_ABILITY_HOOK(i, k, a, &r);
#endif
            jm_ability_row(&r, y);
        }
    }
    list_more(MASTERY_TOP, MASTERY_ROWS, top, n);
    if (st.page == 3) jm_job_head();
    else { jm_kind_tabs(kind); jm_float_plate("JP", jm_jp(s, c), 1); }
}
// [MODE] on a row: the job's own text (ffid, by FFT job id), or the ability's panel.
static void mastery_detail(const SaveUnit *s)
{
    u8 c = (u8)(st.status_col & 31);
    if (st.page == 3) {
        c = mastery_job(s, st.status_row);
        if (c < JM_CAREERS)
            jm_text_panel(mastery_job_name(s, c), "Job", id_text((u16)(1024 + (c == 0 && jm_own_job ? jm_own_job : c == 0 && s->type == 2 ? 0x01 : 0x4A + c))));
    } else {
        const u8 *j = JM_JOB(jm_record(s, c));
        u8 k = jm_entry(j, (u8)(st.status_col >> 5), st.status_row);
        if (k < JM_NONE) {
            u16 a = jm_ability(j, k);
            jm_ability_panel(cj_ability_name(common, a), a, ability_help(a), jm_learned(s, c, k) ? JM_NO_COST : jm_cost(a));
        }
    }
}
// Its picture (op 1): composed once into the sheet's planes, a part a frame -- the tab bar,
// the list, the plate (status_header.inc), [MODE]'s detail -- then only shown, with
// the glove on its row.
static void mastery_draw(void)
{
    void *sl = rt_light, *sd = rt_dark;
    SaveUnit s;
    u8 k, list = 0;
    if (!mastery_unit(&s)) return;
    // The page's key: the glove's row is not in it (the detail, which reads the row, is).
    if (W->status_i != st.sel + 1 || W->status_page != st.page || W->status_col != st.status_col
        || W->status_info != st.status_info) {
        // The same page scrolled, or its next kind: only the list is drawn again, at once.
        list = W->status_i == st.sel + 1 && W->status_page == st.page && W->status_n == 9
            && !((W->status_info | st.status_info) & 1);
        W->status_i = (u8)(st.sel + 1); W->status_page = st.page; W->status_n = list;
        W->status_col = st.status_col; W->status_info = st.status_info;
    }
    rt_light = W->status[0]; rt_dark = W->status[1];
    k = W->status_n;
    if (k < 9) {
        W->status_n = (u8)(k + 1);           // 3 while the plate is drawn: status_header's cue
        if (!k) {
            memset(W->status, 0, sizeof W->status);
            status_bar(st.sel, st.page, 1);
        } else if (k == 1) {
            if (list) draw_rect(0, JM_BODY_Y, 160, (s16)(RT_H - JM_BODY_Y), C_WHITE);
            mastery_list(&s);
        }
        else if (k == 2) status_header(st.sel, 0, 0);
        else mastery_detail(&s);
        if (list || k == 3 || (k == 2 && !(st.status_info & 1))) W->status_n = 9;
    }
    rt_light = sl; rt_dark = sd;
    copy_box(W->status[0], W->status[1], 0, 0, 10, RT_H);
    if (W->status_n == 9 && !(st.status_info & 1) && mastery_count(&s))
        draw_hand(0, (s16)(MASTERY_TOP - 1 + (st.status_row - (st.status_info >> 1)) * JM_LIST_H));
}
