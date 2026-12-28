// The second wave's ground and sky (surface_fx.inc; campaign/SURFACE_FX.md): fireflies (60,
// 60b), birds and their shadows (62, 62b), a cloud's shadow (63), light shafts indoors (67),
// torches (69), dead leaves (71), bats (72), slanted rain and its splashes (74)
// and the storm (66b). The mock-ups: x/studio-review/terrain/life_sky.py, life_v8.py,
// life_v9.py. One version of each map (user 2026-12-12): nothing here darkens or relights the
// map as a whole; a flash lasts a few frames, a shadow passes.

// ---------------------------------------------------------------- shared
// the 2x2 Bayer dither at density n/4 for screen row y, as a long (bit 31 the leftmost pixel x
// even), the scene's parity: the dots stay on the ground when the camera pans
// (a table of the four parities, read in place: the rotation by the camera's x parity was a
// 31-bit shift a call)
static const u32 SURF_BAY[5][2][2] = {
    { { 0, 0 }, { 0, 0 } },
    { { 0xAAAAAAAAUL, 0x55555555UL }, { 0, 0 } },
    { { 0xAAAAAAAAUL, 0x55555555UL }, { 0x55555555UL, 0xAAAAAAAAUL } },
    { { 0xFFFFFFFFUL, 0xFFFFFFFFUL }, { 0x55555555UL, 0xAAAAAAAAUL } },
    { { 0xFFFFFFFFUL, 0xFFFFFFFFUL }, { 0xFFFFFFFFUL, 0xFFFFFFFFUL } } };
#define surf_bayer(n, y) (SURF_BAY[n][((y) + st.camy) & 1][st.camx & 1])
#define SPAN_DARKEN 0
#define SPAN_LIGHTEN 1
#define SPAN_FLASH 2                     // the lightning: white but the darkest, which goes dark grey
#define SPAN_LIGHTEN2 3
#if SURF_USE(SURF_63) || SURF_USE(SURF_62B)
// THE RULE OF EVERY SHADOW (3DS 2bfbc13d, then the windmill, 2026-12-28): it falls on the map's own
// pixels, never on the void around it. The view's depth masks hold exactly the pixels the map
// drew, whatever its shape, its heights, the view or the camera, so SPAN_DARKEN is cut by them.
// (The map's ground diamond, lifted to its centre tile, was a guess: right on Gariland, off by
// seven levels at the windmill, whose centre stands on a wall.)
static u32 surf_land[RT_W / 32];         // the screen row's drawn pixels, where surf_land_row read them
static s16 surf_el, surf_er;             // the first and last pixel of the row's depth span, on screen
static void surf_land_row(s16 y, s16 x0, s16 x1)
{
    const u8 *t, *t2;
    u32 *o;
    u16 sx, w, n, sh = (u16)(st.camx & 15);
    s16 a;
    surf_el = RT_W; surf_er = -1;        // no such row: nothing drawn
    y = (s16)(y + st.camy);
    if ((u16)y >= SC_H || vbuf_rot != st.rot) return;
    DEPTH_ROW(y, t, sx, w);              // even spans
    a = (s16)(8 * sx - st.camx);
    if (x0 < a) x0 = a;
    if (x0 < 0) x0 = 0;
    a = (s16)(a + 8 * w - 1);
    if (x1 > a) x1 = a;
    if (x1 >= RT_W) x1 = RT_W - 1;
    if (x0 > x1) return;
    surf_el = x0; surf_er = x1;
    a = (s16)(x0 >> 5); n = (u16)((x1 >> 5) - a); o = surf_land + a;
    // Whole longs, past the span's ends too (still inside vbuf): surf_span stops at them
    t += DEPTH_STRIDE + (st.camx >> 4) * 2 + 4 * a; t2 = t + 2 * DEPTH_STRIDE;
#ifdef __m68k__
    asm volatile("1:\tmove.l\t(%0)+,%%d0\n\tor.l\t(%1)+,%%d0\n\tmove.w\t(%0),%%d1\n\tor.w\t(%1),%%d1\n"
        "\tlsl.l\t%4,%%d0\n\tswap\t%%d1\n\tclr.w\t%%d1\n\trol.l\t%4,%%d1\n\tor.w\t%%d1,%%d0\n"
        "\tmove.l\t%%d0,(%2)+\n\tdbra\t%3,1b\n"
        : "+a"(t), "+a"(t2), "+a"(o), "+d"(n) : "d"(sh) : "d0", "d1", "memory", "cc");
#else
    do {
        u32 k = RD32(t, 0) | RD32(t2, 0), v = (u32)(RD16(t, 2) | RD16(t2, 2)) << 16;
        *o++ = sh ? k << sh | v >> (32 - sh) : k;
        t += 4; t2 += 4;
    } while (n--);
#endif
}
#define SPAN_LAND(a) (surf_land + (a))
#define SPAN_CLIP(a, b) if (a < surf_el) a = surf_el; if (b > surf_er) b = surf_er
#else
#define SPAN_LAND(a) ((const u32 *)RT_NULL)
#define SPAN_CLIP(a, b)
#endif
// Row y's pixels x0..x1 (clipped) under the pattern p: a grey darker (on the map's pixels only:
// surf_land_row first) or lighter, a long at a time
static void surf_span(s16 y, s16 x0, s16 x1, u32 p, u8 op)
{
    u32 *PL, *PD, lm, rm;
    s16 a, b;
    if ((u16)y >= RT_H || !p) return;
    if (op == SPAN_DARKEN) { SPAN_CLIP(x0, x1); }
    if (x0 < 0) x0 = 0;
    if (x1 >= RT_W) x1 = RT_W - 1;
    if (x0 > x1) return;
    a = (s16)(x0 >> 5); b = (s16)(x1 >> 5);
    {
        u16 o = (u16)(SURF_SC_ROW(y) + 4 * a);
        PL = (u32 *)((u8 *)rt_light + o); PD = (u32 *)((u8 *)rt_dark + o);
    }
    lm = 0xFFFFFFFFUL >> (x0 & 31); rm = 0xFFFFFFFFUL << (31 - (x1 & 31));
#ifdef __m68k__
    {   // asm (the first long under lm, the last under rm; d0 the mask, d1 l, d2 d)
        u16 n = (u16)(b - a);
        const u32 *g = SPAN_LAND(a);
#define SURF_SPAN_ASM(OP) asm volatile( \
            "1:\tmove.l\t%5,%%d0\n\tand.l\t%2,%%d0\n\tmoveq\t#-1,%2\n\ttst.w\t%3\n\tbne.s\t2f\n\tand.l\t%6,%%d0\n2:" \
            OP "\tdbra\t%3,1b\n" \
            : "+a"(PL), "+a"(PD), "+d"(lm), "+d"(n), "+a"(g) : "d"(p), "d"(rm) : "d0", "d1", "d2", "memory", "cc")
        switch (op) {
        case SPAN_DARKEN:                // m &= the map; l ^= m & ~(l & d), d |= m & l
            SURF_SPAN_ASM("\tand.l\t(%4)+,%%d0\n"
                          "\tmove.l\t(%0),%%d1\n\tmove.l\t(%1),%%d2\n\tand.l\t%%d1,%%d2\n\tnot.l\t%%d2\n\tand.l\t%%d0,%%d2\n"
                          "\teor.l\t%%d2,(%0)+\n\tand.l\t%%d0,%%d1\n\tor.l\t%%d1,(%1)+\n"); break;
        case SPAN_LIGHTEN:               // l ^= m & (l | d), d &= ~(m & ~l)
            SURF_SPAN_ASM("\tmove.l\t(%0),%%d1\n\tmove.l\t(%1),%%d2\n\tor.l\t%%d1,%%d2\n\tand.l\t%%d0,%%d2\n\teor.l\t%%d2,(%0)+\n"
                          "\tnot.l\t%%d1\n\tand.l\t%%d0,%%d1\n\tnot.l\t%%d1\n\tand.l\t%%d1,(%1)+\n"); break;
        }
#undef SURF_SPAN_ASM
    }
