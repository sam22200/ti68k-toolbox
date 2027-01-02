// An arrow held: one step on the press, then after 8 frames one every 3 (3DS 1c419f1d; "partout",
// the user, 2027-01-01). Each program calls list_repeat() once, at the top of its game_update: the
// repeated step is given back as a fresh press (rt_prev), so every list, menu and cursor behind it
// follows, whatever it reads (input_pressed, rt_keys & ~rt_prev), with nothing to write in it.
// LIST_REP: the counter, 3 on the frame of a repeated step (the battle keeps it in its state).
#ifndef FFT_LIST_REPEAT_H
#define FFT_LIST_REPEAT_H
#ifndef LIST_REP
static u8 list_rep;
#define LIST_REP list_rep
#endif
static void list_repeat(u32 arrows)
{
    u32 held = rt_keys & arrows;
    if (!held || held & ~rt_prev || (u8)(LIST_REP - 1) > 7) LIST_REP = 8;
    else if (!--LIST_REP) { LIST_REP = 3; rt_prev &= ~held; }
}
#endif
