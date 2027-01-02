// The resident's door to MOD_SURF (campaign/SURFACE_FX.md): the surface effects run in their
// own image, in a heap block of their own (HW3Patch), never the zone -- the zone changes hands
// with the AI and the screens, and this layer runs on every frame.
//
// Nothing is allocated unless the map's descriptor names an effect (CD(SURF_FX)) or the DEBUG
// page forces one: today no Chapter I map does, so the layer costs the battle no RAM. The
// image then holds only the effects that map chose (surface_set.h), and makes its own block
// for the masks (surface.inc surf_begin). A map whose image or masks do not fit plays without
// them: the block is given back at once and not asked for again until the forcing changes.
// Included by fft.c with FFT_SURFACE and FFT_MODULES, after the companion's loader.
static u8 *surf_img;                     // the image's heap copy, 0: none
static u8 *surf_run;                     // where it runs: the zone while it sets up, then surf_img
static u32 surf_ikey;                    // the forcing it was set up with (a change sets it up again)
static const Work *surf_tried;           // ...the battle and forcing last refused
static u32 surf_tkey;
static u8 surf_rain_on;                  // the draw makes it rain (rain.inc, fft.c)
#define SURF_RAINING() (surf_img && surf_rain_on)
#define SURF_ACTIVE() (surf_img != RT_NULL)   // the layer runs: its draw decides the rain
static u8 surf_dark_on;                  // a night water effect or a water layer: the map's glints stay off (fft.c)
#define SURF_DARK_WATER() (surf_img && surf_dark_on)
static u8 surf_lend;                     // op 1's argument: the water tiles may go into the pose
                                         // cache's tail (surface.inc surf_begin, which gives it back)
#define SURF_RESET() (surf_img = surf_run = RT_NULL, surf_tried = RT_NULL, ac_live = AC_N)
// The Design "a new draw" seed (user 2026-12-14: "ça me met toujours la même animation"): the
// rules' rt_seed is fixed per battle (the scenario's number; Orbonne's 97), so it drew the same
// set at every entry. The 256 Hz clock when the battle's effects are first set up instead (not
// at the scenario's start: Orbonne's runs before the title, always the same ticks after the
// launch), kept for the battle (the Settings redraw the same set); the rules never see it.
// SURF_SEED() at a battle's start asks for a new one. 0: rt_seed (a check carrier, the PC).
static u16 surf_seed;
#define SURF_SEED() (surf_seed = 0)
#if defined(__m68k__) && !defined(RT_CYCLES)
#define SURF_SEED_TAKE() do { if (!surf_seed) surf_seed = (u16)rt_ticks() | 1; } while (0)
#else
#define SURF_SEED_TAKE() ((void)0)
#endif

static u16 surf_call2(u8 op, u8 a)
{
    const u8 *m = mod_images[MOD_SURF];
    ModCtx *x = (ModCtx *)(surf_run + RD16(m, 4));
    x->ctx_vbuf = vbuf; x->ctx_vplane = vplane;   // (the depth the masks read)
    return ((u16 (*)(u8, u8))(surf_run + RD16(m, 2)))(op, a);
}
#define surf_call(op) surf_call2(op, 0)

// THE PARTS (campaign/SURFACE_FX.md "Base and parts"): MOD_SURF is the layer's base; each
// effect's code, each mask but the water's, and the battle-start draw are parts in the
// archived banks ffsurf1 and ffsurf2 (tools/surface_parts.py: 'FSP1', first part, count, the
// tables' offset, then an offset per part; a part: entry, RAM size, stored size, its bytes).
// Part k is copied into a block of its own, its statics cleared, and written in the base's
// surf_box at index a (op 5: where, from its context); the base gives the blocks back.
#define SURF_DOOR_WANT 15                // surface.inc SURF_WANT (checked there)
#define SURF_DOOR_PICK 7                 // surface_parts.h SURF_PART_PICK
#define SURF_DOOR_KEEP 256               // free RAM a part must leave (check_fx_limits FLOOR 128)
static void surf_part_in(u8 k, u8 a)
{
    static const char bank[2][8] = { "ffsurf1", "ffsurf2" };
    const u8 *m = mod_images[MOD_SURF];
    u8 **box = (u8 **)(surf_run + RD16(m, 4) + surf_call(5)), b;
    for (b = 0; b < 2; b++) {
        const u8 *f = rt_file(bank[b], RT_NULL), *r;
        u16 size, stored;
        u8 *blk;
        if (!f || k < RD16(f, 2) || k >= RD16(f, 2) + RD16(f, 3)) continue;
        r = f + RD16(f, 5 + k - RD16(f, 2));
        size = RD16(r, 1); stored = RD16(r, 2);
        // (and the battle keeps some air; not for the draw's part, given back within the same
        // frame by op 6: at Gariland its 4,766 bytes missed the air by 14, 2026-12-16)
        if ((blk = malloc(size + (k == SURF_DOOR_PICK ? 0 : SURF_DOOR_KEEP))) != RT_NULL) {
            free(blk);
            if (!(blk = malloc(size))) return;
        } else {                         // no RAM: the pose cache's tail, if the tiles left it, on
            // the second try -- the draw's part at once, its poses decoded again (op 8: whole
            // entries, the door rounds; a 16-byte count in a byte once wrapped past 4,080 bytes and
            // the copy ran over the pose cache's end into vbuf: an Address Error at Gariland, 2026-12-16)
            u8 e = !acache || size >= AC_N * UNIT_FB ? 0
                 : (u8)surf_call2(8, (u8)((size + UNIT_FB - 1) / UNIT_FB | (k == SURF_DOOR_PICK ? 128 : 0)));
            if (!e) return;              // (the base leaves its effects out)
            blk = (u8 *)acache[e];
        }
        fcopy(blk, r + 6, stored);
        memset(blk + stored, 0, size - stored);
        box[a] = blk; box[SURF_DOOR_WANT + a] = blk + RD16(r, 0);
        return;
    }
}

