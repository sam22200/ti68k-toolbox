// The end of a chapter, two full screens before the world map (the original shows no message there: its burning
// fort, the Save question, then the next chapter's title). `wm.handoff` 1: the chapter's own title, closed by
// "End of"; 2: the next one's and how to install it, which [F1] reopens on the map. Titles are ffflow's.
#include "flow.h"
#include "flow_draw.inc"
#include "../scene_fade.inc"
enum { CE_TITLE = 6, CE_NEXT = 13, CE_NEXT_NAME, CE_NEXT_NAME2, CE_END };     // tools/shared_font_assets.py TEXTS
#define CE_FADE 8
static u16 ce_clock;                       // since the screen opened
static u8 ce_leave;                        // fading out, 1..CE_FADE; the map then comes in, as many more (scene_fade)

static u8 ce_base, ce_rest;                // renders of the still parts: two each, one per hidden buffer (grayscale double buffer)

static void chapter_end_open(u8 page) { wm.handoff = page; ce_clock = 0; ce_leave = ce_base = ce_rest = 0; }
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
// Ramza and Delita as the next chapter has them, at the PS1's own size (ffflow's Q_FACES), in a double frame.
static void ce_face(const u8 *face, s16 x)
{
    u32 clear[48];
#ifdef __m68k__
    RtSprite sp = { 32, 48, face, face + 192, clear };
#else
    u32 rows[2][48];                       // (portrait32.inc: a 32-pixel row is a native long)
    u8 k;
    RtSprite sp = { 32, 48, rows[0], rows[1], clear };
    for (k = 0; k < 96; k++) rows[k / 48][k % 48] = qlong(face + 4 * k);
#endif
    memset(clear, 0, sizeof clear);
    draw_rect((s16)(x - 4), 44, 40, 56, C_DGRAY); draw_rect((s16)(x - 3), 45, 38, 54, C_BLACK);
    draw_rect((s16)(x - 2), 46, 36, 52, C_WHITE); draw_rect((s16)(x - 1), 47, 34, 50, C_BLACK);
    draw_sprite(x, 48, &sp);
}
// A parchment unrolls between them, a quill writes on it, a seal closes it.
#define CP_TOP 49
#define CP_OPEN 36                         // its height, open
#define CP_START 49                        // in ticks: the titles are there
static void cp_roller(s16 y)
{
    draw_rect(43, (s16)(y - 1), 74, 6, C_DGRAY); draw_rect(43, y, 74, 1, C_WHITE);
    draw_rect(45, (s16)(y - 1), 70, 1, C_BLACK); draw_rect(45, (s16)(y + 4), 70, 1, C_BLACK);
    draw_rect(45, y, 70, 1, C_DGRAY); draw_rect(45, (s16)(y + 1), 70, 1, C_WHITE); draw_rect(45, (s16)(y + 2), 70, 1, C_LGRAY);
}
static void cp_quill(s16 x, s16 y)
{
    static const u8 wide[13] = { 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 3, 2, 1 };
    u8 k;
    for (k = 0; k < 13; k++) {
        s16 at = (s16)(x + k * 3 / 4);
        draw_rect((s16)(at - 1), (s16)(y - k), (s16)(wide[k] + 3), 1, C_BLACK);
        draw_rect(at, (s16)(y - k), (s16)(wide[k] + 1), 1, C_LGRAY); draw_rect(at, (s16)(y - k), 1, 1, C_DGRAY);
    }
}
static void cp_seal(s16 y, u8 pressed, u8 glint)
{
    static const u8 half[2][9] = { { 8, 8, 8, 7, 7, 6, 5, 4, 2 }, { 6, 6, 6, 5, 4, 3, 2 } };
    u8 r = pressed ? 6 : 8, k;
    for (k = 0; k <= r; k++) {
        s16 w = half[pressed][k], in = (s16)(k == r ? 0 : half[pressed][k + 1] < w - 1 ? half[pressed][k + 1] : w - 1);
        draw_rect((s16)(80 - w), (s16)(y - k), (s16)(2 * w + 1), 1, C_WHITE); draw_rect((s16)(80 - w), (s16)(y + k), (s16)(2 * w + 1), 1, C_WHITE);
        if (k < r) { draw_rect((s16)(80 - in), (s16)(y - k), (s16)(2 * in + 1), 1, C_DGRAY); draw_rect((s16)(80 - in), (s16)(y + k), (s16)(2 * in + 1), 1, C_DGRAY); }
    }
    draw_rect(80, (s16)(y - 2), 1, 5, C_WHITE); draw_rect(78, (s16)(y - 1), 5, 1, C_WHITE);
    if (pressed && glint < 7) draw_rect((s16)(77 + glint), (s16)(y - 3 + glint), 1, 1, C_LGRAY);
}
static void ce_parchment(const char *const *said)
{
    static const u8 torn[8] = { 0x1B, 0x26, 0x8D, 0x63, 0x1E, 0xB4, 0x39, 0xC6 };
    u16 t = ce_clock;
    s16 open = (s16)(t < CP_START ? 0 : (t - CP_START) * 3 / 2), ink = (s16)(t < CP_START + 28 ? 0 : (t - CP_START - 28) * 2), y;
    u8 k;
    if (open > CP_OPEN) open = CP_OPEN;
    draw_rect(48, CP_TOP + 4, 64, open, C_WHITE);
    draw_rect(49, CP_TOP + 4, 62, open < 2 ? open : 2, C_LGRAY);
    for (y = 0; y < open; y++) {                         // its torn edges
        u8 cut = (u8)(torn[y & 7] >> ((y >> 3) & 3));
        draw_rect(48, (s16)(CP_TOP + 4 + y), 1, 1, cut & 1 ? C_BLACK : C_LGRAY);
        draw_rect(111, (s16)(CP_TOP + 4 + y), 1, 1, cut & 2 ? C_BLACK : C_LGRAY);
    }
    cp_roller(CP_TOP); cp_roller((s16)(CP_TOP + 4 + open));
    for (k = 0; k < 3 && ink > 0; k++) {
        s16 w = map_menu_width(said[k]), x = (s16)((160 - w) / 2), row = (s16)(57 + 10 * k);
        text(x, row, said[k], k == 1 ? C_BLACK : C_DGRAY, 158);
        if (ink < w) { draw_rect((s16)(x + ink), row, (s16)(w - ink), 8, C_WHITE); cp_quill((s16)(x + ink), (s16)(row + 5)); }
        ink = (s16)(ink - w - 6);
    }
    if (ink > 8) cp_seal(CP_TOP + 5 + CP_OPEN, (u8)(ink > 14), (u8)(t >> 2 & 31));
}
static void chapter_end_render(const u8 *titles)
{
    char file[20];
    u16 t = ce_clock;
    u8 whole = (u8)(ce_base < 2 || ce_leave), written = (u8)(t > (wm.handoff == 1 ? 90 : 46));
    if (!qvalid(titles)) titles = RT_NULL;
    if (whole) { draw_rect(0, 0, 160, 100, C_BLACK); if (ce_base < 2) ce_base++; }
    if (wm.handoff == 1) {
        if (!whole && ce_rest >= 2) return;
        if (!whole) draw_rect(0, 30, 160, 41, C_BLACK);
        ce_rule(30, t);
        if (titles && t > 16) qtitle_reveal(titles, CE_END, 36, (u16)(4 * (t - 16)));
        if (titles && t > 40) qtitle_reveal(titles, CE_TITLE, 50, (u16)(4 * (t - 40)));
        ce_rule(70, t);
    } else {
        static const char *const last[3] = { "No other chapter", "follows yet.", "Keep your saves." };
        const char *said[3];
        memcpy(file, "chapter-00.89g", 15);
        file[8] = (char)('0' + wm.chapter / 10); file[9] = (char)('0' + wm.chapter % 10);
        said[0] = "To go on, send"; said[1] = file; said[2] = last[2];
        if (titles && wm.chapter != FP_MAP_LAST && (whole || ce_rest < 2)) {
            if (!whole) draw_rect(0, 0, 160, 44, C_BLACK);
            qtitle_reveal(titles, CE_NEXT, 1, (u16)(4 * t));
            qtitle_reveal(titles, CE_NEXT_NAME, 14, (u16)(4 * t)); qtitle_reveal(titles, CE_NEXT_NAME2, 28, (u16)(4 * t));
        }
        if (titles && whole) { ce_face(qpart(titles, Q_FACES), 6); ce_face(qpart(titles, Q_FACES) + 384, 122); }
        if (!whole && t <= CP_START) { if (written && ce_rest < 2) ce_rest++; return; }
        if (!whole) draw_rect(43, 47, 74, 53, C_BLACK);
        ce_parchment(wm.chapter == FP_MAP_LAST ? last : said);
    }
    if (written && ce_rest < 2) ce_rest++;
    if (ce_leave) scene_fade(ce_leave);
}
