// The surface effects' kernels and effects (surface.inc; campaign/SURFACE_FX.md).
// x/fxbench/opt2.inc's, measured under ti-cycles, moved to the game's planes: the screen's
// two planes apart (rt_light, rt_dark, 30-byte rows), the masks as planes of 20-byte rows.
// Textures and anchors are tied to the scene, not the screen: a tile's row and shift take
// the camera in, a particle stands on a tile, so nothing slides when the camera pans.

#define SURF_SC_ROW(y) ((u16)(y) * RT_PBYTES)
// (SURF_NAT: surface.inc, where the water plane is cut)

// ---------------------------------------------------------------- a mask's longs
// For each long of the screen under a non-empty long of the mask: pl, pd the screen's
// light and dark longs, m the mask, y the screen row; ROW runs once a row.
#define SURF_SPAN(mask, ya, yb, ROW, ...) do { \
    u8 y = (u8)(ya); const u8 *mk_ = (mask) + (u16)y * SURF_PB; \
    u8 *l_ = (u8 *)rt_light + SURF_SC_ROW(y), *d_ = (u8 *)rt_dark + SURF_SC_ROW(y); \
    for (; y < (u8)(yb); y++, mk_ += SURF_PB, l_ += RT_PBYTES, d_ += RT_PBYTES) { \
        const PlaneWord *k_ = (const PlaneWord *)mk_; PlaneWord *pl = (PlaneWord *)l_, *pd = (PlaneWord *)d_; u8 c_; \
        if (!(k_[0] | k_[1] | k_[2] | k_[3] | k_[4])) continue; \
        ROW; \
        for (c_ = 0; c_ < 5; c_++, pl++, pd++) { u32 m = k_[c_]; if (m) { __VA_ARGS__ } } \
    } } while (0)

// a tile's 32 row words rotated once when its shift changes (opt2.inc rot_tile)
typedef struct { const u32 *src; u16 sx; u32 row[32]; } SurfRot;
static SurfRot surf_ra, surf_rb;
static u32 surf_rol(u32 w, u16 n)
{
    n &= 31;
    if (n & 16) w = (w << 16) | (w >> 16);
    n &= 15;
    return n ? (w << n) | (w >> (32 - n)) : w;
}
static const u32 *surf_rot(SurfRot *c, const u32 *tile, u16 sx)
{
    sx &= 31;
    if (c->src != tile || c->sx != sx) {
        const u32 *s = tile; u32 *d = c->row; u16 i = 32;
        c->src = tile; c->sx = sx;
        do *d++ = SURF_NAT(surf_rol(*s++, sx)); while (--i);
    }
    return c->row;
}

// The ops, as opt2.inc's kernels: white, two-level (white / light grey), veil (towards light
// grey), lighten (a level lighter), darken (a level darker), all under mask & tile.
#define OP_WHITE 0
#define OP_VEIL 1
#define OP_LIGHTEN 2
#define OP_DARKEN 3
// k_tile in 68000 on the TI (2026-12-15, the >70k effects' pass 1: the C beside
// them on the PC, the capacity carrier's TI checksum unchanged): the row loop and the five
// longs in registers, the tile row a table index, an empty mask long skipped.
#if defined(__m68k__) && RT_PBYTES - SURF_PB == 10
// a mask long: d0 = m & w (the tile's row in d4), the screen's light long at (a1), dark at (a2)
#define KT_LONG(OPS) "\tmove.l\t(%%a0)+,%%d0\n\tand.l\t%%d4,%%d0\n\tbeq.s\t3f\n" OPS "3:\taddq.l\t#4,%%a1\n\taddq.l\t#4,%%a2\n"
#define KT_WHITE KT_LONG("\tnot.l\t%%d0\n\tand.l\t%%d0,(%%a1)\n\tand.l\t%%d0,(%%a2)\n")
// veil: l |= a & ~(l & d); d &= l | ~a
#define KT_VEIL KT_LONG("\tmove.l\t(%%a1),%%d1\n\tmove.l\t%%d1,%%d5\n\tand.l\t(%%a2),%%d5\n\tnot.l\t%%d5\n" \
                        "\tand.l\t%%d0,%%d5\n\tor.l\t%%d5,(%%a1)\n\tnot.l\t%%d0\n\tor.l\t%%d1,%%d0\n\tand.l\t%%d0,(%%a2)\n")
// lighten: l = (l & ~a) | (d & ~l & a); d &= l | ~a
#define KT_LIGHTEN KT_LONG("\tmove.l\t(%%a1),%%d1\n\tmove.l\t%%d1,%%d5\n\tnot.l\t%%d5\n\tand.l\t(%%a2),%%d5\n" \
                           "\tand.l\t%%d0,%%d5\n\tnot.l\t%%d0\n\tmove.l\t%%d0,%%d6\n\tand.l\t%%d1,%%d6\n\tor.l\t%%d5,%%d6\n" \
                           "\tmove.l\t%%d6,(%%a1)\n\tor.l\t%%d1,%%d0\n\tand.l\t%%d0,(%%a2)\n")
// darken: l ^= a & ~(l & d); d |= a & l
#define KT_DARKEN KT_LONG("\tmove.l\t(%%a1),%%d1\n\tmove.l\t%%d1,%%d5\n\tand.l\t(%%a2),%%d5\n\tnot.l\t%%d5\n" \
                          "\tand.l\t%%d0,%%d5\n\teor.l\t%%d5,(%%a1)\n\tand.l\t%%d1,%%d0\n\tor.l\t%%d0,(%%a2)\n")
#define KT_ROWS(L) "1:\tmove.l\t0(%%a3,%%d3.w),%%d4\n\taddq.w\t#4,%%d3\n\tand.w\t#124,%%d3\n\ttst.l\t%%d4\n\tbeq\t2f\n" \
                   L L L L L "\tlea\t10(%%a1),%%a1\n\tlea\t10(%%a2),%%a2\n\tdbra\t%%d2,1b\n\tbra\t4f\n" \
                   "2:\tlea\t20(%%a0),%%a0\n\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d2,1b\n4:\n"
#define KT_RUN(L) asm volatile(KT_ROWS(L) : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2), "+d"(d3) : "a"(a3) \
                               : "d0", "d1", "d4", "d5", "d6", "memory", "cc")
static void __attribute__((noinline)) k_tile(const u8 *mask, u8 y0, u8 y1, const u32 *tile, u16 vy, u16 sx, u8 op)
{
    register const u32 *a3 asm("%a3") = surf_rot(&surf_ra, tile, (u16)(sx + st.camx));
    register const u8 *a0 asm("%a0") = mask + (u16)y0 * SURF_PB;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register u16 d2 asm("%d2") = (u16)(y1 - y0 - 1);
    register u16 d3 asm("%d3") = (u16)(((u16)(y0 + vy + st.camy) & 31) << 2);
    if (y0 >= y1) return;
    switch (op) {
    case OP_WHITE: KT_RUN(KT_WHITE); break;
    case OP_VEIL: KT_RUN(KT_VEIL); break;
    case OP_LIGHTEN: KT_RUN(KT_LIGHTEN); break;
    default: KT_RUN(KT_DARKEN);
    }
}
#else
static void k_tile(const u8 *mask, u8 y0, u8 y1, const u32 *tile, u16 vy, u16 sx, u8 op)
{
    const u32 *rt = surf_rot(&surf_ra, tile, (u16)(sx + st.camx));
    u16 ty = (u16)(vy + st.camy);
    u32 w = 0;
    switch (op) {
    case OP_WHITE:
        SURF_SPAN(mask, y0, y1, w = rt[(y + ty) & 31], { u32 a = ~(m & w); *pl &= a; *pd &= a; });
        break;
    case OP_VEIL:
        SURF_SPAN(mask, y0, y1, w = rt[(y + ty) & 31],
                  { u32 a = m & w, l = *pl, d = *pd; *pl = l | (a & ~(l & d)); *pd = d & (l | ~a); });
        break;
    case OP_LIGHTEN:
        SURF_SPAN(mask, y0, y1, w = rt[(y + ty) & 31],
                  { u32 a = m & w, l = *pl, d = *pd; *pl = (l & ~a) | (d & ~l & a); *pd = d & (l | ~a); });
        break;
    default:
        SURF_SPAN(mask, y0, y1, w = rt[(y + ty) & 31],
                  { u32 a = m & w, l = *pl, d = *pd; *pl = l ^ (a & ~(l & d)); *pd = d | (a & l); });
    }
}
#endif
// THE SCALES (1, and dithered on 11): the mock-up's own pattern (user 2026-12-27: "ecailles
// vivantes est mal rendu"; it was one word repeated on every row, vertical stripes): Lenalia's
// 24 x 12 tile (look.py SCALES), a pixel to the left one time in two (12 frames) and a sixth of
// its right edges gone white in turn (8 frames). surf_sc[p][r]: row r's white pixels from the
// screen's column 16 p on (24 = three bytes: a long is the row's bytes from p on), 36 deep so
// a tile's rows never wrap; made again when the phase or the camera's column changes.
#if SURF_USE(SURF_1) || SURF_USE(SURF_11)
static u32 surf_sc[3][36];
static u16 surf_sck = 0xFFFF;
static void surf_scales(u16 t, u8 dither)
{
    u16 c = (u16)st.camx % 24, two = (u16)(t / 12) & 1, k = (u16)(t >> 3) % 6, y, now = (u16)(c | two << 5 | k << 6 | dither << 9);
    if (now == surf_sck) return;
    surf_sck = now;
    for (y = 0; y < 12; y++) {
        u32 v = SURF_SCALES[y], n = (v << 1 | v >> 23) & 0xFFFFFFUL, w;   // bit 23 the leftmost column
        u16 g = (u16)(12 - (y >> 1) - k) % 6;
        w = (two ? n : v) & ~(v & ~n & (0xF00000UL >> (4 * g)));
        w = dither ? w & (y & 1 ? 0x555555UL : 0xAAAAAAUL) : ~w & 0xFFFFFFUL;
        w = (w << c | w >> (24 - c)) & 0xFFFFFFUL;
        surf_sc[0][y] = surf_sc[0][y + 12] = surf_sc[0][y + 24] = SURF_NAT(w << 8 | w >> 16);
        surf_sc[1][y] = surf_sc[1][y + 12] = surf_sc[1][y + 24] = SURF_NAT(w << 24 | w);
        surf_sc[2][y] = surf_sc[2][y + 12] = surf_sc[2][y + 24] = SURF_NAT(w << 16 | w >> 8);
    }
}
// white through the water plane
static void __attribute__((noinline)) k_scales(const u8 *mask, u8 y0, u8 y1)
{
#if defined(__m68k__) && RT_PBYTES - SURF_PB == 10
    register const u8 *a0 asm("%a0") = mask + (u16)y0 * SURF_PB;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register u16 d2 asm("%d2") = (u16)(y1 - y0 - 1);
    register u16 d3 asm("%d3") = (u16)(y0 + st.camy) % 12;
    register const u32 *a3 asm("%a3") = surf_sc[0] + d3;
    if (y0 >= y1) return;
    d3 = (u16)(12 - d3);
#define KS_LONG(R) "\tmove.l\t(%%a0)+,%%d0\n\tand.l\t" R ",%%d0\n\tbeq.s\t3f\n\tnot.l\t%%d0\n\tand.l\t%%d0,(%%a1)\n\tand.l\t%%d0,(%%a2)\n" \
                   "3:\taddq.l\t#4,%%a1\n\taddq.l\t#4,%%a2\n"
    asm volatile("1:\tmove.l\t288(%%a3),%%d5\n\tmove.l\t144(%%a3),%%d6\n\tmove.l\t(%%a3)+,%%d4\n"
                 KS_LONG("%%d4") KS_LONG("%%d5") KS_LONG("%%d6") KS_LONG("%%d4") KS_LONG("%%d5")
                 "\tsubq.w\t#1,%%d3\n\tbne.s\t2f\n\tmoveq\t#12,%%d3\n\tlea\t-48(%%a3),%%a3\n"
                 "2:\tlea\t10(%%a1),%%a1\n\tlea\t10(%%a2),%%a2\n\tdbra\t%%d2,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d2), "+d"(d3) : : "d0", "d4", "d5", "d6", "memory", "cc");
#undef KS_LONG
#else
    static const u8 P[5] = { 0, 2, 1, 0, 2 };
    SURF_SPAN(mask, y0, y1, (void)0, { u32 a = ~(m & surf_sc[P[c_]][(u16)(y + st.camy) % 12]); *pl &= a; *pd &= a; });
#endif
}
#endif

// Rows shifted a pixel left or right from what the copy put there (refraction, mirage, the
// bank's mirror): the row's longs read before any is written. mask 0: the whole width.
#ifdef __m68k__
// In 68000 (2026-12-15, pass 3: the row loop too): a row's 160 pixels shifted through X, long
// by long (lsr then roxr rightwards, lsl then roxl leftwards; the masked write's and/eor leave
// X alone), each long read before it is written; the row's sine, its threshold and its empty
// mask tested in registers, the row pointers stepped.
#define RS_M(I, OP, P) "\tmove.l\t" #I "(" P "),%%d2\n\tmove.l\t%%d2,%%d0\n\t" OP "\t#1,%%d0\n\tmove.l\t" #I "(%0),%%d1\n" \
                       "\tbeq.s\t5f\n\teor.l\t%%d2,%%d0\n\tand.l\t%%d1,%%d0\n\teor.l\t%%d0," #I "(" P ")\n5:\n"
#define RS_U(I, OP, P) "\tmove.l\t" #I "(" P "),%%d0\n\t" OP "\t#1,%%d0\n\tmove.l\t%%d0," #I "(" P ")\n"
#define RS_RIGHT(X, P) X(0, "lsr.l", P) X(4, "roxr.l", P) X(8, "roxr.l", P) X(12, "roxr.l", P) X(16, "roxr.l", P)
#define RS_LEFT(X, P) X(16, "lsl.l", P) X(12, "roxl.l", P) X(8, "roxl.l", P) X(4, "roxl.l", P) X(0, "roxl.l", P)
static void __attribute__((noinline)) k_rowshift(const u8 *mask, u8 y0, u8 y1, s16 amp, u16 phase)
{
    register const u8 *a0 asm("%a0") = mask ? mask + (u16)y0 * SURF_PB : RT_NULL;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register const s8 *a3 asm("%a3") = SURF_SIN;
    register u16 d7 asm("%d7") = (u16)(y1 - y0 - 1);
    register s16 d5 asm("%d5") = amp;
    register u16 d6 asm("%d6") = (u16)(((u16)(y0 + st.camy) * 4 + phase) & 63);
    if (y0 >= y1) return;
    asm volatile(
        "1:\tmove.b\t0(%3,%6.w),%%d3\n\text.w\t%%d3\n\taddq.w\t#4,%6\n\tand.w\t#63,%6\n"
        "\tcmp.w\t%5,%%d3\n\tbge.s\t2f\n\tmove.w\t%%d3,%%d4\n\tneg.w\t%%d4\n\tcmp.w\t%5,%%d4\n\tblt\t8f\n"
        "2:\tcmpa.w\t#0,%0\n\tbeq\t20f\n"
        "\tmove.l\t(%0),%%d1\n\tor.l\t4(%0),%%d1\n\tor.l\t8(%0),%%d1\n\tor.l\t12(%0),%%d1\n\tor.l\t16(%0),%%d1\n\tbeq\t8f\n"
        "\ttst.w\t%%d3\n\tble\t3f\n" RS_RIGHT(RS_M, "%1") RS_RIGHT(RS_M, "%2") "\tbra\t8f\n"
        "3:\n" RS_LEFT(RS_M, "%1") RS_LEFT(RS_M, "%2") "\tbra\t8f\n"
        "20:\ttst.w\t%%d3\n\tble\t21f\n" RS_RIGHT(RS_U, "%1") RS_RIGHT(RS_U, "%2") "\tbra\t8f\n"
        "21:\n" RS_LEFT(RS_U, "%1") RS_LEFT(RS_U, "%2")
        "8:\tlea\t%c8(%1),%1\n\tlea\t%c8(%2),%2\n\tcmpa.w\t#0,%0\n\tbeq.s\t9f\n\tlea\t%c9(%0),%0\n"
        "9:\tdbra\t%4,1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d7), "+d"(d5), "+d"(d6) : "i"(0), "i"(RT_PBYTES), "i"(SURF_PB)
        : "d0", "d1", "d2", "d3", "d4", "memory", "cc");
}
#else
static void k_rowshift(const u8 *mask, u8 y0, u8 y1, s16 amp, u16 phase)
{
    u8 y;
    for (y = y0; y < y1; y++) {
        s8 v = SURF_SIN[(u8)((y + st.camy) * 4 + phase) & 63];
        const PlaneWord *k = mask ? (const PlaneWord *)(mask + (u16)y * SURF_PB) : RT_NULL;
        PlaneWord *pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y)), *pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y));
        u32 bl[5], bd[5];
        u8 c;
        if (v < amp && v > -amp) continue;
        if (k && !(k[0] | k[1] | k[2] | k[3] | k[4])) continue;
        for (c = 0; c < 5; c++) { bl[c] = SURF_NAT(pl[c]); bd[c] = SURF_NAT(pd[c]); }
        for (c = 0; c < 5; c++) {
            u32 m = k ? k[c] : 0xFFFFFFFFUL, nl, nd;
            if (!m) continue;
            if (v > 0) {
                nl = bl[c] >> 1; nd = bd[c] >> 1;
                if (c) { nl |= bl[c - 1] << 31; nd |= bd[c - 1] << 31; }
            } else {
                nl = bl[c] << 1; nd = bd[c] << 1;
                if (c < 4) { nl |= bl[c + 1] >> 31; nd |= bd[c + 1] >> 31; }
            }
            nl = SURF_NAT(nl); nd = SURF_NAT(nd);
            pl[c] ^= (pl[c] ^ nl) & m; pd[c] ^= (pd[c] ^ nd) & m;
        }
    }
}
#endif

