// The picture an effect plays over does not change, so stop rebuilding it.
//
// During a wash the camera stands still, the scenery is dimmed the same way every
// frame, and every unit but the focused one stands in the same place in the same
// pose. The frame rebuilds all of that from nothing anyway: ten units at UNIT_K is
// 200 of the 332 kilocycles booked, and that is why `battle-fx` peaks at 338,710
// and leaves an effect 21,290.
//
// So the finished picture -- dimmed scenery plus the units that do not move -- is
// kept ONCE in `W->bg`, the screen copy the engine already blits back every frame,
// and the frames after it skip the unit pass and the dimming entirely. What is
// drawn per frame is then the kept picture, the focused unit, the effect, and the
// HUD, which is what the frame is actually about.
//
// `W->bg` normally holds the UNDIMMED scene with no units, which is what makes the
// picture need no repair when an effect ends (fx_focus.inc). Here it holds the
// finished one instead, so leaving the wash invalidates it and the next frame pays
// one `copy_view()`.
//
// Behind FFT_FX_KEEP while it is being measured. Its three bytes of state are
// statics and not `Work` members, because `sizeof(Work)` feeds MOD_SIG and a core
// built with the flag would refuse modules built without it -- measured, the native
// run came back with identity 0xff0000 and no battle.

// What the kept picture is a picture OF: WHERE the other units stand, and who is
// in focus. Any change there and it is baked again.
//
// It deliberately does NOT include their pose. Measured: with the pose in the
// signature the capacity scenario baked 37 times and served 2 frames, because
// thirteen actors breathe on thirteen different phases and one of them changes
// almost every frame. So the concession is explicit -- **during a wash the units
// that are not the focus hold their pose** -- and it is what makes the whole idea
// work at all. A wash lasts a second or two, the picture behind the effect is
// dimmed anyway, and the unit the action concerns keeps animating.
// NEITHER of the two units the action concerns is baked, so both keep animating
// through the effect and the focus switch at ACT_HIT does not force a second
// composition. Baking the non-focused one cost both: the caster froze mid-swing,
// and the switch invalidated the picture in the MIDDLE of the action (measured
// at act_t 19, where every effect's own peak frame sits -- 39 to 68 % through
// its window).
#define FX_KEEP_LIVE(i) ((i) == st.atk || (i) == st.tgt)

static u16 fx_keep_sig(const u8 *vis, u8 focus)
{
    u16 s = 0x9e37u;
    u8 i;
    (void)focus;
    for (i = 0; i < NUNIT; i++) {
        if (!vis[i] || FX_KEEP_LIVE(i)) continue;
        s = (u16)(s * 31u + W->feet_k[i]);
        s = (u16)(s * 31u + W->cover[i].depth);
    }
    return (u16)(s | 1u);                  // 0 is "nothing kept"
}

#ifndef __m68k__
unsigned long fx_keep_served, fx_keep_baked;   // the PC's instrument, not the engine's
long fx_keep_left_min = 32000, fx_keep_left_max = -32000, fx_keep_tries;
unsigned char fx_keep_when[64]; unsigned char fx_keep_when_n;   /* act_t de chaque composition */
#endif

#define FX_KEEP_SLICES 4            // frames the copy is spread over

static u8 fx_keep_focus(void)
{
    u8 sel = W->fx_sel;
    return (!sel || sel == FX_ALL) ? FX_NO_UNIT : (u8)(sel - 1);
}

// Decided before the budget is booked and before the scene is put back, because
// both depend on it. Returns 1 when `W->bg` already holds this frame's picture.
// An action that takes a cut-away never keeps its picture. Alternating between
// the two is where a PC/68000 divergence lived: the cut-away frames clear the
// kept copy and the frames between bake it again, and the two builds did not
// agree on what `W->bg` held across that churn. A cut-away frame costs almost
// nothing anyway -- the map is a memset and two units -- so there is nothing to
// keep. A baked effect makes `fx_tall()` false and the keep works normally,
// which is the configuration that matters.
static u8 fx_keep_banned;