#else
    for (; a <= b; a++, PL++, PD++) {    // (bitwise: the planes' byte order needs only m's)
        u32 m = p, l = *PL, d = *PD;
        m &= lm; lm = 0xFFFFFFFFUL;
        if (a == b) m &= rm;
        if (op == SPAN_DARKEN) m &= *SPAN_LAND(a);
        m = SURF_NAT(m);
        switch (op) {
        case SPAN_DARKEN:   *PL = (l & ~m) | ((~l | d) & m); *PD = d | (l & m); break;
        case SPAN_LIGHTEN:  *PL = (l & ~m) | (d & ~l & m); *PD = (d & ~m) | (d & l & m); break;
        case SPAN_LIGHTEN2: *PL = (l & ~m) | (d & l & m); *PD = d & ~m; break;
        default:            *PL = l & ~m; *PD = (d & ~m) | (d & l & m); break;
        }
    }
#endif
}
// the screen position of tile cell `cell`'s top (its stand), 0 when it has no tile
static u8 surf_cell_xy(u16 cell, s16 *x, s16 *y)
{
    s16 u, v;
    u16 node = node_at((s16)(cell % MAP_W), (s16)(cell / MAP_W), 0);
    if (node >= MAP_N) return 0;
    view_of(st.rot, (s16)(cell % MAP_W), (s16)(cell / MAP_W), &u, &v);
    *x = (s16)(scene_x(st.rot, u, v) - st.camx);
    *y = (s16)(scene_y(u, v) - map_tiles[node].stand * (HU / 2) - st.camy);
    return 1;
}
#define EACH_CELL(cells, c, x, y) for (c = 0; cells && c < cells[0]; c++) if (surf_cell_xy(RD16(cells, 1 + c), &x, &y))
// a pixel's grey at screen (x, y)
static u8 surf_get(s16 x, s16 y)
{
    u8 b = (u8)(0x80 >> (x & 7));
    const u8 *l = (const u8 *)rt_light + SURF_SC_ROW(y) + (x >> 3), *d = (const u8 *)rt_dark + SURF_SC_ROW(y) + (x >> 3);
    return (u8)(((*l & b) ? 1 : 0) | ((*d & b) ? 2 : 0));
}

