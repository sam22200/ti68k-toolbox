#ifndef FFT_FX_BANK_H
#define FFT_FX_BANK_H
// WHICH ABILITIES HAVE A DECODED EFFECT -- AS DATA, NOT AS CODE.
//
// This was a table of ability ids and resource names compiled into the engine.
// Fifty effects cannot be a compiled table: every new one would be a code change
// and a rebuilt core. It is an archived index instead, `ffex`, written by
// `tools/effect_index.py` from whatever banks the chapter actually built:
//
//   'FXIX' | count u16 | per entry: abil u16, head u8, prim u8, name[8]
//
// `prim` is zero for an ordinary baked bank, and `name` is then the archived
// variable to read in place. A NON-ZERO `prim` names one of the engine's own
// renderers instead -- no bank, no archive, no pool -- and the first two bytes
// of `name` carry the wash's length in ticks. That is the path FFT's thirty
// routine families take: one of them, `update_ring_stack_mesh_state`, is
// thirty-one of the 199 effect files on its own.
//
// So **adding an effect is a data change**: bake the bank, add the line, rebuild
// the chapter. And **removing one is deleting a line** -- an ability with no
// entry simply has no bank, `fx_washes()` is false for it, and the action plays
// its ordinary timeline. That is also what happens when the player turns effects
// off in CATALOG, and what happens on any build that ships no `ffex` at all.
//
// `head` is the effect's reach above the victim's feet in pixels, which the
// camera needs BEFORE the bank is opened -- it eases over a dozen frames and
// arriving late means the first images are off the top of the screen.
// `effect_export.py` prints it as "hauteur au-dessus des pieds".
#define FXI_ENTRY 12
#define FXI_HEAD 6                 // the 'FXIX' header, before the first entry
#define FXI_HEAD_B 2               // ...and, in an entry, the reach above the feet
#define FXI_PRIM 3                 // 0 for a bank, else the native primitive's id

static const u8 *fx_index(u16 *count)
{
    u16 n = 0;
    const u8 *p = resource_file("ffex", &n);
    *count = 0;
    if (!p || n < FXI_HEAD) return RT_NULL;
    if (p[0] != 'F' || p[1] != 'X' || p[2] != 'I' || p[3] != 'X') return RT_NULL;
    *count = (u16)((u16)p[4] << 8 | p[5]);
    if ((u32)FXI_HEAD + (u32)FXI_ENTRY * *count > n) { *count = 0; return RT_NULL; }
    return p + FXI_HEAD;
}

// The entry for an ability, or null. One linear scan of at most a few dozen
// 12-byte records, against a wash that costs a hundred thousand cycles.
static const u8 *fx_index_find(u16 abil)
{
    u16 n, i;
    const u8 *e = fx_index(&n);
    if (!e) return RT_NULL;
    for (i = 0; i < n; i++, e += FXI_ENTRY)
        if ((u16)((u16)e[0] << 8 | e[1]) == abil) return e;
    return RT_NULL;
}

// How far the effect reaches above the victim's feet, 0 when it has no bank.
static s16 fxb_headroom(u16 abil)
{
    const u8 *e;
#ifdef FFT_CHAPTER
    if (st.scenery & SCENERY_NO_FX) return 0;
#endif
    e = fx_index_find(abil);
    return e ? (s16)e[2] : 0;
}
#define FXB_CAM_PAD 14     // rows of sky kept above the effect's own top
#endif