// 29c, the agitated mirror: a core (user 2026-12-18, "pas onduler sur les canaux"; the 2x2
// rule, studio/effects.py CORE): its rows are the wide water's, the tiles 0..nwide-1 surf_tiles
// made first (each tile's rows on the plane, merged into at most 8 runs), every wet pixel of
// those rows shifted at its crests (~38 %), twice as fast as 29. A canal crossing those rows
// ripples with them (no second plane: RAM); Gariland's canals elsewhere stay still.
static void __attribute__((noinline)) fx_core_ripple(Surf *s, u16 t)
{
    u8 a[8], z[8], n = 0, i, j;
    const SurfTile *w = s->wt, *e = w + s->nwide;
    for (; w < e; w++) {
        s16 y0 = (s16)(w->y - s->camy), y1 = (s16)(y0 + w->rows);
        if (y0 < s->wy0) y0 = s->wy0;
        if (y1 > s->wy1) y1 = s->wy1;
        if (y0 >= y1) continue;
        for (i = 0; i < n && (y0 > z[i] || y1 < a[i]); i++) ;
        if (i == n) { if (n == 8) i = 7; else { a[n] = (u8)y0; z[n++] = (u8)y1; continue; } }
        if (y0 < a[i]) a[i] = (u8)y0;
        if (y1 > z[i]) z[i] = (u8)y1;
    }
    for (i = 0; i < n; i++)              // runs a later tile joined: merged, from the start
        for (j = 0; j < n; j++)          // again (none shifted twice)
            if (j != i && a[j] <= z[i] && z[j] >= a[i]) {
                if (a[j] < a[i]) a[i] = a[j];
                if (z[j] > z[i]) z[i] = z[j];
                a[j] = a[--n]; z[j] = z[n]; i = 255; break;
            }
    for (i = 0; i < n; i++) k_rowshift(s->wet, a[i], z[i], 105, (u16)(t >> 1));
}

// ---------------------------------------------------------------- particles
// While the camera moves the window has no water plane: surf_frame sets surf_tc and a particle
// is cut by the tops of the tiles surf_ct names instead, set before each shape: its anchor's
// (SURF_CT1), its anchor's and their neighbours under the shape (SURF_CTN8), or every tile
// under a shape that travels (surf_ct_under): the plane's pixels (check_surface_fx.c compares
// both cuts in the four views). surf_pan: the camera moves, a SN_PAN effect is degraded (one
// row in two, surf_pm times fewer particles).
#ifndef SURF_PART                        // (parted: the frame's state and the cut's tiles are the
static u8 surf_tc, surf_cn, surf_pan, surf_pm = 1;   // block's, surface.inc: the sprite part reads them)
static const SurfTile *surf_ct[SURF_CTN];
#endif
#define SURF_CT1(k) (surf_ct[0] = &s->wt[k], surf_cn = 1)
#define SURF_CTN8(k, id, x, y) do { if (surf_tc) surf_ct_near(s, (u8)(k), (u8)(id), (s16)(x), (s16)(y)); } while (0)
#define EV(e) ((u8)((e) * surf_pm))
// tile t's top on screen pixel (x, y)
static u8 surf_tb(const SurfTile *t, s16 x, s16 y)
{
    u16 r, d;
    r = (u16)(y - (t->y - st.camy)); d = (u16)(x - (t->x - st.camx));
    return (u8)(r < t->rows && d < 32 && (t->m[r] >> (31 - d) & 1));
}
// every water tile whose top's box meets the world box x0..x1, y0..y1-1, SURF_CTN at most
static void surf_ct_box(const Surf *s, s16 x0, s16 x1, s16 y0, s16 y1)
{
    const SurfTile *t = s->wt, *e = t + s->nwt;
    surf_cn = 0;
    for (; t < e; t++)
        if (t->x <= x1 && t->x + 32 > x0 && t->y < y1 && t->y + (s16)t->rows > y0) {
            surf_ct[surf_cn++] = t;
            if (surf_cn == SURF_CTN) return;
        }
}
// ...the box of shape id at screen (x, y)
static void surf_ct_under(const Surf *s, u8 id, s16 x, s16 y)
{
    const SurfShape *p = &SURF_SHAPES[id];
    s16 y0 = (s16)(y + p->y0 + st.camy);
    surf_ct_box(s, (s16)(x + p->lo + st.camx), (s16)(x + p->hi + st.camx), y0, (s16)(y0 + p->h));
}
// the tiles of anchor k's neighbourhood (SurfTile.nb) whose top's box meets shape id's at
// screen (x, y), SURF_CTN at most
static void surf_ct_near(const Surf *s, u8 k, u8 id, s16 x, s16 y)
{
    const SurfShape *p = &SURF_SHAPES[id];
    s16 x0 = (s16)(x + p->lo + st.camx), x1 = (s16)(x + p->hi + st.camx);
    s16 y0 = (s16)(y + p->y0 + st.camy), y1 = (s16)(y0 + p->h);
    const SurfTile *a = &s->wt[k];
    u8 j;
    surf_cn = 0;
    for (j = 0; j <= a->nn; j++) {
        const SurfTile *t = j ? &s->wt[a->nb[j - 1]] : a;
        if (t->x + 1 <= x1 && t->x + 23 > x0 && t->y < y1 && t->y + (s16)t->rows > y0) {
            surf_ct[surf_cn++] = t;
            if (surf_cn == SURF_CTN) return;
        }
    }
}
// A compiled shape (surface_data.h) at screen (x, y), its rows cut by the mask when given (by
// surf_ct's tiles under surf_tc) and by the screen's sides, three 16-bit words a row.
#if defined(SURF_PART) && !SURF_HAS_SPR   // an effect's part: the sprite part's blitter (surf_link
#define surf_spr_rows(d, xx, y, r, mask) \
    ({ asm volatile("| SURF_USES_SPR"); surf->hk.spr_rows(d, xx, y, r, mask); })   // made sure it came)
