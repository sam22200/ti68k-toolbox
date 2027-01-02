#ifndef FFT_GEAR_PAGE_INC
#define FFT_GEAR_PAGE_INC
// What a unit carries, and one piece described: the Status sheet's Eqp. page (SCREENS) and the
// battle's Equip Change (equipment_ui.inc) show the same pictures; the campaign's descriptions are
// detail_panel.inc's. Needs item_help.inc; the
// slots' page needs unit_sheet.inc's US_PAGES.
#ifdef US_PAGES
#include "item_icon.inc"
static void status_gear(const u8 *eq)
{
    UnitEquip e;
    u8 k;
    for (k = 0; k < US_SLOTS; k++) {
        u8 id = eq[status_slot_order[k]];
        e.icon[k] = status_icon(id);
        e.name[k] = id == 0xFF ? RT_NULL : items[id].name;
    }
    unit_sheet_equip(&e);
}
#endif
#ifndef FFT_CHAPTER
// Line k of a piece: 3 its slot and its name, 4 and 5 its bonuses, 6 to 8 FFT's own
// description, then its effects.
static void item_line(u8 k, const char *slot, u8 id)
{
    char s[64];
    u8 n = 0;
    const Item *it;
    if (k == 3) {
        ui_text(6, 42, slot, C_DGRAY, 68);
        ui_text(70, 42, id == 0xFF ? "No item" : items[id].name, C_BLACK, 159);
        return;
    }
    if (id == 0xFF) return;
    it = &items[id];
    if (k == 4) { n = put_s(s, n, "HP +"); n = put_n(s, n, it->hp); n = put_s(s, n, "   MP +"); n = put_n(s, n, it->mp);
                  n = put_s(s, n, "   PA +"); n = put_n(s, n, it->pa); n = put_s(s, n, "   MA +"); n = put_n(s, n, it->ma); }
    else if (k == 5 && it->wp) {               // a weapon's power, evade and range, as the source
        const char *e = item_effect(id);
        n = put_s(s, n, "Power "); n = put_n(s, n, it->wp);
        n = put_s(s, n, "   Evade "); n = put_n(s, n, it->sev); s[n++] = '%';
        if (*e == 'R') { n = put_s(s, n, "   Range "); for (e += 6; *e > ' '; ) s[n++] = *e++; }
    } else if (k == 5) { n = put_s(s, n, "Speed +"); n = put_n(s, n, it->sp); n = put_s(s, n, "   Move +"); n = put_n(s, n, it->move);
                         n = put_s(s, n, "   Jump +"); n = put_n(s, n, it->jump); }
    else {
        const char *t = item_help(id);
        u8 row = (u8)(k - 6), h = 0;
        while (h <= row && item_detail_line(t, 150, h, s)) h++;
        if (row >= h) {
            t = item_effect(id); row = (u8)(row - h);
            if (*t == 'R') row++;              // (Range) said on the power's line
        }
        item_detail_line(t, 150, row, s); n = (u8)strlen(s);
    }
    s[n] = 0;
    ui_text(6, k < 6 ? (s16)(42 + 8 * (k - 3)) : (s16)(68 + 7 * (k - 6)), s, C_BLACK, 159);
}
#endif
#endif
