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
// k_tile and k_two in 68000 on the TI (2026-12-15, the >70k effects' pass 1: the C beside
// them on the PC, the capacity carrier's TI checksum unchanged): the row loop and the five
// longs in registers, the tile row a table index (k_dtwo's), an empty mask long skipped.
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
// k_two: mw = m & w, mg = m & g (g = the grey row & ~w): l = (l & ~mw) | mg, d &= ~(mw | mg)
#define KW_LONG "\tmove.l\t(%%a0)+,%%d0\n\tand.l\t%%d7,%%d0\n\tbeq.s\t3f\n\tmove.l\t%%d0,%%d1\n\tand.l\t%%d4,%%d0\n\tand.l\t%%d5,%%d1\n" \
                "\tmove.l\t%%d0,%%d6\n\tor.l\t%%d1,%%d6\n\tnot.l\t%%d6\n\tand.l\t%%d6,(%%a2)\n" \
                "\tnot.l\t%%d0\n\tand.l\t%%d0,(%%a1)\n\tor.l\t%%d1,(%%a1)\n3:\taddq.l\t#4,%%a1\n\taddq.l\t#4,%%a2\n"
static void __attribute__((noinline)) k_two(const u8 *mask, u8 y0, u8 y1, const u32 *tw, const u32 *tg, u16 vy, u16 sx)
{
    register const u32 *a4 asm("%a4") = surf_rot(&surf_rb, tg, (u16)(sx + st.camx));
    register const u32 *a3 asm("%a3") = surf_rot(&surf_ra, tw, (u16)(sx + st.camx));   // (every caller has a white tile)
    register const u8 *a0 asm("%a0") = mask + (u16)y0 * SURF_PB;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register u16 d2 asm("%d2") = (u16)(y1 - y0 - 1);
    register u16 d3 asm("%d3") = (u16)(((u16)(y0 + vy + st.camy) & 31) << 2);
    if (y0 >= y1) return;
    asm volatile("1:\tmove.l\t0(%%a3,%%d3.w),%%d4\n\tmove.l\t0(%%a4,%%d3.w),%%d5\n\tmove.l\t%%d4,%%d0\n\tnot.l\t%%d0\n"
                 "\tand.l\t%%d0,%%d5\n\taddq.w\t#4,%%d3\n\tand.w\t#124,%%d3\n\tmove.l\t%%d4,%%d7\n\tor.l\t%%d5,%%d7\n"
                 KW_LONG KW_LONG KW_LONG KW_LONG KW_LONG
                 "\tlea\t10(%%a1),%%a1\n\tlea\t10(%%a2),%%a2\n\tdbra\t%%d2,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2), "+d"(d3) : "a"(a3), "a"(a4)
                 : "d0", "d1", "d4", "d5", "d6", "d7", "memory", "cc");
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
static void k_two(const u8 *mask, u8 y0, u8 y1, const u32 *tw, const u32 *tg, u16 vy, u16 sx)
{
    const u32 *rw = tw ? surf_rot(&surf_ra, tw, (u16)(sx + st.camx)) : RT_NULL;
    const u32 *rg = surf_rot(&surf_rb, tg, (u16)(sx + st.camx));
    u16 ty = (u16)(vy + st.camy);
    u32 w = 0, g = 0;
    SURF_SPAN(mask, y0, y1, { w = rw ? rw[(y + ty) & 31] : 0; g = rg[(y + ty) & 31] & ~w; },
              { u32 mw = m & w, mg = m & g; *pl = (*pl & ~mw) | mg; *pd &= ~(mw | mg); });
}
#endif
// The night water (user 2026-12-14: the water's colour is the effect's, not the map's): k_dark
// paints it dark grey (the dark plane alone) before 17's moon; k_dtwo is k_dark then k_two's
// grey (no white) in one pass, light grey under the tile (10f's clouds). In 68000 on the TI
// (asm by default, CLAUDE.md), the C beside it on the PC; the capacity carrier's checksum
// (check_capacity_render.py --surf 22 / 19) proves them equal. Every long of the rows is read,
// an empty one skipped: 10f 215k -> 80k (C, one pass) -> see SURFACE_FX.md.
#if RT_PBYTES - SURF_PB != 10
#error k_dark/k_dtwo step 10 bytes from a mask row's end to the screen row's next
#endif
#ifdef __m68k__
#define KD_LONG(OPS) "\tmove.l\t(%%a0)+,%%d0\n\tbeq.s\t3f\n" OPS "3:\taddq.l\t#4,%%a1\n\taddq.l\t#4,%%a2\n"
#define KD_DARK KD_LONG("\tor.l\t%%d0,(%%a2)\n\tnot.l\t%%d0\n\tand.l\t%%d0,(%%a1)\n")
#define KD_DTWO KD_LONG("\tmove.l\t%%d0,%%d5\n\tand.l\t%%d4,%%d5\n\tmove.l\t%%d0,%%d6\n\tnot.l\t%%d6\n" \
                        "\tand.l\t%%d6,(%%a1)\n\tor.l\t%%d5,(%%a1)\n\teor.l\t%%d0,%%d5\n" \
                        "\tand.l\t%%d6,(%%a2)\n\tor.l\t%%d5,(%%a2)\n")
