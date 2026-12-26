// The scenes' fade (campaign/scene.c, mapbeats.inc): down to full black and up from it through the
// four greys, as between two programs (campaign/loading.c). `f` as fade.inc's: 1..8 out, 9..16 in;
// the picture 1, 2 then 3 levels darker (base.inc's PlaneWord). fade.inc's dither is for the town's rooms only.
static void scene_fade(u8 f)
{
    u8 k = (u8)(f < 9 ? f : 17 - f), r, w;
    k = k > 6 ? 3 : k > 3 ? 2 : 1;
    for (r = 0; r < 100; r++) {
        PlaneWord *l = (PlaneWord *)((u8 *)rt_light + (u16)r * RT_PBYTES), *d = (PlaneWord *)((u8 *)rt_dark + (u16)r * RT_PBYTES);
        for (w = 5; w; w--, l++, d++) {
            u32 a = *l, b = *d;
            *l = k == 3 ? 0xFFFFFFFFUL : k == 2 ? a | b : b | ~a;
            *d = k > 1 ? 0xFFFFFFFFUL : a | b;
        }
    }
}
