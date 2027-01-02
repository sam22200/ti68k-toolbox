#ifndef FFT_LIST_MORE_INC
#define FFT_LIST_MORE_INC
// CHOICE_MENU.md rule 6: a solid three-pixel triangle where the list goes on, above its
// first row when `first` rows are hidden, below its last when more follow.
enum { LIST_PITCH = 10 };               // the lists' row, management's and the battle's
static void list_more(s16 top, u8 shown, u8 first, u8 n)
{
    u8 i;
    if (first) for (i = 0; i < 3; i++)
        draw_rect((s16)(155 - i), (s16)(top + 1 + i), (s16)(1 + 2 * i), 1, C_BLACK);   // apex up, on x 155
    if (first + shown < n) for (i = 0; i < 3; i++)
        draw_rect((s16)(153 + i), (s16)(top + (shown - 1) * LIST_PITCH + 2 + i), (s16)(5 - 2 * i), 1, C_BLACK);
}
#endif
