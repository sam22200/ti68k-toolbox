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
// Here: [ENTER] on the Status sheet's Status tab (page 2) opens it for a blue-team unit with a
// campaign record -- the party (JM_SAVE->unit) or a guest (JM_SAVE->guest, by its stable
// key) -- and never for an enemy or a monster. It REPLACES the sheet (CHOICE_MENU.md rule 11):
// it draws into the sheet's own planes (W->status) and keeps only what redraws it, the sheet's
// own fields: st.page 3 (the job table) or 4 (one job's abilities), st.status_row (the row),
// st.status_col (the job's career | its kind << 5), st.status_info (bit 0: [MODE]'s detail,
// the rest: the list's first row shown). [shift] or [ESC] goes back a level: abilities, jobs,
// the sheet, which recomposes itself (its key, W->status_page, has changed). Both pages are
// management's own Learn pages (job_mastery.inc, fed from the record), composed once a part a
// frame. MOD_MASTERY's image with modules; in one piece, the resident's.
// Not modelled: the source's JP costs and its dashes for an ability that JP cannot buy
// (jobstts_ability_get_jp_cost_display_value): nothing is bought here, so the user chose no
// price at all (2026-12-09) -- an unlearned entry is only greyed, light grey, name included
// (the source's ABILITY_LIST_ENTRY_DISABLED).
#define US_TEXT(x,y,t,c,l) ui_text(x,y,t,c,l)
#define US_WIDTH(t) ui_width(t)
#include "portrait32.inc"
#define US_PORTRAIT(p,x,y) portrait32(p,x,y)
#include "unit_sheet.inc"
#include "status_header.inc"            // the plate and the tab bar, this image's own copy
#include "item_help.inc"
static const u8 *jm_mg;                 // ffmg, read in place (the battle's status_icon does too)
#define JM_JOB(c) (jm_mg + RD16(jm_mg, 2) + (u16)(c) * 32)
#include "job_mastery.h"
#include "job_mastery.inc"
#include "job_share.inc"
#define JM_SAVE battle_save.view       // the campaign save, read in place (funds_load)
enum { MASTERY_TOP = 52, MASTERY_ROWS = 5 };   // management's list under its floating plate

// Unit i's record in the campaign save, or 0: no bank, a monster, an enemy, no record.
static const SaveUnit *unit_record(u8 i)
{
    const Unit *u = &st.unit[i];
    const SaveUnit *r;
    u8 g = (u8)(u->slot - PARTY_MAX);
    if (!jm_mg) {
        jm_mg = flow_ui ? flow_ui : rt_file("ffmg", RT_NULL);
        if (jm_mg && memcmp(jm_mg, "FMG5", 4)) jm_mg = RT_NULL;
    }
    if (!jm_mg || unit_monster(u) || unit_home_team(u) == TEAM_ENEMY) return RT_NULL;
    if (!battle_save.view) return RT_NULL;    // no campaign save: no record to show
    if (W->guest_key[i]) {
        if (g >= GUEST_MAX || (u16)(JM_SAVE->guest_id[g][0] << 8 | JM_SAVE->guest_id[g][1]) != W->guest_key[i])
            return RT_NULL;
        r = &JM_SAVE->guest[g];
    } else if (st.party_in && u->slot < JM_SAVE->n && u->slot < PARTY_MAX) r = &JM_SAVE->unit[u->slot];
    else return RT_NULL;
    return r->type == 3 ? RT_NULL : r;
}
// The selected unit's saved careers, with the battle's own JP for the one it fights in (what
// save_unit_progress writes at the end), or 0.
static u8 mastery_unit(SaveUnit *out)
{
    const Unit *u = &st.unit[st.sel];
    const SaveUnit *r = unit_record(st.sel);
    u8 c;
    if (!r) return 0;
    memcpy(out, r, sizeof *out);
    c = jm_career(out);
    out->jp[c][0] = (u8)(u->jp >> 8); out->jp[c][1] = (u8)u->jp;
    out->tjp[c][0] = (u8)(u->tjp >> 8); out->tjp[c][1] = (u8)u->tjp;
    share_apply(out, st.sel);           // and what it received in the other jobs
    return 1;
}
#include "crystal.inc"
// The rows of the page: the jobs shown, or the open job's abilities of the open kind.
static u8 mastery_count(const SaveUnit *s)
{
    u8 n = 0;
    if (st.page == 3) while (jm_job_entry(s, n, JM_SAVE->unit, JM_SAVE->n) < JM_CAREERS) n++;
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
    u8 r = 0;
    st.page = 3; st.status_info = 0;
    while (jm_job_entry(s, r, JM_SAVE->unit, JM_SAVE->n) < JM_CAREERS
           && jm_job_entry(s, r, JM_SAVE->unit, JM_SAVE->n) != c) r++;
    mastery_row(jm_job_entry(s, r, JM_SAVE->unit, JM_SAVE->n) == c ? r : 0);
}
// Its keys (op 2); 1: they are used up. Asked by the resident on page 2's [ENTER] and on every
// frame of pages 3 and 4; [MODE] is MOD_TURN's help_key, which toggles the detail.
static u8 mastery_keys(void)
{
    SaveUnit s;
    u8 n;
    if (!mastery_unit(&s)) {
        if (st.page < 3) return 0;          // not this unit's: [ENTER] closes the sheet, as before
        st.page = 2; st.status_row = st.status_col = st.status_info = 0;
        return 1;
    }
    if (st.page == 2) { mastery_jobs(&s, jm_career(&s)); return 1; }
    if (st.status_info & 1) {               // the detail: any of these closes it
        if (input_pressed(K_A | K_ENTER | K_ESC | K_B)) st.status_info &= (u8)~1;
        return 1;
    }
    if (st.page == 4 && input_pressed(K_LEFT | K_RIGHT | K_F2 | K_F4)) {
        u8 kind = (u8)(st.status_col >> 5);
        kind = (u8)((kind + (input_pressed(K_LEFT | K_F2) ? 3 : 1)) & 3);
        st.status_col = (u8)((st.status_col & 31) | kind << 5);
        st.status_row = st.status_info = 0;
        return 1;
    }
    n = mastery_count(&s);
    if (n) {
        if (input_pressed(K_UP)) mastery_row(st.status_row ? (u8)(st.status_row - 1) : (u8)(n - 1));
        if (input_pressed(K_DOWN)) mastery_row(st.status_row + 1 < n ? (u8)(st.status_row + 1) : 0);
    }
    if (input_pressed(K_ESC | K_B)) {
        if (st.page == 4) mastery_jobs(&s, (u8)(st.status_col & 31));
        else { st.page = 2; st.status_row = st.status_col = st.status_info = 0; }
    } else if (input_pressed(K_A | K_ENTER)) {
        if (st.page == 3 && n) {
            st.status_col = jm_job_entry(&s, st.status_row, JM_SAVE->unit, JM_SAVE->n);
            st.page = 4; st.status_row = st.status_info = 0;
        } else if (st.page == 4) { st.page = 2; st.status_row = st.status_col = st.status_info = 0; }
    }
    return 1;
}

