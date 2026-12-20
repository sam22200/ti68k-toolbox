// Face to face (campaign/FACE_TO_FACE.md): two windows of the scene on one screen, split by
// a line of 14 px tilt (x 87 at the top, 73 at the bottom: always inside the third long of a
// row, columns 64-95). The left camera's longs 0-2, the right one's 2-4, the third merged
// under the line, white | black | white. cam: left x, y, right x, y, each inside the scene;
// planes of RT_PBYTES rows. test_f2f.c checks it against two plain copies under ti-cycles
// (`make f2f-test`). Settled cameras sit on word columns (mapbeats.inc f2f_aim): no rotation,
// the cheapest copy; a glide's frames pay the rotations.
#ifndef F2F_COPY_INC                     // (test_f2f.c includes it again for a C f2f_copy)
#define F2F_COPY_INC
#if defined(__m68k__) && !defined(FFT_SCENE_C)
#define F2F_ASM 1
#endif
typedef struct { u32 keep, nline, black; } F2fBand;   // a band of rows with one line column

#if !defined(F2F_ASM) || defined(SCENE_TEST)
#define CVL(s, k, sh) (RD32(s, 2 * (k)) << (sh) | (u16)(RD16(s, 2 * (k) + 2) >> (16 - (sh))))
static void f2f_rows_c(const u8 *l, const u8 *r, u8 *d, s16 rows, u16 shl, u16 shr, u16 stride,
    const F2fBand *b)
{   // l: the left window's row, r: the right window's from its third long
    for (; rows > 0; rows--, l += stride, r += stride, d += RT_PBYTES) {
        u32 a = CVL(l, 2, shl), c = CVL(r, 0, shr);
        WR32(d, 0, CVL(l, 0, shl)); WR32(d, 2, CVL(l, 1, shl));
        WR32(d, 4, ((((a ^ c) & b->keep) ^ c) & b->nline) | b->black);
        WR32(d, 6, CVL(r, 1, shr)); WR32(d, 8, CVL(r, 2, shr));
    }
}
#undef CVL
#endif

