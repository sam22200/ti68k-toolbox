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

static u16 surf_call(u8 op)
{
    const u8 *m = mod_images[MOD_SURF];
    ModCtx *x = (ModCtx *)(surf_img + RD16(m, 4));
    x->ctx_vbuf = vbuf; x->ctx_vplane = vplane;   // (the depth the masks read)
    return ((u16 (*)(u8, u8))(surf_img + RD16(m, 2)))(op, 0);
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
    if (!(r = surf_call(1))) {           // nothing this build carries, or no room for the masks
        free(surf_img); surf_img = RT_NULL;
        surf_tried = W; surf_tkey = want;
    }
    surf_rain_on = (u8)(r >> 1 & 1);
}
