// Cold scalar prediction preparation; area UI supplies its cached batch line.
#include "forecast_box.inc"
#ifdef FFT_CHAPTER
#include "reaction_live.h"
// The recipient's equipped reaction, a black tag with its name in white under the forecast
// (Counter, Hamedo...: the player knows before striking; user's choice B, 2026-12-22). No
// Work byte of its own: it rides the forecast rows' unused bytes FC_TAG..FC_TAG+9, plane 0
// its pixels (black and white: both screen planes alike), plane 2 its mask, and plane 1's
// byte 0 the even screen byte its ten start at, plus one (0: no tag; forecast_panel_text
// clears it, so the area UI's box has none). draw_forecast lifts the box above it.
static void reaction_tag(u16 id)
{
    void *sl = rt_light, *sd = rt_dark;
    const char *s = ABIL_NAME(id);
    u8 w, x, e, i;
    if (!s || !*s) return;
    w = (u8)(ui_width(s) + 5); if (w > 64) w = 64;   // the longest, Meatbone Slash, is 58
    x = (u8)((RT_W - w) >> 1); e = (u8)((x >> 3) & ~1);
    for (i = 0; i < 2; i++) {                  // plane 2 the mask, then plane 0 the picture
        rt_light = rt_dark = (u8 *)W->forecast[i ? 0 : 2] + FC_TAG - e;
        draw_rect(x, 0, w, FC_ROWS, C_BLACK);
        draw_rect(x, 0, 1, 1, C_WHITE); draw_rect(x + w - 1, 0, 1, 1, C_WHITE);
        draw_rect(x, FC_ROWS - 1, 1, 1, C_WHITE); draw_rect(x + w - 1, FC_ROWS - 1, 1, 1, C_WHITE);
    }
    ui_text(x + 2, 2, s, C_WHITE, x + w - 2);
    rt_light = sl; rt_dark = sd;
    ((u8 *)W->forecast[1])[0] = (u8)(e + 1);
}
static void forecast_reaction(u8 a, u8 t)
{
    if (t < NUNIT && t != a && st.reaction[t] && reaction_live(t)) reaction_tag(st.reaction[t]);
}
// The reaction that fires, named at the same place without the box, for either side (FFT
// announces it before it plays: battle_state_announce_next_charged_action; user's choice A,
// 2026-12-31). draw_hud asks for it once per launch. Hamedo has no queued request.
static void reaction_name(void)
{
    const CoreAction *c = &st.action;
    memset(W->forecast, 0, sizeof W->forecast);
    reaction_tag(c->cursor & 128 ? REACTION_HAMEDO : reaction_id(c->reaction[c->actor]));
    W->fc_key = FC_REACT;
}
#endif
static void make_forecast(u8 a,u8 t,AbId ab)
{
    char s[28];forecast_text(a,t,ab,s);forecast_panel_text(s);
#ifdef FFT_CHAPTER
    if (ab != FORECAST_FAR) forecast_reaction(a, W->preview_target);
#endif
}