#ifdef F2F_ASM
// cv_rows' long (scene_asm.inc): the source long rotated by sh, merged with the next one's
// under -1 << sh; the left window's three longs, the right's three, the third two merged
#define F2_MERGE(m) "\teor.l\t%%d7,%%d6\n\tand.l\t" m ",%%d6\n\teor.l\t%%d7,%%d6\n"
#define F2_NEXT(a, sh) "\tmove.l\t(" a ")+,%%d7\n\trol.l\t" sh ",%%d7\n"
#define F2_LAST(a, sh) "\tmove.w\t(" a "),%%d7\n\tswap\t%%d7\n\trol.l\t" sh ",%%d7\n"
static void __attribute__((noinline)) f2f_rows(const u8 *l, const u8 *r, u8 *d, s16 rows,
    u16 shl, u16 shr, u16 stride, const F2fBand *b)
{
    if (rows <= 0) return;
    if (!(shl | shr)) {                  // both cameras on a word column (settled): no rotation
    register const u8 *a0 asm("%a0") = l;
    register u8 *a1 asm("%a1") = d;
    register const u8 *a2 asm("%a2") = r;
    register const F2fBand *a3 asm("%a3") = b;
    register const u8 *a4 asm("%a4") = (const u8 *)(u32)(u16)(stride - 12);
    register s16 d0 asm("%d0") = rows;
    asm volatile(
        "1:\tmove.l\t(%%a0)+,(%%a1)+\n\tmove.l\t(%%a0)+,(%%a1)+\n\tmove.l\t(%%a0)+,%%d5\n"
        "\tmove.l\t(%%a2)+,%%d6\n"
        "\teor.l\t%%d6,%%d5\n\tand.l\t(%%a3),%%d5\n\teor.l\t%%d6,%%d5\n"
        "\tand.l\t4(%%a3),%%d5\n\tor.l\t8(%%a3),%%d5\n\tmove.l\t%%d5,(%%a1)+\n"
        "\tmove.l\t(%%a2)+,(%%a1)+\n\tmove.l\t(%%a2)+,(%%a1)+\n"
        "\tadda.w\t%%a4,%%a0\n\tadda.w\t%%a4,%%a2\n\tlea\t10(%%a1),%%a1\n"
        "\tsubq.w\t#1,%%d0\n\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d0)
        : "a"(a3), "a"(a4)
        : "d5", "d6", "memory", "cc");
    return;
    }
    {
    register const u8 *a0 asm("%a0") = l;
    register u8 *a1 asm("%a1") = d;
    register const u8 *a2 asm("%a2") = r;
    register const F2fBand *a3 asm("%a3") = b;
    register const u8 *a4 asm("%a4") = (const u8 *)(u32)(u16)(stride - 12);   // a row's rest
    register s16 d0 asm("%d0") = rows;
    register u16 d1 asm("%d1") = shl;
    register u16 d2 asm("%d2") = shr;
    register u32 d3 asm("%d3") = 0xFFFFFFFFUL << shl;
    register u32 d4 asm("%d4") = 0xFFFFFFFFUL << shr;
    asm volatile(
        "1:\tmove.l\t(%%a0)+,%%d6\n\trol.l\t%%d1,%%d6\n"
        F2_NEXT("%%a0", "%%d1") F2_MERGE("%%d3") "\tmove.l\t%%d6,(%%a1)+\n\tmove.l\t%%d7,%%d6\n"
        F2_NEXT("%%a0", "%%d1") F2_MERGE("%%d3") "\tmove.l\t%%d6,(%%a1)+\n\tmove.l\t%%d7,%%d6\n"
        F2_LAST("%%a0", "%%d1") F2_MERGE("%%d3") "\tmove.l\t%%d6,%%d5\n"          /* left 2 */
        "\tmove.l\t(%%a2)+,%%d6\n\trol.l\t%%d2,%%d6\n"
        F2_NEXT("%%a2", "%%d2") F2_MERGE("%%d4")                                   /* right 2 */
        "\teor.l\t%%d6,%%d5\n\tand.l\t(%%a3),%%d5\n\teor.l\t%%d6,%%d5\n"          /* the cut */
        "\tand.l\t4(%%a3),%%d5\n\tor.l\t8(%%a3),%%d5\n\tmove.l\t%%d5,(%%a1)+\n"   /* the line */
        "\tmove.l\t%%d7,%%d6\n"
        F2_NEXT("%%a2", "%%d2") F2_MERGE("%%d4") "\tmove.l\t%%d6,(%%a1)+\n\tmove.l\t%%d7,%%d6\n"
        F2_LAST("%%a2", "%%d2") F2_MERGE("%%d4") "\tmove.l\t%%d6,(%%a1)+\n"
        "\tadda.w\t%%a4,%%a0\n\tadda.w\t%%a4,%%a2\n\tlea\t10(%%a1),%%a1\n"
        "\tsubq.w\t#1,%%d0\n\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d0)
        : "a"(a3), "a"(a4), "d"(d1), "d"(d2), "d"(d3), "d"(d4)
        : "d5", "d6", "d7", "memory", "cc");
    }
}
#undef F2_MERGE
#undef F2_NEXT
#undef F2_LAST
#else
#define f2f_rows f2f_rows_c
#endif

#if RT_PBYTES != 30
#error f2f_rows steps 20 bytes of a 30-byte screen row
#endif