#else
static void surf_spr_rows(const u32 *d, s16 xx, s16 y, s16 r, const u8 *mask);
#endif
static void surf_spr(u8 id, s16 x, s16 y, const u8 *mask)
{
    const SurfShape *s = &SURF_SHAPES[id];
    if (x + s->hi < 0 || x + s->lo >= RT_W) return;
    surf_spr_rows(SURF_ROWS + 3 * (u16)s->at, (s16)(x + s->lo), (s16)(y + s->y0), s->h, mask);
}
// r rows of three words (mask, light, dark; bit 31 the pixel xx) from screen row y: the
// compiled shapes
#if !defined(SURF_PART) || SURF_HAS_SPR
#ifdef __m68k__
// THE SPRITE PART IN 68000 (2026-12-14): one setup in C, two loops -- the three words on screen
// and no tile cut (a plane mask, or a row of ones read with no step), or the general one: the
// words off screen masked out (col), and while the camera moves the tiles' rows under the shape
// (surf_ct) worked per row by the subroutine at 5: the C below it, which the PC runs, makes the
// same bits. A word off screen is read and written back unchanged (its mask 0).
typedef struct { s16 td, ty; const u32 *m; u16 rows; } SurfSprTile;   // a tile: left from word w0, top
typedef struct { u16 col[3]; s16 y; u16 tc, cn; u32 qs; SurfSprTile t[SURF_CTN]; } SurfSprJob;
static const u16 surf_spr_ones[3] = { 0xFFFF, 0xFFFF, 0xFFFF };
static void surf_spr_rows(const u32 *d, s16 xx, s16 y, s16 r, const u8 *mask)
{
    SurfSprJob k;
    s16 w0 = (s16)(xx >> 4);
    u16 sh = (u16)(xx & 15), sl, n, c;
    u8 *ql, *qd;
    const u8 *qm;
    u32 qs;
    if (xx >= RT_W || xx < -32 || r <= 0) return;
    if (y < 0) { if (r <= -y) return; d += 3 * (u16)(-y); r = (s16)(r + y); y = 0; }
    if (y + r > RT_H) { if (y >= RT_H) return; r = (s16)(RT_H - y); }
    k.tc = surf_tc; k.cn = 0;
    if (surf_tc) {
        for (c = 0; c < surf_cn; c++) {
            const SurfTile *t = surf_ct[c];
            k.t[c].td = (s16)(t->x - st.camx - w0 * 16); k.t[c].ty = (s16)(t->y - st.camy);
            k.t[c].m = t->m; k.t[c].rows = t->rows;
        }
        k.cn = surf_cn; mask = RT_NULL;
    }
    for (c = 0; c < 3; c++) k.col[c] = (u16)(w0 + c) < RT_W / 16 ? 0xFFFF : 0;
    k.y = y;
    n = (u16)(r - 1); sl = (u16)(16 - sh);
    ql = (u8 *)rt_light + SURF_SC_ROW(y) + 2 * w0; qd = (u8 *)rt_dark + SURF_SC_ROW(y) + 2 * w0;
    if (mask) { qm = mask + (u16)y * SURF_PB + 2 * w0; qs = SURF_PB; }
    else { qm = (const u8 *)surf_spr_ones; qs = 0; }
    k.qs = qs;
#define SURF_SPR_PLANE(Q) \
    "\tmove.l\t(%0)+,%%d1\n\tmove.w\t%%d1,%%d2\n\tlsl.w\t%5,%%d2\n\tlsr.l\t%4,%%d1\n" \
    "\tmove.l\t(" Q "),%%d6\n\teor.l\t%%d1,%%d6\n\tand.l\t%%d0,%%d6\n\teor.l\t%%d6,(" Q ")\n" \
    "\tmove.w\t4(" Q "),%%d6\n\teor.w\t%%d2,%%d6\n\tand.w\t%%d5,%%d6\n\teor.w\t%%d6,4(" Q ")\n"
#define SURF_SPR_MASK(STEP) \
    "\tmove.l\t(%0)+,%%d0\n\tmove.w\t%%d0,%%d5\n\tlsl.w\t%5,%%d5\n\tlsr.l\t%4,%%d0\n" \
    "\tand.l\t(%3),%%d0\n\tand.w\t4(%3),%%d5\n\tadda.l\t" STEP ",%3\n"
    {
        register const u32 *a0 asm("%a0") = d;
        register u8 *a1 asm("%a1") = ql;
        register u8 *a2 asm("%a2") = qd;
        register const u8 *a3 asm("%a3") = qm;
        register SurfSprJob *a5 asm("%a5") = &k;
        if (!surf_tc && w0 >= 0 && w0 <= RT_W / 16 - 3)
            asm volatile(
                "1:\n" SURF_SPR_MASK("%7") SURF_SPR_PLANE("%1") SURF_SPR_PLANE("%2")
                "\tlea\t30(%1),%1\n\tlea\t30(%2),%2\n\tdbra\t%6,1b\n"
                : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(sh), "+d"(sl), "+d"(n)
                : "a"(qs)
                : "d0", "d1", "d2", "d5", "d6", "memory", "cc");
        else
            asm volatile(
                "2:\n" SURF_SPR_MASK("%c13(%7)")
                "\tand.l\t(%7),%%d0\n\tand.w\t4(%7),%%d5\n"          /* the words on screen */
                "\ttst.w\t%c8(%7)\n\tjbeq\t3f\n"
                "\tbsr\t5f\n"                                          /* the tiles' rows */
                "3:\n" SURF_SPR_PLANE("%1") SURF_SPR_PLANE("%2")
                "\tlea\t30(%1),%1\n\tlea\t30(%2),%2\n\taddq.w\t#1,%c9(%7)\n\tdbra\t%6,2b\n"
                "\tjbra\t9f\n"
                /* d0 &= hi, d5 &= lo >> 16: the tiles' rows at row y, shifted to word w0 */
                "5:\tmovem.l\t%%d3-%%d4/%%d7/%%a0-%%a1,-(%%sp)\n"
                "\tmoveq\t#0,%%d1\n\tmoveq\t#0,%%d2\n"
                "\tmove.w\t%c10(%7),%%d7\n\tjbeq\t8f\n\tsubq.w\t#1,%%d7\n"
                "\tlea\t%c11(%7),%%a0\n"
                "4:\tmove.w\t%c9(%7),%%d6\n\tsub.w\t2(%%a0),%%d6\n"   /* rr = y - ty */
                "\tcmp.w\t8(%%a0),%%d6\n\tjbcc\t7f\n"                  /* (unsigned) past its rows */
                "\tadd.w\t%%d6,%%d6\n\tadd.w\t%%d6,%%d6\n"
                "\tmove.l\t4(%%a0),%%a1\n\tmove.l\t(%%a1,%%d6.w),%%d6\n"   /* b */
                "\tmove.w\t(%%a0),%%d3\n"                               /* e */
                "\tjbmi\t6f\n"
                "\tcmp.w\t#32,%%d3\n\tjbcc\t10f\n"
                "\tmove.l\t%%d6,%%d4\n\tlsr.l\t%%d3,%%d4\n\tor.l\t%%d4,%%d1\n"   /* hi |= b >> e */
                "10:\tmove.w\t%%d3,%%d4\n\tsub.w\t#32,%%d4\n\tjbmi\t11f\n"
                "\tlsr.l\t%%d4,%%d6\n\tor.l\t%%d6,%%d2\n\tjbra\t7f\n"   /* lo |= b >> (e - 32) */
                "11:\tneg.w\t%%d4\n\tcmp.w\t#32,%%d4\n\tjbcc\t7f\n"
                "\tlsl.l\t%%d4,%%d6\n\tor.l\t%%d6,%%d2\n\tjbra\t7f\n"   /* lo |= b << (32 - e) */
                "6:\tneg.w\t%%d3\n\tcmp.w\t#32,%%d3\n\tjbcc\t7f\n"
                "\tlsl.l\t%%d3,%%d6\n\tor.l\t%%d6,%%d1\n"              /* hi |= b << -e */
                "7:\tlea\t%c12(%%a0),%%a0\n\tdbra\t%%d7,4b\n"
                "8:\tand.l\t%%d1,%%d0\n\tswap\t%%d2\n\tand.w\t%%d2,%%d5\n"
                "\tmovem.l\t(%%sp)+,%%d3-%%d4/%%d7/%%a0-%%a1\n\trts\n"
                "9:\n"
                : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(sh), "+d"(sl), "+d"(n)
                : "a"(a5), "i"(__builtin_offsetof(SurfSprJob, tc)), "i"(__builtin_offsetof(SurfSprJob, y)),
                  "i"(__builtin_offsetof(SurfSprJob, cn)), "i"(__builtin_offsetof(SurfSprJob, t)), "i"(sizeof(SurfSprTile)),
                  "i"(__builtin_offsetof(SurfSprJob, qs))
                : "d0", "d1", "d2", "d5", "d6", "memory", "cc");
    }
#undef SURF_SPR_MASK
#undef SURF_SPR_PLANE
}
#else
static void surf_spr_rows(const u32 *d, s16 xx, s16 y, s16 r, const u8 *mask)
{
    s16 w0 = (s16)(xx >> 4);
    u16 sh = (u16)(xx & 15);
    s16 td[SURF_CTN], ty[SURF_CTN];
    if (xx >= RT_W || xx < -32) return;
    if (y < 0) { if (r <= -y) return; d += 3 * (u16)(-y); r = (s16)(r + y); y = 0; }
    if (y + r > RT_H) { if (y >= RT_H) return; r = (s16)(RT_H - y); }
    if (surf_tc) {                       // the tiles' screen top, their left from word w0's
        u8 c;
        for (c = 0; c < surf_cn; c++) {
            td[c] = (s16)(surf_ct[c]->x - st.camx - w0 * 16); ty[c] = (s16)(surf_ct[c]->y - st.camy);
        }
        mask = RT_NULL;
    }
    for (; r > 0; r--, y++, d += 3) {
        u8 *ql = (u8 *)rt_light + SURF_SC_ROW(y), *qd = (u8 *)rt_dark + SURF_SC_ROW(y);
        const u8 *qm = mask ? mask + (u16)y * SURF_PB : RT_NULL;
        u32 M = d[0], Lv = d[1], Dv = d[2];
        u16 mw[3], lw[3], dw[3];
        s16 k;
        mw[0] = (u16)(M >> (16 + sh)); lw[0] = (u16)(Lv >> (16 + sh)); dw[0] = (u16)(Dv >> (16 + sh));
        mw[1] = (u16)(M >> sh); lw[1] = (u16)(Lv >> sh); dw[1] = (u16)(Dv >> sh);
        mw[2] = (u16)(M << (16 - sh)); lw[2] = (u16)(Lv << (16 - sh)); dw[2] = (u16)(Dv << (16 - sh));
        if (surf_tc) {                   // the tiles' rows on words w0..w0+2: hi 0-1, lo 2
            // (C: the same loop in inline asm cost 28c 7k more a frame and saved the fish 3.5k,
            // ti-cycles on the Gariland pan, 2026-12-12)
            u32 hi = 0, lo = 0;
            u8 c;
            for (c = 0; c < surf_cn; c++) {
                u16 rr = (u16)(y - ty[c]);
                s16 e = td[c];
                u32 b;
                if (rr >= surf_ct[c]->rows) continue;
                b = surf_ct[c]->m[rr];
                if (e > -32 && e < 32) hi |= e >= 0 ? b >> e : b << -e;
                e = (s16)(e - 32);
                if (e > -32) lo |= e >= 0 ? b >> e : b << -e;
            }
            mw[0] &= (u16)(hi >> 16); mw[1] &= (u16)hi; mw[2] &= (u16)(lo >> 16);
        }
        for (k = 0; k < 3; k++) {
            s16 j = (s16)(w0 + k);
            u16 m = mw[k];
            if (!m || (u16)j >= RT_W / 16) continue;
            if (qm) m &= RD16(qm, j);
            WR16(ql, j, (u16)((RD16(ql, j) & ~m) | (lw[k] & m)));
            WR16(qd, j, (u16)((RD16(qd, j) & ~m) | (dw[k] & m)));
        }
    }
}
#endif
#endif
// SHP_RING (+ 2 r + grey, r 0..6), SHP_RAIN (+ age 0..9), SHP_FISH (+ going left), SHP_LEAF,
// SHP_PAD, SHP_BUBBLE, SHP_HOT (+ 2 r + v, r 0..2), SHP_STAR (+ armed): surface_data.h