// The keep starts with the ACTION, not with the wash.
//
// `W->fx_sel` only goes up at ACT_BLOW, so the four composing frames used to land
// on the first frames of the effect -- where they also pay the dimming and the
// first bank frames -- and that is where the whole scenario peaked: 366,448 of a
// 360,000 budget on the last slice, against 264,000 on a served wash frame.
// Starting at ACT_WIND instead composes over the wind-up, which costs an ordinary
// battle frame and nothing else, and the wash's very first frame is then served.
//
// It is sound because the signature only covers the units the action does NOT
// concern, and those do not move between the wind-up and the blow.
static u8 fx_keep_wants(void)
{
    // ...AND ONLY OVER A FINISHED SCENE COPY. The engine builds `W->bg` a quarter
    // of the rows at a time; taking it over before it is whole bakes whatever was
    // on screen -- in a carrier where the action starts on frame 0, a blank grey
    // field -- and then serves that for the whole wash, because the signature
    // never changes afterwards. In a real battle the copy has been complete for
    // seconds, so this costs nothing and is simply the honest precondition.
    return (u8)(st.mode == M_ACT && st.act_t >= ACT_WIND && fx_washes()
                && (fx_keep_on || bg_usable()));
}

static u8 fx_keep_serve(const u8 *vis)
{
    u16 sig;
    // ASKED OF THE ACTION, NOT OF THE FRAME. `fx_tall()` is false while the wash
    // winds up and true once the effect is tall, so an action whose cut-away
    // starts late composed the kept picture and then threw it away -- the churn
    // this file's header names as a PC/68000 divergence, and it was still live:
    // a Meteor cut-away came back FBF8 against EEF0. `fx_cutaway_action()` is
    // the same answer on every frame of the action, so the keep is never taken
    // over at all and there is nothing for the two machines to disagree about.
    if (!fx_keep_wants()) fx_keep_banned = 0;
    else if (fx_cutaway_action()) fx_keep_banned = 1;
    if (!fx_keep_wants() || fx_keep_banned) {
        fx_keep_slice = 0;
        if (fx_keep_on) {                  // the wash is over: the kept picture holds
            fx_keep_on = 0;                // units, and the scene copy must be remade
            W->bg_ok = W->bg_part = 0;
        }
        return 0;
    }
    sig = fx_keep_sig(vis, fx_keep_focus());
    if (fx_keep_on && fx_keep_what == sig && bg_usable()) {
#ifndef __m68k__
        fx_keep_served++;
#endif
        return 1;
    }
    if (fx_keep_what != sig) { fx_keep_slice = 0; fx_keep_what = sig; }
    if (fx_keep_on) { fx_keep_on = 0; W->bg_ok = W->bg_part = 0; }
    return 0;
}