#if SURF_USE(SURF_60) || SURF_USE(SURF_60B)
// 60 / 60b: a firefly glows slowly out of step (off, a spark, a lit cross with its halo), a
// dark ring keeping it readable on light ground; bobbing a pixel or two
static void surf_firefly(s16 x, s16 y, u16 t, u8 n)
{
    s8 g = SURF_SIN[(u8)(t * 8 / 15 + n * 23) & 63];
    if (g < 10) return;
    x = (s16)(x + (SURF_SIN[(u8)((t * 4 / 15 + n * 11 + 16) & 63)] >> 6));
    y = (s16)(y + (SURF_SIN[(u8)((t * 2 / 15 + n * 11) & 63)] * 3 >> 8));
    surf_spr((u8)(SHP_FIREFLY + (g >= 49)), x, y, RT_NULL);
}
#endif
#if SURF_USE(SURF_60)
static void fx_fireflies(Surf *s, u8 z, u16 t)
{
    u8 k;
    EACH_Z(z, k, 3) surf_firefly((s16)(ZX(z, k) + (s16)(k * 7 % 13) - 6), (s16)(ZY(z, k) - 3 - (s16)(k * 3 % 5)), t, k);
}
#endif
#if SURF_USE(SURF_60B)
static void fx_fireflies_cells(const u8 *cells, u16 t)
{
    u8 c;
    s16 x, y;
    EACH_CELL(cells, c, x, y) {
        surf_firefly((s16)(x + 6), (s16)(y - 4), t, (u8)(c * 2));
        surf_firefly((s16)(x - 7), (s16)(y + 2), t, (u8)(c * 2 + 1));
    }
}
#endif

#if SURF_USE(SURF_62) || SURF_USE(SURF_62B)
// 62 / 62b: a V of four birds crossing the sky once a loop, 62b with their shadow 50 px below,
// a dash a grey darker. They cross the MAP, not the screen (3DS 3aa78d4f, as the cloud's
// shadow): anchored in the scene, from left of the map's left corner to right of its right
// one, BIRD_UP px above the middle of its ground (lifted to its centre tile), so the camera
// pans past them and the battle's camera, which frames the map, sees them; a shadow falls
// only on the map's own pixels (surf_land_row).
#define BIRD_UP 40
static void fx_birds(u16 t, u8 shadows)
{
    u16 u = (u16)(t % 600), vw = st.rot & 1 ? MAP_H : MAP_W, vh = st.rot & 1 ? MAP_W : MAP_H, m;
    s16 lift, ty, by, lx, rx, ly;
    u8 k;
    if (u >= 240) return;
    m = node_at((s16)(MAP_W / 2), (s16)(MAP_H / 2), 0);
    lift = (s16)(m < MAP_N ? map_tiles[m].stand * (HU / 2) : 0);
    ty = (s16)(scene_y(0, 0) - lift);
    by = (s16)(scene_y((s16)vw, (s16)vh) - lift);
    lx = scene_x(st.rot, 0, (s16)vh); rx = scene_x(st.rot, (s16)vw, 0);
    if (lx > rx) { s16 z = lx; lx = rx; rx = z; }
    lx = (s16)(lx - 25 + (s16)((u32)u * (u16)(rx - lx + 50) / 240) - st.camx);
    ly = (s16)((ty + by) / 2 - BIRD_UP - (s16)(u / 24) - st.camy);
    for (k = 0; k < 4; k++) {
        s16 rank = (s16)((k + 1) >> 1), x = (s16)(lx - rank * 10), y = (s16)(ly + ((k & 1) ? 1 : -1) * rank * 4 + rank);
        if (shadows) {
            surf_land_row((s16)(y + 50), (s16)(x + 2), (s16)(x + 4));
            surf_span((s16)(y + 50), (s16)(x + 2), (s16)(x + 4), 0xFFFFFFFFUL, SPAN_DARKEN);
        }
        surf_spr((u8)(SHP_BIRD + ((t / 3 + k * 2) & 3) % 3), (s16)(x + 3), (s16)(y + 1), RT_NULL);
    }
}
#undef BIRD_UP
#endif

