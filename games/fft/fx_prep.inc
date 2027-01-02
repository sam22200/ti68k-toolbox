// THE WASH'S PREPARATION -- resolving the ability against the archived index,
// opening its bank, unpacking its parts into the pool, giving them back.
//
// It runs at an action's WIND-UP and at the end of its wash, and nowhere else,
// which is the definition of what belongs in MOD_FX: 1,478 bytes of battle
// resident, measured by stubbing (campaign/COMBAT_FX.md). The schedule keeps
// only the early-out -- the ability has not changed -- and the three thin
// callers in `fx_play.inc` that reach the image through `FX_PREP`.
//
// Everything it writes is `FXB` (fx_baked.h), the one instance the resident
// owns and the image reaches through `ModCtx`; everything it reaches back for
// -- the decompressor, the companion's block, the map's -- travels the same
// way, because an image admits no undefined symbol.
static void fx_baked_for(u16 abil);     /* `fx_bank_borrow` opens the file first */
#include "fx_baked.inc"

// A BANK IS A STAGING. `fx_staged` holds what was measured on the original; an
// ability we have decoded and chosen to play is staged by the fact of being in
// the index. An ability absent from it -- or every ability, when CATALOG turns
// effects off or the chapter ships no `ffex` -- plays its ordinary action.
static void fx_baked_for(u16 abil)
{
    const u8 *e;
    if (fxb_resolved && abil == fxb_for) return;
    fx_bank_return();                   /* another ability: give the pool back first */
    fxb_for = abil; fxb_resolved = 1;
    fx_baked_open("");
    fxb_prim = 0; fxb_head = 0; fxb_entry = 0; fxb_global = 0;
    fxb_table = RT_NULL; fxb_rows = 0; fxb_peak = 0; fxb_tail = 0;
    fxb_prog = RT_NULL; fxb_prog_size = 0; fxb_packed = RT_NULL;
    // CATALOG can switch the whole layer off, and then nothing below runs: no
    // bank is opened, `fxb_entry` stays clear, `fx_washes()` sees only
    // `FX_STAGES` and every ability plays the action a build with no `ffex`
    // plays. One bit, read in the one place that decides.
#ifdef FFT_CHAPTER
    if (st.scenery & SCENERY_NO_FX) return;
#endif
    e = fx_index_find(abil);
    if (!e) return;
    fxb_entry = 1;
    fxb_head = e[FXI_HEAD_B];
    fxb_global = (u8)((e[FXI_PRIM] & FXI_GLOBAL) != 0);
    // A NATIVE entry names a primitive instead of a bank: no archive, no pool,
    // no unpack. `effect_index.py` writes the primitive in the byte that used to
    // be reserved and the wash's length in the first two of the name. This is
    // the path the thirty routine families take -- one of them covers
    // thirty-one effect files (fft-assets, effect-to-ti.md section 10b).
    if (e[FXI_PRIM] & FXI_PRIM_MASK) {
        fxb_prim = (u8)(e[FXI_PRIM] & FXI_PRIM_MASK);
        fxb_ticks = (u16)((u16)e[4] << 8 | e[5]);
        if (!fxb_ticks) fxb_ticks = 40;
        if (fxb_prim == FXN_PROGRAM || fxb_prim == FXN_PROGRAM_Z) {
            fxb_prog = fx_index_payload(e, &fxb_prog_size);
            // A packed one is not readable in place: it is unpacked into a
            // pool block when the wash borrows (`fx_bank_borrow`), and until
            // then there is nothing to walk.
            if (fxb_prim == FXN_PROGRAM_Z) { fxb_packed = fxb_prog; fxb_prog = RT_NULL; }
            return;
        }
        // ...or its shape table, in place in the same archived file.
        fxb_table = fx_index_table(e, &fxb_rows);
        fxb_peak = fx_index_table_at(e, 1);
        fxb_tail = fx_index_table_at(e, 2);
        return;
    }
    {
        char name[FXI_FLIGHT - 3];
        u8 i;
        for (i = 0; i < FXI_FLIGHT - 4; i++) name[i] = (char)e[4 + i];
        name[FXI_FLIGHT - 4] = 0;
        fxb_tail = e[FXI_FLIGHT];       // a bank has no table: how long it flies from the caster
        fx_baked_open(name);
    }
}
