// The battle's descriptions, Formation's own panels (the user, 2027-01-01: one screen everywhere):
// the piece, the ability or the command under the glove of the Status sheet (pages 0 and 1) and of
// Equip Change, drawn once over the page in W->status, then only shown. MOD_EQUIP_UI's with modules.
// st.status_info: 1 open, 2 a piece's second page; W->status_info: the one drawn. Whoever draws the
// page composes it again when st.status_info is back to 0.
static u8 equipment_pointed(void);
static void detail_draw(void)
{
    const Unit *u = &st.unit[st.sel];
    u8 row = st.status_row, equip = st.mode == M_EQUIP, id;
    u16 a;
    if (equip || !st.page) {
        const u8 *r;
        id = equip ? equipment_pointed() : u->eq[status_slot_order[row]];
        r = item_record(id);
        if (r) item_detail_draw(r, id, items[id].name, st.status_info);
        else st.status_info = 0;                // (an empty slot says nothing)
        return;
    }
    a = row ? status_set_id(st.sel, row) : 0;
    if (a) jm_ability_panel(ABIL_NAME(a), a, ability_help(a), jm_cost(a));
    else if (!row && u->set2) jm_text_panel(SKILL_NAME(u->set2), "Command", set_help(u->set2));
    else st.status_info = 0;
}
static u8 detail_shown(void)
{
    if (!st.status_info) return 0;
    if (W->status_info != st.status_info) {
        void *sl = rt_light, *sd = rt_dark;
        rt_light = W->status[0]; rt_dark = W->status[1];
        detail_draw();
        rt_light = sl; rt_dark = sd;
        W->status_info = st.status_info;
    }
    copy_box(W->status[0], W->status[1], 0, 0, 10, RT_H);
    return 1;
}