#if SURF_USE(SURF_63)
// 63: a cloud's shadow drifting across (30 s), a soft ellipse a sixth of the screen: its core a
// grey darker, its rim and fringe dithered, its heart a little deeper; frayed row by row.
// It crosses the MAP, not the screen: anchored in the scene (the camera pans past it) along the
// map's middle, each row cut to the map's own pixels (surf_land_row).
static void fx_cloud(u16 t)
{
    u16 u = (u16)(t % 900), vw = st.rot & 1 ? MAP_H : MAP_W, vh = st.rot & 1 ? MAP_W : MAP_H, m = node_at((s16)(MAP_W / 2), (s16)(MAP_H / 2), 0);
    s16 lift = (s16)(m < MAP_N ? map_tiles[m].stand * (HU / 2) : 0);
    s16 ty = (s16)(scene_y(0, 0) - lift), by = (s16)(scene_y((s16)vw, (s16)vh) - lift);
    s16 lx = scene_x(st.rot, 0, (s16)vh), rx = scene_x(st.rot, (s16)vw, 0), r;
    s16 cx, cy;
    if (lx > rx) { r = lx; lx = rx; rx = r; }
    cx = (s16)(lx - 40 + (s16)((u32)u * (u16)(rx - lx + 80) / 900) - st.camx);
    cy = (s16)((ty + by) / 2 - 15 + (s16)(u / 30) - st.camy);
    // half-widths of 34 sqrt(T^2 - (dy/16)^2) for T = 1.1, 0.95, 0.75, 0.55, dy = 0..17: the
    // mock-up's cloud at 80 % (45 rows were 113k a frame, ti-cycles 2026-12-12)
    static const u8 CHW[4][18] = {
        { 37, 37, 37, 37, 36, 36, 35, 34, 33, 32, 31, 29, 27, 25, 23, 20, 16, 10 },
        { 32, 32, 32, 32, 31, 31, 30, 29, 27, 26, 24, 22, 20, 17, 13, 5, 0, 0 },
        { 26, 25, 25, 25, 24, 23, 22, 21, 19, 17, 14, 10, 0, 0, 0, 0, 0, 0 },
        { 19, 19, 18, 18, 17, 15, 14, 11, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0 } };
    for (r = -17; r <= 17; r++) {
        s16 y = (s16)(cy + r), a = r < 0 ? (s16)-r : r, fr = (s16)(SURF_SIN[(u8)((y + st.camy) * 5 + (t >> 4)) & 63] >> 5);
        const u8 h0 = CHW[0][a], h1 = CHW[1][a], h2 = CHW[2][a], h3 = CHW[3][a];
        s16 c = (s16)(cx + fr);
        u32 b1, b2;
        if ((u16)y >= RT_H || !h0) continue;
        surf_land_row(y, (s16)(c - h0), (s16)(c + h0));
        b1 = surf_bayer(1, y); b2 = surf_bayer(2, y);
        // a grey darker over the fringe's dots, the rim's that are not the fringe's and the
        // core's that are not the rim's: three disjoint sets (b1 within b2), so three spans of
        // which a row draws two (b1 is empty on odd rows, b2 & ~b1 on even ones), not six;
        // the heart a second grey on b1's quarter (was b2's half)
        surf_span(y, (s16)(c - h0), (s16)(c + h0), b1, SPAN_DARKEN);
        if (h1) surf_span(y, (s16)(c - h1), (s16)(c + h1), b2 & ~b1, SPAN_DARKEN);
        if (h2) surf_span(y, (s16)(c - h2), (s16)(c + h2), ~b2, SPAN_DARKEN);
        if (h3) surf_span(y, (s16)(c - h3), (s16)(c + h3), b1, SPAN_DARKEN);
    }
}
#endif

#if SURF_USE(SURF_67) || SURF_USE(SURF_69)
// The long at word-aligned l / d lightened under a, then under b (big-endian masks, each pixel a
// level lighter per mask): two spans' work in one read and one write of each plane
static void surf_lt2(u8 *l, u8 *d, u32 a, u32 b)
{
#ifdef __m68k__
    asm volatile(                        // for each mask m: l ^= m & (l | d), d &= l | ~m (l before)
        "\tmove.l\t(%0),%%d0\n\tmove.l\t(%1),%%d1\n"
        "\tmove.l\t%%d0,%%d2\n\tor.l\t%%d1,%%d2\n\tand.l\t%2,%%d2\n\tnot.l\t%2\n\tor.l\t%%d0,%2\n\tand.l\t%2,%%d1\n\teor.l\t%%d2,%%d0\n"
        "\tmove.l\t%%d0,%%d2\n\tor.l\t%%d1,%%d2\n\tand.l\t%3,%%d2\n\tnot.l\t%3\n\tor.l\t%%d0,%3\n\tand.l\t%3,%%d1\n\teor.l\t%%d2,%%d0\n"
        "\tmove.l\t%%d0,(%0)\n\tmove.l\t%%d1,(%1)\n"
        : "+a"(l), "+a"(d), "+d"(a), "+d"(b) : : "d0", "d1", "d2", "memory", "cc");
#else
    u32 L, D, m;
    memcpy(&L, l, 4); memcpy(&D, d, 4);
    m = SURF_NAT(a); { u32 t = m & (L | D); D &= L | ~m; L ^= t; }
    m = SURF_NAT(b); { u32 t = m & (L | D); D &= L | ~m; L ^= t; }
    memcpy(l, &L, 4); memcpy(d, &D, 4);
#endif
}
#endif
#if SURF_USE(SURF_67)
// 67: two slanted shafts of light from the windows (a tile cell marks the window wall: the
// first shaft's top), breathing slowly; dust motes float in them. Degraded after three passes
// (three shafts 48 rows long cost ~112k a window): two shafts 36 rows long
static void fx_shafts(const u8 *cells, u16 t)
{
    static const s8 X0[2] = { 0, 24 }, WD[2] = { 9, 10 };
    u8 c, k, n = (u8)(SURF_SIN[(u8)(t * 4 / 45) & 63] > -38 ? 3 : 2);
    u16 t20 = (u16)(t / 20), t6 = (u16)(t / 6);
    s16 x, y, r;
    EACH_CELL(cells, c, x, y) for (k = 0; k < 2; k++) {
        // a shaft 36 rows long (toward the floor), its slope 11/10 stepped a row at a time; the edges'
        // and the body's quarter-lighter one span, then the body's own (was four spans a row
        // down to the screen's bottom: 1.2M cycles with three windows)
        s16 h = (s16)(WD[k] >> 1), top = (s16)(y + 6), end = (s16)(y + 6 + 36), m;
        u32 e0 = (u32)(0xFFFFFFFFUL << (27 - 2 * h)), b0 = (u32)(0xFFFFFFFFUL << (31 - 2 * h)) >> 2;   // edges+body, body
        u8 q;
        if (top < 0) top = 0;
        if (end > RT_H) end = RT_H;
        SZB(60);
        m = (s16)(x + X0[k] + ((top - y) * 11) / 10); q = (u8)(((top - y) * 11) % 10);
        for (r = top; r < end; r++) {
            s16 xl = (s16)(m - h - 2);
            if (xl >= RT_W) break;
            if (xl > -32) {              // the whole row in one long: from xl's word, or the
                u16 o = SURF_SC_ROW(r);  // screen's first or last long, the masks shifted out
                u32 me = e0, mb = b0;
                if (xl < 0) { me <<= -xl; mb <<= -xl; }
                else if (xl > RT_W - 32) { o += (RT_W - 32) / 8; me >>= xl - (RT_W - 32); mb >>= xl - (RT_W - 32); }
                else { o += (u16)xl >> 4 << 1; me >>= xl & 15; mb >>= xl & 15; }
                surf_lt2((u8 *)rt_light + o, (u8 *)rt_dark + o, me & surf_bayer(1, r), mb & surf_bayer(n, r));
            }
            m++; if (++q >= 10) { q = 0; m++; }
        }
        SZE(60); SZB(61);
        for (r = 0; r < 6; r++) {        // the motes, slowly drifting, blinking now and then
            u16 a = (u16)(k * 8 + r);
            s16 my = (s16)(y + 10 + (s16)((a * 37 + t20) & 31)), mx = (s16)(x + X0[k] + (((my - y) * 141) >> 7) + (s16)(a * 5 & 7) - 4 + (SURF_SIN[(u8)(t6 + a * 9) & 63] >> 6));
            if ((u16)mx < RT_W && (u16)my < RT_H && ((t / 8 + a * 7) & 3)) surf_px(mx, my, (u8)(surf_get(mx, my) >= 1 ? 0 : 1));
        }
        SZE(61);
    }
}
#endif