static void __attribute__((noinline)) k_dark(const u8 *mask, u8 y0, u8 y1)
{
    register const u8 *a0 asm("%a0") = mask + (u16)y0 * SURF_PB;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register u16 d2 asm("%d2") = (u16)(y1 - y0 - 1);
    if (y0 >= y1) return;
    asm volatile("1:\n" KD_DARK KD_DARK KD_DARK KD_DARK KD_DARK
                 "\tlea\t10(%%a1),%%a1\n\tlea\t10(%%a2),%%a2\n\tdbra\t%%d2,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2) : : "d0", "memory", "cc");
}
static void __attribute__((noinline)) k_dtwo(const u8 *mask, u8 y0, u8 y1, const u32 *tg, u16 vy, u16 sx)
{
    register const u32 *a3 asm("%a3") = surf_rot(&surf_rb, tg, (u16)(sx + st.camx));
    register const u8 *a0 asm("%a0") = mask + (u16)y0 * SURF_PB;
    register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(y0);
    register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(y0);
    register u16 d2 asm("%d2") = (u16)(y1 - y0 - 1);
    register u16 d3 asm("%d3") = (u16)(((u16)(y0 + vy + st.camy) & 31) << 2);   // the tile row's byte
    if (y0 >= y1) return;
    asm volatile("1:\tmove.l\t0(%%a3,%%d3.w),%%d4\n\taddq.w\t#4,%%d3\n\tand.w\t#124,%%d3\n"
                 KD_DTWO KD_DTWO KD_DTWO KD_DTWO KD_DTWO
                 "\tlea\t10(%%a1),%%a1\n\tlea\t10(%%a2),%%a2\n\tdbra\t%%d2,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2), "+d"(d3) : "a"(a3)
                 : "d0", "d4", "d5", "d6", "memory", "cc");
}
#else
static void k_dark(const u8 *mask, u8 y0, u8 y1)
{
    SURF_SPAN(mask, y0, y1, (void)0, { *pl &= ~m; *pd |= m; });
}
static void k_dtwo(const u8 *mask, u8 y0, u8 y1, const u32 *tg, u16 vy, u16 sx)
{
    const u32 *rg = surf_rot(&surf_rb, tg, (u16)(sx + st.camx));
    u16 ty = (u16)(vy + st.camy);
    u32 g = 0;
    SURF_SPAN(mask, y0, y1, g = rg[(y + ty) & 31],
              { u32 mg = m & g; *pl = (*pl & ~m) | mg; *pd = (*pd & ~m) | (m ^ mg); });
}
#endif
// a fixed pattern (the scales), white under it; `two`: every other world row only (19b,
// 2026-12-15: 82k on its river maps, the target 70k)
#if defined(__m68k__) && RT_PBYTES - SURF_PB == 10
static void __attribute__((noinline)) k_pat(const u8 *mask, u8 y0, u8 y1, u32 w, u8 two)
{
    register const u8 *a0 asm("%a0");
    register u8 *a1 asm("%a1");
    register u8 *a2 asm("%a2");
    register u16 d2 asm("%d2");
    register u32 d4 asm("%d4") = w;
    register u16 d3 asm("%d3") = two ? SURF_PB : 0;
    register u16 d5 asm("%d5") = two ? 10 + RT_PBYTES : 10;
    if (two && ((y0 + st.camy) & 1)) y0++;
    if (y0 >= y1) return;
    a0 = mask + (u16)y0 * SURF_PB; a1 = (u8 *)rt_light + SURF_SC_ROW(y0); a2 = (u8 *)rt_dark + SURF_SC_ROW(y0);
    d2 = (u16)(two ? (y1 - y0 + 1) / 2 - 1 : y1 - y0 - 1);
    asm volatile("1:\n" KT_WHITE KT_WHITE KT_WHITE KT_WHITE KT_WHITE
                 "\tadda.w\t%%d3,%%a0\n\tadda.w\t%%d5,%%a1\n\tadda.w\t%%d5,%%a2\n\tdbra\t%%d2,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2) : "d"(d4), "d"(d3), "d"(d5) : "d0", "memory", "cc");
}
#else
static void k_pat(const u8 *mask, u8 y0, u8 y1, u32 w, u8 two)
{
    if (!two) {
        SURF_SPAN(mask, y0, y1, (void)0, { u32 a = ~(m & w); *pl &= a; *pd &= a; });
        return;
    }
    if ((y0 + st.camy) & 1) y0++;
    for (; y0 < y1; y0 += 2)
        SURF_SPAN(mask, y0, y0 + 1, (void)0, { u32 a = ~(m & w); *pl &= a; *pd &= a; });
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
// compiled shapes, and the sprites composed each frame (banners)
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
static const u32 SCALE_A = 0xC3C3C3C3UL, SCALE_B = 0x87878787UL;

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

static void fx_scales(Surf *s, u16 t, u16 slide, u8 two)
{
    u32 w = ((t / 12) & 1) ? SCALE_A : SCALE_B;
    k_pat(s->wet, s->wy0, s->wy1, SURF_NAT(surf_rol(w, (u16)(st.camx + slide))), two);
}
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
// the moon's column of dashes down the water, under the anchor nearest the middle of ALL the
// water's anchors: a place in the world, not on the screen (user 2026-12-15: under the visible
// anchor nearest the screen's middle, the column followed the cursor as the camera moved).
// A row is written a long at a time (2026-12-14: 161k -> see SURFACE_FX.md): pixel x of row y
// is white where bit (x + y) & 31 of the row's noise word is set, on the water; the table holds
// each word bit-reversed (tools/surface_fx.py), so a long of the row is that word rotated left
// by y, whatever the long. (Drawn only on a still camera with the plane: SN_WET, no SN_PAN.)
static void fx_moon(Surf *s, u16 t)
{
    s16 y, c0 = RT_W / 2, best = 0x7FFF, mx, top = 0x7FFF, bot = -0x7FFF, wy0, wy1;
    u16 t4 = (u16)(t / 4);
    s32 sum = 0;
    u8 k;
    if (!WNC) return;                    // the column on the wide water only (user 2026-12-16):
    for (k = 0; k < WNC; k++) sum += s->pts[k][0];   // its anchors' middle, its rows' span
    mx = (s16)(sum / WNC);               // (once a frame, WNC anchors: no division in a loop)
    for (k = 0; k < WNC; k++) {
        s16 d = (s16)(s->pts[k][0] - mx);
        if (d < 0) d = (s16)-d;
        if (d < best) { best = d; c0 = WX(k); }
        if (WY(k) - 6 < top) top = (s16)(WY(k) - 6);
        if (WY(k) + 8 > bot) bot = (s16)(WY(k) + 8);
    }
    if (c0 < -16 || c0 >= RT_W + 16) return;   // the column is off screen
    wy0 = top > s->wy0 ? top : s->wy0; wy1 = bot < s->wy1 ? bot : s->wy1;
#ifdef __m68k__
    {   // THE COLUMN IN 68000 (2026-12-15): a row's centre, half-width, span and noise word in
        // registers, its one or two longs whitened on the water; rows two apart, pointers stepped
        struct { s16 c0, t, wy0, nc, end; } q;
        s16 ys = (s16)(wy0 < 0 ? 0 : wy0 & ~1), ye = (s16)(wy1 < RT_H ? wy1 : RT_H);
        if (ys >= ye) return;
        q.c0 = c0; q.t = (s16)t; q.wy0 = wy0; q.nc = (s16)(st.camy + t4); q.end = ye;
        {
            register const u8 *a0 asm("%a0") = s->wet + (u16)ys * SURF_PB;
            register u8 *a1 asm("%a1") = (u8 *)rt_light + SURF_SC_ROW(ys);
            register u8 *a2 asm("%a2") = (u8 *)rt_dark + SURF_SC_ROW(ys);
            register const s8 *a3 asm("%a3") = SURF_SIN;
            register const u32 *a4 asm("%a4") = SURF_NOISE;
            register void *a5 asm("%a5") = &q;
            register s16 d7 asm("%d7") = ys;
            asm volatile(
                "1:\tmove.w\t%6,%%d0\n\tadd.w\t%%d0,%%d0\n\tadd.w\t%%d0,%%d0\n\tadd.w\t2(%5),%%d0\n\tand.w\t#63,%%d0\n"
                "\tmove.b\t0(%3,%%d0.w),%%d0\n\text.w\t%%d0\n\tasr.w\t#6,%%d0\n\tadd.w\t(%5),%%d0\n"   /* c */
                "\tmove.w\t%6,%%d1\n\tsub.w\t4(%5),%%d1\n\tbpl.s\t2f\n\tmoveq\t#0,%%d1\n"
                "2:\tasr.w\t#3,%%d1\n\taddq.w\t#2,%%d1\n"                                       /* hw */
                "\tmove.w\t%%d0,%%d2\n\tsub.w\t%%d1,%%d2\n\tbpl.s\t3f\n\tmoveq\t#0,%%d2\n"    /* x0 */
                "3:\tmove.w\t%%d0,%%d3\n\tadd.w\t%%d1,%%d3\n\tcmp.w\t#159,%%d3\n\tble.s\t4f\n\tmove.w\t#159,%%d3\n"   /* x1 */
                "4:\tcmp.w\t%%d2,%%d3\n\tblt\t9f\n"
                "\tmove.w\t%6,%%d4\n\tadd.w\t6(%5),%%d4\n\tand.w\t#31,%%d4\n\tadd.w\t%%d4,%%d4\n\tadd.w\t%%d4,%%d4\n"
                "\tmove.l\t0(%4,%%d4.w),%%d4\n\tmove.w\t%6,%%d5\n\tand.w\t#31,%%d5\n\trol.l\t%%d5,%%d4\n"   /* bits */
                "\tmove.w\t%%d2,%%d5\n\tlsr.w\t#5,%%d5\n\tmove.w\t%%d3,%%d1\n\tlsr.w\t#5,%%d1\n\tsub.w\t%%d5,%%d1\n"   /* j0, j1 - j0 */
                "\tadd.w\t%%d5,%%d5\n\tadd.w\t%%d5,%%d5\n"
                "\tand.w\t#31,%%d2\n\tmoveq\t#-1,%%d0\n\tlsr.l\t%%d2,%%d0\n"                    /* m0 */
                "\tand.w\t#31,%%d3\n\tneg.w\t%%d3\n\tadd.w\t#31,%%d3\n\tmoveq\t#-1,%%d2\n\tlsl.l\t%%d3,%%d2\n"   /* m1 */
                "\ttst.w\t%%d1\n\tbne.s\t5f\n\tand.l\t%%d2,%%d0\n\tbra.s\t6f\n"
                "5:\tand.l\t%%d4,%%d2\n\tand.l\t4(%0,%%d5.w),%%d2\n\tnot.l\t%%d2\n\tand.l\t%%d2,4(%1,%%d5.w)\n\tand.l\t%%d2,4(%2,%%d5.w)\n"
                "6:\tand.l\t%%d4,%%d0\n\tand.l\t0(%0,%%d5.w),%%d0\n\tnot.l\t%%d0\n\tand.l\t%%d0,0(%1,%%d5.w)\n\tand.l\t%%d0,0(%2,%%d5.w)\n"
                "9:\tlea\t%c8(%1),%1\n\tlea\t%c8(%2),%2\n\tlea\t%c9(%0),%0\n\taddq.w\t#2,%6\n\tcmp.w\t8(%5),%6\n\tblt\t1b\n"
                : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+a"(a5), "+d"(d7) : "i"(0), "i"(2 * RT_PBYTES), "i"(2 * SURF_PB)
                : "d0", "d1", "d2", "d3", "d4", "d5", "memory", "cc");
        }
        return;
    }
#endif
    for (y = (s16)(wy0 & ~1); y < wy1 && y < RT_H; y += 2) {
        s16 c = (s16)(c0 + (SURF_SIN[(u8)(y * 4 + t) & 63] >> 6)), hw = (s16)(2 + (y - wy0) / 8);
        s16 x0 = (s16)(c - hw), x1 = (s16)(c + hw);
        u32 bits;
        const PlaneWord *mk;
        PlaneWord *pl, *pd;
        u8 j, j1;
        if (y < 0) continue;
        if (x0 < 0) x0 = 0;
        if (x1 > RT_W - 1) x1 = RT_W - 1;
        if (x0 > x1) continue;
        bits = surf_rol(SURF_NOISE[(u16)(y + st.camy + t4) & 31], (u16)y);
        j = (u8)(x0 >> 5); j1 = (u8)(x1 >> 5);
        mk = (const PlaneWord *)(s->wet + (u16)y * SURF_PB) + j;
        pl = (PlaneWord *)((u8 *)rt_light + SURF_SC_ROW(y)) + j;
        pd = (PlaneWord *)((u8 *)rt_dark + SURF_SC_ROW(y)) + j;
        for (; j <= j1; j++, mk++, pl++, pd++) {
            u32 m = bits, a;
            if (j == (u8)(x0 >> 5)) m &= 0xFFFFFFFFUL >> (x0 & 31);
            if (j == j1) m &= 0xFFFFFFFFUL << (31 - (x1 & 31));
            a = SURF_NAT(m) & *mk;
            *pl &= ~a; *pd &= ~a;
        }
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
static void fx_pads(Surf *s, u16 t)
{
    u8 k;
    EACH_WC(k, 5) SURF_CT1(k), surf_spr(SHP_PAD, (s16)(WX(k) + (((t + k * 17) / 30) & 1)), WY(k), s->wet);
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
// a blade of grass: six pixels up from (x0, y), row k2 bent by SIN(ph + 3 k2) * k2 >> 9 (-2..1),
// black, its top two dark grey; on the mask's pixels (surf_plot's, pixel for pixel, user
// 2026-12-14 "mega gourmand": 224k on Gariland). The rows walk up by a stride: no multiply.
static void surf_blade(s16 x0, s16 y, u8 ph, const u8 *mask)
{
    const u8 *mr;
    u8 *lr, *dr, k2;
    s16 s5;
    if (surf_tc || !mask || (u16)(x0 - 2) >= RT_W - 3 || (u16)(y - 5) >= RT_H - 5) {   // moving, at an edge
        for (k2 = 0; k2 < 6; k2++)
            surf_plot((s16)(x0 + (SURF_SIN[(u8)(ph + k2 * 3) & 63] * (s16)k2 >> 9)), (s16)(y - k2), (u8)(k2 < 4 ? 3 : 2), mask);
        return;
    }
    // whole on the screen. The bend SIN * K >> 9 is, SIN being -127..127: 0 on row 0, SIN >> 7
    // (0 or -1) on rows 1-4 (4 * 127 < 512), (SIN + 4 SIN) >> 9 on row 5 -- the same pixels.
    mr = mask + (u16)y * SURF_PB; lr = (u8 *)rt_light + (u16)y * RT_PBYTES; dr = (u8 *)rt_dark + (u16)y * RT_PBYTES;
    s5 = SURF_SIN[(u8)(ph + 15) & 63];
#ifdef __m68k__
    // a pixel: bit 7 - (x & 7) = ~x mod 8 of byte x >> 3 (btst/bset take a byte's bit mod 8)
#define SURF_BLADE_OP_1 "bset"           // black: light and dark set
#define SURF_BLADE_OP_0 "bclr"           // dark grey: light clear, dark set
#define SURF_BLADE_PX(X, BLACK) asm volatile(                                                   \
        "move.w %0,%%d0\n\tmove.w %%d0,%%d1\n\tasr.w #3,%%d1\n\tnot.w %%d0\n\t"                 \
        "btst %%d0,0(%1,%%d1.w)\n\tbeq.s 1f\n\t"                                                \
        SURF_BLADE_OP_##BLACK " %%d0,0(%2,%%d1.w)\n\t"                                          \
        "bset %%d0,0(%3,%%d1.w)\n1:"                                                            \
        : : "d"((s16)(X)), "a"(mr), "a"(lr), "a"(dr) : "d0", "d1", "cc", "memory")
#else
#define SURF_BLADE_PX(X, BLACK) do { s16 x_ = (s16)(X); u8 b_ = (u8)(0x80 >> (x_ & 7)), c_ = (u8)(x_ >> 3); \
        if (mr[c_] & b_) { if (BLACK) lr[c_] |= b_; else lr[c_] &= (u8)~b_; dr[c_] |= b_; } } while (0)
#endif
#define SURF_BLADE_UP() (mr -= SURF_PB, lr -= RT_PBYTES, dr -= RT_PBYTES)
    SURF_BLADE_PX(x0, 1); SURF_BLADE_UP();
    SURF_BLADE_PX(x0 + (SURF_SIN[(u8)(ph + 3) & 63] >> 7), 1); SURF_BLADE_UP();
    SURF_BLADE_PX(x0 + (SURF_SIN[(u8)(ph + 6) & 63] >> 7), 1); SURF_BLADE_UP();
    SURF_BLADE_PX(x0 + (SURF_SIN[(u8)(ph + 9) & 63] >> 7), 1); SURF_BLADE_UP();
    SURF_BLADE_PX(x0 + (SURF_SIN[(u8)(ph + 12) & 63] >> 7), 0); SURF_BLADE_UP();
    SURF_BLADE_PX(x0 + ((s16)(s5 + (s5 << 2)) >> 9), 0);
#undef SURF_BLADE_PX
#undef SURF_BLADE_UP
}
static void fx_algae(Surf *s, u16 t)
{
    u8 h = (u8)(t / 2), k, a7 = 0, b3 = 0, j;   // n = 2 k + j: n * 7 % 13, n * 3 % 5, h + n * 5
    for (k = 0; k < WNC; k++)          // (a core: the wide water's anchors)
        for (j = 0; j < 2; j++) {
            if (NEAR_SCREEN(WX(k), WY(k)))
                surf_blade((s16)(WX(k) + a7 - 6), (s16)(WY(k) + b3), h, s->wet);
            a7 = (u8)(a7 + 7); if (a7 >= 13) a7 = (u8)(a7 - 13);
            b3 = (u8)(b3 + 3); if (b3 >= 5) b3 = (u8)(b3 - 5);
            h = (u8)(h + 5);
        }
}
// zone effects
static u8 fx_gust(u16 t, u16 every, u16 lasts) { return (u16)(t % every) < lasts; }
static void fx_stagnant(Surf *s, u8 z, u16 t)
{
    u8 k;                                // (lightened 2026-12-15, user "70k max": one anchor in
    EACH_Z(z, k, 6)                      // six, not three, discs 4 px narrower and 2 rows lower:
        surf_disc(s->zp[z], (s16)(ZX(z, k) + (SURF_SIN[(u8)(t / 2 + k * 11) & 63] >> 6)), ZY(z, k),
                  (s16)(10 + (k & 3) * 2), 5);   // 235k -> under 70k)
}
// trails of wind blowing across the zone, one from an anchor in four
static void fx_wind(Surf *s, u8 z, u16 t, u8 every, u8 twin)
{
    u8 k, j;
    SURF_PT_BEGIN;
#ifdef __m68k__
    // IN 68000 (2026-12-15): a trail's sixteen points worked and drawn dark grey (light bit
    // cleared, dark set) in registers, its twin three rows lower on the first twelve
    if (!surf_tc) {
        EACH_Z(z, k, EV(every)) {
            register u8 *a1 asm("%a1") = (u8 *)rt_light;
            register u8 *a2 asm("%a2") = (u8 *)rt_dark;
            register const s8 *a3 asm("%a3") = SURF_SIN;
            register s32 a4 asm("%a4") = ZX(z, k) - 54;   // bx
            register s32 a5 asm("%a5") = ZY(z, k) + 8;    // by
            register u16 d7 asm("%d7") = (u16)(t + k * 24);
            register u16 d5 asm("%d5") = twin ? 12 : 0;   // the twin's points
            asm volatile(
                "\tmoveq\t#0,%%d6\n"
                "1:\tmove.w\t%5,%%d0\n\tsub.w\t%%d6,%%d0\n\tand.w\t#127,%%d0\n"          /* u */
                "\tmove.w\t%%d0,%%d1\n\tsub.w\t#45,%%d1\n\tcmp.w\t#30,%%d1\n\tbcc.s\t2f\n"
                "\tadd.w\t%%d1,%%d1\n\tmove.w\t%%d1,%%d2\n\tand.w\t#63,%%d1\n\tmove.b\t0(%2,%%d1.w),%%d1\n\text.w\t%%d1\n"
                "\tasr.w\t#5,%%d1\n\tadd.w\t%3,%%d1\n\tadd.w\t#54,%%d1\n"              /* x = bx + 54 + SIN >> 5 */
                "\tadd.w\t#16,%%d2\n\tand.w\t#63,%%d2\n\tmove.b\t0(%2,%%d2.w),%%d2\n\text.w\t%%d2\n"
                "\tasr.w\t#5,%%d2\n\tadd.w\t%4,%%d2\n\tsub.w\t#15,%%d2\n\tbra.s\t3f\n"  /* y = by - 15 + SIN >> 5 */
                "2:\tmove.w\t%3,%%d1\n\tadd.w\t%%d0,%%d1\n\tlsr.w\t#2,%%d0\n\tmove.w\t%4,%%d2\n\tsub.w\t%%d0,%%d2\n"
                "3:\tcmp.w\t%7,%%d1\n\tbcc.s\t9f\n"                                      /* x off the screen: both */
                "\tmove.w\t%%d1,%%d3\n\tlsr.w\t#3,%%d3\n\tnot.w\t%%d1\n"
                "\tcmp.w\t%8,%%d2\n\tbcc.s\t4f\n"
                "\tmove.w\t%%d2,%%d4\n\tlsl.w\t#4,%%d4\n\tsub.w\t%%d2,%%d4\n\tadd.w\t%%d4,%%d4\n\tadd.w\t%%d3,%%d4\n"
                "\tbclr\t%%d1,0(%0,%%d4.w)\n\tbset\t%%d1,0(%1,%%d4.w)\n"
                "4:\tcmp.w\t%%d5,%%d6\n\tbcc.s\t9f\n\taddq.w\t#3,%%d2\n\tcmp.w\t%8,%%d2\n\tbcc.s\t9f\n"
                "\tmove.w\t%%d2,%%d4\n\tlsl.w\t#4,%%d4\n\tsub.w\t%%d2,%%d4\n\tadd.w\t%%d4,%%d4\n\tadd.w\t%%d3,%%d4\n"
                "\tbclr\t%%d1,0(%0,%%d4.w)\n\tbset\t%%d1,0(%1,%%d4.w)\n"
                "9:\taddq.w\t#1,%%d6\n\tcmp.w\t#16,%%d6\n\tbcs\t1b\n"
                : "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+a"(a5), "+d"(d7), "+d"(d5)
                : "i"(RT_W), "i"(RT_H)
                : "d0", "d1", "d2", "d3", "d4", "d6", "memory", "cc");
        }
        return;
    }
#endif
    EACH_Z(z, k, EV(every)) {
        s16 bx = (s16)(ZX(z, k) - 54), by = (s16)(ZY(z, k) + 8);
        for (j = 0; j < 16; j++) {
            u16 u = (u16)((t - j + k * 24) & 127);
            s16 x = (s16)(bx + u), y = (s16)(by - (s16)(u >> 2));
            if (u >= 45 && u < 75) {
                x = (s16)(bx + 54 + (SURF_SIN[(u8)((u - 45) * 2) & 63] >> 5));
                y = (s16)(by - 15 + (SURF_SIN[(u8)((u - 45) * 2 + 16) & 63] >> 5));
            }
            SURF_PT(x, y, 2, RT_NULL);
            if (twin && j < 12) SURF_PT(x, y + 3, 2, RT_NULL);
        }
    }
    SURF_PT_END(RT_NULL);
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
static void fx_gold(Surf *s, u8 z, u16 t)
{
    u8 k, j;
    u16 a = (u16)(t / 3 % 24), b = (u16)(t / 4 % 20);
    SURF_PT_BEGIN;   // (n 13 + t / 3) % 24, (n 7 + t / 4) % 20 for
    k_tile(s->zp[z], 0, RT_H, SURF_SHAFT, 0, (u16)(t >> 2), OP_LIGHTEN);   // n = 2 k + j, carried
#ifdef __m68k__
    // IN 68000 (2026-12-15): every anchor's two motes, a and b carried in d5's two words, drawn
    // light grey (light set, dark cleared) on the zone's pixels
    if (!surf_tc && s->zp[z] && ZN(z)) {
        register const u8 *a0 asm("%a0") = s->zp[z];
        register u8 *a1 asm("%a1") = (u8 *)rt_light;
        register u8 *a2 asm("%a2") = (u8 *)rt_dark;
        register const s16 *a3 asm("%a3") = &s->zpts[z][0][0];
        register s32 a4 asm("%a4") = st.camx;
        register s32 a5 asm("%a5") = st.camy;
        register u32 d5 asm("%d5") = (u32)b << 16 | a;
        register u16 d7 asm("%d7") = (u16)(ZN(z) - 1);
#define GOLD_CNT(L1, L2) "\tadd.w\t#13,%%d5\n\tcmp.w\t#24,%%d5\n\tbcs.s\t" #L1 "f\n\tsub.w\t#24,%%d5\n" \
        #L1 ":\tswap\t%%d5\n\taddq.w\t#7,%%d5\n\tcmp.w\t#20,%%d5\n\tbcs.s\t" #L2 "f\n\tsub.w\t#20,%%d5\n" #L2 ":\tswap\t%%d5\n"
        asm volatile(
            "1:\tmove.w\t(%3)+,%%d3\n\tsub.w\t%4,%%d3\n\tmove.w\t(%3)+,%%d4\n\tsub.w\t%5,%%d4\n"
            "\tmove.w\t%%d3,%%d0\n\tadd.w\t#40,%%d0\n\tcmp.w\t#240,%%d0\n\tbcc\t7f\n"   /* NEAR_SCREEN, else */
            "\tmove.w\t%%d4,%%d0\n\tadd.w\t#40,%%d0\n\tcmp.w\t#180,%%d0\n\tbcc\t7f\n"   /* the counters only */
            "\tmoveq\t#1,%%d1\n"                                                      /* j: two motes */
            "2:\tmove.w\t%%d1,-(%%sp)\n\tbeq\t6f\n"                              /* the first mote only (70k max) */
            "\tmove.w\t%%d3,%%d0\n\tadd.w\t%%d5,%%d0\n\tsub.w\t#12,%%d0\n"           /* x + a - 12 */
            "\tmove.l\t%%d5,%%d6\n\tswap\t%%d6\n\tmove.w\t%%d4,%%d1\n\tsub.w\t%%d6,%%d1\n"   /* y - b */
            "\tcmp.w\t%8,%%d0\n\tbcc.s\t6f\n\tcmp.w\t%9,%%d1\n\tbcc.s\t6f\n"
            "\tmove.w\t%%d0,%%d2\n\tlsr.w\t#3,%%d2\n\tnot.w\t%%d0\n"
            "\tmove.w\t%%d1,%%d6\n\tlsl.w\t#2,%%d6\n\tadd.w\t%%d1,%%d6\n\tlsl.w\t#2,%%d6\n\tadd.w\t%%d2,%%d6\n"
            "\tbtst\t%%d0,0(%0,%%d6.w)\n\tbeq.s\t6f\n"
            "\tmove.w\t%%d1,%%d6\n\tlsl.w\t#4,%%d6\n\tsub.w\t%%d1,%%d6\n\tadd.w\t%%d6,%%d6\n\tadd.w\t%%d2,%%d6\n"
            "\tbset\t%%d0,0(%1,%%d6.w)\n\tbclr\t%%d0,0(%2,%%d6.w)\n"
            "6:\n" GOLD_CNT(3, 4)
            "\tmove.w\t(%%sp)+,%%d1\n\tdbra\t%%d1,2b\n\tbra.s\t8f\n"
            "7:\n" GOLD_CNT(3, 4) GOLD_CNT(3, 4)
            "8:\tdbra\t%7,1b\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+a"(a5), "+d"(d5), "+d"(d7)
            : "i"(RT_W), "i"(RT_H)
            : "d0", "d1", "d2", "d3", "d4", "d6", "memory", "cc");
#undef GOLD_CNT
        return;
    }
#endif
    for (k = 0; k < ZN(z); k++) {        // (2026-12-15: two divisions a particle were most of 42)
        s16 x = ZX(z, k), y = ZY(z, k);
        u8 on = NEAR_SCREEN(x, y);
        for (j = 0; j < 2; j++) {
            if (on && !j) SURF_PT(x + (s16)a - 12, y - (s16)b, 1, s->zp[z]);   // (one mote of two: 70k max)
            a = (u16)(a + 13); if (a >= 24) a = (u16)(a - 24);
            b = (u16)(b + 7); if (b >= 20) b = (u16)(b - 20);
        }
    }
    SURF_PT_END(s->zp[z]);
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
// row (y + ty) & 31 of `tile` rotated left by sx, or the constant kw when tile is 0.
#ifdef __m68k__
// A tile at screen x: w0 = x >> 4, s = x & 15; the tile's row rotated right by s lands on the
// long at word w0 (him) and the word after (lom: the rotation's wrapped bits); the texture
// rows are kept rotated for word w0's parity (surf_tx[w0 & 1]) and 56 deep, so a tile's 12
// rows (24 at one in two) never wrap.
static u32 surf_tx[2][56];
static const u32 *surf_txs;
static u16 surf_txx = 0xFFFF;
static void surf_tex(const u32 *tile, u16 sx, u32 kw)
{
    if (tile && tile == surf_txs && sx == surf_txx) return;
    surf_txs = tile; surf_txx = sx;
    if (!tile) {
        u16 i;
        u32 k2 = kw << 16 | kw >> 16;
        for (i = 0; i < 56; i++) { surf_tx[0][i] = kw; surf_tx[1][i] = k2; }
        return;
    }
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
static void surf_twhite(Surf *s, const u32 *tile, u16 vy, u16 sx, u32 kw)
{
    const SurfTile *t = s->wt, *te = t + s->nwt;
    u16 ty = (u16)(vy + st.camy);
#ifdef __m68k__
    surf_tex(tile, (u16)(sx + st.camx), kw);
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
    const u32 *rt = tile ? surf_rot(&surf_ra, tile, (u16)(sx + st.camx)) : RT_NULL;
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
            w = rt ? rt[(y + ty) & 31] : kw;
            if (c0 >= 0 && (m = mm >> sh)) { m = ~(SURF_NAT(m) & w); *pl &= m; *pd &= m; }
            if (sh && c0 < 4 && (m = mm << (32 - sh))) { m = ~(SURF_NAT(m) & w); pl[1] &= m; pd[1] &= m; }
        }
    }
#endif
}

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
        if (surf_tc) surf_twhite(s, RT_NULL, 0, 0, SURF_NAT(surf_rol(((t / 12) & 1) ? SCALE_A : SCALE_B, (u16)st.camx)));
        else fx_scales(s, t, 0, 0);} break;
    case SURF_3: case SURF_3B: case SURF_3C: if (SURF_USE(SURF_3) || SURF_USE(SURF_3B) || SURF_USE(SURF_3C)) { k_rowshift(s->wet, s->wy0, s->wy1, 40, (u16)(t >> 2));} break;
    case SURF_5: if (SURF_USE(SURF_5)) { u16 sx, vy; surf_drift(t, &sx, &vy);
        if (surf_tc) surf_twhite(s, SURF_CAUSTIC, vy, sx, 0);
        else k_tile(s->wet, s->wy0, s->wy1, SURF_CAUSTIC, vy, sx, OP_WHITE);} break;
    case SURF_5B: case SURF_32: if (SURF_USE(SURF_5B) || SURF_USE(SURF_32)) { u16 sx, vy; surf_drift(t, &sx, &vy);
        if (surf_tc) surf_twhite(s, SURF_CAUSTIC_S, vy, sx, 0);
        else k_tile(s->wet, s->wy0, s->wy1, SURF_CAUSTIC_S, vy, sx, OP_WHITE);} break;
    case SURF_7: if (SURF_USE(SURF_7)) { k_tile(s->edge, s->wy0, s->wy1, SURF_CAUSTIC, (u16)(t >> 3), (u16)(t >> 1), OP_WHITE);} break;
    case SURF_31: if (SURF_USE(SURF_31)) {
        fx_scales(s, t, 0, 0);
        k_tile(s->edge, s->wy0, s->wy1, SURF_CAUSTIC, (u16)(t >> 3), (u16)(t >> 1), OP_WHITE);} break;
    case SURF_12: if (SURF_USE(SURF_12)) { fx_algae(s, t);} break;
    case SURF_10: case SURF_10C: if (SURF_USE(SURF_10) || SURF_USE(SURF_10C)) { k_two(s->wet, s->wy0, s->wy1, SURF_CLOUD_W, SURF_CLOUD_G, 0, (u16)(t / 6));} break;
    case SURF_10B: if (SURF_USE(SURF_10B)) { fx_scales(s, t, 0, 0); k_two(s->wet, s->wy0, s->wy1, SURF_CLOUD_W, SURF_CLOUD_G, 0, (u16)(t / 6));} break;
    case SURF_10E: if (SURF_USE(SURF_10E)) { k_tile(s->wet, s->wy0, s->wy1, SURF_CLOUD_W, 0, (u16)(t / 6), OP_DARKEN);} break;
    case SURF_10F: if (SURF_USE(SURF_10F)) { k_dtwo(s->wet, s->wy0, s->wy1, SURF_CLOUD_W, 0, (u16)(t / 6)); fx_moon(s, t);} break;
    case SURF_15: if (SURF_USE(SURF_15)) { fx_sparkle(s, t, 2, 8, 2, WN);} break;
    case SURF_15B: if (SURF_USE(SURF_15B)) { fx_sparkle(s, t, 5, 16, 4, WN);} break;
    case SURF_17: if (SURF_USE(SURF_17)) { k_dark(s->wet, s->wy0, s->wy1); fx_moon(s, t);} break;
    case SURF_18: if (SURF_USE(SURF_18)) {
        k_rowshift(s->wet, s->wy0, (u8)(s->wy0 + 26 < s->wy1 ? s->wy0 + 26 : s->wy1), 30, (u16)(t >> 1));
        fx_sparkle(s, t, 2, 8, 2, WNC);} break;
    case SURF_19: if (SURF_USE(SURF_19)) { fx_stars(s, t, 7);} break;
    case SURF_19B: if (SURF_USE(SURF_19B)) { fx_scales(s, 0, (u16)(t >> 3), 1); fx_stars(s, t, 7);} break;
    case SURF_29: if (SURF_USE(SURF_29)) { k_rowshift(s->wet, s->wy0, (u8)(s->wy0 + 22 < s->wy1 ? s->wy0 + 22 : s->wy1), 60, (u16)(t >> 2));} break;
    case SURF_29B: if (SURF_USE(SURF_29B)) { k_rowshift(s->wet, s->wy0, (u8)(s->wy0 + 22 < s->wy1 ? s->wy0 + 22 : s->wy1), 100, (u16)(t >> 2));} break;
    case SURF_9: if (SURF_USE(SURF_9)) { fx_rings(s, t, 2, 6, 64, 30, 0);} break;
    case SURF_9B: if (SURF_USE(SURF_9B)) { fx_rings(s, t, 2, 12, 120, 60, 1);} break;
    case SURF_9C: if (SURF_USE(SURF_9C)) { fx_rings(s, t, 5, 30, 120, 60, 1);} break;
    case SURF_23: if (SURF_USE(SURF_23)) { fx_bubbles(s, t);} break;
    case SURF_24D: case SURF_24E: if (SURF_USE(SURF_24D) || SURF_USE(SURF_24E)) { fx_fish(s, t);} break;
    case SURF_25: case SURF_25B: if (SURF_USE(SURF_25) || SURF_USE(SURF_25B)) { fx_leaves(s, t);} break;
    case SURF_26: if (SURF_USE(SURF_26)) { k_two(s->wet, s->wy0, s->wy1, SURF_CURRENT_W, SURF_CURRENT_G, 0, (u16)(t >> 1));} break;
    case SURF_27: if (SURF_USE(SURF_27)) { fx_rain(s, t, 1, 0);} break;
    case SURF_27B: if (SURF_USE(SURF_27B)) { fx_rain(s, t, 2, 1);} break;
    case SURF_28C: case SURF_28D: if (SURF_USE(SURF_28C) || SURF_USE(SURF_28D)) { fx_pads(s, t);} break;
    case SURF_33: if (SURF_USE(SURF_33)) { fx_steam(s, t, 1, WN);} break;
    case SURF_34: if (SURF_USE(SURF_34)) { k_rowshift(s->near, 0, RT_H, 60, (u16)(t >> 1));} break;
    case SURF_35: if (SURF_USE(SURF_35)) { k_tile(s->near, 0, RT_H, SURF_FOG, 0, (u16)(t >> 2), OP_VEIL);} break;
    case SURF_36: if (SURF_USE(SURF_36)) { fx_hot(s, t);} break;
    case SURF_37: if (SURF_USE(SURF_37)) { fx_puffs(s, t);} break;
    case SURF_38: case SURF_39: if (SURF_USE(SURF_38) || SURF_USE(SURF_39)) { k_tile(zp, 0, RT_H, SURF_FOG, 0, (u16)(t >> 2), OP_VEIL);} break;
    case SURF_40: if (SURF_USE(SURF_40)) { k_tile(zp, 0, RT_H, SURF_FOG_THICK, 0, (u16)(t >> 2), OP_VEIL);} break;
    case SURF_42: if (SURF_USE(SURF_42)) { if (fx_gust(t, 1350, 120)) fx_gold(s, z, t);} break;
    case SURF_43: if (SURF_USE(SURF_43)) { {
        u16 y0 = (u16)((RT_H - t / 3 % RT_H) % RT_H);
        if (y0 > 66) y0 = 66;
        k_rowshift(zp, (u8)y0, (u8)(y0 + 33), 60, (u16)(t >> 2));
        break;
    }} break;
    case SURF_44: if (SURF_USE(SURF_44)) { k_rowshift(RT_NULL, 0, 30, 60, (u16)(t >> 2));} break;
    case SURF_45: if (SURF_USE(SURF_45)) { if (fx_gust(t, 3600, 150)) k_tile(zp, 0, RT_H, SURF_CURRENT_W, 0, t, OP_LIGHTEN);} break;
    case SURF_46: if (SURF_USE(SURF_46)) { fx_stagnant(s, z, t);} break;
    case SURF_47: if (SURF_USE(SURF_47)) { fx_wind(s, z, t, 4, 1);} break;
    case SURF_47B: if (SURF_USE(SURF_47B)) { fx_wind(s, z, t, 7, 1);} break;
    case SURF_47C: if (SURF_USE(SURF_47C)) { fx_wind(s, z, t, 7, 0);} break;
    case SURF_48: if (SURF_USE(SURF_48)) { fx_snow(t);} break;
    case SURF_49: if (SURF_USE(SURF_49)) { fx_frost(s, z, t);} break;
    case SURF_52B: if (SURF_USE(SURF_52B)) { fx_chimneys(s->cells[i], t);} break;
#if SURF_USE(SURF_54)
    case SURF_54: fx_striders(s, t, 10); break;
#endif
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
#if SURF_USE(SURF_57)
    case SURF_57: fx_sun(s, t); break;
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
#if SURF_USE(SURF_70)
    case SURF_70: fx_banners(s->cells[i], t); break;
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
#if SURF_HAS_FALLS
    case SURF_59C: case SURF_59E: fx_falls(s, fx, t); break;
#endif
#if SURF_USE(SURF_73)
    case SURF_73: fx_surf(s, s->cells[i], t); break;
#endif
    }
}
