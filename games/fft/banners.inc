// Unchanged banner rasterization, shared by PC and ORDER image.
#include "scene_asm.inc"                // shade_longs, mask_words (MOD_ORDER's image too)
#define BN_Y (st.banner == BN_START ? 2 : 34)
static const u8 bn_width[4] = BN_WIDTHS;
static u8 bn_line(u8 kind,u8 line){return kind==BN_START?line:kind;}
// the scenery shaded a grey darker (white light, light dark, dark black) behind a diagonal edge
// x + y = c coming from the top left: before it (in), or past it (out: it leaves the same way)
static void bn_shade1(u8 *l, u8 *d, u32 k)    // a long of both planes (k: its pixels)
{
    u32 shade_light = RD32(l, 0), shade_dark = RD32(d, 0);
    WR32(l, 0, (shade_light & ~k) | ((~shade_light | shade_dark) & k));
    WR32(d, 0, shade_dark | (shade_light & k));
}
static void bn_shade(void)
{
    u8 *l = rt_light, *d = rt_dark, out = st.banner_t >= W->bn_end - DK_N;
    s16 c = (s16)(out ? st.banner_t - (W->bn_end - DK_N) : st.banner_t + 1) * DK_SPEED, y;
    for (y = 0; y < RT_H; y++, l += RT_PBYTES, d += RT_PBYTES) {
        s16 e = c - y, a, b;
        u8 *pl, *pd, *pe;
        if (e < 0) e = 0;
        if (e > RT_W) e = RT_W;
        a = out ? e : 0; b = out ? RT_W : e;
        if (a >= b) continue;
        pl = l + (a >> 5) * 4; pd = d + (a >> 5) * 4; pe = l + (b >> 5) * 4;
        if (a & 31) {                          // the edge's long, then the whole ones
            u32 k = 0xFFFFFFFFUL >> (a & 31);
            if (pl == pe) k &= ~(0xFFFFFFFFUL >> (b & 31));
            bn_shade1(pl, pd, k);
            if (pl == pe) continue;
            pl += 4; pd += 4;
        }
        {                                      // the whole longs
            u16 n = (u16)((pe - pl) >> 2);
            shade_longs(pl, pd, n); pl += 4 * n; pd += 4 * n;
        }
        if (b & 31) bn_shade1(pl, pd, ~(0xFFFFFFFFUL >> (b & 31)));
    }
}

// Reveal word-aligned strips directly from the archived bank. Outlined text is all
// present before its first frame; the complete word always gets BN_HOLD frames.
static void bn_draw(void)
{
    const u8 *bank = UI_SHARED(BANNERS);
    u8 line;
    if (st.banner_t >= W->bn_end - DK_N) {   // read: the shade leaves
#ifdef FFT_CHAPTER
        if (st.open_next) {              // ...or the cue it held (banner_setup.inc), as map_cue set it
            st.open_stage = st.open_next; st.open_next = st.banner = W->status_i = 0; st.open_beat = CUE_NEW;
        }
#endif
        return;
    }
    for (line = 0; line < (st.banner == BN_START ? 2 : 1); line++) {
        u8 k = bn_line(st.banner, line), r;
        const u8 *g;u8 width=bn_width[k];
#ifdef FFT_CHAPTER
        if(st.banner==BN_START&&W->goal){
            if(!W->goal[10+line])continue;
            g=W->goal+RD16(W->goal,3+line);width=W->goal[10+line];
        }else
#endif
        g=bank+RD16(bank,k);
        const u8 *l = g + 4;
        u16 size = (u16)(g[2] * g[3]);
        const u8 *d = l + size, *m = d + size;
        s16 c = (s16)(st.banner_t - W->bn_t0[line]) * BN_SPEED + ((RT_W - width) >> 1);
        u8 full;
        u16 tail = 0, o;
        if (st.banner_t <= W->bn_t0[line]) continue;
        if (c > RT_W) c = RT_W;
        c -= g[0];
        if (c <= 0) continue;
        full = (u8)(c >> 4);
        if (full >= g[3] / 2) full = g[3] / 2;
        else if (c & 15) tail = (u16)(0xFFFFU << (16 - (c & 15)));
        o = (u16)((BN_Y + g[1]) * RT_PBYTES + (g[0] >> 3));
        for (r = g[2]; r; r--, l += g[3], d += g[3], m += g[3], o += RT_PBYTES) {
            u8 *sl = (u8 *)rt_light + o, *sd = (u8 *)rt_dark + o;
            s16 w;
            mask_words(l, d, m, sl, sd, full);  // screen & ~mask | picture & mask
            w = full;
            if (tail) {
                u16 km = RD16(m, w) & tail;
                RMW16(sl + 2 * w, km, RD16(l, w) & km);
                RMW16(sd + 2 * w, km, RD16(d, w) & km);
            }
        }
    }
}

