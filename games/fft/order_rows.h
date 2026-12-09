// The Turn window's rows (st.turns, fft.c M_ORDER): a unit's turn, or a deferred action,
// ORDER_ACT | its caster, as FFT's AT list mixes them (battle_action_calculate_at_list;
// battle_action_sort_at_list keeps the entry's unit + 0x40 and its ability). Shared by the list
// (ORDER, turn_order.inc), its labels (RESULTS, window_label.inc) and [MODE]'s help (TURN,
// menu_help.inc): each image carries its own few bytes, none of them the resident.
#ifndef FFT_ORDER_ROWS_H
#define FFT_ORDER_ROWS_H
#ifdef FFT_CHAPTER
// The ability an action's row stands for: the one deferred, or the one previewed
// (turn_order.inc, order_planned): only an ability list's entry is previewed.
static AbId order_ability(u8 code)
{
    u8 a = (u8)(code & (u8)~ORDER_ACT);
    if (!(st.status_info & ORDER_PREVIEW) || a != st.act) return st.pending[a].ability;
    return known_cmd(a, st.skill);
}
#endif
#endif
