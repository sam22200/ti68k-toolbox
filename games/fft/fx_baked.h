// The wash's RESOLVED ENTRY and the parts it borrowed, in one place so both
// sides of the module boundary read the same bytes (fx_play.inc, fx_baked.inc,
// campaign/COMBAT_FX.md).
//
// WHY IT IS A STRUCT. The preparation -- resolving the ability against the
// archived index, opening its bank, unpacking its parts into the pool, giving
// them back -- runs only at an action's wind-up and at the end of its wash, so
// it belongs in MOD_FX with the shapes rather than in the battle resident
// (1,478 bytes, measured by stubbing, 2026-12-02). A module image has none of
// the resident's statics and its own do not survive a reinstall, so everything
// the two halves share lives here and the image reaches it through `ModCtx`,
// exactly as `FxKeep` does for the kept picture.
//
// And it fixes something that was already wrong: the shapes read `fxb_table`
// and `fxb_rows` to play a generator's rows, and in the image those were the
// image's OWN statics -- never written, so every table-driven effect drew from
// an empty table. One instance, reached through the context, is what the
// comment at the top of `fx_key()` always claimed.
#ifndef FFT_FX_BAKED_H
#define FFT_FX_BAKED_H
// TWO BLOCKS, AND THE POOL STOPS FIGHTING THE IMAGE  (measured 2026-12-02)
//
// This was 4, and the two blocks it added were the two that could not be had:
// block 2 is the tail of the pose cache, which `AC_N` 42 -> 13 took from 6,448
// bytes down to 416, and block 3 IS the execution zone MOD_FX runs from -- a
// bank unpacked there is a jump into its own data on the next frame.
#define FXP_MAX 2                       /* parts a bank may be split into */
typedef struct {
    const u8 *table;        /* the entry's rows, in the archive */
    const u8 *prog;         /* ...or its recorded program */
    const u8 *packed;       /* ...still packed, until the wash borrows */
    const u8 *bank;         /* part 0, or the archived image itself */
    const u8 *file;         /* the FFZ5 header, when the bank is split */
    const u8 *part[FXP_MAX];        /* where each part was unpacked */
    u16 first[FXP_MAX];             /* the first global frame of each part */
    u16 prog_size;
    u16 rows;               /* rows of the entry's table */
    u16 frames;             /* images in the bank */
    u16 ticks;              /* ticks in the whole wash */
    u16 for_;               /* the ability the fields above were resolved for */
    u8 resolved;            /* ...and whether they were (`for_` 0 is an ability) */
    u8 peak, tail;          /* the table's two markers; a bank's `tail`: its flight */
    u8 parts;
    u8 borrowed;            /* the pool is taken: it has to go back */
    u8 prim;                /* a NATIVE primitive instead of a bank */
    u8 head;                /* its reach above the feet, from the index */
    u8 global;              /* once over the area, not once per victim */
    u8 entry;               /* the ability has an index entry at all */
    // ...and what the preparation reaches back for, bound by `fx_zone_call`.
    // They live here rather than in `ModCtx` because every image carries a
    // context and only this one needs them (module.h says what that cost).
    void (*unpack)(const u8 *s,u8 *d);
    u16 **comp;             /* pool block 0: the companion's */
    u8 **nav;               /* pool block 1: the map's */
    u16 *navcap;
} FxBaked;
// The names below are unchanged everywhere else; `FXB` is the resident's own
// instance (fft.c) or the context's (module.h).
#define fxb_table     FXB.table
#define fxb_prog      FXB.prog
#define fxb_prog_size FXB.prog_size
#define fxb_packed    FXB.packed
#define fxb_bank      FXB.bank
#define fxb_file      FXB.file
#define fxb_part      FXB.part
#define fxb_first     FXB.first
#define fxb_rows      FXB.rows
#define fxb_frames    FXB.frames
#define fxb_ticks     FXB.ticks
#define fxb_for       FXB.for_
#define fxb_resolved  FXB.resolved
#define fxb_peak      FXB.peak
#define fxb_tail      FXB.tail
#define fxb_parts     FXB.parts
#define fxb_borrowed  FXB.borrowed
#define fxb_prim      FXB.prim
#define fxb_head      FXB.head
#define fxb_global    FXB.global
#define fxb_entry     FXB.entry
// WHAT THE PREPARATION REACHES BACK FOR. The decompressor is asm the resident
// links and the pool's blocks are the resident's own allocations, so in the
// image all four travel through `ModCtx`: an image admits no undefined symbol.
#ifdef FFT_MODULE
#define FXP_UNPACK(s,d) FXB.unpack((s),(d))
#define FXP_COMP        ((u8 *)(*FXB.comp))
#define FXP_NAVBUF      (*FXB.nav)
#define FXP_NAVCAP      (*FXB.navcap)
#else
#define FXP_UNPACK(s,d) zx0_unpack((s),(d))
#define FXP_COMP        ((u8 *)comp_block)
#define FXP_NAVBUF      navbuf
#define FXP_NAVCAP      nav_capacity
#endif
#endif