// a pixel of colour v (0 white .. 3 black) at screen (x, y), on the mask's pixels only
static void __attribute__((noinline)) surf_plot(s16 x, s16 y, u8 v, const u8 *mask)
{
    u8 *l, *d, b;
    if ((u16)x >= RT_W || (u16)y >= RT_H) return;
    b = (u8)(0x80 >> (x & 7));
    if (surf_tc) { u8 i = 0; do if (i >= surf_cn) return; while (!surf_tb(surf_ct[i++], x, y)); }   // (surf_ct's tiles)
    else if (mask && !(mask[(u16)y * SURF_PB + (x >> 3)] & b)) return;
    l = (u8 *)rt_light + SURF_SC_ROW(y) + (x >> 3); d = (u8 *)rt_dark + SURF_SC_ROW(y) + (x >> 3);
    if (v & 1) *l |= b; else *l &= (u8)~b;
    if (v & 2) *d |= b; else *d &= (u8)~b;
}
// THE POINTS IN A BATCH (2026-12-15): an effect of many pixels lists them (SURF_PT, in order:
// a later one over an earlier one) and one 68000 loop draws them -- a call and the C's
// registers per pixel were most of the wind's and the gold's cost. While the tiles cut the
// shapes (surf_tc), surf_plot draws them one by one, as before.
typedef struct { s16 x, y; u16 v; } SurfPt;
#define SURF_PTB 48
#ifdef __m68k__
static void __attribute__((noinline)) surf_plots(const SurfPt *p, u16 n, const u8 *mask)
{
    if (!n) return;
    if (surf_tc) { for (; n; n--, p++) surf_plot(p->x, p->y, (u8)p->v, mask); return; }
    {
        register const SurfPt *a3 asm("%a3") = p;
        register const u8 *a0 asm("%a0") = mask;
        register u8 *a1 asm("%a1") = (u8 *)rt_light;
        register u8 *a2 asm("%a2") = (u8 *)rt_dark;
        register u16 d6 asm("%d6") = (u16)(n - 1);
        asm volatile("8:\tmove.w\t(%0)+,%%d0\n\tmove.w\t(%0)+,%%d1\n\tmove.w\t(%0)+,%%d3\n"
                     "\tcmp.w\t%5,%%d0\n\tbcc.s\t9f\n\tcmp.w\t%6,%%d1\n\tbcc.s\t9f\n"   /* (unsigned) off the screen */
                     "\tmove.w\t%%d0,%%d2\n\tlsr.w\t#3,%%d2\n\tnot.w\t%%d0\n"          /* d2 = x >> 3, d0 the bit */
                     "\tmove.w\t%%d1,%%d4\n\tlsl.w\t#4,%%d4\n\tsub.w\t%%d1,%%d4\n\tadd.w\t%%d4,%%d4\n\tadd.w\t%%d2,%%d4\n"   /* 30 y + x >> 3 */
                     "\tcmpa.w\t#0,%1\n\tbeq.s\t5f\n"
                     "\tmove.w\t%%d1,%%d5\n\tlsl.w\t#2,%%d5\n\tadd.w\t%%d1,%%d5\n\tlsl.w\t#2,%%d5\n\tadd.w\t%%d2,%%d5\n"   /* 20 y + x >> 3 */
                     "\tbtst\t%%d0,0(%1,%%d5.w)\n\tbeq.s\t9f\n"
                     "5:\tbtst\t#0,%%d3\n\tbeq.s\t2f\n\tbset\t%%d0,0(%2,%%d4.w)\n\tbra.s\t3f\n2:\tbclr\t%%d0,0(%2,%%d4.w)\n"
                     "3:\tbtst\t#1,%%d3\n\tbeq.s\t4f\n\tbset\t%%d0,0(%3,%%d4.w)\n\tbra.s\t9f\n4:\tbclr\t%%d0,0(%3,%%d4.w)\n"
                     "9:\tdbra\t%4,8b\n"
                     : "+a"(a3), "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d6) : "i"(RT_W), "i"(RT_H)
                     : "d0", "d1", "d2", "d3", "d4", "d5", "memory", "cc");
    }
}
#else
static void surf_plots(const SurfPt *p, u16 n, const u8 *mask)
{
    for (; n; n--, p++) surf_plot(p->x, p->y, (u8)p->v, mask);
}
#endif
#define SURF_PT_BEGIN SurfPt pb_[SURF_PTB]; u16 pn_ = 0
#define SURF_PT(X, Y, V, MASK) do { pb_[pn_].x = (s16)(X); pb_[pn_].y = (s16)(Y); pb_[pn_].v = (V); \
        if (++pn_ == SURF_PTB) { surf_plots(pb_, pn_, MASK); pn_ = 0; } } while (0)
#define SURF_PT_END(MASK) surf_plots(pb_, pn_, MASK)
// a column h high ending on row y, one or two pixels wide, a level lighter (steam)
#ifdef __m68k__
// In 68000 (2026-12-15): a column's pixels down the rows, a level lighter -- black to dark grey
// (bchg of the light bit, which was set), dark to light grey (bchg, which was clear, then bclr
// of the dark bit), light grey to white (bclr)
static void __attribute__((noinline)) surf_col_light(s16 x, s16 y, s16 h, u8 two)
{
    s16 top = (s16)(y - h + 1), k;
    if (top < 0) top = 0;
    if (y >= RT_H) y = RT_H - 1;
    if (top > y) return;
    for (k = 0; k <= two; k++) {
        s16 xx = (s16)(x + k);
        if ((u16)xx >= RT_W) continue;
        {
            register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(top) + (xx >> 3);
            register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(top) + (xx >> 3);
            register u16 d0 asm("%d0") = (u16)~xx;
            register u16 d1 asm("%d1") = (u16)(y - top);
            asm volatile("1:\tbtst\t%2,(%1)\n\tbeq.s\t2f\n\tbchg\t%2,(%0)\n\tbne.s\t3f\n\tbclr\t%2,(%1)\n\tbra.s\t3f\n"
                         "2:\tbclr\t%2,(%0)\n3:\tlea\t%c4(%0),%0\n\tlea\t%c4(%1),%1\n\tdbra\t%3,1b\n"
                         : "+a"(a1), "+a"(a2), "+d"(d0), "+d"(d1) : "i"(RT_PBYTES) : "memory", "cc");
        }
    }
}
#else
static void surf_col_light(s16 x, s16 y, s16 h, u8 two)
{
    s16 top = (s16)(y - h + 1), k;
    if (top < 0) top = 0;
    if (y >= RT_H) y = RT_H - 1;
    for (; top <= y; top++)
        for (k = 0; k <= two; k++) {
            s16 xx = (s16)(x + k);
            u8 *l, *d, b;
            if ((u16)xx >= RT_W) continue;
            b = (u8)(0x80 >> (xx & 7));
            l = (u8 *)rt_light + SURF_SC_ROW(top) + (xx >> 3); d = (u8 *)rt_dark + SURF_SC_ROW(top) + (xx >> 3);
            if (*d & b) { if (*l & b) *l &= (u8)~b; else { *l |= b; *d &= (u8)~b; } }
            else *l &= (u8)~b;
        }
}
#endif
// a veiled ellipse (puffs, stagnant mist), every other row's pixels on alternate columns,
// cut by the region's mask when given
#ifdef __m68k__
// THE DISC IN 68000 (2026-12-15): the half-widths in a table (one division a pair of rows),
// then every row in one loop -- clipped to the screen, its longs' bits, odd rows' every other
// pixel, the region's, veiled -- the row pointers stepped, no multiply
static void __attribute__((noinline)) surf_disc(const u8 *region, s16 cx, s16 cy, s16 rx, s16 ry)
{
    s16 dy, hwt[16], y0, y1;
    u16 rr = (u16)(ry * ry);
    if (rx < 1 || ry < 1) return;
    if (ry > 15) ry = 15;                // (puffs <= 6, the stagnant mist 6)
    for (dy = 0; dy <= ry; dy++) hwt[dy] = (s16)((u16)(rx * (u16)(rr - (u16)(dy * dy))) / rr);
    y0 = (s16)(cy - ry); y1 = (s16)(cy + ry);
    if (y0 < 0) y0 = 0;
    if (y1 > RT_H - 1) y1 = RT_H - 1;
    if (y0 > y1) return;
    {
        register const u8 *a0 asm("%a0") = region ? region + (u16)y0 * SURF_PB : RT_NULL;
        register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
        register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
        register const s16 *a3 asm("%a3") = hwt;
        register s32 a4 asm("%a4") = cx;
        register s32 a5 asm("%a5") = y1 - y0;
        register s16 d7 asm("%d7") = (s16)(y0 - cy);
        asm volatile(
            "10:\tmove.w\t%6,%%d0\n\tbpl.s\t1f\n\tneg.w\t%%d0\n1:\tadd.w\t%%d0,%%d0\n\tmove.w\t0(%3,%%d0.w),%%d0\n"
            "\tmove.w\t%4,%%d1\n\tsub.w\t%%d0,%%d1\n\tbpl.s\t2f\n\tmoveq\t#0,%%d1\n"
            "2:\tmove.w\t%4,%%d2\n\tadd.w\t%%d0,%%d2\n\tcmp.w\t%7,%%d2\n\tble.s\t3f\n\tmove.w\t%7,%%d2\n"
            "3:\tcmp.w\t%%d1,%%d2\n\tblt\t20f\n"
            "\tmove.w\t%%d1,%%d3\n\tlsr.w\t#5,%%d3\n\tmove.w\t%%d2,%%d5\n\tlsr.w\t#5,%%d5\n\tsub.w\t%%d3,%%d5\n\tlsl.w\t#2,%%d3\n"
            "\tmove.w\t%%d1,%%d4\n\tand.w\t#-32,%%d4\n\tsub.w\t%%d4,%%d2\n\tand.w\t#31,%%d1\n"   /* x0 - a, x1 - a */
            "11:\tmoveq\t#-1,%%d0\n\ttst.w\t%%d1\n\tble.s\t4f\n\tlsr.l\t%%d1,%%d0\n"
            "4:\tcmp.w\t#31,%%d2\n\tbge.s\t5f\n\tmove.w\t%%d2,%%d4\n\taddq.w\t#1,%%d4\n\tmoveq\t#-1,%%d6\n\tlsr.l\t%%d4,%%d6\n\tnot.l\t%%d6\n\tand.l\t%%d6,%%d0\n"
            "5:\tbtst\t#0,%6\n\tbeq.s\t6f\n\tand.l\t#0xAAAAAAAA,%%d0\n"
            "6:\tcmpa.w\t#0,%0\n\tbeq.s\t7f\n\tand.l\t0(%0,%%d3.w),%%d0\n"
            "7:\tmove.l\t0(%1,%%d3.w),%%d4\n\tmove.l\t%%d4,%%d6\n\tand.l\t0(%2,%%d3.w),%%d6\n\tnot.l\t%%d6\n\tand.l\t%%d0,%%d6\n"
            "\tor.l\t%%d6,0(%1,%%d3.w)\n\tnot.l\t%%d0\n\tor.l\t%%d4,%%d0\n\tand.l\t%%d0,0(%2,%%d3.w)\n"
            "\taddq.w\t#4,%%d3\n\tsub.w\t#32,%%d1\n\tsub.w\t#32,%%d2\n\tdbra\t%%d5,11b\n"
            "20:\tlea\t%c8(%1),%1\n\tlea\t%c8(%2),%2\n\tcmpa.w\t#0,%0\n\tbeq.s\t8f\n\tlea\t%c9(%0),%0\n"
            "8:\taddq.w\t#1,%6\n\tsubq.l\t#1,%5\n\tmove.l\t%5,%%d0\n\tbpl\t10b\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+a"(a5), "+d"(d7)
            : "i"(RT_W - 1), "i"(RT_PBYTES), "i"(SURF_PB)
            : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "memory", "cc");
    }
}
#else
static void surf_disc(const u8 *region, s16 cx, s16 cy, s16 rx, s16 ry)
{
    s16 dy;
    u16 rr = (u16)(ry * ry);
    if (rx < 1 || ry < 1) return;
    for (dy = (s16)-ry; dy <= ry; dy++) {
        s16 y = (s16)(cy + dy), hw, x0, x1, j;
        if ((u16)y >= RT_H) continue;
        hw = (s16)((u16)(rx * (u16)(rr - (u16)(dy * dy))) / rr);
        x0 = (s16)(cx - hw); x1 = (s16)(cx + hw);
        if (x0 < 0) x0 = 0;
        if (x1 > RT_W - 1) x1 = RT_W - 1;
        if (x0 > x1) continue;
        for (j = (s16)(x0 >> 5); j <= (x1 >> 5); j++) {
            s16 a = (s16)(j * 32);
            PlaneWord *pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y) + 4 * j);
            PlaneWord *pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y) + 4 * j);
            u32 m = 0xFFFFFFFFUL, l, d;
            if (x0 > a) m = 0xFFFFFFFFUL >> (x0 - a);
            if (x1 < a + 31) m &= ~(0xFFFFFFFFUL >> (x1 - a + 1));
            if (dy & 1) m &= 0xAAAAAAAAUL;
            m = SURF_NAT(m);
            if (region) m &= *(const PlaneWord *)(region + (u16)y * SURF_PB + 4 * j);
            l = *pl; d = *pd;
            *pl = l | (m & ~(l & d)); *pd = d & (l | ~m);
        }
    }
}
#endif
// a puff of chimney smoke <= 15 px wide, its rows as 16-bit words (opt2 k_puff16)
static const u16 SURF_P16[52] = { 0x0080, 0x02A0, 0x03E0, 0x02A0, 0x0080, 0x0080, 0x03E0, 0x02A0, 0x07F0, 0x02A0, 0x03E0, 0x0080, 0x0080, 0x07F0, 0x0AA8, 0x0FF8, 0x0AA8, 0x07F0, 0x0080, 0x0080, 0x02A0, 0x0FF8, 0x0AA8, 0x1FFC, 0x0AA8, 0x0FF8, 0x02A0, 0x0080, 0x0080, 0x0FF8, 0x0AA8, 0x1FFC, 0x2AAA, 0x3FFE, 0x2AAA, 0x1FFC, 0x0AA8, 0x0FF8, 0x0080, 0x0080, 0x0AA8, 0x1FFC, 0x2AAA, 0x7FFF, 0x2AAA, 0x7FFF, 0x2AAA, 0x7FFF, 0x2AAA, 0x1FFC, 0x0AA8, 0x0080 };
static const u8 SURF_P16_AT[6] = { 0, 5, 12, 19, 28, 39 }, SURF_P16_N[6] = { 5, 7, 7, 9, 11, 13 };
static void surf_puff(s16 cx, s16 cy, u16 r)
{
    const u16 *s;
    u16 n, sh;
    s16 x = (s16)(cx - 8), y;
    if ((u16)x >= RT_W - 16) return;      // at the sides: skipped
    if (r > 7) r = 7;
    if (r < 2) r = 2;
    s = SURF_P16 + SURF_P16_AT[r - 2]; n = SURF_P16_N[r - 2];
    y = (s16)(cy - (s16)(n >> 1));
    sh = (u16)(x & 15);
#ifdef __m68k__
    if (y < 0) { if (n <= (u16)-y) return; s += -y; n = (u16)(n + y); y = 0; }   // (2026-12-15) the rows on screen,
    if (y + (s16)n > RT_H) { if (y >= RT_H) return; n = (u16)(RT_H - y); }        // then veiled in 68000
    {
        register const u16 *a0 asm("%a0") = s;
        register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y) + ((x >> 4) << 1);
        register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y) + ((x >> 4) << 1);
        register u16 d1 asm("%d1") = sh;
        register u16 d2 asm("%d2") = (u16)(n - 1);
        asm volatile("1:\tmoveq\t#0,%%d0\n\tmove.w\t(%0)+,%%d0\n\tswap\t%%d0\n\tlsr.l\t%3,%%d0\n"
                     "\tmove.l\t(%1),%%d5\n\tmove.l\t%%d5,%%d6\n\tand.l\t(%2),%%d6\n\tnot.l\t%%d6\n\tand.l\t%%d0,%%d6\n"
                     "\tor.l\t%%d6,(%1)\n\tnot.l\t%%d0\n\tor.l\t%%d5,%%d0\n\tand.l\t%%d0,(%2)\n"
                     "\tlea\t%c5(%1),%1\n\tlea\t%c5(%2),%2\n\tdbra\t%4,1b\n"
                     : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d1), "+d"(d2) : "i"(RT_PBYTES) : "d0", "d5", "d6", "memory", "cc");
    }