#if SURF_USE(SURF_69)
// 69: torches on the walls (tile cells): a flame flickering through three shapes over its
// bracket, a dithered halo that pulses and now and then jumps -- for maps ripped dark
static void fx_torches(const u8 *cells, u16 t)
{
    u8 c;
    s16 x, y, r;
    // the halo's half-widths for R = 6, 7, 8 and |dy| = 0..R: h^2 + dy^2 < R^2 (a quarter
    // lighter), 25 (h^2 + dy^2) < 9 R^2 (half: 0.6 R) -- were two while loops of products a row
    static const u8 TORCH_H[3][9] = { { 5, 5, 5, 5, 4, 3, 0 }, { 6, 6, 6, 6, 5, 4, 3, 0 }, { 7, 7, 7, 7, 6, 6, 5, 3, 0 } },
                    TORCH_H2[3][9] = { { 3, 3, 2, 1 }, { 4, 4, 3, 2, 1 }, { 4, 4, 4, 3, 2 } };
    SZB(57);
    EACH_CELL(cells, c, x, y) {
        s16 fx = x, fy = (s16)(y - 14), R = (s16)(7 + (SURF_SIN[(u8)((t * 3) / 2 + c * 20) & 63] >> 7) + ((t + c * 5) % 11 == 0));
        const u8 *th = TORCH_H[R - 6], *th2 = TORCH_H2[R - 6];
        SZE(57); SZB(55);
        for (r = (s16)-R; r <= R; r++) {   // the halo: a quarter lighter out to R, half to 0.6 R
            s16 a = r < 0 ? (s16)-r : r, h = th[a], h2 = th2[a], yy = (s16)(fy - 2 + r), xl = (s16)(fx - 8);
            if ((u16)yy >= RT_H) continue;
            if (xl >= 0 && xl <= RT_W - 32) {   // 17 px from xl's word: one long, both levels
                u16 o = (u16)(SURF_SC_ROW(yy) + ((u16)xl >> 4 << 1));
                u8 sh = (u8)(xl & 15);
                u32 m1 = (u32)(0xFFFFFFFFUL << (31 - 2 * h)) >> (8 - h + sh), m2 = h2 ? (u32)(0xFFFFFFFFUL << (31 - 2 * h2)) >> (8 - h2 + sh) : 0;
                surf_lt2((u8 *)rt_light + o, (u8 *)rt_dark + o, m1 & surf_bayer(1, yy), m2 & surf_bayer(2, yy));
            } else {
                surf_span(yy, (s16)(fx - h), (s16)(fx + h), surf_bayer(1, yy), SPAN_LIGHTEN);
                if (h2) surf_span(yy, (s16)(fx - h2), (s16)(fx + h2), surf_bayer(2, yy), SPAN_LIGHTEN);
            }
        }
        SZE(55); SZB(56);
        surf_spr((u8)(SHP_FLAME + (t / 4 + c) % 3), fx, fy, RT_NULL);
        SZE(56); SZB(57);
    }
    SZE(57);
}
#endif

