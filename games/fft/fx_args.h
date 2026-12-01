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
typedef struct {
    const u8 *prog;         /* the recorded program, or null for the table */
    u16 prog_size, wash_t;
    s16 ax, ay, bx, by;
    u8 which, dt, global;   /* the table's primitive and its own clock */
} FxArgs;
#endif
