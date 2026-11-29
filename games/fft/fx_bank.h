#ifndef FFT_FX_BANK_H
#define FFT_FX_BANK_H
// Which abilities have a decoded effect of their own, and how tall it stands.
//
// Two readers need this and they are compiled apart: fx_play.inc opens the bank
// and draws it, and camera_target.inc has to give the effect room BEFORE it
// plays -- the camera eases over a dozen frames and arriving late means the
// first frames of the effect are cut off by the top of the screen. Keeping the
// list in one header is what stops the two from drifting.
//
// `fxb_head` is the effect's own reach above the victim's feet, in pixels: the
// largest -dy the bank's table carries, which `tools/effect_export.py` prints as
// "hauteur au-dessus des pieds" when it bakes one. It is a number about the
// PICTURE, so it is checked against the bank, not guessed:
// check_capacity_render.py --fx-baked fails if the two disagree.
//
// Holy is not here: baking it takes about 118 KB (fx_play.inc says why), so it
// wants the disc primitive instead and the camera has nothing to read yet.
// Rows of sky kept above the effect's own top. Six was the first value and it
// read as the effect touching the edge: at 160x100 a few pixels are the whole
// margin the eye gets. Fourteen is about half a unit's height, which is enough
// to see as air. It is bounded at the other end by the victim, who goes down by
// the same amount -- the two HUD plates leave a free corridor down the middle,
// so she stays visible, but her feet must not reach the bottom row: Night
// Sword's 70 + 14 puts them at 84 of 100, fifteen rows clear.
#define FXB_CAM_PAD 14
#define FXB_N 2
static const u16 fxb_abil[FXB_N] = { 0x09b, 0x0a5 };     /* Stasis Sword, Night Sword */
static const char *const fxb_name[FXB_N] = { "ffe163", "ffe173" };
static const u8 fxb_head[FXB_N] = { 56, 70 };

// The effect's height above the victim's feet, or 0 when the ability has no bank.
static s16 fxb_headroom(u16 abil)
{
    u8 i;
    for (i = 0; i < FXB_N; i++)
        if (fxb_abil[i] == abil) return (s16)fxb_head[i];
    return 0;
}
#endif
