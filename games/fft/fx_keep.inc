#if MOD_CORE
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

// It does NOT ask who is on screen. It used to, and that is what kept the pan paying for
// a rebuild every frame: a camera that climbs to meet a meteor takes every unit off the
// screen on the way up and brings them back on the way down, so the signature changed on
// almost every frame of the climb and the picture was thrown away each time -- 2 frames
// slid out of 48. Visibility is a fact about the CAMERA, and the camera is already in
// `bg_x`/`bg_y`; what the signature is for is WHERE the units stand, which does not change
// because the frame stopped showing them. A unit that walks off screen moves, so its
// `feet_k` changes and the signature catches it the way it always did.
static u16 fx_keep_sig(const u8 *vis, u8 focus)
{
    u16 s = 0x9e37u;
    u8 i;
    (void)focus; (void)vis;
    for (i = 0; i < NUNIT; i++) {
        if (FX_KEEP_LIVE(i)) continue;
        s = (u16)(s * 31u + W->feet_k[i]);
        s = (u16)(s * 31u + W->cover[i].depth);
    }
    return (u16)(s | 1u);                  // 0 is "nothing kept"
}

#ifndef __m68k__
unsigned long fx_keep_served, fx_keep_baked, fx_keep_slid;   // the PC's instrument, not the engine's
long fx_keep_left_min = 32000, fx_keep_left_max = -32000, fx_keep_tries;
unsigned char fx_keep_when[64]; unsigned char fx_keep_when_n;   /* act_t de chaque composition */
#endif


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

// THE PAN DOES NOT HAVE TO THROW THE PICTURE AWAY.
//
// `bg_usable()` wants the copy to be aligned to the camera, so a camera that moves one
// row makes the finished picture worthless and the frame pays the whole rebuild again:
// `copy_view()` at 105k, the thirteen-unit pass at ~200k and the dimming at 42k. That is
// why Meteor -- whose camera climbs to meet the rock and comes back down with it --
// measured 438,802 against a budget of 360,000, and why trimming the bloom changed nothing:
// the peak is the frame the camera MOVES on, not the frame the effect is biggest on.
//
// But the pan is purely vertical, and on an isometric map a vertical pan is a pure
// TRANSLATION of the screen: every pixel of the kept picture -- scenery and baked units
// alike -- is still the right pixel, d rows further up or down. So the picture is moved
// with a memmove, and only the band of `d` rows that came in over the edge is unknown.
// That band is repaired from the scene, and then redrawn for the units whose box reaches
// into it -- drawing a unit over the rows the slide already carries is the same pixels,
// so there is nothing to clip and nothing to get wrong.
//
// Beyond this many rows in one frame the band is most of the screen and the rebuild is
// the cheaper answer. Meteor's sharpest step is 17 rows (48 -> 65 on the climb).
#ifndef FX_SLIDE_MAX                   // 0 builds the control the slide is checked against
#define FX_SLIDE_MAX 40
#endif

#endif  /* MOD_CORE: the three routines that do the keep's WORK follow, and they
           are 1,136 bytes that run only during a wash -- so they live in MOD_FX
           with the shapes (fx_keep.h says how their state crosses). */
#define FX_KEEP_SLICES 4            // frames the copy is spread over (both halves read it)
#if FX_DRAW_HALF

// The band's share of the scene, written straight into `W->bg` at the NEW camera row.
// `copy_view` does the same thing for the whole window; this is its row range, and the
// rows above the scene are left white, exactly as `copy_view` leaves them (both planes
// clear is white, and the sky is white).
static void fx_slide_rows(s16 y0, s16 n)
{
    s16 r, j, sh = (s16)(st.camx & 15), wb = (s16)((st.camx >> 4) << 1);
    for (r = y0; r < y0 + n; r++) {
        u8 *bl = (u8 *)W->bg[0] + r * (RT_W / 8), *bd = (u8 *)W->bg[1] + r * (RT_W / 8);
        s16 sy = (s16)(st.camy + r);
        if (sy < 0) {
            memset(bl, 0, RT_W / 8); memset(bd, 0, RT_W / 8);
        } else {
            long o = muls16(sy, SC_BYTES) + wb;
            const u8 *sl = scene_l + o, *sd = scene_d + o;
            for (j = 0; j < RT_W / 16; j++) {
                WR16(bl, j, (u16)((RD32(sl, j) << sh) >> 16));
                WR16(bd, j, (u16)((RD32(sd, j) << sh) >> 16));
            }
        }
    }
}

