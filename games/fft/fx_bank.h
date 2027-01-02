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
// The top bit of that same byte says HOW AN AREA CAST IS STAGED, because that is
// a property of the effect file and not of the ability: set, the original plays
// it once over the area and then walks the victims for their numbers (Meteor,
// Quake, Ultima, Ice 4...); clear, it replays whole on each victim in turn. It
// rides in `prim` rather than in `head` because `head` is a pixel count that
// `--fit` lets reach 140, while a primitive id is one of a handful. Read off
// the cast records' origin by `tools/effect_anim.py`, written by
// `tools/effect_index.py` as a `*` after the head.
#define FXI_GLOBAL 0x80
#define FXI_PRIM_MASK 0x7f
// A NATIVE ENTRY'S `name[8]`: ticks u16, table offset u16, row count u16, two
// spare. The offset is counted from the first byte after the records, where
// `effect_index.py` appends the shape tables -- so the table is read IN PLACE
// out of the archive and costs the battle resident nothing. Compiled in, each
// one was ~350 bytes of the program and a rebuilt core, which is the one thing
// the header above promises this index does not cost.
#define FXI_FLIGHT    11            // a BANK entry's last name byte (names are 6 letters): ticks it
                                   // takes to fly from the caster to the target, 0 = on the target;
                                   // 65..88: a jet along a line, 89..127: a Soul (fx_play.inc)
#define FXI_SKY       0x80         // ...or, with this bit, the tick it lands on, falling from the sky
#define FXI_SLOW      0x40         // with FXI_SKY: a slow fall, a row and a half a tick (Raise)
#define FXI_TABLE_OFF 6
#define FXI_TABLE_N   8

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

// A RESERVED PRIMITIVE ID means the payload is a recorded PROGRAM rather than
// a shape table: the per-effect logic resolved offline, call by call, so the
// engine keeps only the drawing routines. They are shared and do not grow with
// the number of effects, which is the whole point -- the resident is the one
// hard AMS limit and thirty generator families are waiting.
#define FXI_PRIM_PROGRAM 127
// ...and the same thing ZX0 packed. The programs are runs of op codes and they
// pack to about a fifth: Holy 9,337 -> 1,627, Meteor 6,283 -> 1,341. Seventy
// five effects is the difference between 150 KB of archive and 600, which is
// the whole archive budget -- so the packed form is the shipping one and the
// raw form is for bringing one up.
#define FXI_PRIM_PROGRAM_Z 126

static const u8 *fx_index_payload(const u8 *e, u16 *size)
{
    u16 n = 0, off;
    const u8 *p = fx_index(&n);
    *size = 0;
    if (!e || !p) return RT_NULL;
    *size = (u16)((u16)e[FXI_TABLE_N] << 8 | e[FXI_TABLE_N + 1]);
    if (!*size) return RT_NULL;
    off = (u16)((u16)e[FXI_TABLE_OFF] << 8 | e[FXI_TABLE_OFF + 1]);
    return p + (u16)(FXI_ENTRY * n) + off;
}

// An entry's shape table, in place, with its row count. Null when the entry
// names no table -- a primitive that draws from nothing but its own maths, or
// an ordinary bank.
static const u8 *fx_index_table(const u8 *e, u16 *rows)
{
    u16 n = 0, off, count;
    const u8 *p = fx_index(&n);
    *rows = 0;
    if (!e || !p) return RT_NULL;
    count = (u16)((u16)e[FXI_TABLE_N] << 8 | e[FXI_TABLE_N + 1]);
    if (!count) return RT_NULL;
    off = (u16)((u16)e[FXI_TABLE_OFF] << 8 | e[FXI_TABLE_OFF + 1]);
    *rows = count;
    return p + (u16)(FXI_ENTRY * n) + off + 3;      /* past N, PEAK, TAIL */
}

static u8 fx_index_table_at(const u8 *e, u8 field)   /* 0: N, 1: PEAK, 2: TAIL */
{
    u16 n = 0, off;
    const u8 *p = fx_index(&n);
    if (!e || !p) return 0;
    if (!((u16)e[FXI_TABLE_N] << 8 | e[FXI_TABLE_N + 1])) return 0;
    off = (u16)((u16)e[FXI_TABLE_OFF] << 8 | e[FXI_TABLE_OFF + 1]);
    return p[(u16)(FXI_ENTRY * n) + off + field];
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
// The camera asks it on every frame of an action: kept per battle in the resident (W is
// cleared for each battle, the index does not change during one; ti3ds-pc 2026-12-14).
static s16 fxb_headroom(u16 abil)
{
    const u8 *e;
    s16 h;
#ifdef FFT_CHAPTER
    if (st.scenery & SCENERY_NO_FX) return 0;
#endif
#if MOD_CORE
    if (W && W->fhh_k == (u16)(abil + 1)) return W->fhh_r;
#endif
    e = fx_index_find(abil);
    h = e ? (s16)e[2] : 0;
#if MOD_CORE
    if (W) { W->fhh_k = (u16)(abil + 1); W->fhh_r = h; }
#endif
    return h;
}
#define FXB_CAM_PAD 14     // rows of sky kept above the effect's own top
#endif
