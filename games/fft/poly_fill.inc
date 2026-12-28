// Convex polygons of solid shades into the target D (Dst), for the low-poly turn: the battle's (fft.c)
// and the scene player's (campaign/scene.c). Needs turn_pat, SHADES, span_l and span_r (turn_map.inc).
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define lmask CONTOUR_REF_lmask
#else
static const u16 lmask[16] = { 0xFFFF, 0x7FFF, 0x3FFF, 0x1FFF, 0x0FFF, 0x07FF, 0x03FF, 0x01FF,
    0x00FF, 0x007F, 0x003F, 0x001F, 0x000F, 0x0007, 0x0003, 0x0001 };
#endif   // pixels >= x & 15

// rows ymin.. of the target from span_l/span_r, an 8 x 8 pattern of 16-bit rows aligned to
// the target's pixels (the rotation frames)
#ifdef __m68k__
// The rotation's shades are solid (art.h turn_pat: each plane all 0 or all 1): on the LCD's
// own target a row is a masked word at each end and plain stores between, both planes (the
// dark one at a fixed distance from the light). ~9.3k a polygon in C (fill_spans), measured.
#define TURN_SOLID(p) ((p) >= &turn_pat[0][0][0] && (p) < &turn_pat[0][0][0] + SHADES * 16)
// A whole quad in asm (the rotation's tops and walls): the top vertex, a y-monotone test
// (else fill_poly's spans), both edges stepped in registers and every row filled in the same
// loop, as mode7's TriSpans; each edge's x at a row is fill_poly's, so the pixels are too.
// The shades are solid (each plane all 0 or all 1): an end word is one OR (k) or AND (~k)
// in memory, a middle word one store; four copies of the row loop, one per pair of planes.
#define TQ_PRE_1(r) ""
#define TQ_PRE_0(r) "\tnot.w\t%%" r "\n"
#define TQ_OP_1 "or.w"
#define TQ_OP_0 "and.w"
#define TQ_MID_11(r) ""
#define TQ_MID_00(r) ""
#define TQ_MID_10(r) "\tnot.w\t%%" r "\n"
#define TQ_MID_01(r) "\tnot.w\t%%" r "\n"
#define TQ_E(r, vl, vd) TQ_PRE_##vl(r) "\t" TQ_OP_##vl "\t%%" r ",(%%a3)\n" TQ_MID_##vl##vd(r) \
        "\t" TQ_OP_##vd "\t%%" r ",0(%%a3,%%d7.l)\n"
#define TQ_ML_1 "\tmove.w\t#-1,(%%a3)\n"
#define TQ_ML_0 "\tclr.w\t(%%a3)\n"
#define TQ_MD_1 "\tmove.w\t#-1,0(%%a3,%%d7.l)\n"
#define TQ_MD_0 "\tclr.w\t0(%%a3,%%d7.l)\n"
// d6+1 rows from a0: x = d3 and d4 (16.16, stepped by a1 and a2), then rts
#define TQ_ROWS(vl, vd)                                                                    \
        "1:\tmove.l\t%%d3,%%d0\n\tswap\t%%d0\n\tmove.l\t%%d4,%%d1\n\tswap\t%%d1\n"           \
        "\tadd.l\t%%a1,%%d3\n\tadd.l\t%%a2,%%d4\n"                                           \
        "\tcmp.w\t%%d1,%%d0\n\tble.s\t0f\n\texg\t%%d0,%%d1\n"                                \
        "0:\ttst.w\t%%d0\n\tbge.s\t2f\n\tmoveq\t#0,%%d0\n"                       /* clipped */ \
        "2:\tcmp.w\t#%c6,%%d1\n\tble.s\t3f\n\tmove.w\t#%c6,%%d1\n"                           \
        "3:\tcmp.w\t%%d1,%%d0\n\tbge\t9f\n"                                                  \
        "\tmove.w\t%%d0,%%d2\n\tasr.w\t#4,%%d2\n"                          /* xa / 16 */     \
        "\tsubq.w\t#1,%%d1\n\tmove.w\t%%d1,%%d5\n\tasr.w\t#4,%%d5\n\tsub.w\t%%d2,%%d5\n" /* n */ \
        "\tadd.w\t%%d2,%%d2\n\tlea\t0(%%a0,%%d2.w),%%a3\n"                                 \
        "\tand.w\t#15,%%d0\n\tmoveq\t#-1,%%d2\n\tlsr.w\t%%d0,%%d2\n"          /* k */          \
        "\tand.w\t#15,%%d1\n\tmoveq\t#15,%%d0\n\tsub.w\t%%d1,%%d0\n"                         \
        "\tmoveq\t#-1,%%d1\n\tlsl.w\t%%d0,%%d1\n"                              /* kr */         \
        "\ttst.w\t%%d5\n\tbne.s\t4f\n\tand.w\t%%d1,%%d2\n"                                   \
        "4:\n" TQ_E("d2", vl, vd)                                                            \
        "\ttst.w\t%%d5\n\tbeq.s\t9f\n"                                                       \
        "\taddq.l\t#2,%%a3\n\tsubq.w\t#2,%%d5\n\tbmi.s\t6f\n"                                \
        "5:\n" TQ_ML_##vl TQ_MD_##vd "\taddq.l\t#2,%%a3\n\tdbra\t%%d5,5b\n"                   \
        "6:\n" TQ_E("d1", vl, vd)                                                            \
        "9:\tlea\t%c7(%%a0),%%a0\n\tdbra\t%%d6,1b\n\trts\n"
