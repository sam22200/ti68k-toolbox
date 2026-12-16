// THE SPARKLES' ANCHOR WALK AND PIXELS (surface_fx.inc fx_sparkle; check_surf_sparks.c: the
// 68000 loop and the C give the same planes, PC checksum = TI checksum). Needs SurfTile,
// SURF_PB, SURF_SC_ROW, rt_light and rt_dark. The loop reads SurfTile's x, y at 0, 2, m at 4
// and rows at 52.
//
// The drawing anchors are every `every`-th from p (the first one's), h walking by d = 7 every
// with its remainders m9 = h % 9, q5 = (h >> 3) % 5, r8 = h & 7; where h + d wraps, single
// steps of 7 to the next h % every = 0 and the remainders divided again. An anchor whose cross
// may show draws a white point at (m9 - 4, q5 - 2) from it, and with star the cross around
// it; w (the anchor's tile, 0: none) cuts it by the tile's top (surf_tb), else the mask (0:
// none). One 68000 loop for the walk and the pixels (2026-12-16): the C walk spilled its
// remainders to the stack (~720 cycles an anchor, 2.1M of the fluidity check's player part).
// every <= 5 (dq = d >> 3 <= 4: one correction of q5 a step).
typedef struct {
    const void *end;                     // &p[n]: the walk stops at or past it
    u16 pstep, tstep, d, dm9, dq, dr;    // every * 4, every * sizeof (SurfTile) (0: no tiles), 7 every, ...
    u16 star, every, tstep1, pad;        // ... the cross on, every, sizeof (SurfTile) (0: no tiles)
} SurfSpkFr;
#ifdef __m68k__
typedef char surf_tile_layout_[(__builtin_offsetof(SurfTile, m) == 4 && __builtin_offsetof(SurfTile, rows) == 52
                                && __builtin_offsetof(SurfTile, y) == 2) ? 1 : -1];
