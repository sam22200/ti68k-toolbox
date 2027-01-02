#ifndef FFT_STATUS_HEADER_INC
#define FFT_STATUS_HEADER_INC
// The Status sheet's plate and tab bar (2026-12-14: out of the resident, 1,378 bytes). Compiled
// into each image that draws them -- SCREENS (draw_status) and MASTERY (the job pages) -- and
// into the one-piece build once. Needs unit_sheet.inc with US_PORTRAIT and US_WIDTH.
#include "identity_pool.h"
#include "monster_formation.h"
// The battle fills the campaign's own unit plate (../unit_sheet.inc), so a unit reads the
// same here as in the management sheet, in Formation and on the deployment screen. What the
// battle has and a saved roster has not -- live HP and MP against their maxima, and CT --
// the snapshot carries too; what it lacks it simply leaves blank.
static u8 status_item_evade(const Unit *u, u8 slot)
{ return u->eq[slot] == 255 ? 0 : items[u->eq[slot]].sev; }
static u8 status_magic_evade(const Unit *u)
{
#ifdef FFT_CHAPTER
    u8 k, m = 0;                      // the magic evade a chapter packs into the item's tag
    for (k = 0; k < EQ_N; k++) if (u->eq[k] != 255)
        m = (u8)(m + ((items[u->eq[k]].pad >> ITEM_MAGIC_SHIFT) & ITEM_MAGIC_MASK));
    return m;
#else
    (void)u; return 0;                // the tech demo's item table carries none
#endif
}
// The sheet's own tabs, in the order a battle wants them: what it carries first.
// The page body under the plate and the bar is the management sheet's own (unit_sheet.inc).
// The plate and the tab bar are built on separate frames (draw_status): together with
// the sheet's own first render they came to 476,894 cycles, over the 360k budget, and
// the plate is 196,704 of that.
static void status_fill(UnitSheet *d, u8 i)
{
    const Unit *u = &st.unit[i];
    u8 gfx = u->gfx;
#ifdef FFT_CHAPTER
    gfx = GFX_PORTRAIT(gfx); d->job = JOB_NAME(u->job);
    {   // (a monster's as on the battle's cards, fft.c unit_card_battle)
        const u8 *q;
        d->portrait = unit_monster(u) && (q = rt_file("ffma", RT_NULL)) ? monster_formation_portrait(q, u->job) :
            identity_portrait(pgfx, pgfx[UI_PORTRAITS + gfx]);
    }
#else
    d->job = GFX_CHEMIST(gfx) ? "Chemist" : "Squire";
    d->portrait = igfx + UI_PORTRAITS + (u16)gfx * 348;
#endif
    d->name = unit_name(i);
    d->shown = US_ALL;
    d->max_hp = u->max_hp; d->max_mp = u->max_mp;
    d->v[US_LV] = u->level;  d->v[US_XP] = u->exp;
    d->v[US_HP] = u->hp;     d->v[US_MP] = u->mp;
    d->v[US_PA] = u->pa;     d->v[US_MA] = u->ma;
    d->v[US_AT] = u->eq[EQ_WEAPON] == 255 ? 0 : items[u->eq[EQ_WEAPON]].wp;
    d->v[US_BRAVE] = u->brave; d->v[US_FAITH] = u->faith;
    d->v[US_MOVE] = u->move; d->v[US_JUMP] = u->jump; d->v[US_SPEED] = u->sp;
    d->v[US_JLV] = job_level(u); d->v[US_CT] = u->ct;
    d->v[US_CEV] = jobs[u->job].cev;
    d->v[US_SEV] = status_item_evade(u, EQ_SHIELD);
    d->v[US_AEV] = status_item_evade(u, EQ_ACC);
    d->v[US_WEV] = status_item_evade(u, EQ_WEAPON);
    d->v[US_MEV] = status_magic_evade(u);
}
static void status_plate(u8 i)
{
    UnitSheet sheet;
    status_fill(&sheet, i);
    unit_sheet_plate(&sheet, 0, 0);
}
static void status_bar(u8 i, u8 tab, u8 slots)
{
    const char *name[4];                  // built here: a module image has no relocations
    u8 n = 3;
    name[0] = "Eqp."; name[1] = "Abil."; name[2] = "Status";
#ifdef FFT_CHAPTER
    if (unit_shows_jobs(&st.unit[i])) { name[3] = "Jobs"; n = 4; }
    if (tab > 3) { unit_sheet_tabs(US_PLATE_H, name, n, 3, "F1 F5"); return; }   // a job's abilities: their kinds
#else
    (void)i;
#endif
    unit_sheet_tabs(US_PLATE_H, name, n, tab, 0);
    // The keys live at the bar's free right end, which frees the whole body for the page.
    ui_text(108, US_PLATE_H + 1, slots ? "2nd ESC" : "ESC back", C_LGRAY, 158);
}
// draw_status calls this twice, and W->status_n says which piece is due: the tab bar on
// the sheet's first chunk (status_n 1), the plate on its third (status_n 3).
static void status_header(u8 i, u8 tab, u8 slots)
{
    if (W->status_n > 2) { status_plate(i); return; }
    status_bar(i, tab, slots);
}
#endif