#else
    for (; n; n--, s++, y++) {
        PlaneWord *pl, *pd;
        u32 m, l, d;
        if ((u16)y >= RT_H) continue;
        pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y) + ((x >> 4) << 1));
        pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y) + ((x >> 4) << 1));
        m = SURF_NAT(((u32)*s << 16) >> sh); l = *pl; d = *pd;
        *pl = l | (m & ~(l & d)); *pd = d & (l | ~m);
    }
#endif
}

// ---------------------------------------------------------------- the effects
// Particles stand on anchors: every water tile's top centre (s->pts), every zone tile's
// (s->zpts), in scene coordinates. An effect walks them all and draws on those near the
// window: its density follows the water on screen and nothing jumps when the camera pans.
// `every`: one anchor in so many carries a particle (the bench's counts on Lenalia's ~20
// visible tiles); k, the anchor's number, staggers its clock.
#define WX(k) ((s16)(s->pts[k][0] - st.camx))
#define WY(k) ((s16)(s->pts[k][1] - st.camy))
#define WN (s->npts)
#define ZN(z) (s->nzpts[z])
#define ZX(z, k) ((s16)(s->zpts[z][k][0] - st.camx))
#define ZY(z, k) ((s16)(s->zpts[z][k][1] - st.camy))
#define NEAR_SCREEN(x, y) ((u16)((x) + 40) < RT_W + 80 && (u16)((y) + 40) < RT_H + 80)
#define EACH_W(k, every) for (k = 0; k < WN; k = (u8)(k + (every))) if (NEAR_SCREEN(WX(k), WY(k)))
// a core effect (surface.inc SURF_CORE: the sun, the moon's column, herbs, pads...) walks the wide
// water's anchors only, the first nwide (surf_tiles; user 2026-12-16: none on a one-tile canal)
#define WNC (s->nwide)
#define EACH_WC(k, every) for (k = 0; k < WNC; k = (u8)(k + (every))) if (NEAR_SCREEN(WX(k), WY(k)))
#define EACH_Z(z, k, every) for (k = 0; k < ZN(z); k = (u8)(k + (every))) if (NEAR_SCREEN(ZX(z, k), ZY(z, k)))