typedef char surf_spkfr_layout_[(__builtin_offsetof(SurfSpkFr, star) == 16 && sizeof (SurfSpkFr) == 24) ? 1 : -1];
static void __attribute__((noinline)) surf_sparkle_walk(const s16 (*p)[2], const SurfTile *w, const SurfSpkFr *fr,
                                                        u16 h, u16 m9, u16 q5, u16 r8, s16 cx, s16 cy, const u8 *mask)
{
    register const s16 (*a0)[2] asm("%a0") = p;
    register const SurfTile *a4 asm("%a4") = w;
    register const SurfSpkFr *a5 asm("%a5") = fr;
    register const u8 *a1 asm("%a1") = mask;
    register u8 *a2 asm("%a2") = (u8 *)rt_light;
    register u8 *a3 asm("%a3") = (u8 *)rt_dark;
    register u16 d2 asm("%d2") = h, d3 asm("%d3") = m9, d4 asm("%d4") = q5, d5 asm("%d5") = r8;
    register s16 d6 asm("%d6") = cx, d7 asm("%d7") = cy;
    asm volatile(
        /* the frame: (sp) end, 4 pstep, 6 tstep, 8 d, 10 dm9, 12 dq, 14 dr, 16 star, 18 every, 20 tstep1 */
        "\tlea\t-24(%%sp),%%sp\n"
        "\tmove.l\t(%2)+,(%%sp)\n\tmove.l\t(%2)+,4(%%sp)\n\tmove.l\t(%2)+,8(%%sp)\n"
        "\tmove.l\t(%2)+,12(%%sp)\n\tmove.l\t(%2)+,16(%%sp)\n\tmove.l\t(%2)+,20(%%sp)\n"
        "\tbra\t19f\n"
        /* an anchor: its point on the screen, a pixel of its cross may show */
        "10:\tmove.w\t(%0),%%d0\n\tsub.w\t%%d6,%%d0\n\tmove.w\t2(%0),%%d1\n\tsub.w\t%%d7,%%d1\n"
        "\taddq.w\t#5,%%d0\n\tcmp.w\t%12,%%d0\n\tbcc.s\t13f\n"
        "\taddq.w\t#3,%%d1\n\tcmp.w\t%13,%%d1\n\tbcc.s\t13f\n"
        "\tadd.w\t%%d3,%%d0\n\tsub.w\t#9,%%d0\n\tadd.w\t%%d4,%%d1\n\tsubq.w\t#5,%%d1\n"
        "\tmovem.l\t%%d3-%%d7,-(%%sp)\n"
        "\tcmpa.w\t#0,%1\n\tbeq.s\t11f\n"
        "\tmove.w\t(%1),%%d3\n\tsub.w\t%%d6,%%d3\n\tmove.w\t2(%1),%%d4\n\tsub.w\t%%d7,%%d4\n"   /* the tile's corner */
        "11:\tmoveq\t#0,%%d5\n\tmoveq\t#0,%%d6\n\tbsr\t30f\n"
        "\ttst.w\t36(%%sp)\n\tbeq.s\t12f\n"                                                    /* the cross */
        "\tmoveq\t#1,%%d5\n\tmoveq\t#0,%%d6\n\tbsr\t30f\n"
        "\tmoveq\t#-1,%%d5\n\tmoveq\t#0,%%d6\n\tbsr\t30f\n"
        "\tmoveq\t#0,%%d5\n\tmoveq\t#1,%%d6\n\tbsr\t30f\n"
        "\tmoveq\t#0,%%d5\n\tmoveq\t#-1,%%d6\n\tbsr\t30f\n"
        "12:\tmovem.l\t(%%sp)+,%%d3-%%d7\n"
        /* the next drawing anchor */
        "13:\tmove.w\t%%d2,%%d0\n\tadd.w\t8(%%sp),%%d0\n\tbcs.s\t17f\n"
        "\tmove.w\t%%d0,%%d2\n\tadda.w\t4(%%sp),%0\n\tadda.w\t6(%%sp),%1\n"
        "\tadd.w\t10(%%sp),%%d3\n\tcmp.w\t#9,%%d3\n\tbcs.s\t14f\n\tsub.w\t#9,%%d3\n"
        "14:\tadd.w\t12(%%sp),%%d4\n"
        "\tadd.w\t14(%%sp),%%d5\n\tcmp.w\t#8,%%d5\n\tbcs.s\t15f\n\tsubq.w\t#8,%%d5\n\taddq.w\t#1,%%d4\n"
        "15:\tcmp.w\t#5,%%d4\n\tbcs.s\t19f\n\tsubq.w\t#5,%%d4\n\tbra.s\t19f\n"
        /* h + d wraps: single steps to the next h % every = 0, the remainders divided again */
        "17:\taddq.w\t#7,%%d2\n\taddq.l\t#4,%0\n\tadda.w\t20(%%sp),%1\n"
        "\tmoveq\t#0,%%d0\n\tmove.w\t%%d2,%%d0\n\tdivu.w\t18(%%sp),%%d0\n\tswap\t%%d0\n\ttst.w\t%%d0\n\tbne.s\t17b\n"
        "\tmoveq\t#0,%%d3\n\tmove.w\t%%d2,%%d3\n\tdivu.w\t#9,%%d3\n\tswap\t%%d3\n"
        "\tmoveq\t#0,%%d4\n\tmove.w\t%%d2,%%d4\n\tlsr.w\t#3,%%d4\n\tdivu.w\t#5,%%d4\n\tswap\t%%d4\n"
        "\tmoveq\t#7,%%d5\n\tand.w\t%%d2,%%d5\n"
        "19:\tcmpa.l\t(%%sp),%0\n\tbcs\t10b\n"
        "\tlea\t24(%%sp),%%sp\n\tbra\t39f\n"
        /* pixel (x + d5, y + d6) of x d0, y d1: d7 px, d6 py (unsigned: off the screen) */
        "30:\tmove.w\t%%d5,%%d7\n\tadd.w\t%%d0,%%d7\n\tcmp.w\t%10,%%d7\n\tbcc.s\t38f\n"
        "\tadd.w\t%%d1,%%d6\n\tcmp.w\t%11,%%d6\n\tbcc.s\t38f\n"
        "\tcmpa.w\t#0,%1\n\tbeq.s\t35f\n"
        /* the tile's top (corner d3, d4): d5 = column in it, d6 = its row, bit 31 - d5 of m[row] */
        "\tmove.w\t%%d7,%%d5\n\tsub.w\t%%d3,%%d5\n\tcmp.w\t#32,%%d5\n\tbcc.s\t38f\n"
        "\tmove.w\t%%d6,%2\n\tsub.w\t%%d4,%%d6\n\tcmp.w\t#12,%%d6\n\tbcc.s\t38f\n"
        "\tcmp.b\t52(%1),%%d6\n\tbcc.s\t38f\n"
        "\tlsl.w\t#2,%%d6\n\tmove.l\t4(%1,%%d6.w),%%d6\n"
        "\tnot.w\t%%d5\n\tbtst\t%%d5,%%d6\n\tbeq.s\t38f\n"
        "\tmove.w\t%2,%%d6\n\tbra.s\t36f\n"                                                   /* py again */
        /* the mask's pixel: 20 py + px >> 3, bit 7 - px & 7 */
        "35:\tcmpa.w\t#0,%3\n\tbeq.s\t36f\n"
        "\tmove.w\t%%d6,%%d5\n\tlsl.w\t#2,%%d5\n\tadd.w\t%%d6,%%d5\n\tlsl.w\t#2,%%d5\n"
        "\tmove.w\t%%d6,%2\n\tmove.w\t%%d7,%%d6\n\tlsr.w\t#3,%%d6\n\tadd.w\t%%d6,%%d5\n"
        "\tmove.w\t%%d7,%%d6\n\tnot.w\t%%d6\n\tbtst\t%%d6,0(%3,%%d5.w)\n\tbeq.s\t38f\n"
        "\tmove.w\t%2,%%d6\n"                                                                  /* py again */
        /* white: both planes' bits cleared at 30 py + px >> 3 */
        "36:\tmove.w\t%%d6,%%d5\n\tlsl.w\t#4,%%d5\n\tsub.w\t%%d6,%%d5\n\tadd.w\t%%d5,%%d5\n"
        "\tmove.w\t%%d7,%%d6\n\tlsr.w\t#3,%%d6\n\tadd.w\t%%d6,%%d5\n\tnot.w\t%%d7\n"
        "\tbclr\t%%d7,0(%4,%%d5.w)\n\tbclr\t%%d7,0(%5,%%d5.w)\n"
        "38:\trts\n"
        "39:\n"
        : "+a"(a0), "+a"(a4), "+a"(a5), "+a"(a1), "+a"(a2), "+a"(a3),
          "+d"(d2), "+d"(d3), "+d"(d4), "+d"(d5)
        : "i"(RT_W), "i"(RT_H), "i"(RT_W + 10), "i"(RT_H + 6), "d"(d6), "d"(d7)
        : "d0", "d1", "memory", "cc");
}
#else
static void surf_sparkle_walk(const s16 (*p)[2], const SurfTile *w, const SurfSpkFr *fr,
                              u16 h, u16 m9, u16 q5, u16 r8, s16 cx, s16 cy, const u8 *mask)
{
    static const s8 o[5][2] = { {0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    const s16 (*end)[2] = (const s16 (*)[2])fr->end;
    while (p < end) {
        s16 x = (s16)((*p)[0] - cx), y = (s16)((*p)[1] - cy);
        if ((u16)(x + 5) < RT_W + 10 && (u16)(y + 3) < RT_H + 6) {   // a pixel of its cross shows
            u8 j;
            x = (s16)(x + m9 - 4); y = (s16)(y + q5 - 2);
            for (j = 0; j < (fr->star ? 5 : 1); j++) {
                s16 px = (s16)(x + o[j][0]), py = (s16)(y + o[j][1]);
                u8 b = (u8)(0x80 >> (px & 7));
                if ((u16)px >= RT_W || (u16)py >= RT_H) continue;
                if (w) {                 // surf_tb: the tile's top
                    u16 r = (u16)(py - (w->y - cy)), d = (u16)(px - (w->x - cx));
                    if (!(r < 12 && r < w->rows && d < 32 && (w->m[r] >> (31 - d) & 1))) continue;
                } else if (mask && !(mask[(u16)py * SURF_PB + (px >> 3)] & b)) continue;
                ((u8 *)rt_light)[SURF_SC_ROW(py) + (px >> 3)] &= (u8)~b;
                ((u8 *)rt_dark)[SURF_SC_ROW(py) + (px >> 3)] &= (u8)~b;
            }
        }
        if ((u16)(h + fr->d) < fr->d) {  // h wraps within the stride: single steps to the next
            do { h = (u16)(h + 7); p++; if (w) w++; } while (h % fr->every);
            m9 = (u16)(h % 9); q5 = (u16)((h >> 3) % 5); r8 = (u16)(h & 7);
            continue;
        }
        h = (u16)(h + fr->d); p += fr->every; if (w) w += fr->every;
        if ((m9 = (u16)(m9 + fr->dm9)) >= 9) m9 = (u16)(m9 - 9);
        q5 = (u16)(q5 + fr->dq);
        if ((r8 = (u16)(r8 + fr->dr)) >= 8) { r8 = (u16)(r8 - 8); q5++; }
        if (q5 >= 5) q5 = (u16)(q5 - 5);
    }
}
#endif