#if SURF_USE(SURF_71)
// 71: dead leaves falling from the screen's top onto the ground's anchors, swinging and
// turning, lying a while, then fading
static void fx_fall_leaves(Surf *s, u8 z, u16 t)
{
    u8 k;
    for (k = 0; k < 16 && ZN(z); k++) {
        u8 a = (u8)((k * 7) % ZN(z));
        u16 fall = (u16)(100 + (k * 13) % 40), u = (u16)((t + 480 - (k * 31) % 480) % 480);
        s16 x1 = (s16)(ZX(z, a) + (s16)(k * 5 % 17) - 8), y1 = ZY(z, a), x;
        u8 ph = (u8)(k * 41);
        if ((u16)(x1 + 10) > RT_W + 20 || (u16)y1 >= RT_H) continue;
        if (u < fall) {
            u8 i = (u8)((u * 64 / 46 + ph) & 63);
            s8 cv = SURF_SIN[(u8)(i + 16) & 63];
            u8 turn = (u8)((cv < 0 ? -cv : cv) * 3 >> 7);
            x = (s16)(x1 + (SURF_SIN[i] * 6 >> 7));
            surf_spr((u8)(SHP_FLEAF + (turn > 2 ? 2 : turn)), x, (s16)(-4 + (s16)((s32)(y1 + 4) * u / fall)), RT_NULL);
        } else if (u < fall + 60) {
            x = (s16)(x1 + (SURF_SIN[(u8)((fall * 64 / 46 + ph) & 63)] * 6 >> 7));
            surf_spr((u8)(SHP_FLEAF + 3 + (u >= fall + 45)), x, y1, RT_NULL);
        }
    }
}
#endif

#if SURF_USE(SURF_72)
// 72: four bats circling a roost (the first tile cell), the jerky flight of a bat
static void fx_bats(const u8 *cells, u16 t)
{
    s16 rx, ry;
    u8 k;
    if (!cells || !cells[0] || !surf_cell_xy(RD16(cells, 1), &rx, &ry)) return;
    ry = (s16)(ry - 12);
    for (k = 0; k < 4; k++) {
        u8 a = (u8)((u32)t * 64 / (70 + 13 * k) + k * 17);
        s16 jit = (s16)((SURF_SIN[(u8)(t * 15 / 4 + k * 51) & 63] * 3 + SURF_SIN[(u8)(t * 37 / 4 + k * 10) & 63] * 2) >> 7);
        s16 y = (s16)(ry + (SURF_SIN[(u8)(2 * a + k * 10) & 63] * 9 >> 7) + jit * 3 / 5);
        s16 x = (s16)(rx + (SURF_SIN[a & 63] * (26 + 6 * k) >> 7) + jit);
        surf_spr((u8)(SHP_BAT + ((t / 2 + k) & 1)), x, y, RT_NULL);
    }
}
#endif

#if SURF_USE(SURF_66B)
// 66b's rain (74 alone was removed 2026-12-15): rain falling slightly slanted (four-pixel streaks, a pixel left every two rows, grey by
// the ground's shade) that splashes in crowns on the ground's anchors: a dot, a crown, wider,
// white drops over a dark foot
static void fx_splash(Surf *s, u8 z, u16 t)
{
    u8 k, n = ZN(z), every = surf_pm;
    if (!n) return;
    // a drop's period 16 frames (was 14..21: three divisions and two modulos a drop, 60k a
    // frame), its phase by k; its anchor by a product, not a modulo
    for (k = 0; k < 48; k = (u8)(k + every)) {
        u16 v = (u16)(t + k * 7), u = v & 15, cyc = v >> 4;
        u8 a = (u8)(((u16)(u8)(k * 3 + cyc * 97) * n) >> 8);
        s16 x1 = (s16)(ZX(z, a) + (s16)((cyc * 7 + k) & 15) - 8), y1 = (s16)(ZY(z, a) + (s16)((cyc * 3 + k) & 7) - 4);
        if ((u16)(x1 + 8) > RT_W + 16 || (u16)y1 >= RT_H + 8) continue;
        if (u < 8) {                     // the streak: four pixels up, one left every two;
            // a pixel white or light grey goes dark grey, a darker one light grey (d -> l, ~d -> d)
            s16 y = (s16)(y1 - (8 - (s16)u) * 5), x = (s16)(x1 - (8 - (s16)u)), j;
            for (j = 0; j < 4; j++) {
                s16 yy = (s16)(y - j), xx = (s16)(x - (j >> 1));
                if ((u16)xx < RT_W && (u16)yy < RT_H) {
                    u16 o = (u16)(SURF_SC_ROW(yy) + (xx >> 3));
                    u8 *l = (u8 *)rt_light + o, *d = (u8 *)rt_dark + o, b = (u8)(0x80 >> (xx & 7));
                    if (*d & b) { *l |= b; *d &= (u8)~b; } else { *l &= (u8)~b; *d |= b; }
                }
            }
        } else if (u < 11) {
            static const s8 CR[3][3] = { { 0, 0, 0 }, { -1, 1, 1 }, { -2, 2, 2 } };
            u8 w = (u8)(u - 8), i;
            s16 yc = (s16)(y1 - (w > 0));
            for (i = 0; i < (w ? 2 : 1); i++) {
                s16 xx = (s16)(x1 + CR[w][i]);
                surf_px(xx, (s16)(yc + 1), 3);
                surf_px(xx, yc, 0);
            }
            if (w == 1) { surf_px(x1, (s16)(y1 - 3), 0); surf_px(x1, (s16)(y1 - 2), 3); }
        }
    }
}
#endif

