#define FX_ALL 255
#define FX_NO_UNIT 255                  // what a caller passes for "dim everything"
#if MOD_CORE
// Focus dimming for combat effects: step 1 of campaign/COMBAT_FX.md -- the palette,
// the focus and the restoration. No effect, primitive or asset lives here.
//
// The finished picture is dimmed so that one unit reads against it, and that unit is
// then drawn again at normal brightness through its own cover mask, so the scenery
// still occludes it. Redrawing it over everything would be wrong, and the spec says so.
// The HUD is composed afterwards and stays bright.
//
// rt.h: grey = light + 2 * dark, which makes the dimming bitwise, with no lookup table
// and no per-pixel branch.
//
// **THE SKY STAYS WHITE.** It used to be v -> min(v + 1, 3) over all four levels --
// `d' = d | l`, `l' = d | ~l` -- which takes white to light grey, and the one thing a
// 160x100 four-grey picture cannot spare is its white. Gariland's sky is most of the
// top of the screen and it went grey for every effect.
//
// So white is left alone and the other three still step down:
//
//     blanc  (0,0) -> blanc        gris clair (1,0) -> gris fonce
//     gris fonce (0,1) -> noir     noir (1,1) -> noir
//
//     d' = d | l        l' = d
//
// which is the old rule with `(b | ~a) & (a | b)` folded, and that simplifies to `b`.
// It is CHEAPER as well as righter: no `not.l` at all, and the new light plane is the
// old dark plane, so the asm ORs once per long word and swaps the two store addresses.
//
// The spec's second, deeper level was built, reviewed on the picture and dropped
// (2026-11-27): it leaves the scenery on dark grey and black alone and the relief
// stops reading. One level is therefore all there is, so the dimming arrives in a
// single step; four greys offer no fade between "normal" and "one level down".
//
// Nothing here touches W->bg. The kept screen copy stays the undimmed scene, so the
// picture needs no repair when an effect ends: the next frame simply stops dimming.
// That also leaves copy_view()'s PC invariant -- the copy equals the view -- intact.

// The whole state is one byte, and it has to stay one byte: sizeof(Work) feeds MOD_SIG
// (module.h), so growing Work makes the core refuse every already-built module image and
// the battle never starts. One u8 fits the padding the struct already had; two did not.
//   0        off
//   1..n     on, unit n-1 stays bright
//   FX_ALL   on, nothing stays bright

// The 160 visible pixels of a row are its first five long words (screen_scene()).
//
// On the 68000 this is fxdark.s. The white-preserving rule needs one `or.l` a long word
// and no temporary at all -- the new light plane IS the old dark plane -- so the asm
// loads both, ORs, and writes each register file to the OTHER plane's address.
#ifdef __m68k__
void fx_dark_asm(u8 *l asm("%a0"), u8 *d asm("%a1"),
                 short rows asm("%d0"), long stride asm("%d1")) __attribute__((__regparm__(4)));
static void fx_dark(void) { fx_dark_asm(rt_light, rt_dark, RT_H, RT_PBYTES); }
#else
static void fx_dark(void)
{
    u8 *lp = rt_light, *dp = rt_dark;
    s16 y;
    for (y = 0; y < RT_H; y++, lp += RT_PBYTES, dp += RT_PBYTES) {
        PlaneWord *l = (PlaneWord *)lp, *d = (PlaneWord *)dp;
        PlaneWord a0 = l[0], a1 = l[1], a2 = l[2], a3 = l[3], a4 = l[4];
        PlaneWord b0 = d[0], b1 = d[1], b2 = d[2], b3 = d[3], b4 = d[4];
        d[0] = b0 | a0; d[1] = b1 | a1; d[2] = b2 | a2; d[3] = b3 | a3; d[4] = b4 | a4;
        l[0] = b0;      l[1] = b1;      l[2] = b2;      l[3] = b3;      l[4] = b4;
    }
}
#endif

// Ask for a focus: unit stays bright, or FX_NO_UNIT for the whole picture. on = 0 restores.
// The caller owns the timing, so the spec's anticipation and focus phases belong to the
// effect scheduler, not here.
static void fx_focus(u8 unit, u8 on)
{
    W->fx_sel = !on ? 0 : unit >= NUNIT ? FX_ALL : (u8)(unit + 1);
}

// After the units are drawn and before the HUD. Returns whether it dimmed, so the frame
// budget is charged for what happened rather than for what was asked.
static u8 fx_wash_tail(void);           // fx_play.inc: the result is up, do not dim
#endif  /* MOD_CORE: the dimming itself follows, and it draws */
#if FX_DRAW_HALF
// THE DIMMING AND THE UNIT IT SPARES. 490 bytes of resident that run only while
// `W->fx_sel` is set -- a wash -- so they go with the shapes (MOD_FX).
//
// `lit` is the two reasons the picture stays bright, decided by the schedule,
// which stays resident: a cut-away is a flat field with nothing to dim, and the
// tail of a wash has the result up. They used to be two branches with the same
// body as the third; one body is both smaller and easier to be sure of.
static u8 fx_apply_lit(const Feet *f, const u8 *vis, u8 lit)
{
    u8 sel = W->fx_sel;
    if (!sel) return 0;
    if (!lit) fx_dark();
    // The focused unit returns to normal brightness, still occluded by the scenery:
    // its cover mask is the one the ordinary pass just used. A unit out of the view has
    // no mask and nothing to redraw, which is why vis is checked and not just the index.
    if (sel != FX_ALL && --sel < NUNIT && vis[sel]) {
#ifdef FFT_FX_KEEP
        // The ordinary pass skipped this unit so that it would not be baked, and
        // the weapon it may be swinging went with it. Only when the picture was
        // dimmed: a cut-away never took it out in the first place.
        if (!lit && st.mode == M_ACT && sel == st.atk)
            draw_weapon(f[sel].x, f[sel].y, sel, f[sel].depth);
#endif
        draw_unit_covered(f[sel].x - st.camx, f[sel].y - st.camy, st.rot, sel, &W->cover[sel]);
    }
    return (u8)!lit;
}
#endif  /* FX_DRAW_HALF */
#if MOD_CORE
static u8 fx_apply(const Feet *f, const u8 *vis)
{
    if (!W->fx_sel) return 0;
    return FX_APPLY(f, vis, (u8)(fx_tall() || fx_wash_tail()));
}
#endif  /* MOD_CORE */
