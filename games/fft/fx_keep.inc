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
static u16 fx_keep_sig(const u8 *vis, u8 focus)
{
    u16 s = (u16)(0x9e37u + focus);
    u8 i;
    for (i = 0; i < NUNIT; i++) {
        if (!vis[i] || i == focus) continue;
        s = (u16)(s * 31u + W->feet_k[i]);
        s = (u16)(s * 31u + W->cover[i].depth);
    }
    return (u16)(s | 1u);                  // 0 is "nothing kept"
}

#ifndef __m68k__
unsigned long fx_keep_served, fx_keep_baked;   // the PC's instrument, not the engine's
long fx_keep_left_min = 32000, fx_keep_left_max = -32000, fx_keep_tries;
#endif

#define FX_KEEP_SLICES 4            // frames the copy is spread over

static u8 fx_keep_focus(void)
{
    u8 sel = W->fx_sel;
    return (!sel || sel == FX_ALL) ? FX_NO_UNIT : (u8)(sel - 1);
}

// Decided before the budget is booked and before the scene is put back, because
// both depend on it. Returns 1 when `W->bg` already holds this frame's picture.
static u8 fx_keep_serve(const u8 *vis)
{
    u16 sig;
    if (!W->fx_sel || fx_tall()) {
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
#endif
    /* the four quarters were reserved in the frame's booking */
}

// The one unit the kept picture does not carry, drawn over it each frame with the
// weapon it may be swinging.
static void fx_keep_draw(const Feet *f, const u8 *vis)
{
    u8 sel = fx_keep_focus();
    if (sel >= NUNIT || !vis[sel]) return;
    if (st.mode == M_ACT && sel == st.atk) draw_weapon(f[sel].x, f[sel].y, sel, f[sel].depth);
    draw_unit_covered(f[sel].x - st.camx, f[sel].y - st.camy, st.rot, sel, &W->cover[sel]);
}