static void fx_rings(Surf *s, u16 t, u8 every, u8 spacing, u8 period, u8 life, u8 slow)
{
    u8 k;
    EACH_W(k, EV(every)) {
        u16 age = (u16)((u16)(t - k * spacing) % period), r;
        u8 id;
        if (age > life) continue;
        r = slow ? age / 9 : age * 2 / 9;
        if (r > 6) r = 6;
        id = (u8)(SHP_RING + 2 * r + (age >= life * 2 / 3));
        SURF_CTN8(k, id, WX(k), WY(k));
        surf_spr(id, WX(k), WY(k), s->wet);
    }
}
#include "surface_sparks.inc"           // surf_sparkle_walk: the sparkles' walk and pixels
// a white point that flashes a cross on its first frames, one anchor in `every` (<= 5) at a
// time. Anchor k's point: h = k * 7 + b * 13 (u16), drawn when h % every is 0, at h % 9 - 4
// and (h >> 3) % 5 - 2 from it. Four divisions an anchor were 28k a frame on Gariland's canals
// (2026-12-16, the fluidity check's player part with 15 in the set: 6.9M of the layer's
// 10.6M): 7 and every (2, 5) share no factor, so the drawing anchors are every `every`-th,
// h walks by 7 * every and its remainders with it, divided again only where h wraps. Same
// points as the divisions for every t (checked exhaustively on the PC, 2026-12-16: 44M
// drawing anchors, 0 differ); an anchor whose cross is off the screen is skipped. The walk
// and the pixels are one 68000 loop (surface_sparks.inc).
static void fx_sparkle(Surf *s, u16 t, u8 every, u8 life, u8 cross, u8 n)   // n: WN, or WNC (18's points)
{
    u16 b = (u16)(t / life), h = (u16)(b * 13), d = (u16)(7 * every), k = 0;
    SurfSpkFr fr;
    while (h % every) { h = (u16)(h + 7); k++; }
    if (k >= n) return;
    fr.end = &s->pts[n]; fr.pstep = (u16)(every * 4); fr.d = d;
    fr.tstep1 = surf_tc ? (u16)sizeof (SurfTile) : 0; fr.tstep = (u16)(every * fr.tstep1);
    fr.dm9 = (u16)(d % 9); fr.dq = (u16)(d >> 3); fr.dr = (u16)(d & 7);
    fr.star = (u16)(t % life < cross); fr.every = every; fr.pad = 0;
    surf_sparkle_walk((const s16 (*)[2])&s->pts[k], surf_tc ? &s->wt[k] : RT_NULL, &fr, h, (u16)(h % 9),
                      (u16)((h >> 3) % 5), (u16)(h & 7), st.camx, st.camy, s->wet);
}
static void fx_stars(Surf *s, u16 t, u8 every)
{
    u8 k;
    EACH_W(k, 1) {
        u16 u = (u16)(t + k * 8), slot = u / 24;
        if ((u16)(k + slot * 3) % every) continue;
        SURF_CT1(k); surf_spr((u8)(SHP_STAR + (u % 24 < 10)), WX(k), WY(k), s->wet);
    }
}
// A particle's anchor and place, drawn afresh at each of its cycles (user 2026-12-15: the drops
// and the bubbles came back to the same places): a hash of (cycle, slot), one 16 x 16 multiply;
// the anchor from its high byte (k = hi * WN / 256), the offsets from its low bits.
static u16 __attribute__((unused)) surf_mix(u16 a)
{
    a = (u16)(a * 40503u);
    return (u16)(a ^ (a >> 7));
}
#define SURF_MIX_K(h) ((u8)((u16)(((h) >> 8) * (u16)WN) >> 8))
static void fx_bubbles(Surf *s, u16 t)
{
    // a bubble per two anchors, each on its own clock (slots 23 frames apart: b and the cycle
    // n carried from slot to slot), rising 12 px over 60 frames from a place drawn afresh each
    // cycle; b / 5 as (b 205) >> 10 (exact under 60): no division a bubble
    u8 j, e = EV(2), nd = (u8)((WN + e - 1) / e);
    u16 b = (u16)(t % 60), n = (u16)(t / 60);
    for (j = 0; j < nd; j++) {
        u16 h = surf_mix((u16)(n * 61u + j));
        u8 k = SURF_MIX_K(h);
        if (NEAR_SCREEN(WX(k), WY(k))) {
            s16 x = (s16)(WX(k) + (s16)(h & 7) + (s16)(h >> 3 & 3) - 5);
            s16 y = (s16)(WY(k) + 2 + (s16)(h >> 5 & 3) - (s16)((u16)(b * 205) >> 10));
            SURF_CTN8(k, SHP_BUBBLE, x, y);
            surf_spr(SHP_BUBBLE, x, y, s->wet);
        }
        b = (u16)(b + 23); if (b >= 60) { b = (u16)(b - 60); n++; }
    }
}
// a fish per seven anchors, swimming to the next anchors and back: 64 frames, 32 resting
static void fx_fish(Surf *s, u16 t)
{
    u8 k;
    EACH_WC(k, 7) {
        u16 u = (u16)(t + k * 41), seg = (u16)(u / 96 % 4), f = u % 96;
        u8 a = (u8)((k + (seg < 2 ? seg : 4 - seg)) % WNC), b = (u8)((k + (seg < 2 ? seg + 1 : 3 - seg)) % WNC);
        s16 x0 = WX(a), y0 = WY(a), x1 = WX(b), y1 = WY(b), x, y;
        if (f > 64) f = 64;
        x = (s16)(x0 + (s16)((s16)(x1 - x0) * (s16)f / 64));
        y = (s16)(y0 + (s16)((s16)(y1 - y0) * (s16)f / 64));
        if (surf_tc) surf_ct_under(s, (u8)(SHP_FISH + (x1 < x0)), x, y);
        surf_spr((u8)(SHP_FISH + (x1 < x0)), x, y, s->wet);
    }
}
static void fx_leaves(Surf *s, u16 t)
{
    // a leaf per four anchors (user 2026-12-15: too many to the square metre, and the old ones
    // jumped back every 16 px), each on its own 256-frame clock (slots 89 apart): it lies on a
    // place drawn afresh, drifts a pixel every 32 frames sideways and every 64 down the water,
    // swaying, and sinks for its last 32 frames to come back elsewhere
    u8 j, e = EV(4), nd = (u8)((WN + e - 1) / e);
    for (j = 0; j < nd; j++) {
        u16 u = (u16)(t + j * 89u), f = (u16)(u & 255), h = surf_mix((u16)((u >> 8) * 61u + j));
        u8 k = SURF_MIX_K(h);
        s16 x, y, d = (s16)(f >> 5);
        if (f >= 224 || !NEAR_SCREEN(WX(k), WY(k))) continue;
        x = (s16)(WX(k) + (s16)(h & 15) - 8 + ((h & 16) ? d : (s16)-d));
        y = (s16)(WY(k) + (s16)(h >> 5 & 7) - 4 + (s16)(f >> 6) + (SURF_SIN[(u8)((f >> 1) + j * 9) & 63] >> 6));
        SURF_CTN8(k, SHP_LEAF, x, y);
        surf_spr(SHP_LEAF, x, y, s->wet);
    }
}
static void fx_rain(Surf *s, u16 t, u8 every, u8 slow)
{
    // a drop per `every` anchors, each on its own clock (slots 37 frames apart: age and the
    // fall n carried from slot to slot), falling 10 frames on the water of an anchor drawn
    // afresh each fall, anywhere on its tile (user 2026-12-15: "toujours les memes" places)
    u8 j, e = EV(every), nd = (u8)((WN + e - 1) / e);
    u16 age, n;
    if (slow) t >>= 1;
    age = (u16)(t % 10); n = (u16)(t / 10);
    for (j = 0; j < nd; j++) {
        u16 h = surf_mix((u16)(n * 61u + j));
        u8 k = SURF_MIX_K(h);
        if (NEAR_SCREEN(WX(k), WY(k))) {
            s16 x = (s16)(WX(k) + (s16)(h & 15) - 8), y = (s16)(WY(k) + (s16)(h >> 4 & 7) - 4);
            SURF_CTN8(k, SHP_RAIN + age, x, y);
            surf_spr((u8)(SHP_RAIN + age), x, y, s->wet);
        }
        age = (u16)(age + 7); n = (u16)(n + 3);
        if (age >= 10) { age = (u16)(age - 10); n++; }
    }
}
static void fx_steam(Surf *s, u16 t, u8 every, u8 n)   // n: WN, or WNC (36's)
{
    // column n = 2 k + j: n 7 % 13 and age (t + 9 n) % 56 carried from anchor to anchor (k steps
    // by e), age 3 / 10 as (age 3 205) >> 11 (exact under 1029): no division (2026-12-15)
    u8 k, j, e = EV(every);
    u16 a7 = 0, ag = (u16)(t % 56), d7 = (u16)(14 * e % 13), d9 = (u16)(18 * e % 56);
    for (k = 0; k < n; k = (u8)(k + e)) {
        if (NEAR_SCREEN(WX(k), WY(k))) {
            u16 b7 = a7, age = ag;
            for (j = 0; j < 2; j++) {
                u16 n = (u16)(k * 2 + j);
                if (j && (k & 1)) break;      // 1.5 columns an anchor
                surf_col_light((s16)(WX(k) + (s16)b7 - 6 + (SURF_SIN[(u8)(age * 2 + n * 7) & 63] >> 6)),
                               (s16)(WY(k) + 3 - (s16)((u16)(age * 3 * 205) >> 11)), (s16)(4 + (age >> 3)), age < 37);
                b7 = (u16)(b7 + 7); if (b7 >= 13) b7 = (u16)(b7 - 13);
                age = (u16)(age + 9); if (age >= 56) age = (u16)(age - 56);
            }
        }
        a7 = (u16)(a7 + d7); if (a7 >= 13) a7 = (u16)(a7 - 13);
        ag = (u16)(ag + d9); if (ag >= 56) ag = (u16)(ag - 56);
    }
}
static void fx_hot(Surf *s, u16 t)
{
    u8 k;
    EACH_WC(k, EV(2)) {
        u16 age = (u16)((t + k * 3) % 30);
        u8 id = (u8)(SHP_HOT + 2 * (age / 10) + (age >= 18));
        SURF_CTN8(k, id, WX(k), WY(k));
        surf_spr(id, WX(k), WY(k), s->wet);
    }
    fx_steam(s, t, 2, WNC);            // (one anchor in two: 167k -> under 70k, 2026-12-15)
}
static void fx_puffs(Surf *s, u16 t)
{
    u8 k;
    EACH_W(k, EV(3)) {
        u16 age = (u16)((t + k * 9) % 60);
        surf_disc(RT_NULL, (s16)(WX(k) + (SURF_SIN[(u8)(age + k * 9) & 63] >> 6)), (s16)(WY(k) - (s16)(age * 7 / 25)),
                  (s16)(3 + age / 5), (s16)(2 + age / 12));
    }
}
static void fx_snow(u16 t)
{
    u16 j, dx = (u16)(t / 5), dy = (u16)(t * 2 / 5);
    s32 bx = (s32)dx + st.camx + 320, by = (s32)dy + st.camy + 200;
    SURF_PT_BEGIN;
    // THE LATTICE j (157, 82) mod (160, 100): the 45 flakes spread over the whole screen, the
    // nearest two 18 pixels apart. (97, 61) put them on one diagonal band 7 pixels apart that
    // crossed the screen and came back (user 2026-12-15); the step was searched for the widest gap.
    if (bx >= 2 && bx + 45 * 157 < 0xFFF0L && by >= 0 && by + 45 * 82 < 0xFFF0L) {
        // (j 157 + bx) % 160 and (j 82 + by) % 100 carried from flake to flake (exact: no wrap
        // of the sums), the sine's -2..1 folded back in: no division a flake (2026-12-15)
        u16 rx = (u16)((u16)bx % RT_W), ry = (u16)((u16)by % RT_H), sx = (u16)(157 * surf_pm % RT_W), sy = (u16)(82 * surf_pm % RT_H);
        for (j = 0; j < 45; j = (u16)(j + surf_pm)) {
            s16 x = (s16)(rx + (SURF_SIN[(u8)(t + j * 7) & 63] >> 6));
            if (x < 0) x = (s16)(x + RT_W); else if (x >= RT_W) x = (s16)(x - RT_W);
            SURF_PT(x, ry, 0, RT_NULL); SURF_PT(x, ry - 1, 2, RT_NULL);
            rx = (u16)(rx + sx); if (rx >= RT_W) rx = (u16)(rx - RT_W);
            ry = (u16)(ry + sy); if (ry >= RT_H) ry = (u16)(ry - RT_H);
        }
        SURF_PT_END(RT_NULL);
        return;
    }
    for (j = 0; j < 45; j = (u16)(j + surf_pm)) {
        s16 x = (s16)((u16)(j * 157 + dx + st.camx + (u16)(SURF_SIN[(u8)(t + j * 7) & 63] >> 6) + 320) % RT_W);
        s16 y = (s16)((u16)(j * 82 + dy + st.camy + 200) % RT_H);
        SURF_PT(x, y, 0, RT_NULL); SURF_PT(x, y - 1, 2, RT_NULL);
    }
    SURF_PT_END(RT_NULL);
}
// SNOW IN THREE SIZES (the user, 2026-12-31: variants A and C of six): 48b falls straight and calm, 48c slants in the
// wind. A bigger flake falls faster, as the source's three sprites do. A flake is
// white on the map, even where the map is white, and light grey in the void around it (the user, 2026-12-31): the view's
// depth masks tell at its middle. Each row of a flake: its pixels in the high nibble of a word. A size at a time: the
// lattice (102, 83) mod the box, no two of the fifty under 18 pixels apart, walked by each size's own step.
typedef struct {                         // a size: its rows, the step to its next one
    u16 rows[4]; u8 *light, *dark; u16 sx, sy, last;
    const u8 *line, *mask, *mask2; u16 cx, cy, h;   // the view's depth rows and its two masks, the camera one pixel in
} FlakeJob;
static const u16 SURF_FLAKE[3][4] = { { 0xC000, 0xC000, 0, 0 }, { 0xC000, 0xE000, 0xC000, 0 }, { 0x6000, 0xF000, 0xF000, 0x6000 } };
#define FLAKE_W 168                      // they wrap in a box a little over the screen: none appears or leaves at once
#define FLAKE_H 108
#if defined(__m68k__) && defined(FFT_VIEW_SPLIT)
// Past the right side it writes in the row's hidden bytes (30 a row, 20 seen), left of the screen
// in the row above's: only the corner (y 0, x < 0) has none and is left out, on the PC too. The picture ends at row 99
// (RT_DRAW_ROWS 100): its rows are cut there.
static void __attribute__((noinline)) surf_flakes(const FlakeJob *job, u16 x, u16 y, u16 n, u8 a)
{
    register const FlakeJob *a4 asm("%a4") = job;
    register const s8 *a3 asm("%a3") = SURF_SIN;
    register u16 d4 asm("%d4") = x, d5 asm("%d5") = y, d6 asm("%d6") = (u16)(n - 1), d7 asm("%d7") = a;
    asm volatile("1:\tmoveq\t#63,%%d0\n\tand.w\t%5,%%d0\n\tmove.b\t0(%1,%%d0.w),%%d0\n\text.w\t%%d0\n\tasr.w\t#6,%%d0\n\tadd.w\t%2,%%d0\n\tsubq.w\t#4,%%d0\n"
                 "\tmove.l\t%0,%%a0\n\tmove.w\t20(%0),%%d1\n\tmove.w\t%3,%%d2\n\tsubq.w\t#4,%%d2\n\tbgt.s\t3f\n\tbeq.s\t2f\n"
                 "\tadd.w\t%%d2,%%d1\n\tbmi.w\t8f\n\tadd.w\t%%d2,%%d2\n\tsuba.w\t%%d2,%%a0\n\tmoveq\t#0,%%d2\n"   /* over the top: its rows from y 0 on */
                 "2:\ttst.w\t%%d0\n\tbmi.w\t8f\n"
                 "3:\tmoveq\t#99,%%d3\n\tsub.w\t%%d2,%%d3\n\tbmi.w\t8f\n\tcmp.w\t%%d1,%%d3\n\tbcc.s\t9f\n\tmove.w\t%%d3,%%d1\n"   /* past the bottom */
                 "9:\tswap\t%%d1\n\tmove.w\t%%d2,%%d3\n\tadd.w\t36(%0),%%d3\n\tcmp.w\t38(%0),%%d3\n\tbcc.s\t10f\n"   /* its middle's row of the view */
                 "\tadd.w\t%%d3,%%d3\n\tadd.w\t%%d3,%%d3\n\tmove.l\t22(%0),%%a2\n\tadd.w\t%%d3,%%a2\n"
                 "\tmove.w\t%%d0,%%d1\n\tadd.w\t34(%0),%%d1\n\tmove.w\t%%d1,%%d3\n\tasr.w\t#3,%%d3\n"
                 "\tsub.b\t2(%%a2),%%d3\n\tcmp.b\t3(%%a2),%%d3\n\tbcc.s\t10f\n\tadd.b\t2(%%a2),%%d3\n\tadd.w\t(%%a2),%%d3\n\tnot.w\t%%d1\n"
                 "\tmove.l\t26(%0),%%a1\n\tbtst\t%%d1,0(%%a1,%%d3.w)\n\tbne.s\t11f\n"
                 "\tmove.l\t30(%0),%%a1\n\tbtst\t%%d1,0(%%a1,%%d3.w)\n\tbne.s\t11f\n"
                 "10:\tmove.w\t#-1,%%d1\n\tbra.s\t12f\n11:\tclr.w\t%%d1\n12:\tswap\t%%d1\n"   /* d1 < 0: in the void */
                 "\tmove.w\t%%d2,%%d3\n\tlsl.w\t#4,%%d2\n\tsub.w\t%%d3,%%d2\n\tmove.w\t%%d0,%%d3\n\tasr.w\t#4,%%d3\n\tadd.w\t%%d3,%%d2\n\tadd.w\t%%d2,%%d2\n"   /* 30 y + 2 (x >> 4) */
                 "\tmove.l\t8(%0),%%a1\n\tadd.w\t%%d2,%%a1\n\tmove.l\t12(%0),%%a2\n\tadd.w\t%%d2,%%a2\n\tand.w\t#15,%%d0\n\tcmp.w\t#12,%%d0\n\tbhi.s\t5f\n"
                 "\ttst.l\t%%d1\n\tbmi.s\t13f\n"
                 "4:\tmove.w\t(%%a0)+,%%d2\n\tlsr.w\t%%d0,%%d2\n\tnot.w\t%%d2\n\tand.w\t%%d2,(%%a1)\n\tand.w\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,4b\n\tbra.s\t8f\n"
                 "13:\tmove.w\t(%%a0)+,%%d2\n\tlsr.w\t%%d0,%%d2\n\tor.w\t%%d2,(%%a1)\n\tnot.w\t%%d2\n\tand.w\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,13b\n\tbra.s\t8f\n"
                 "5:\ttst.l\t%%d1\n\tbmi.s\t15f\n"
                 "14:\tmove.w\t(%%a0)+,%%d2\n\tswap\t%%d2\n\tclr.w\t%%d2\n\tlsr.l\t%%d0,%%d2\n\tnot.l\t%%d2\n\tand.l\t%%d2,(%%a1)\n\tand.l\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,14b\n\tbra.s\t8f\n"
                 "15:\tmove.w\t(%%a0)+,%%d2\n\tswap\t%%d2\n\tclr.w\t%%d2\n\tlsr.l\t%%d0,%%d2\n\tor.l\t%%d2,(%%a1)\n\tnot.l\t%%d2\n\tand.l\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,15b\n"
                 "8:\tadd.w\t16(%0),%2\n\tcmp.w\t%6,%2\n\tbcs.s\t6f\n\tsub.w\t%6,%2\n"
                 "6:\tadd.w\t18(%0),%3\n\tcmp.w\t%7,%3\n\tbcs.s\t7f\n\tsub.w\t%7,%3\n"
                 "7:\tadd.w\t#19,%5\n\tdbra\t%4,1b\n"
                 : "+a"(a4), "+a"(a3), "+d"(d4), "+d"(d5), "+d"(d6), "+d"(d7) : "i"(FLAKE_W), "i"(FLAKE_H)
                 : "d0", "d1", "d2", "d3", "a0", "a1", "a2", "memory", "cc");
}
typedef char flake_job_40[sizeof(FlakeJob) == 40 && RT_PBYTES == 30 && RT_H == 100 ? 1 : -1];
#else
static void surf_flakes(const FlakeJob *job, u16 x, u16 y, u16 n, u8 a)
{
    for (; n; n--, a = (u8)(a + 19)) {
        s16 sx = (s16)((s16)x - 4 + (SURF_SIN[a & 63] >> 6)), sy = (s16)((s16)y - 4);
        s16 my = (s16)((sy < 0 ? 0 : sy) + (s16)job->cy), mx = (s16)(sx + (s16)job->cx);
        u16 r, k, sky = 1;
        if ((u16)my < job->h) {
            const u8 *z; s16 z0, zw, zb = (s16)(mx >> 3);
            DEPTH_ROW(my, z, z0, zw);
            if (zb >= z0 && zb < z0 + zw && (z[DEPTH_STRIDE + zb] | z[3UL * DEPTH_STRIDE + zb]) & 0x80 >> (mx & 7)) sky = 0;
        }
        for (r = 0; r <= job->last; r++) if (sx >= 0 || sy > 0)
            for (k = 0; k < 4; k++) if (job->rows[r] >> (15 - k) & 1) {
                s16 px = (s16)(sx + k), py = (s16)(sy + r);
                u8 bit = (u8)(0x80 >> (px & 7)), *l, *d;
                if (px < 0 || px >= RT_W || py < 0 || py >= RT_H) continue;
                l = job->light + SURF_SC_ROW(py) + (px >> 3); d = job->dark + SURF_SC_ROW(py) + (px >> 3);
                if (sky) *l |= bit; else *l &= (u8)~bit;
                *d &= (u8)~bit;
            }
        x = (u16)(x + job->sx); if (x >= FLAKE_W) x = (u16)(x - FLAKE_W);
        y = (u16)(y + job->sy); if (y >= FLAKE_H) y = (u16)(y - FLAKE_H);
    }
}
#endif
static void fx_flakes(u16 t, u8 wind)
{
    // half of them small, one in six big: the lattice's points by six, from these on
    static const u8 pass[4][3] = { { 0, 1, 2 }, { 1, 0, 6 }, { 1, 2, 6 }, { 2, 4, 6 } };   // the size, the first, the step
    u16 n = wind ? 32 : 50, down = (u16)(t % 270), side = (u16)(t % 252), j;
    FlakeJob job;
    job.light = (u8 *)rt_light; job.dark = (u8 *)rt_dark;
    job.line = vbuf; job.mask = vbuf + DEPTH_STRIDE; job.mask2 = vbuf + 3UL * DEPTH_STRIDE;
    job.cx = (u16)(st.camx + 1); job.cy = (u16)(st.camy + 1); job.h = vbuf_rot == st.rot ? SC_H : 0;
    for (j = 0; j < 4; j++) {            // a size's drift, exact at each wrap: 2/5, 4/5, 6/5 of a pixel a step, or 4/5, 6/5, 8/5
        u16 size = pass[j][0], at = pass[j][1], by = pass[j][2];
        u16 x = (u16)(FLAKE_W * 8 + at * 102 - st.camx - (wind ? (u16)(side * (2 * size + 2)) / 3 : 0)) % FLAKE_W;
        u16 y = (u16)(FLAKE_H * 8 + at * 83 - st.camy + (u16)(down * (2 * (size + wind) + 2)) / 5) % FLAKE_H;
        memcpy(job.rows, SURF_FLAKE[size], sizeof job.rows);
        job.last = (u16)(size + 1); job.sx = (u16)(by * 102 % FLAKE_W); job.sy = (u16)(by * 83 % FLAKE_H);
        surf_flakes(&job, x, y, (u16)((n - at + by - 1) / by), (u8)((wind ? t : t >> 1) + at * 19));
    }
}
static void fx_frost(Surf *s, u8 z, u16 t)
{
    u8 k;
    SURF_PT_BEGIN;
    EACH_Z(z, k, 1) {
        u16 h = (u16)(k * 5 + t / 8);
        s16 x, y;
        if (h % 4) continue;
        x = (s16)(ZX(z, k) + (s16)(h % 13) - 6); y = (s16)(ZY(z, k) + (s16)(h % 5) - 2);
        SURF_PT(x, y, 0, RT_NULL);
        if ((t & 7) < 4) {
            SURF_PT(x + 1, y, 0, RT_NULL); SURF_PT(x - 1, y, 0, RT_NULL);
            SURF_PT(x, y + 1, 0, RT_NULL); SURF_PT(x, y - 1, 0, RT_NULL);
        }
    }
    SURF_PT_END(RT_NULL);
}
// the chimneys of a 52b: three veiled puffs each, rising slowly from the tile's top
static void fx_chimneys(const u8 *cells, u16 t)
{
    u8 n, c, k;
    if (!cells) return;
    n = cells[0];
    for (c = 0; c < n; c++) {
        u16 cell = RD16(cells, 1 + c), node;
        s16 u, v, x, y;
        node = node_at((s16)(cell % MAP_W), (s16)(cell / MAP_W), 0);
        if (node >= MAP_N) continue;
        view_of(st.rot, (s16)(cell % MAP_W), (s16)(cell / MAP_W), &u, &v);
        x = (s16)(scene_x(st.rot, u, v) - st.camx);
        y = (s16)(scene_y(u, v) - map_tiles[node].stand * (HU / 2) - st.camy);
        for (k = 0; k < 3; k++) {
            u16 age = (u16)((t + k * 30 + c * 11) % 90);
            surf_puff((s16)(x + (s16)(age >> 3)), (s16)(y - (s16)((age * 5) >> 4)), (u16)(2 + (age >> 4)));
        }
    }
}