// Called after the unit pass and BEFORE the dimming. Two reasons it goes there and
// not after: the dimming is only 42k against the 200k of the unit pass, so keeping
// an undimmed picture buys nearly all of the saving and leaves the composing frame
// 42k lighter; and the focused unit, which animates, is simply not drawn yet -- a
// new pose drawn over a baked old one leaves the old one showing round the edges.
static void fx_keep_save(const Feet *f, const u8 *vis)
{
    u8 *l = rt_light, *d = rt_dark;
    PlaneWord *p = W->bg[0], *q = W->bg[1], *a, *b;
    s16 y, y0 = RT_H, y1 = 0;
    u8 i;
    if (fx_keep_what == 0 || st.banner || st.morph_mask) return;
    // Only the rows the units stand in have to be kept: everywhere else `W->bg`
    // already holds the scene, and the scene is what belongs there. So the copy is
    // the union of their boxes' rows, not the screen -- and the rows outside stay
    // exactly what the engine put there, which is why this leaves `W->bg` a valid
    // picture either way.
    for (i = 0; i < NUNIT; i++) {
        s16 top;
        if (!vis[i]) continue;
        top = (s16)(f[i].y - st.camy - UNIT_FOOT);
        if (top < y0) y0 = top;
        if (top + UNIT_SH > y1) y1 = (s16)(top + UNIT_SH);
    }
    if (y0 < 0) y0 = 0;
    if (y1 > RT_H) y1 = RT_H;
    if (y0 >= y1) { y0 = 0; y1 = RT_H; }
    // No wait for room: `W->left` is a RESERVATION, and in the 13-actor capacity
    // worst case it books 547k to 619k for a frame that measures 331k, so no frame
    // ever looks affordable. Measured, the frame that keeps the picture is the one
    // number this whole idea turns on, and it is reported below rather than guessed.
    // A slice a frame. Until the last one lands nothing is served, and a partly
    // kept picture is harmless: the units already baked into it sit exactly where
    // the ordinary pass draws them again, so blitting it and drawing over it gives
    // the same screen. That is what lets the cost be spread at all -- the engine's
    // own quarter-by-quarter save cannot be, because there W->bg holds the SCENE
    // and half a scene is not a scene.
    {
        s16 band = (s16)(y1 - y0), step = (s16)((band + FX_KEEP_SLICES - 1) / FX_KEEP_SLICES);
        if (step < 1) step = 1;
        y0 = (s16)(y0 + step * fx_keep_slice);
        y1 = (s16)(y0 + step) < y1 ? (s16)(y0 + step) : y1;
    }
    l += (long)y0 * RT_PBYTES; d += (long)y0 * RT_PBYTES;
    p += (long)y0 * (RT_W / 32); q += (long)y0 * (RT_W / 32);
    for (y = y0; y < y1; y++, l += RT_PBYTES, d += RT_PBYTES) {
        a = (PlaneWord *)l; b = (PlaneWord *)d;
        *p++ = a[0]; *p++ = a[1]; *p++ = a[2]; *p++ = a[3]; *p++ = a[4];
        *q++ = b[0]; *q++ = b[1]; *q++ = b[2]; *q++ = b[3]; *q++ = b[4];
    }
    W->bg_x = st.camx; W->bg_y = st.camy; W->bg_ver = scene_ver;
    W->bg_part = 0; W->bg_ok = 1;
    if (++fx_keep_slice < FX_KEEP_SLICES) return;      // more rows to come
    fx_keep_slice = 0; fx_keep_on = 1;
#ifndef __m68k__
    fx_keep_baked++;
    if (fx_keep_when_n < 64) fx_keep_when[fx_keep_when_n++] = st.act_t;
#endif
    /* the four quarters were reserved in the frame's booking */
}

// The focused unit again, over whatever has just been drawn on it.
static void fx_keep_draw_focus(const Feet *f, const u8 *vis)
{
    u8 sel = fx_keep_focus();
    if (sel >= NUNIT || !vis[sel]) return;
    if (st.mode == M_ACT && sel == st.atk) draw_weapon(f[sel].x, f[sel].y, sel, f[sel].depth);
    draw_unit_covered(f[sel].x - st.camx, f[sel].y - st.camy, st.rot, sel, &W->cover[sel]);
}

// The units the kept picture does not carry. This draws the one that is NOT in
// focus, between the bake and the dimming, so it is dimmed exactly as the baked
// ones were; fx_apply draws the focused one after, at full brightness. The
// picture is therefore the same as without any of this.
static void fx_keep_draw(const Feet *f, const u8 *vis)
{
    u8 sel = fx_keep_focus(), i;
    for (i = 0; i < NUNIT; i++) {
        if (i == sel || !FX_KEEP_LIVE(i) || !vis[i]) continue;
        if (st.mode == M_ACT && i == st.atk) draw_weapon(f[i].x, f[i].y, i, f[i].depth);
        draw_unit_covered(f[i].x - st.camx, f[i].y - st.camy, st.rot, i, &W->cover[i]);
    }
}