// A job's name, as management's job_name reads it.
static const char *mastery_job_name(const SaveUnit *s, u8 c)
{
    const u8 *j = JM_JOB(jm_record(s, c));
    u16 at = jm_b16(j);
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
            u8 k = jm_job_entry(s, i, JM_SAVE->unit, JM_SAVE->n);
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
            r.name = cj_ability_name(common, a); r.cost = JM_NO_COST;   // read-only: no price
            r.learned = jm_learned(s, c, k);
            r.ink = r.learned ? C_BLACK : C_LGRAY;   // every unlearned entry greyed, the user's light grey
#ifdef MASTERY_ABILITY_HOOK
            MASTERY_ABILITY_HOOK(i, k, a, &r);
#endif
            jm_ability_row(&r, y);
        }
    }
    jm_more(MASTERY_TOP, MASTERY_ROWS, top, n);
    if (st.page == 3) jm_job_head();
    else { jm_kind_tabs(kind); jm_float_plate("JP", jm_jp(s, c), 1); }
}
// [MODE] on a row: the job's own text (ffid, by FFT job id), or the ability's panel.
static void mastery_detail(const SaveUnit *s)
{
    u8 c = (u8)(st.status_col & 31);
    if (st.page == 3) {
        c = jm_job_entry(s, st.status_row, JM_SAVE->unit, JM_SAVE->n);
        if (c < JM_CAREERS)
            jm_text_panel(mastery_job_name(s, c), "Job", id_text((u16)(1024 + (c == 0 && s->type == 2 ? 0x01 : 0x4A + c))));
    } else {
        const u8 *j = JM_JOB(jm_record(s, c));
        u8 k = jm_entry(j, (u8)(st.status_col >> 5), st.status_row);
        if (k < JM_NONE) {
            u16 a = jm_ability(j, k);
            jm_ability_panel(cj_ability_name(common, a), a, ability_help(a), JM_NO_COST);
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
    u8 k;
    if (!mastery_unit(&s)) return;
    // The page's key: the glove's row is not in it (the detail, which reads the row, is).
    if (W->status_i != st.sel + 1 || W->status_page != st.page || W->status_col != st.status_col
        || W->status_info != st.status_info) {
        W->status_i = (u8)(st.sel + 1); W->status_page = st.page; W->status_n = 0;
        W->status_col = st.status_col; W->status_info = st.status_info;
    }
    rt_light = W->status[0]; rt_dark = W->status[1];
    k = W->status_n;
    if (k < 9) {
        W->status_n = (u8)(k + 1);           // 3 while the plate is drawn: status_header's cue
        if (!k) {
            const char *tab[2];
            tab[0] = "Jobs"; tab[1] = mastery_job_name(&s, (u8)(st.status_col & 31));
            memset(W->status, 0, sizeof W->status);
            unit_sheet_tabs(US_PLATE_H, tab, (u8)(st.page - 2), (u8)(st.page - 3), 0);
            ui_text(108, US_PLATE_H + 1, "ESC back", C_LGRAY, 158);
        } else if (k == 1) mastery_list(&s);
        else if (k == 2) status_header(st.sel, 0, 0);
        else mastery_detail(&s);
        if (k == 3 || (k == 2 && !(st.status_info & 1))) W->status_n = 9;
    }
    rt_light = sl; rt_dark = sd;
    copy_box(W->status[0], W->status[1], 0, 0, 10, RT_H);
    if (W->status_n == 9 && !(st.status_info & 1) && mastery_count(&s))
        draw_hand(0, (s16)(MASTERY_TOP - 1 + (st.status_row - (st.status_info >> 1)) * JM_LIST_H));
}