// ---------------------------------------------------------------- white through the tiles
// A white-texture effect (scales, caustics) drawn straight through each visible water tile's
// row masks, with no window plane: the same pixels as through the plane (the tops tile the
// plane, white is idempotent; check_surface_fx.c), ~16k + 1.6k a visible tile on the TI.
// surf_pan: one row in two (the scene's even rows) while the camera moves. The texture is
// row (y + ty) & 31 of `tile` rotated left by sx.
#ifdef __m68k__
// A tile at screen x: w0 = x >> 4, s = x & 15; the tile's row rotated right by s lands on the
// long at word w0 (him) and the word after (lom: the rotation's wrapped bits); the texture
// rows are kept rotated for word w0's parity (surf_tx[w0 & 1]) and 56 deep, so a tile's 12
// rows (24 at one in two) never wrap.
static u32 surf_tx[2][56];
static const u32 *surf_txs;
static u16 surf_txx = 0xFFFF;
static void surf_tex(const u32 *tile, u16 sx)
{
    if (tile == surf_txs && sx == surf_txx) return;
    surf_txs = tile; surf_txx = sx;
    {                                    // 32 rows rotated left by sx (ror by 32 - sx: <= 16 either way)
        register const u32 *a0 asm("%a0") = tile;
        register u32 *a1 asm("%a1") = surf_tx[0];
        register u32 *a2 asm("%a2") = surf_tx[1];
        register u16 d2 asm("%d2") = (u16)(sx & 31);
        asm volatile(
            "\tmoveq\t#31,%%d0\n"
            "\tcmp.w\t#16,%%d2\n"
            "\tjbhi\t2f\n"
            "1:\tmove.l\t(%%a0)+,%%d1\n\trol.l\t%%d2,%%d1\n\tmove.l\t%%d1,(%%a1)+\n\tswap\t%%d1\n\tmove.l\t%%d1,(%%a2)+\n"
            "\tdbra\t%%d0,1b\n\tjbra\t4f\n"
            "2:\tneg.w\t%%d2\n\tadd.w\t#32,%%d2\n"
            "3:\tmove.l\t(%%a0)+,%%d1\n\tror.l\t%%d2,%%d1\n\tmove.l\t%%d1,(%%a1)+\n\tswap\t%%d1\n\tmove.l\t%%d1,(%%a2)+\n"
            "\tdbra\t%%d0,3b\n"
            "4:\tlea\t-128(%%a1),%%a0\n\tmoveq\t#5,%%d0\n"     /* rows 32-55 again: 24 longs each */
            "5:\tmove.l\t(%%a0)+,(%%a1)+\n\tmove.l\t(%%a0)+,(%%a1)+\n\tmove.l\t(%%a0)+,(%%a1)+\n\tmove.l\t(%%a0)+,(%%a1)+\n\tdbra\t%%d0,5b\n"
            "\tlea\t-128(%%a2),%%a0\n\tmoveq\t#5,%%d0\n"
            "6:\tmove.l\t(%%a0)+,(%%a2)+\n\tmove.l\t(%%a0)+,(%%a2)+\n\tmove.l\t(%%a0)+,(%%a2)+\n\tmove.l\t(%%a0)+,(%%a2)+\n\tdbra\t%%d0,6b\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2) : : "d0", "d1", "memory", "cc");
    }
}
// a tile's rows: d1 = its row rotated right by s, & texture; white where d1 & him on the long
// at a1/a2, where d1 & lom (swapped) on the word after; one row in two (hv) skips a row of
// both the tile and the texture
#define SURF_KW_ROW(LM, LT, NX) \
    "1:\tmove.l\t" LM ",%%d1\n" NX "\tjbeq\t4f\n" \
    "\tror.l\t%%d3,%%d1\n\tand.l\t" LT ",%%d1\n" \
    "\tmove.l\t%%d1,%%d2\n\tand.l\t%%d4,%%d1\n\tjbeq\t2f\n" \
    "\tnot.l\t%%d1\n\tand.l\t%%d1,(%%a1)\n\tand.l\t%%d1,(%%a2)\n" \
    "2:\tand.l\t%%d5,%%d2\n\tjbeq\t3f\n" \
    "\tswap\t%%d2\n\tnot.w\t%%d2\n\tand.w\t%%d2,4(%%a1)\n\tand.w\t%%d2,4(%%a2)\n"
static inline void __attribute__((always_inline)) surf_kw_rows(const u32 *m, u8 *pl, u8 *pd, const u32 *tx,
                                                               u16 n, u16 sh, u32 him, u32 lom, u8 hv)
{
    register const u32 *a0 asm("%a0") = m;
    register u8 *a1 asm("%a1") = pl;
    register u8 *a2 asm("%a2") = pd;
    register const u32 *a3 asm("%a3") = tx;
    register u16 d0 asm("%d0") = (u16)(n - 1);
    register u16 d3 asm("%d3") = sh;
    register u32 d4 asm("%d4") = him;
    register u32 d5 asm("%d5") = lom;
    if (!hv)
        asm volatile(SURF_KW_ROW("(%%a0)+", "(%%a3)+", "")
            "3:\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d0,1b\n\tjbra\t5f\n"
            "4:\taddq.l\t#4,%%a3\n\tjbra\t3b\n5:\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d0) : "d"(d3), "d"(d4), "d"(d5) : "d1", "d2", "memory", "cc");
    else
        asm volatile(SURF_KW_ROW("(%%a0)", "(%%a3)", "\taddq.l\t#8,%%a0\n")
            "3:\taddq.l\t#8,%%a3\n\tlea\t60(%%a1),%%a1\n\tlea\t60(%%a2),%%a2\n\tdbra\t%%d0,1b\n\tjbra\t5f\n"
            "4:\tjbra\t3b\n5:\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d0) : "d"(d3), "d"(d4), "d"(d5) : "d1", "d2", "memory", "cc");
}
#undef SURF_KW_ROW
#endif
static void surf_twhite(Surf *s, const u32 *tile, u16 vy, u16 sx)
{
    const SurfTile *t = s->wt, *te = t + s->nwt;
    u16 ty = (u16)(vy + st.camy);
#ifdef __m68k__
    surf_tex(tile, (u16)(sx + st.camx));
    for (; t < te; t++) {                // the left side from word 0 (the wrapped low bits
        s16 x = (s16)(t->x - st.camx), yt = (s16)(t->y - st.camy), r = 0, re = t->rows, w0;   // masked),
        u16 sh, y;                       // the right from word 8
        u32 him, lom;
        if (x <= -23 || x >= RT_W || yt <= -12 || yt >= RT_H) continue;
        if (yt < 0) r = (s16)-yt;
        if (yt + re > RT_H) re = (s16)(RT_H - yt);
        if (surf_pan && ((t->y + r) & 1)) r++;
        if (r >= re) continue;
        if (x < 0) { w0 = 0; sh = (u16)(32 + x); him = 0xFFFFFFFFUL << (u16)-x; lom = 0; }
        else if (x >= 144) { w0 = 8; sh = (u16)(x - 128); him = 0xFFFFFFFFUL >> sh; lom = 0; }
        else { w0 = (s16)(x >> 4); sh = (u16)(x & 15); him = 0xFFFFFFFFUL >> sh; lom = w0 == 8 ? 0 : ~him; }
        y = (u16)(yt + r);
        surf_kw_rows(t->m + r, (u8 *)rt_light + SURF_SC_ROW(y) + 2 * w0, (u8 *)rt_dark + SURF_SC_ROW(y) + 2 * w0,
                     surf_tx[w0 & 1] + ((y + ty) & 31), (u16)(surf_pan ? (re - r + 1) >> 1 : re - r), sh, him, lom, surf_pan);
    }
#else
    const u32 *rt = surf_rot(&surf_ra, tile, (u16)(sx + st.camx));
    for (; t < te; t++) {                // the tile's row as two screen longs (c0, c0 + 1)
        s16 x = (s16)(t->x - st.camx), yt = (s16)(t->y - st.camy), r = 0, re = t->rows, c0;
        u16 sh;
        if (x <= -32 || x >= RT_W || yt <= -12 || yt >= RT_H) continue;
        if (yt < 0) r = (s16)-yt;
        if (yt + re > RT_H) re = (s16)(RT_H - yt);
        if (surf_pan && ((t->y + r) & 1)) r++;
        sh = (u16)(x & 31); c0 = (s16)(x >> 5);
        for (; r < re; r = (s16)(r + 1 + surf_pan)) {
            u32 mm = t->m[r], w, m;
            u8 y = (u8)(yt + r);
            PlaneWord *pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y)) + c0;
            PlaneWord *pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y)) + c0;
            if (!mm) continue;
            w = rt[(y + ty) & 31];
            if (c0 >= 0 && (m = mm >> sh)) { m = ~(SURF_NAT(m) & w); *pl &= m; *pd &= m; }
            if (sh && c0 < 4 && (m = mm << (32 - sh))) { m = ~(SURF_NAT(m) & w); pl[1] &= m; pd[1] &= m; }
        }
    }
