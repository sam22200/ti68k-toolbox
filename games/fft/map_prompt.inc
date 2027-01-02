// What the map beats draw over their whole frame: the sky they come down from, the skip's question, a sequence's
// choice. MOD_EQUIPMENT's op 9 with modules: a cold image, and MOD_STAGE (mapcold.inc) is full.
#include "mapcold.inc"
#if !MOD_CORE
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define hand_gfx CONTOUR_REF_hand_gfx
#endif
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#include "choice_menu.inc"
#endif
#include "scene_skip.h"
#include "sky_slide.inc"

// n words (n > 0) at pixel x of a row: from the screen's left side; past its right one, the plane's 80 hidden pixels.
static void sky_words(u8 *row, s16 x, const u8 *w, u8 n)
{
    s16 c = (s16)(x >> 4);
    u8 k = (u8)(16 - (x & 15));
    for (; c < -1; c++, w += 2) if (!--n) return;
    if (c < 0) {                                // half out: its right part alone
        if (k < 16) WR16(row, 0, (u16)(RD16(row, 0) | RD16(w, 0) << k));
        if (!--n) return;
        c = 0; w += 2;
    }
    row += 2 * c;
#ifdef __m68k__
    {
        register u8 *d asm("%a1") = row;
        register const u8 *p asm("%a0") = w;
        register u16 i asm("%d1") = (u16)(n - 1);
        register u16 by asm("%d2") = k;
        asm volatile("1: moveq #0,%%d0\n move.w (%0)+,%%d0\n lsl.l %3,%%d0\n or.l %%d0,(%1)\n addq.l #2,%1\n dbf %2,1b"
                     : "+a"(p), "+a"(d), "+d"(i) : "d"(by) : "d0", "cc", "memory");
    }
#else
    for (; n; n--, row += 2, w += 2) {
        u32 v = (u32)RD16(w, 0) << k;
        WR16(row, 0, (u16)(RD16(row, 0) | v >> 16)); WR16(row, 1, (u16)(RD16(row, 1) | v));
    }
#endif
}
static void sky_art(void)
{
    const u8 *p = sky_sprite();
    s16 y;
    u8 rows;
    if (!p) return;
    rows = p[0]; y = (s16)(W->f2f[1] - st.camy - rows);        // its first row on the screen
    for (p += 2; rows; rows--, y++) {
        u8 n = p[1];
        if (n && y >= 0 && y < RT_H) {
            u16 at = (u16)((u16)y * RT_PBYTES);
            s16 x = (s16)(16 * p[0] - st.camx);
            sky_words((u8 *)rt_light + at, x, p + 2, n); sky_words((u8 *)rt_dark + at, x, p + 2 + 2 * n, n);
        }
        p += 2 + 4 * n;
    }
}
// The two answers are the speaker's own words, as the source's: a row each in their box, beside their portrait,
// the glove before the one it is on (beats.inc opening_dialog_draw's place; the rows are indented for it).
#define DLG_FACE_W 20                   // (dialogue_box.inc's, which the image has not: another value would not compile)
static void map_choice_draw(void)
{
    static const ChoiceLayout row = { 0, 0, 0, 0, 0, CHOICE_BARE, 0, 0, 0, 0, 0, 7, 0, 0, 0 };
    ChoiceLayout p;
    u8 i;
    for (i = 0; i < sizeof p; i++) ((u8 *)&p)[i] = ((const u8 *)&row)[i];     // (an image has no memcpy)
    p.x = (s16)((W->dialog_face == 0xFF ? (RT_W - W->dialog_w) >> 1 : DLG_FACE_W + 2 + ((RT_W - DLG_FACE_W - 2 - W->dialog_w) >> 1)) + CHOICE_HAND_X(4 + 9 * 2));     // (nine spaces: story_encounter.py ANSWER_INDENT)
    p.y = (s16)((st.open_top ? 0 : RT_H - W->dialog_h) + CHOICE_HAND_Y(4));
    choice_cursor_animated(&p, (u8)(st.open_seen - 1), W->frz_n);
}

static void map_prompt_draw(void)               // over the whole frame, the fade included
{
    if (st.quit == SKY_FALL) {
        if (W->f2f_on & 1) return;
        if (W->f2f[1]) { sky_slide(rt_light, W->f2f[1]); sky_slide(rt_dark, W->f2f[1]); }
        sky_art();
    } else if (st.quit == COME_IN) ;
    else if (st.quit) scene_skip_draw(st.quit, W->frz_n);
    else map_choice_draw();
}
