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
static u8 *surf_img;                     // the image's copy, 0: none
static const Work *surf_tried;           // ...the battle and forcing last refused
static u32 surf_tkey;
static u8 surf_rain_on;                  // the draw makes it rain (rain.inc, fft.c)
#define SURF_RAINING() (surf_img && surf_rain_on)
#define SURF_RESET() (surf_img = RT_NULL, surf_tried = RT_NULL)

static u16 surf_call2(u8 op, u8 a)
{
    const u8 *m = mod_images[MOD_SURF];
    ModCtx *x = (ModCtx *)(surf_img + RD16(m, 4));
    x->ctx_vbuf = vbuf; x->ctx_vplane = vplane;   // (the depth the masks read)
    return ((u16 (*)(u8, u8))(surf_img + RD16(m, 2)))(op, a);
}
#define surf_call(op) surf_call2(op, 0)

// THE PARTS (campaign/SURFACE_FX.md "Base and parts"): MOD_SURF is the layer's base; each
// effect's code, each mask but the water's, and the battle-start draw are parts in the
// archived banks ffsurf1 and ffsurf2 (tools/surface_parts.py: 'FSP1', first part, count, the
// tables' offset, then an offset per part; a part: entry, RAM size, stored size, its bytes).
// Part k is copied into a block of its own, its statics cleared, and written in the base's
// surf_box at index a (op 5: where, from its context); the base gives the blocks back.
#define SURF_DOOR_WANT 14                // surface.inc SURF_WANT (checked there)
#define SURF_DOOR_PICK 6                 // surface_parts.h SURF_PART_PICK
#define SURF_DOOR_KEEP 256               // free RAM a part must leave (check_fx_limits FLOOR 128)
static void surf_part_in(u8 k, u8 a)
{
    static const char bank[2][8] = { "ffsurf1", "ffsurf2" };
    const u8 *m = mod_images[MOD_SURF];
    u8 **box = (u8 **)(surf_img + RD16(m, 4) + surf_call(5)), b;
    for (b = 0; b < 2; b++) {
        const u8 *f = rt_file(bank[b], RT_NULL), *r;
        u16 size, stored;
        u8 *blk;
        if (!f || k < RD16(f, 2) || k >= RD16(f, 2) + RD16(f, 3)) continue;
        r = f + RD16(f, 5 + k - RD16(f, 2));
        size = RD16(r, 1); stored = RD16(r, 2);
        if (!(blk = malloc(size + SURF_DOOR_KEEP))) return;   // (no RAM: the base leaves its effects out,
        free(blk);                                           // and the battle keeps some air)
        if (!(blk = malloc(size))) return;
        fcopy(blk, r + 6, stored);
        memset(blk + stored, 0, size - stored);
        box[a] = blk; box[SURF_DOOR_WANT + a] = blk + RD16(r, 0);
        return;
    }
}

static void surf_free(void)
{
    if (surf_img) { surf_call(2); free(surf_img); surf_img = RT_NULL; }
}

static void surf_frame(void)
{
    const u8 *m = mod_images[MOD_SURF];
    u32 want = (u32)st.dbg_surf | (u32)st.dbg_zone << 8 | (u32)st.fx_opt << 16
               | (u32)(st.scenery & SCENERY_DESIGN) << 24;   // (surface.inc SURF_KEY)
    u16 r;
    if (!m) return;
    if (surf_img && ((ModCtx *)(surf_img + RD16(m, 4)))->w != W) surf_free();
    if (!surf_img) {
        if (surf_tried == W && surf_tkey == want) return;
        surf_tried = W; surf_tkey = want;
        if (!st.dbg_surf && !CD(SURF_FX)) return;
        if (!(surf_img = malloc(RD16(m, 3)))) return;
        mod_install(MOD_SURF, surf_img);
    }
    r = surf_call(1);
    if (r & 8) {                         // the battle-start draw: its part for the draw only
        surf_part_in(SURF_DOOR_PICK, 0);
        surf_call(6);
        r = surf_call(1);
    }
    if (r & 4) {                         // the parts the draw needs, then the base binds them
        u8 a, k;
        for (a = 0; (k = (u8)surf_call2(3, a)) != 0; a++) surf_part_in(k, a);
        r = surf_call(4);
    }
    if (!r) {                            // nothing this build carries, or no room for the masks
        free(surf_img); surf_img = RT_NULL;
        surf_tried = W; surf_tkey = want;
    }
    surf_rain_on = (u8)(r >> 1 & 1);
}