// Returns 0 (nothing drawn) for a quad that is not y-monotone.
static u8 __attribute__((noinline)) turn_quad(const s16 *px, const s16 *py, u16 vl, u16 vd)
{
    register u8 *a0 asm("%a0") = D.l;
    register const s16 *a4 asm("%a4") = px;
    register const s16 *a5 asm("%a5") = py;
    register s32 d3 asm("%d3") = vl;
    register s32 d4 asm("%d4") = vd;
    register s32 d7 asm("%d7") = D.d - D.l;
    asm volatile(
        // the row loop for this pair of planes
        "\ttst.w\t%%d3\n\tbeq.s\t80f\n\ttst.w\t%%d4\n\tbeq.s\t81f\n\tlea\t61f(%%pc),%%a6\n\tbra.s\t83f\n"
        "81:\tlea\t62f(%%pc),%%a6\n\tbra.s\t83f\n"
        "80:\ttst.w\t%%d4\n\tbeq.s\t82f\n\tlea\t63f(%%pc),%%a6\n\tbra.s\t83f\n"
        "82:\tlea\t64f(%%pc),%%a6\n"
        // ymin d3, ymax d4, the top vertex d2 (byte offset)
        "83:\tmove.w\t(%%a5),%%d3\n\tmove.w\t%%d3,%%d4\n\tmoveq\t#0,%%d2\n"
        "\tmove.w\t2(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#2,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        "1:\tmove.w\t4(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#4,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        "1:\tmove.w\t6(%%a5),%%d5\n\tcmp.w\t%%d3,%%d5\n\tbge.s\t1f\n\tmove.w\t%%d5,%%d3\n\tmoveq\t#6,%%d2\n"
        "1:\tcmp.w\t%%d4,%%d5\n\tble.s\t1f\n\tmove.w\t%%d5,%%d4\n"
        // y-monotone: from the top, y never falls then never rises, back to the top
        "1:\tmove.w\t%%d2,%%d1\n\tmoveq\t#4,%%d5\n"
        "84:\tmove.w\t%%d1,%%d0\n\taddq.w\t#2,%%d0\n\tand.w\t#6,%%d0\n"
        "\tmove.w\t0(%%a5,%%d0.w),%%d6\n\tcmp.w\t0(%%a5,%%d1.w),%%d6\n\tblt.s\t85f\n"
        "\tmove.w\t%%d0,%%d1\n\tsubq.w\t#1,%%d5\n\tbne.s\t84b\n\tbra.s\t86f\n"
        "85:\tmove.w\t%%d1,%%d0\n\taddq.w\t#2,%%d0\n\tand.w\t#6,%%d0\n"
        "\tmove.w\t0(%%a5,%%d0.w),%%d6\n\tcmp.w\t0(%%a5,%%d1.w),%%d6\n\tbgt\t97f\n"
        "\tmove.w\t%%d0,%%d1\n\tsubq.w\t#1,%%d5\n\tbne.s\t85b\n"
        // clip to the rows [0, RT_H)
        "86:\ttst.w\t%%d3\n\tbge.s\t1f\n\tclr.w\t%%d3\n"
        "1:\tcmp.w\t#%c8,%%d4\n\tble.s\t1f\n\tmove.w\t#%c8,%%d4\n"
        "1:\tcmp.w\t%%d4,%%d3\n\tbge\t96f\n"
        // locals: 0 y, 2 ymax, 4 A's end, 6 B's end, 8 A's vertex, 10 B's vertex
        "\tlea\t-12(%%sp),%%sp\n\tmove.w\t%%d3,(%%sp)\n\tmove.w\t%%d4,2(%%sp)\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tmove.w\t%%d3,%%d0\n\tmuls.w\t#%c7,%%d0\n\tadd.l\t%%d0,%%a0\n"
        "\tmove.w\t%%d3,%%d6\n\tmoveq\t#2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d3\n\tmove.l\t%%d0,%%a1\n\tmove.w\t%%d2,8(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,4(%%sp)\n"
        "\tmove.w\t10(%%sp),%%d2\n\tmoveq\t#-2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d4\n\tmove.l\t%%d0,%%a2\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,6(%%sp)\n"
        // rows up to the nearer edge end, then that edge's next one
        "87:\tmove.w\t4(%%sp),%%d6\n\tcmp.w\t6(%%sp),%%d6\n\tble.s\t1f\n\tmove.w\t6(%%sp),%%d6\n"
        "1:\tmove.w\t%%d6,%%d0\n\tsub.w\t(%%sp),%%d6\n\tmove.w\t%%d0,(%%sp)\n\tsubq.w\t#1,%%d6\n\tjsr\t(%%a6)\n"
        "\tmove.w\t(%%sp),%%d6\n\tcmp.w\t2(%%sp),%%d6\n\tbge.s\t89f\n"
        "\tcmp.w\t4(%%sp),%%d6\n\tbne.s\t88f\n"
        "\tmove.w\t8(%%sp),%%d2\n\tmoveq\t#2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d3\n\tmove.l\t%%d0,%%a1\n\tmove.w\t%%d2,8(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,4(%%sp)\n"
        "\tmove.w\t(%%sp),%%d6\n"
        "88:\tcmp.w\t6(%%sp),%%d6\n\tbne.s\t87b\n"
        "\tmove.w\t10(%%sp),%%d2\n\tmoveq\t#-2,%%d0\n\tbsr\t70f\n"
        "\tmove.l\t%%d1,%%d4\n\tmove.l\t%%d0,%%a2\n\tmove.w\t%%d2,10(%%sp)\n"
        "\tcmp.w\t2(%%sp),%%d5\n\tble.s\t1f\n\tmove.w\t2(%%sp),%%d5\n1:\tmove.w\t%%d5,6(%%sp)\n"
        "\tbra\t87b\n"
        "89:\tlea\t12(%%sp),%%sp\n"
        "96:\tmoveq\t#1,%%d3\n\tbra\t99f\n"
        "97:\tmoveq\t#0,%%d3\n\tbra\t99f\n"
        // the edge leaving vertex d2 (byte offset) by step d0 (2 or -2) that ends below row
        // d6: d1 its x at row max(d6, top)'s centre, d0 its step, d5 its last row, d2 its end
        "70:\tmove.w\t%%d2,%%d5\n\tadd.w\t%%d0,%%d5\n\tand.w\t#6,%%d5\n"
        "\tmove.w\t0(%%a5,%%d5.w),%%d1\n\tcmp.w\t%%d6,%%d1\n\tbgt.s\t71f\n"
        "\tmove.w\t%%d5,%%d2\n\tbra.s\t70b\n"
        "71:\tmove.w\t0(%%a4,%%d5.w),%%d0\n\tsub.w\t0(%%a4,%%d2.w),%%d0\n\text.l\t%%d0\n\tlsl.l\t#8,%%d0\n"
        "\tsub.w\t0(%%a5,%%d2.w),%%d1\n\tdivs.w\t%%d1,%%d0\n"
        "\tmove.w\t0(%%a5,%%d2.w),%%d1\n\tcmp.w\t%%d6,%%d1\n\tbge.s\t72f\n\tmove.w\t%%d6,%%d1\n"
        "72:\tsub.w\t0(%%a5,%%d2.w),%%d1\n\tadd.w\t%%d1,%%d1\n\taddq.w\t#1,%%d1\n"
        "\tmuls.w\t%%d0,%%d1\n\tlsl.l\t#7,%%d1\n\tadd.l\t#32768,%%d1\n"
        "\tswap\t%%d1\n\tadd.w\t0(%%a4,%%d2.w),%%d1\n\tswap\t%%d1\n"
        "\text.l\t%%d0\n\tlsl.l\t#8,%%d0\n"
        "\tmove.w\t%%d5,%%d2\n\tmove.w\t0(%%a5,%%d5.w),%%d5\n\trts\n"
        "61:\n" TQ_ROWS(1, 1)
        "62:\n" TQ_ROWS(1, 0)
        "63:\n" TQ_ROWS(0, 1)
        "64:\n" TQ_ROWS(0, 0)
        "99:\n"
        : "+a"(a0), "+d"(d3), "+d"(d4), "+a"(a4), "+a"(a5), "+d"(d7)
        : "i"(RT_W), "i"(RT_PBYTES), "i"(RT_H)
        : "d0", "d1", "d2", "d5", "d6", "a1", "a2", "a3", "a6", "cc", "memory");
    return (u8)d3;
}
#endif
static void fill_spans(s16 ymin, s16 rows, const u16 *pl, const u16 *pd)
{
    u8 *ql = D.l + ymin * D.stride, *qd = D.d + ymin * D.stride;
    const s16 *sa = span_l, *sb = span_r;
    s16 stride = D.stride, py8 = (ymin + D.oy) & 7;
    for (; rows > 0; rows--, ql += stride, qd += stride, py8 = (py8 + 1) & 7) {
        s16 xa = *sa++, xb = *sb++, n;
        u16 rl, rd, k, kr;
        u8 *al, *ad;
        if (xa < D.x0) xa = D.x0;
        if (xb > D.x1) xb = D.x1;
        if (xa >= xb) continue;
        rl = pl[py8]; rd = pd[py8];
        al = ql + ((xa >> 3) & ~1); ad = qd + ((xa >> 3) & ~1);
        k = lmask[xa & 15];
        kr = (u16)(0xFFFFU << (15 - ((xb - 1) & 15)));
        n = ((xb - 1) >> 4) - (xa >> 4);
        if (!n) k &= kr;
        RMW16(al, k, rl & k); RMW16(ad, k, rd & k);
        if (!n) continue;
        for (al += 2, ad += 2; --n > 0; al += 2, ad += 2) { WR16(al, 0, rl); WR16(ad, 0, rd); }
        RMW16(al, kr, rl & kr); RMW16(ad, kr, rd & kr);
    }
}

static void fill_poly(const s16 *px, const s16 *py, u8 n, const u16 *pl, const u16 *pd)
{
    s16 ymin = 32767, ymax = -32768, y, i, rows;
#ifdef __m68k__
    if (n == 4 && D.stride == RT_PBYTES && !D.x0 && D.x1 == RT_W && !D.y0 && D.y1 == RT_H
        && !D.ox && !D.oy && TURN_SOLID(pl) && TURN_SOLID(pd) && turn_quad(px, py, pl[0], pd[0]))
        return;
#endif
    for (i = 0; i < n; i++) {
        s16 yy = py[i] - D.oy;
        if (yy < ymin) ymin = yy;
        if (yy > ymax) ymax = yy;
    }
    if (ymin < D.y0) ymin = D.y0;
    if (ymax > D.y1) ymax = D.y1;
    rows = ymax - ymin;
    if (rows <= 0) return;
    {
        s16 *a = span_l, *b = span_r;
        for (y = rows; y > 0; y--) { *a++ = 32767; *b++ = -32768; }
    }
    for (i = 0; i < n; i++) {
        s16 j = i + 1 < n ? i + 1 : 0;
        s16 x0 = px[i] - D.ox, y0 = py[i] - D.oy, x1 = px[j] - D.ox, y1 = py[j] - D.oy;
        s16 ya, yb, *sl, *sr, dx8;
        s32 x, dx;
        if (y0 == y1) continue;
        if (y0 > y1) { s16 t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
        ya = y0 < ymin ? ymin : y0;
        yb = y1 > ymax ? ymax : y1;
        if (ya >= yb) continue;
        dx8 = divs32_16((s32)(x1 - x0) << 8, y1 - y0);            // 8.8 slope: |dx| < 128
        dx = (s32)dx8 << 8;
        x = ((s32)x0 << 16) + (muls16(dx8, (s16)(2 * (ya - y0) + 1)) << 7) + 0x8000;  // row centre
        sl = span_l + (ya - ymin); sr = span_r + (ya - ymin);
#ifdef __m68k__
        {                                // the edge's x at each row centre widens the spans
            register s32 d0 asm("%d0") = x;
            register s32 d1 asm("%d1") = dx;
            register s16 d2 asm("%d2") = (s16)(yb - ya - 1);
            register s16 *a0 asm("%a0") = sl, *a1 asm("%a1") = sr;
            asm volatile("1:\tmove.l\t%0,%%d3\n\tswap\t%%d3\n"
                         "\tcmp.w\t(%2),%%d3\n\tbge.s\t2f\n\tmove.w\t%%d3,(%2)\n"
                         "2:\tcmp.w\t(%3),%%d3\n\tble.s\t3f\n\tmove.w\t%%d3,(%3)\n"
                         "3:\taddq.l\t#2,%2\n\taddq.l\t#2,%3\n\tadd.l\t%4,%0\n\tdbra\t%1,1b\n"
                         : "+d"(d0), "+d"(d2), "+a"(a0), "+a"(a1) : "d"(d1) : "d3", "cc", "memory");
        }
#else
        for (y = yb - ya; y > 0; y--, x += dx, sl++, sr++) {
            s16 xi = (s16)(x >> 16);
            if (xi < *sl) *sl = xi;
            if (xi > *sr) *sr = xi;
        }
#endif
    }
    fill_spans(ymin, rows, pl, pd);
}
