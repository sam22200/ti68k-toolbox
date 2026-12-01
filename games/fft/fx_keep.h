// The kept picture's state, in one place so it can be read from both sides of a
// module boundary (fx_keep.inc, campaign/COMBAT_FX.md).
//
// The three routines that do the keep's WORK -- saving the planes, sliding them,
// repairing the band -- are 1,136 bytes of battle resident and run only during a
// wash, so they belong with the shapes in MOD_FX. A module image has no statics
// of the resident's, and an image's own statics do not survive a reinstall, so
// the state they share lives here and the image reaches it through `ModCtx`.
#ifndef FFT_FX_KEEP_H
#define FFT_FX_KEEP_H
typedef struct {
    u16 what;                  // what the copy is a picture of (0: nothing valid)
    s16 slide_d;               // rows the camera moved (0: no slide this frame)
    s16 slide_y0, slide_n;     // the band that came in, which holds nothing yet
    u16 ver;                   // the resident's `scene_ver` at the call: the copy stamps it
    u8  on;                    // W->bg holds the FINISHED picture, not the scene
    u8  slice;                 // rows kept so far, a slice a frame
} FxKeep;
#endif