static void fx_slide_bg(void)
{
    s16 d = fx_slide_d, rows = (s16)(d < 0 ? -d : d);
    u8 *p = (u8 *)W->bg[0], *q = (u8 *)W->bg[1];
    u16 kept = (u16)((RT_H - rows) * (RT_W / 8)), off = (u16)(rows * (RT_W / 8));
    // `memmove` and not a longword loop of our own: measured, the library's is the faster
    // of the two here (396,804 against 401,392 on Meteor's peak frame), which is what the
    // project's rule about reusing what is already measured is for.
    if (d > 0) {                           // the camera went down: the picture rises
        memmove(p, p + off, kept); memmove(q, q + off, kept);
    } else {                               // ...and up: it falls, the band comes in on top
        memmove(p + off, p, kept); memmove(q + off, q, kept);
    }
    W->bg_y = st.camy;                     // the copy is aligned again, so `bg_usable()` holds
    fx_slide_rows(fx_slide_y0, rows);      // ...and the band holds the scene, with no units yet
}

#endif  /* FX_DRAW_HALF */
#if MOD_CORE

// Which units have to be drawn again: the ones whose box reaches into the band. Drawing one
// that did not need it only repeats pixels the slide already carries, so the box is taken
// generously ABOVE -- the markers sit seven rows over the head and a monster body stands
// taller than a human frame -- and exactly at the sprite's own bottom, which is where the
// feet and their shadow are and where nothing is ever drawn lower. A pad on the bottom too
// cost four units a frame instead of one on the way down, for pixels nobody draws.
#define FX_SLIDE_UP 20
static u8 fx_slide_touches(const Feet *f)
{
    s16 by = (s16)(f->y - st.camy - UNIT_FOOT);
    return (u8)(by - FX_SLIDE_UP < fx_slide_y0 + fx_slide_n && by + UNIT_SH > fx_slide_y0);
}

// 0: the picture has to be made. 1: it is on screen as it stands. 2: it is the right
// picture at the wrong offset, and this frame moves it.
static u8 fx_keep_serve(const u8 *vis)
{
    u16 sig;
    fx_slide_d = 0;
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
    if (fx_keep_on && fx_keep_what == sig) {
        if (bg_usable()) {
#ifndef __m68k__
            fx_keep_served++;
#endif
            return 1;
        }
        // The same picture of the same units, only the camera has moved -- and moved
        // vertically, which is the one move that leaves every pixel valid.
        if (W->bg_ok && W->bg_x == st.camx && W->bg_ver == scene_ver) {
            s16 d = (s16)(st.camy - W->bg_y);
            if (d && d > -FX_SLIDE_MAX && d < FX_SLIDE_MAX) {
                fx_slide_d = d;
                // The band is settled here and not in the slide itself, because the
                // frame's budget is booked before the scene is drawn and what it books
                // is exactly the units this band reaches.
                fx_slide_n = (s16)(d < 0 ? -d : d);
                fx_slide_y0 = (s16)(d > 0 ? RT_H - fx_slide_n : 0);
#ifndef __m68k__
                fx_keep_slid++;
#endif
                return 2;
            }
        }
    }
    if (fx_keep_what != sig) { fx_keep_slice = 0; fx_keep_what = sig; }
    if (fx_keep_on) { fx_keep_on = 0; W->bg_ok = W->bg_part = 0; }
    return 0;
}

#endif  /* MOD_CORE */
#if FX_DRAW_HALF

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
    if (fx_slide_d) {
        // The slide carried everything but the band, and the unit pass has just drawn the
        // units that reach into it, so the band is the whole of what the copy is missing.
        // One frame, not four: the next frame slides again and a half-made copy would be
        // slid with the rest.
        y0 = fx_slide_y0; y1 = (s16)(y0 + fx_slide_n);
        if (fx_keep_what == 0 || st.banner || st.morph_mask) {
            W->bg_ok = 0; fx_keep_on = 0;      // nothing may be saved: the copy is torn, say so
            return;
        }
        l += (long)y0 * RT_PBYTES; d += (long)y0 * RT_PBYTES;
        p += (long)y0 * (RT_W / 32); q += (long)y0 * (RT_W / 32);
        for (y = y0; y < y1; y++, l += RT_PBYTES, d += RT_PBYTES) {
            a = (PlaneWord *)l; b = (PlaneWord *)d;
            *p++ = a[0]; *p++ = a[1]; *p++ = a[2]; *p++ = a[3]; *p++ = a[4];
            *q++ = b[0]; *q++ = b[1]; *q++ = b[2]; *q++ = b[3]; *q++ = b[4];
        }
        return;                                // bg_x/bg_y/bg_ver were set by the slide itself
    }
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

#endif  /* FX_DRAW_HALF */
#if MOD_CORE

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
#endif  /* MOD_CORE */
