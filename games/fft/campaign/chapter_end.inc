// The end of a chapter, two full screens before the world map (the original shows no message there: its burning
// fort, the Save question, then the next chapter's title). `wm.handoff` 1: the chapter's own title, closed by
// "End of"; 2: the next one's and how to install it, which [F1] reopens on the map. Titles are ffflow's.
#include "flow.h"
#include "flow_draw.inc"
#include "../scene_fade.inc"
enum { CE_TITLE = 6, CE_NEXT = 13, CE_NEXT_NAME, CE_NEXT_NAME2, CE_END };     // tools/shared_font_assets.py TEXTS
#define CE_LOOP 128                        // the sending, in ticks: a power of two
#define CE_FADE 8
static u16 ce_clock;                       // since the screen opened
static u8 ce_leave;                        // fading out, 1..CE_FADE; the map then comes in, as many more (scene_fade)

static void chapter_end_open(u8 page) { wm.handoff = page; ce_clock = 0; ce_leave = 0; }
static void chapter_end_update(u32 key)
{
    ce_clock++;
    if (ce_leave) {
        if (++ce_leave <= CE_FADE) return;
        if (wm.handoff == 1) chapter_end_open(2); else wm.handoff = 0;       // (ce_leave goes on over the map)
    } else if (key & (K_ENTER | K_A | K_B | K_ESC)) ce_leave = 1;
}
// A rule that opens from the middle, as the original's titles have one.
static void ce_rule(s16 y, u16 t)
{
    s16 w = (s16)(t >= 32 ? 64 : t * 2);
    draw_rect((s16)(80 - w), y, (s16)(2 * w), 1, C_WHITE);
}
// The file goes from the computer to the calculator, which shows the chapter once it has it.
static void ce_sending(s16 y)
{
    u8 t = (u8)(ce_clock & (CE_LOOP - 1)), k, got = (u8)(t >> 2);
    draw_rect(26, y, 32, 21, C_WHITE); draw_rect(28, (s16)(y + 2), 28, 17, C_BLACK);         // the computer
    draw_rect(39, (s16)(y + 21), 6, 3, C_LGRAY); draw_rect(32, (s16)(y + 24), 20, 2, C_WHITE);
    for (k = 0; k < 3; k++) draw_rect(32, (s16)(y + 5 + 4 * k), (s16)(20 - 5 * k), 2, k ? C_DGRAY : C_LGRAY);
    draw_rect(58, (s16)(y + 15), 54, 1, C_DGRAY);                                            // its cable
    draw_rect(112, (s16)(y - 2), 20, 31, C_WHITE); draw_rect(114, y, 16, 12, C_BLACK);       // the calculator
    for (k = 0; k < 12; k++) draw_rect((s16)(114 + 6 * (k % 3)), (s16)(y + 15 + 3 * (k / 3)), 4, 2, k < 3 ? C_BLACK : C_DGRAY);
    if (got < 24) {
        draw_rect(116, (s16)(y + 5), (s16)(got / 2), 2, C_WHITE);
        for (k = 0; k < 3; k++) {
            s16 x = (s16)(60 + ((t + 16 * k) & 63) * 3 / 4);
            draw_rect(x, (s16)(y + 12), 5, 7, C_WHITE); draw_rect((s16)(x + 1), (s16)(y + 14), 3, 1, C_DGRAY); draw_rect((s16)(x + 1), (s16)(y + 16), 3, 1, C_DGRAY);
        }
    } else {                                                                                  // installed: a tick
        static const u8 mark[7] = { 2, 3, 4, 3, 2, 1, 0 };
        for (k = 0; k < 7; k++) draw_rect((s16)(118 + k), (s16)(y + 3 + mark[k]), 2, 2, C_WHITE);
    }
}
static void chapter_end_render(const u8 *titles)
{
    char file[20];
    u16 t = ce_clock;
    draw_rect(0, 0, 160, 100, C_BLACK);
    if (!qvalid(titles)) titles = RT_NULL;
    if (wm.handoff == 1) {
        ce_rule(30, t);
        if (titles && t > 16) qtitle_reveal(titles, CE_END, 36, (u16)(4 * (t - 16)));
        if (titles && t > 40) qtitle_reveal(titles, CE_TITLE, 50, (u16)(4 * (t - 40)));
        ce_rule(70, t);
    } else {
        memcpy(file, "chapter-00.89g", 15);
        file[8] = (char)('0' + wm.chapter / 10); file[9] = (char)('0' + wm.chapter % 10);
        if (titles && wm.chapter != FP_MAP_LAST) {
            qtitle_reveal(titles, CE_NEXT, 1, (u16)(4 * t));
            qtitle_reveal(titles, CE_NEXT_NAME, 14, (u16)(4 * t)); qtitle_reveal(titles, CE_NEXT_NAME2, 28, (u16)(4 * t));
        }
        if (wm.chapter == FP_MAP_LAST) text(20, 46, "No other chapter follows yet.", C_WHITE, 158);
        else {
            ce_sending(47);
            u8 w = (u8)(map_menu_width("To go on, send") + 5);
            s16 x = (s16)((160 - w - map_menu_width(file)) / 2);
            text(x, 80, "To go on, send", C_LGRAY, 158); text((s16)(x + w), 80, file, C_WHITE, 158);
        }
        text((s16)((160 - map_menu_width("Keep the game and your saves.")) / 2), 89, "Keep the game and your saves.", C_LGRAY, 158);
    }
    if (ce_leave) scene_fade(ce_leave);
}