#if SURF_USE(SURF_66B)
// 66b: 74's rain, and once every thirty seconds the lightning: the screen white but its darkest
// (dark grey), the bolt, a fade back in two steps, a second flicker
static const s8 SURF_BOLT[][2] = SURF_BOLT_PTS;
// the bolt's segments, two pixels wide, stepped in 8.8 (a division a segment, not two a pixel)
static void surf_line2(s16 x0, s16 y0, s16 x1, s16 y1)
{
    s16 n = (s16)(ABS16(x1 - x0) > ABS16(y1 - y0) ? ABS16(x1 - x0) : ABS16(y1 - y0)), i;
    s16 dx = n ? (s16)(((x1 - x0) << 8) / n) : 0, dy = n ? (s16)(((y1 - y0) << 8) / n) : 0;
    s16 x = (s16)((x0 << 8) + 128), y = (s16)((y0 << 8) + 128);
    for (i = 0; i <= n; i++, x = (s16)(x + dx), y = (s16)(y + dy)) {
        surf_px((s16)(x >> 8), (s16)(y >> 8), 3); surf_px((s16)((x >> 8) + 1), (s16)(y >> 8), 3);
    }
}
// The whole screen at once (the flash, a fade step): five longs a row, no span to set up
// (100 spans were 95k a flash frame, ti-cycles 2026-12-12)
static void surf_full(u8 op)
{
    u8 *l = (u8 *)rt_light, *d = (u8 *)rt_dark;
#ifdef __m68k__
    u16 n = RT_H - 1;
#define SURF_FULL_ASM(OP) asm volatile("1:\tmoveq\t#4,%%d2\n2:" OP "\tdbra\t%%d2,2b\n" \
        "\tlea\t30-20(%0),%0\n\tlea\t30-20(%1),%1\n\tdbra\t%2,1b\n" \
        : "+a"(l), "+a"(d), "+d"(n) : : "d0", "d1", "d2", "d3", "memory", "cc")
    if (op == SPAN_FLASH)                // white but the darkest: d &= l, l = 0
        SURF_FULL_ASM("\tmove.l\t(%0),%%d0\n\tand.l\t%%d0,(%1)+\n\tclr.l\t(%0)+\n");
    else if (op == SPAN_LIGHTEN2)        // two levels: l &= d, d = 0
        SURF_FULL_ASM("\tmove.l\t(%1),%%d0\n\tand.l\t%%d0,(%0)+\n\tclr.l\t(%1)+\n");
    else                                 // one level: l = d & ~l, d &= l
        SURF_FULL_ASM("\tmove.l\t(%0),%%d0\n\tmove.l\t(%1),%%d1\n\tmove.l\t%%d0,%%d3\n\tnot.l\t%%d3\n"
                      "\tand.l\t%%d1,%%d3\n\tand.l\t%%d0,%%d1\n\tmove.l\t%%d3,(%0)+\n\tmove.l\t%%d1,(%1)+\n");
#undef SURF_FULL_ASM
#else
    u16 r, k;
    for (r = 0; r < RT_H; r++, l += RT_PBYTES, d += RT_PBYTES)
        for (k = 0; k < RT_W / 8; k++) {
            u8 L = l[k], D = d[k];
            if (op == SPAN_FLASH) { d[k] = (u8)(D & L); l[k] = 0; }
            else if (op == SPAN_LIGHTEN2) { l[k] = (u8)(L & D); d[k] = 0; }
            else { l[k] = (u8)(D & ~L); d[k] = (u8)(D & L); }
        }
#endif
}
static void fx_storm(Surf *s, u8 z, u16 t)
{
    u16 u = (u16)(t % 900);
    u8 i;
    if (u < 2 || u == 10) {              // the flash hides the rain: not drawn under it
        surf_full(SPAN_FLASH);
        if (u < 2) {
            for (i = 0; i + 1 < SURF_BOLT_MAIN; i++)
                surf_line2(SURF_BOLT[i][0], SURF_BOLT[i][1], SURF_BOLT[i + 1][0], SURF_BOLT[i + 1][1]);
            for (i = SURF_BOLT_MAIN; i + 1 < (u8)(sizeof SURF_BOLT / 2); i++)
                surf_line2(SURF_BOLT[i][0], SURF_BOLT[i][1], SURF_BOLT[i + 1][0], SURF_BOLT[i + 1][1]);
        }
        return;
    }
    fx_splash(s, z, t);
    if ((u >= 2 && u < 6) || (u >= 11 && u < 13)) surf_full(u < 4 ? SPAN_LIGHTEN2 : SPAN_LIGHTEN);
}
#endif

#if SURF_USE(SURF_65) || SURF_USE(SURF_65B)
// 65 / 65b: the walking unit's last three steps (two a tile), kept where its feet were in the
// scene: in the water a ring spreading from each (65), on dry ground two puffs rising and
// thinning (65b) -- life_v8.py t_rings, t_dust. A few hundred cycles: three shapes at most.
#ifndef unit_feet                       // (a module reaches the resident's through M)
static Feet unit_feet(u8 rot, u8 i);
#endif
static s16 step_x[3], step_y[3];
static u16 step_t[3];
static u8 step_ok, step_i, step_key = 0xFF, step_rot = 0xFF;
static void fx_steps(Surf *s, u16 t, u8 dust)
{
    u8 k;
    if (step_rot != st.rot) { step_rot = st.rot; step_ok = 0; }
    if (st.mode == M_WALK) {
        u8 sk = (u8)(st.path_i * 2 + (st.walk_t >= (WALK_FRAMES + 1) / 2));
        if (sk != step_key) {            // a foot down: on its ground (water for 65, dry for 65b)
            step_key = sk;
            if (!unit_in_water(st.sel) == dust) {
                Feet f = unit_feet(st.rot, st.sel);
                step_i = (u8)(step_i == 2 ? 0 : step_i + 1);
                step_x[step_i] = f.x; step_y[step_i] = (s16)(f.y - 1); step_t[step_i] = t;
                step_ok |= (u8)(1 << step_i);
            }
        }
    } else step_key = 0xFF;
    for (k = 0; k < 3; k++) {
        u16 a = (u16)(t - step_t[k]);
        s16 x = (s16)(step_x[k] - st.camx), y = (s16)(step_y[k] - st.camy);
        if (!(step_ok >> k & 1)) continue;
        if (a >= 26) { step_ok &= (u8)~(1 << k); continue; }
#if SURF_USE(SURF_65)
        if (!dust) {                     // r 1..5 over 26 frames, grey once past 14
            u8 r = (u8)(1 + (a * 5 >> 5));
            surf_mspr(s, (u8)(SHP_RING + 2 * r + (a >= 14)), x, y);
        }
#endif
#if SURF_USE(SURF_65B)
        if (dust && a < 24) {            // two puffs either side, drifting up and apart
            u8 g = (u8)(a * 11 >> 6);
            s16 up = (s16)(a * 3 >> 4), out = (s16)(3 + (a >> 3));
            surf_spr((u8)(SHP_DUST + g), (s16)(x - out), (s16)(y - 1 - up), RT_NULL);
            surf_spr((u8)(SHP_DUST + g), (s16)(x + out), (s16)(y - up - (a > 6)), RT_NULL);
        }
#endif
    }
}
#endif