#endif
}

#if SURF_USE(SURF_1) || SURF_USE(SURF_11)
// The scales through the visible tiles' rows (surf_twhite's walk): their period is 24, so the
// word after a tile's long reads a column of the table of its own.
static void surf_tscales(Surf *s)
{
    const SurfTile *t = s->wt, *te = t + s->nwt;
    for (; t < te; t++) {
        s16 x = (s16)(t->x - st.camx), yt = (s16)(t->y - st.camy), r = 0, re = t->rows;
        if (x <= -23 || x >= RT_W || yt <= -12 || yt >= RT_H) continue;
        if (yt < 0) r = (s16)-yt;
        if (yt + re > RT_H) re = (s16)(RT_H - yt);
        if (surf_pan && ((t->y + r) & 1)) r++;
        if (r >= re) continue;
        {
            u16 y = (u16)(yt + r), q = (u16)(y + st.camy) % 12;
#ifdef __m68k__
            u16 sh, w0;
            u32 him, lom;
            if (x < 0) { w0 = 0; sh = (u16)(32 + x); him = 0xFFFFFFFFUL << (u16)-x; lom = 0; }
            else if (x >= 144) { w0 = 8; sh = (u16)(x - 128); him = 0xFFFFFFFFUL >> sh; lom = 0; }
            else { w0 = (u16)x >> 4; sh = (u16)(x & 15); him = 0xFFFFFFFFUL >> sh; lom = w0 == 8 ? 0 : ~him; }
            {
                register const u32 *a0 asm("%a0") = t->m + r;
                register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y) + 2 * w0;
                register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y) + 2 * w0;
                register const u32 *a3 asm("%a3") = surf_sc[w0 % 3] + q;
                register const u32 *a4 asm("%a4") = surf_sc[(u16)(w0 + 2) % 3] + q;
                register u16 d0 asm("%d0") = (u16)(surf_pan ? (re - r + 1) >> 1 : re - r) - 1;
                register u16 d3 asm("%d3") = sh;
                register u32 d4 asm("%d4") = him;
                register u32 d5 asm("%d5") = lom;
                register u16 d6 asm("%d6") = surf_pan ? 4 : 0, d7 asm("%d7") = surf_pan ? 60 : 30;
                asm volatile(
                    "1:\tmove.l\t(%%a0)+,%%d1\n\tadda.w\t%%d6,%%a0\n\ttst.l\t%%d1\n\tbeq.s\t3f\n"
                    "\tror.l\t%%d3,%%d1\n\tmove.l\t%%d1,%%d2\n\tand.l\t(%%a3),%%d1\n\tand.l\t%%d4,%%d1\n\tbeq.s\t2f\n"
                    "\tnot.l\t%%d1\n\tand.l\t%%d1,(%%a1)\n\tand.l\t%%d1,(%%a2)\n"
                    "2:\tand.l\t%%d5,%%d2\n\tbeq.s\t3f\n"
                    "\tswap\t%%d2\n\tand.w\t(%%a4),%%d2\n\tnot.w\t%%d2\n\tand.w\t%%d2,4(%%a1)\n\tand.w\t%%d2,4(%%a2)\n"
                    "3:\taddq.l\t#4,%%a3\n\tadda.w\t%%d6,%%a3\n\taddq.l\t#4,%%a4\n\tadda.w\t%%d6,%%a4\n"
                    "\tadda.w\t%%d7,%%a1\n\tadda.w\t%%d7,%%a2\n\tdbra\t%%d0,1b\n"
                    : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+d"(d0)
                    : "d"(d3), "d"(d4), "d"(d5), "d"(d6), "d"(d7) : "d1", "d2", "memory", "cc");
            }
#else
            u16 sh = (u16)(x & 31);
            s16 c0 = (s16)(x >> 5);
            for (; r < re; r = (s16)(r + 1 + surf_pan), y = (u16)(y + 1 + surf_pan), q = (u16)(q + 1 + surf_pan)) {
                u32 mm = t->m[r], m;
                PlaneWord *pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y)) + c0;
                PlaneWord *pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y)) + c0;
                if (c0 >= 0 && (m = mm >> sh)) { m = ~(SURF_NAT(m) & surf_sc[2 * c0 % 3][q]); *pl &= m; *pd &= m; }
                if (sh && c0 < 4 && (m = mm << (32 - sh))) { m = ~(SURF_NAT(m) & surf_sc[2 * (c0 + 1) % 3][q]); pl[1] &= m; pd[1] &= m; }
            }
#endif
        }
    }
}
#endif

#include "surface_life.inc"                // the second wave: the water's life
#include "surface_sky.inc"                 // ...its ground and sky
#if SURF_HAS_FALLS
#include "surface_falls.inc"               // ...and the falls
#endif

// The caustics drift along world +X whatever the view (user 2026-12-15: in the Studio their
// direction turned with the camera): world +X's screen signs in this view, an iso axis (2:1),
// as offsets of the tile (k_tile shows texture x + sx, y + vy: the picture moves by -(sx, vy))
#if SURF_USE(SURF_5) || SURF_USE(SURF_5B) || SURF_USE(SURF_32)
static u8 surf_drot = 0xFF;
static s8 surf_ddx, surf_ddy;
static void surf_drift(u16 t, u16 *sx, u16 *vy)
{
    if (surf_drot != st.rot) {
        s16 u0, v0, u1, v1;
        surf_drot = st.rot;
        view_of(st.rot, 0, 0, &u0, &v0); view_of(st.rot, 1, 0, &u1, &v1);
        surf_ddx = scene_x(st.rot, u1, v1) < scene_x(st.rot, u0, v0) ? -1 : 1;
        surf_ddy = scene_y(u1, v1) < scene_y(u0, v0) ? -1 : 1;
    }
    *sx = surf_ddx < 0 ? (u16)-(t >> 4) : (u16)(t >> 4);
    *vy = surf_ddy < 0 ? (u16)-(t >> 5) : (u16)(t >> 5);
}
#endif

// effect fx (its zone z, its index i in the battle's list) drawn this frame
static void surf_draw(u8 fx, u8 z, u8 i)
{
    Surf *s = surf;
    u16 t = s->t;
    const u8 *zp = z < 3 ? s->zp[z] : RT_NULL;
    switch (fx) {
    case SURF_1: case SURF_11: if (SURF_USE(SURF_1) || SURF_USE(SURF_11)) {
        surf_scales(t, fx == SURF_11);
        if (surf_tc) surf_tscales(s);
        else k_scales(s->wet, s->wy0, s->wy1);} break;
    case SURF_5: if (SURF_USE(SURF_5)) { u16 sx, vy; surf_drift(t, &sx, &vy);
        if (surf_tc) surf_twhite(s, SURF_CAUSTIC, vy, sx);
        else k_tile(s->wet, s->wy0, s->wy1, SURF_CAUSTIC, vy, sx, OP_WHITE);} break;
    case SURF_5B: case SURF_32: if (SURF_USE(SURF_5B) || SURF_USE(SURF_32)) { u16 sx, vy; surf_drift(t, &sx, &vy);
        if (surf_tc) surf_twhite(s, SURF_CAUSTIC_S, vy, sx);
        else k_tile(s->wet, s->wy0, s->wy1, SURF_CAUSTIC_S, vy, sx, OP_WHITE);} break;
    case SURF_15: if (SURF_USE(SURF_15)) { fx_sparkle(s, t, 2, 8, 2, WN);} break;
    case SURF_15B: if (SURF_USE(SURF_15B)) { fx_sparkle(s, t, 5, 16, 4, WN);} break;
    case SURF_19: if (SURF_USE(SURF_19)) { fx_stars(s, t, 7);} break;
    case SURF_29: if (SURF_USE(SURF_29)) { k_rowshift(s->wet, s->wy0, (u8)(s->wy0 + 22 < s->wy1 ? s->wy0 + 22 : s->wy1), 60, (u16)(t >> 2));} break;
    case SURF_29B: if (SURF_USE(SURF_29B)) { k_rowshift(s->wet, s->wy0, (u8)(s->wy0 + 22 < s->wy1 ? s->wy0 + 22 : s->wy1), 100, (u16)(t >> 2));} break;
    case SURF_29C: if (SURF_USE(SURF_29C)) { fx_core_ripple(s, t);} break;
    case SURF_9: if (SURF_USE(SURF_9)) { fx_rings(s, t, 2, 6, 64, 30, 0);} break;
    case SURF_9B: if (SURF_USE(SURF_9B)) { fx_rings(s, t, 2, 12, 120, 60, 1);} break;
    case SURF_9C: if (SURF_USE(SURF_9C)) { fx_rings(s, t, 5, 30, 120, 60, 1);} break;
    case SURF_23: if (SURF_USE(SURF_23)) { fx_bubbles(s, t);} break;
    case SURF_24D: case SURF_24E: if (SURF_USE(SURF_24D) || SURF_USE(SURF_24E)) { fx_fish(s, t);} break;
    case SURF_25: case SURF_25B: if (SURF_USE(SURF_25) || SURF_USE(SURF_25B)) { fx_leaves(s, t);} break;
    case SURF_27: if (SURF_USE(SURF_27)) { fx_rain(s, t, 1, 0);} break;
    case SURF_27B: if (SURF_USE(SURF_27B)) { fx_rain(s, t, 2, 1);} break;
    case SURF_33: if (SURF_USE(SURF_33)) { fx_steam(s, t, 1, WN);} break;
    case SURF_36: if (SURF_USE(SURF_36)) { fx_hot(s, t);} break;
    case SURF_37: if (SURF_USE(SURF_37)) { fx_puffs(s, t);} break;
    case SURF_44: if (SURF_USE(SURF_44)) { k_rowshift(RT_NULL, 0, 30, 60, (u16)(t >> 2));} break;
    case SURF_48: if (SURF_USE(SURF_48)) { fx_snow(t);} break;
    case SURF_48B: if (SURF_USE(SURF_48B)) { fx_flakes(t, 0);} break;
    case SURF_48C: if (SURF_USE(SURF_48C)) { fx_flakes(t, 1);} break;
    case SURF_49: if (SURF_USE(SURF_49)) { fx_frost(s, z, t);} break;
    case SURF_52B: if (SURF_USE(SURF_52B)) { fx_chimneys(s->cells[i], t);} break;
#if SURF_USE(SURF_55)
    case SURF_55: fx_frog(s, t); break;
#endif
#if SURF_USE(SURF_55B)
    case SURF_55B: fx_reeds(s, t, 1, 0, 8); break;
#endif
#if SURF_USE(SURF_56)
    case SURF_56: fx_marsh(s, t); break;
#endif
#if SURF_USE(SURF_56E)
    case SURF_56E: fx_dragons(s, t); break;
#endif
#if SURF_USE(SURF_58)
    case SURF_58: fx_branch(s, t); break;
#endif
#if SURF_USE(SURF_33B)
    case SURF_33B: fx_wisps(s, t, 5, 100, 0); break;
#endif
#if SURF_USE(SURF_36B)
    case SURF_36B: fx_wisps(s, t, 10, 70, 1); break;
#endif
#if SURF_USE(SURF_60)
    case SURF_60: fx_fireflies(s, z, t); break;
#endif
#if SURF_USE(SURF_60B)
    case SURF_60B: fx_fireflies_cells(s->cells[i], t); break;
#endif
#if SURF_USE(SURF_62)
    case SURF_62: fx_birds(t, 0); break;
#endif
#if SURF_USE(SURF_62B)
    case SURF_62B: fx_birds(t, 1); break;
#endif
#if SURF_USE(SURF_63)
    case SURF_63: fx_cloud(t); break;
#endif
#if SURF_USE(SURF_66B)
    case SURF_66B: fx_storm(s, z, t); break;
#endif
#if SURF_USE(SURF_67)
    case SURF_67: fx_shafts(s->cells[i], t); break;
#endif
#if SURF_USE(SURF_69)
    case SURF_69: fx_torches(s->cells[i], t); break;
#endif
#if SURF_USE(SURF_71)
    case SURF_71: fx_fall_leaves(s, z, t); break;
#endif
#if SURF_USE(SURF_72)
    case SURF_72: fx_bats(s->cells[i], t); break;
#endif
#if SURF_USE(SURF_65)
    case SURF_65: fx_steps(s, t, 0); break;
#endif
#if SURF_USE(SURF_65B)
    case SURF_65B: fx_steps(s, t, 1); break;
#endif
#if SURF_USE(SURF_68B)
    case SURF_68B: fx_crows(s->cells[i], t); break;
#endif
    }
}