// A 16-px unit sprite's rows (l, d light/dark, m mask: 1 shows the background) cut at the line:
// side 1 keeps the columns left of it (k = the line's column - 1 - the sprite's x: the columns
// kept), side 2 those right of it (k = column + 2 - x: the columns dropped). k steps down with
// the line, 14 px over 99 rows (acc its remainder); the first hold rows above the screen do not
// step. keep = the low word of 0xFFFF0000 >> clamp(k, 0, 16), inverted on side 2.
#if !defined(F2F_ASM) || defined(SCENE_TEST)
static void f2f_clip_c(u16 *l, u16 *d, u16 *m, u16 rows, s16 k, s16 acc, s16 hold, u16 inv)
{
    for (; rows; rows--) {
        s16 c = k < 0 ? 0 : k > 16 ? 16 : k;
        u16 keep = (u16)(0xFFFF0000UL >> c) ^ inv;
        *l++ &= keep; *d++ &= keep; *m++ |= (u16)~keep;
        if (hold) hold--;
        else if ((acc += 14) >= 99) acc -= 99, k--;
    }
}
#endif
#ifdef F2F_ASM
// 26 rows: 4,152 cycles against the C's 6,354 (test_f2f.c, zones 4 and 5; at most 2 units
// straddle the line at Orbonne's gate)
static void __attribute__((noinline)) f2f_clip(u16 *l, u16 *d, u16 *m, u16 rows, s16 k, s16 acc,
    s16 hold, u16 inv)
{
    register u16 *a0 asm("%a0") = l;
    register u16 *a1 asm("%a1") = d;
    register u16 *a2 asm("%a2") = m;
    register s16 d0 asm("%d0") = (s16)(rows - 1);
    register s16 d1 asm("%d1") = k;
    register s16 d2 asm("%d2") = acc;
    register u32 d3 asm("%d3") = 0xFFFF0000UL;
    register u16 d5 asm("%d5") = inv;
    register s16 d6 asm("%d6") = hold;
    if (!rows) return;
    asm volatile(
        "1:\tmove.w\t%%d1,%%d4\n"
        "\tjbpl\t2f\n\tmoveq\t#0,%%d4\n"
        "2:\tcmp.w\t#16,%%d4\n\tjble\t3f\n\tmoveq\t#16,%%d4\n"
        "3:\tmove.l\t%%d3,%%d7\n\tlsr.l\t%%d4,%%d7\n\teor.w\t%%d5,%%d7\n"
        "\tand.w\t%%d7,(%%a0)+\n\tand.w\t%%d7,(%%a1)+\n\tnot.w\t%%d7\n\tor.w\t%%d7,(%%a2)+\n"
        "\ttst.w\t%%d6\n\tjbeq\t4f\n\tsubq.w\t#1,%%d6\n\tjbra\t5f\n"
        "4:\tadd.w\t#14,%%d2\n\tcmp.w\t#99,%%d2\n\tjblt\t5f\n\tsub.w\t#99,%%d2\n\tsubq.w\t#1,%%d1\n"
        "5:\tdbra\t%%d0,1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d0), "+d"(d1), "+d"(d2), "+d"(d6)
        : "d"(d3), "d"(d5)
        : "d4", "d7", "memory", "cc");
}
#else
#define f2f_clip f2f_clip_c
#endif
#endif
static void f2f_copy(const u8 *sl, const u8 *sd, u16 stride, const s16 *cam, void *pl, void *pd)
{
    u16 shl = cam[0] & 15, shr = cam[2] & 15;
    u16 lo = cam[1] * stride + ((cam[0] >> 4) << 1), ro = cam[3] * stride + ((cam[2] >> 4) << 1) + 8;
    u8 *dl = pl, *dd = pd;
    s16 y = 0, lx = 87, acc = 0;
    F2fBand b;
    while (y < RT_H) {                   // a band: the rows before the line steps left
        s16 n = 0;
        do { n++; if ((acc += 14) >= 99) { acc -= 99; break; } } while (y + n < RT_H);
        if (y + n > RT_H) n = RT_H - y;
        b.keep = ~0UL << (97 - lx); b.nline = ~(7UL << (94 - lx)); b.black = 1UL << (95 - lx);
        f2f_rows(sl + lo, sl + ro, dl, n, shl, shr, stride, &b);
        f2f_rows(sd + lo, sd + ro, dd, n, shl, shr, stride, &b);
        lo += n * stride; ro += n * stride; dl += n * RT_PBYTES; dd += n * RT_PBYTES;
        y += n; lx--;
    }
}
