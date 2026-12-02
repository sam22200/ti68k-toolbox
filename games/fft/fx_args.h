// What the combat-effect image is handed, and the whole of it (fx_play.inc).
//
// `fx_play` was measured at 1,865 instructions -- the third biggest function in
// the battle resident -- because -Os inlines the whole shape toolbox and the
// program player into it. That mass lives in its own module image (MOD_FX), and
// a module image has none of the resident's statics: everything it reads has to
// travel. This is everything, and it is deliberately small: no `Feet` array, no
// visibility mask, no bank state. The schedule resolves all of that and hands
// over fourteen bytes.
//
// It rides in `ModCtx`'s transient union, where it costs nothing: the union
// already holds a ten-byte member, so `MOD_SIG` is unchanged and no built image
// has to be rebuilt for it.
#ifndef FFT_FX_ARGS_H
#define FFT_FX_ARGS_H
// WHICH HALF OF `fx_play.inc` AND `fx_keep.inc` THE BUILD COMPILES.
//
// `fx_play` was measured at 1,865 instructions -- the third biggest function in
// the battle resident, ahead of `draw_monster_ko`, `draw_hud` and
// `game_scenario` -- because -Os inlines the whole shape toolbox and the
// program player into it. 6,217 bytes, and the resident is 5,018 over the AMS
// limit with the layer on: that mass IS the reason the effects do not ship
// (campaign/COMBAT_FX.md).
//
// So those files have two halves. The DRAWING half -- the shapes, the program
// player, `fx_draw` -- is the mass, touches nothing of the battle but the two
// plane pointers, and is reached from exactly one place. It goes into its own
// module image on the TI. The SCHEDULING half -- the clocks, the index, the
// pool, the camera -- is read every frame and stays resident.
//
// On the PC and in any build without modules both halves are the same program,
// so the two draw the same pixels and the checksums compare like for like.
// It is OPT-IN, and that is deliberate: `FFT_MODULES` is on for every check
// carrier built for the 68000 as well as for the shipped program, and a carrier
// has no module bank to load an image out of. Only the battle the campaign
// packages ships passes `FFT_FX_IMAGE`; everything else keeps both halves and
// goes on comparing the same pixels.
#ifdef FFT_MODULE
#define FX_DRAW_HALF MOD_PART(MOD_FX)
#elif defined(FFT_FX_IMAGE)
#define FX_DRAW_HALF 0
#else
#define FX_DRAW_HALF 1
#endif


typedef struct {
    const u8 *prog;         /* the recorded program, or null for the table */
    u16 prog_size, wash_t;
    s16 ax, ay, bx, by;
    u8 which, dt, global;   /* the table's primitive and its own clock */
    const Feet *f;          /* ...and what the keep and the dimming need */
    const u8 *vis;
    u8 lit;                 /* the picture stays bright: a cut-away, or the tail */
    // A BAKED BANK'S PART, ALREADY CHOSEN. The schedule owns `fxb_part[]` and
    // `fxb_first[]` and resolves both with a compare and a subtract; what
    // travels is the base to blit from and the image's index inside it, so the
    // 492-byte blitter can live in the image with the rest of the pixel work.
    const u8 *bank;
    u16 bframe;
} FxArgs;
#endif
