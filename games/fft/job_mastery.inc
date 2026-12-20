#ifndef FFT_JOB_MASTERY_INC
#define FFT_JOB_MASTERY_INC
// The job mastery pages, drawn from a presentation snapshot (CHOICE_MENU.md rule 9): the job
// table (a job's name, Lv, JP, Next or Master) and one job's ability list (its four kinds as
// tabs, an ability's name and JP cost or Learned). Management's Learn tab (campaign/manage.c)
// and the battle's read-only job mastery (MOD_MASTERY, the source's JOBSTTS overlay) both
// fill the snapshots from their own banks and call these, so the two read alike; neither
// keeps a second copy of the drawing. The rules behind the numbers are job_mastery.h's.
// Requires unit_sheet.inc (US_TEXT, US_WIDTH, us_number) and item_detail.inc
// (item_detail_wrap, or item_detail_line without ID_ICON), both included before.
enum { JM_BODY_Y = 39, JM_LIST_H = 10 };   // the sheet's body under its tab bar; a row's pitch
// The k-th of a run of strings, each after the other's NUL: an image (the battle's MOD_MASTERY)
// carries no relocations, so no table of pointers.
static const char *jm_nth(const char *s, u8 k)
{
    while (k--) while (*s++) {}
    return s;
}
typedef struct { const char *name; u16 jp, next; u8 lv, master; } JmJob;
typedef struct { const char *name; u16 cost; u8 learned, ink; } JmAbility;
#define JM_NO_COST 0xFFFF               // a read-only list: no JP cost drawn (the battle's)

// CHOICE_MENU.md rule 6: a solid three-pixel triangle where the list goes on, above its
// first row when `first` rows are hidden, below its last when more follow.
static void jm_more(s16 top, u8 shown, u8 first, u8 n)
{
    u8 i;
    if (first) for (i = 0; i < 3; i++)
        draw_rect((s16)(155 - i), (s16)(top + 1 + i), (s16)(1 + 2 * i), 1, C_BLACK);   // apex up, on x 155
    if (first + shown < n) for (i = 0; i < 3; i++)
        draw_rect((s16)(153 + i), (s16)(top + (shown - 1) * JM_LIST_H + 2 + i), (s16)(5 - 2 * i), 1, C_BLACK);
}
// One row of the job table, its list line at y.
static void jm_job_row(const JmJob *r, s16 y)
{
    y = (s16)(y + 2);
    US_TEXT(26, y, r->name, C_BLACK, 159);
    us_number(100, y, r->lv, 0, C_BLACK);
    us_number(124, y, r->jp, 0, C_BLACK);
    if (r->master) US_TEXT(126, y, "Master", C_DGRAY, 151);
    else us_number(150, y, r->next, 0, C_BLACK);
}
// The columns' headings sit on the floating plate's row, so they cost the list no line
// (KCK_10, KCK_13): Lv, the JP the job can spend, and what its next level still needs.
static void jm_job_head(void)
{
    static const u8 at[3] = { 100, 124, 150 };
    u8 i;
    draw_rect(84, (s16)(JM_BODY_Y + 1), 74, 10, C_BLACK);
    for (i = 0; i < 3; i++) {
        const char *head = jm_nth("Lv\0JP\0Next", i);
        US_TEXT((s16)(at[i] - US_WIDTH(head)), (s16)(JM_BODY_Y + 3), head, C_WHITE, 157);
    }
}
// One row of a job's ability list: what this job's JP cannot pay is grey (KCK_11); a
// read-only list (cost JM_NO_COST) shows no price.
static void jm_ability_row(const JmAbility *r, s16 y)
{
    y = (s16)(y + 2);
    US_TEXT(26, y, r->name, r->ink, 159);
    if (r->learned) US_TEXT(118, y, "Learned", C_DGRAY, 151);
    else if (r->cost != JM_NO_COST) us_number(150, y, r->cost, 0, r->ink);
}
// The list's tabs, on the plate's own row like the job table's headings: FFT's four ability
// kinds, the active one lit. The source draws them as icons (FRAME.BIN rows 32..62); at this
// size the user chose their names (2026-12-06).
static void jm_kind_tabs(u8 active)
{
    s16 x = 22, y = (s16)(JM_BODY_Y + 1);
    u8 i;
    for (i = 0; i < 4; i++) {
        const char *name = jm_nth("Act.\0React.\0Supp.\0Move", i);
        s16 w = (s16)(US_WIDTH(name) + 4);
        if (i == active) draw_rect(x, y, w, 10, C_BLACK);
        US_TEXT((s16)(x + 2), (s16)(y + 2), name, i == active ? C_WHITE : C_DGRAY, 157);
        x = (s16)(x + w);
    }
}
// The source's own indicator on a floating plate over the list: the job's JP over its
// abilities, Eqp./All over management's bag.
static void jm_float_plate(const char *label, u16 value, u8 number)
{
    draw_rect(116, (s16)(JM_BODY_Y + 1), 42, 10, C_BLACK);     // the kinds' tabs fill the row up to it
    US_TEXT(120, (s16)(JM_BODY_Y + 3), label, C_WHITE, 150);
    if (number) us_number(154, (s16)(JM_BODY_Y + 3), value, 0, C_WHITE);
}
// [MODE] on a job or an ability (CHOICE_MENU.md rule 10): FFT's own text in a panel.
static void jm_text_panel(const char *title, const char *what, const char *help)
{
#ifndef ID_ICON
    char line[64];
    u8 r;
#endif
    draw_rect(5, 13, 150, 74, C_BLACK);
    draw_rect(6, 14, 148, 72, C_WHITE);
    US_TEXT(10, 17, title, C_BLACK, 152);
    US_TEXT(10, 26, what, C_DGRAY, 100);
#ifdef ID_ICON
    item_detail_wrap(help, 10, 38, 140, 5);
#else   // the same five lines, where item_detail.inc has no item icons (ID_ICON): the battle
    for (r = 0; r < 5 && item_detail_line(help, 140, r, line); r++)
        US_TEXT(10, (s16)(38 + 7 * r), line, C_BLACK, 158);
#endif
    US_TEXT(10, 78, "MODE or SHIFT closes", C_DGRAY, 152);
}
static void jm_ability_panel(const char *name, u16 a, const char *help, u16 cost)
{
    jm_text_panel(name, jm_nth("Action\0Reaction\0Support\0Movement", jm_kind(a)), help);
    if (cost == JM_NO_COST) return;
    US_TEXT(104, 26, "JP", C_DGRAY, 152);
    us_number(146, 26, cost, 0, C_BLACK);
}
#endif