#if SURF_USE(SURF_68B)
// 68b: crows perched on the scenery's tips (tile cells: the Studio's highest), hopping now
// and then, turning their heads; a unit within 28 px (the ground 2:1) and each crow near it
// takes off after its own short delay, flying off to its side out of the view; back once
// every unit has stayed past 40 px for 40 frames, a long glide, wings up the last frames --
// crows_v2.py. The units' feet one frame in four, then a few compares a crow.
#define CROW_MAX 6
static u8 crow_st[CROW_MAX], crow_calm[CROW_MAX];   // 0 perched, 1 waiting, 2 off, 3 away, 4 in
static u16 crow_t[CROW_MAX];
static s16 crow_d[CROW_MAX];            // each crow's nearest unit, measured one frame in four
static u8 crow_tick;
static void fx_crows(const u8 *cells, u16 t)
{
    s16 ux[UNIT_CAPACITY], uy[UNIT_CAPACITY], x, y;
    u8 c, i, nu = 0, fresh = !(crow_tick++ & 3);   // (the feet and the distances were ~10k a
    if (fresh)                                      // frame on Orbonne, 2026-12-16)
        for (i = 0; i < UNIT_CAPACITY; i++) {
            Feet f;
            if (st.unit[i].x >= MAP_W || st.unit[i].z >= MAP_H) continue;
            f = unit_feet(st.rot, i);
            ux[nu] = (s16)(f.x - st.camx); uy[nu] = (s16)(f.y - st.camy); nu++;
        }
    EACH_CELL(cells, c, x, y) {
        u8 *cs = &crow_st[c], k;
        s16 d = 0x7FFF, age, side = x < RT_W / 2 ? -1 : 1;
        if (c >= CROW_MAX) break;
        if (fresh) {
            for (k = 0; k < nu; k++) {   // the nearest unit, |dy| + |dx| / 2 at most 1.5 x hypot
                s16 a = ABS16(uy[k] - y), b = (s16)(ABS16(ux[k] - x) >> 1), e = a > b ? (s16)(a + (b >> 1)) : (s16)(b + (a >> 1));
                if (e < d) d = e;
            }
            crow_d[c] = d;
        } else d = crow_d[c];
        if (*cs == 0 && d < 28) { *cs = 1; crow_t[c] = (u16)(t + 2 + 3 * c); }
        if (*cs == 1 && (s16)(t - crow_t[c]) >= 0) { *cs = 2; crow_t[c] = t; }
        age = (s16)(t - crow_t[c]);
        if (*cs == 2 && age >= 30) { *cs = 3; crow_calm[c] = 0; }
        if (*cs == 3) {
            crow_calm[c] = (u8)(d >= 40 ? (crow_calm[c] < 255 ? crow_calm[c] + 1 : 255) : 0);
            if (crow_calm[c] >= 40 + 6 * c) { *cs = 4; crow_t[c] = t; age = 0; }
        }
        if (*cs == 4 && age >= 44) *cs = 0;
        if (*cs == 2 || *cs == 4) {      // flying: slow off the perch, a long glide back in
            s16 g = *cs == 2 ? (s16)(age * 273 >> 5) : (s16)(256 - (age * 93 >> 4)), f;
            if (g < 0) g = 0;
            f = *cs == 2 ? (s16)(g * g >> 8) : (s16)((g + (g * g >> 8)) >> 1);
            if (*cs == 4 && age >= 40) { surf_spr((u8)(SHP_CROW + (side > 0)), x, (s16)(y - 3), RT_NULL); continue; }
            surf_spr((u8)(SHP_BIRD + (age / (*cs == 2 ? 2 : 4)) % 3),
                     (s16)(x + side * (f * 50 >> 8)), (s16)(y - 4 - (s16)((s32)f * (y + 12) >> 8)), RT_NULL);
            continue;
        }
        if (*cs == 3) continue;
        surf_spr((u8)(SHP_CROW + (u8)(((t + c * 53) / 70) & 1)), x,
                 (s16)(y - 3 - (*cs == 0 && (t + c * 37) % 110 < 4)), RT_NULL);
    }
}
#endif