static void surf_free(void)
{
    if (surf_img) { surf_call(2); free(surf_img); surf_img = surf_run = RT_NULL; }
}

static u16 surf_load(void)              // op 1, the battle-start draw and the parts: the base's word
{                                        // (bit 1: the setup code is there, the image in the zone)
    u16 keep = rt_seed, r;
    if (surf_seed) rt_seed = surf_seed;  // the draw reads it (surface.inc surf_begin), never advances it
    r = surf_call2(1, surf_lend | 2);
    if (r & 8) {                         // the battle-start draw: its part for the draw only
        surf_part_in(SURF_DOOR_PICK, 0);
        surf_call(6);
        r = surf_call2(1, surf_lend | 2);
    }
    rt_seed = keep;
    if (r & 4) {                         // the parts the draw needs, then the base binds them
        u8 a, k;
        for (a = 0; (k = (u8)surf_call2(3, a)) != 0; a++) surf_part_in(k, a);
        r = surf_call(4);
    }
    return r;
}

static void surf_frame(void)
{
    const u8 *m = mod_images[MOD_SURF];
    u32 want = (u32)st.dbg_surf | (u32)st.dbg_zone << 8 | (u32)st.fx_opt << 16
               | (u32)(st.scenery & SCENERY_DESIGN) << 24;   // (surface.inc SURF_KEY)
    u16 r;
    if (!m) return;
    if (surf_img && (((ModCtx *)(surf_img + RD16(m, 4)))->w != W || surf_ikey != want)) surf_free();
    if (!surf_img) {
        // SET UP IN THE ZONE (2026-12-13, campaign/SURFACE_FX.md "RAM"): the image runs its setup
        // from the module zone, free while a battle starts (the next mod_call installs its own
        // again: mod_id 0), then only what the frames run, up to `surf_cold` (op 10, tools/module.py),
        // goes into its heap block, taken first: the setup code (~2.6 KB) costs the heap nothing.
        u16 cut;
        if (st.open_stage || (surf_tried == W && surf_tkey == want)) return;   // (a dialogue's turn: the battle's RAM is not free yet)
        surf_tried = W; surf_tkey = want;
        if (!st.dbg_surf && !CD(SURF_FX)) return;
        SURF_SEED_TAKE();
        for (surf_lend = 0;; surf_lend = 1) {   // the set; again with the tiles lent when the
            u16 got;                     // RAM left effects out (op 7: named, kept)
            mod_id = 0; surf_run = (u8 *)mod_zone;
            mod_install(MOD_SURF, surf_run);
            cut = (u16)(RD16(m, 4) + surf_call(10));
            if (!(surf_img = malloc(cut))) return;
            r = surf_load();
            if (surf_lend) break;
            got = r ? surf_call(7) : 0;
            if (r && (u8)got == (u8)(got >> 8)) break;
            surf_free();
        }
        if (r) {                         // the frames' part moves; the parts learn its context
            memcpy(surf_img, surf_run, cut);
            surf_run = surf_img; surf_ikey = want;
            surf_call(9);
        }
    } else r = surf_call2(1, 0);
    if (!r) {                            // nothing this build carries, or no room for the masks
        surf_free();
        surf_tried = W; surf_tkey = want;
    }
    surf_rain_on = (u8)(r >> 1 & 1);
    surf_dark_on = (u8)(r >> 4 & 1);
}
