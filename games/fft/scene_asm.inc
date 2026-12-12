// Three small 68000 routines of the battle's scene, each beside its C reference (the PC and the
// other builds run the C). Included by fft.c; test_scene_asm.c checks them under ti-cycles
// (`make scene-asm-test`).
//
// fcopy: memcpy for big even blocks (the modules installed, the scene rows backed up): eleven
// registers a movem, ~5 cycles a byte; AMS's memcpy took 109k in the frame Move opens.
// bg_rows: bg_patch's rows, the scene shifted by sh pixels into the screen's copy, both planes.
// cv_rows: copy_view's rows, the camera's window of one scene plane on the screen.

#if defined(__m68k__) && !defined(FFT_SCENE_C)
#define SCENE_ASM 1
#endif

#if !defined(SCENE_ASM) || defined(SCENE_TEST)
static void bg_rows_c(const u8 *sl, u8 *bl, s16 rows, s16 words, u16 sh, u16 sb, u16 splane, u16 boff)
{
    s16 r, j;
    for (r = 0; r < rows; r++, sl += sb, bl += RT_W / 8) {
        const u8 *sd = sl + splane;
        u8 *bd = bl + boff;
        for (j = 0; j < words; j++) {
            WR16(bl, j, (u16)((RD32(sl, j) << sh) >> 16));
            WR16(bd, j, (u16)((RD32(sd, j) << sh) >> 16));
        }
    }
}
#endif

#if !defined(SCENE_ASM) || defined(SCENE_TEST)
// copy_view's rows: the camera's 160 pixels of one plane, from sh pixels into the source row
static void cv_rows_c(const u8 *s, u8 *d, s16 rows, u16 sh, u16 stride)
{
    s16 k;
    for (; rows > 0; rows--, s += stride, d += RT_PBYTES)
        for (k = 0; k < 5; k++)
            WR32(d, 2 * k, RD32(s, 2 * k) << sh | (u16)(RD16(s, 2 * k + 2) >> (16 - sh)));
}
#endif

#ifdef SCENE_ASM
// A long of the copy: r the source long rotated by sh (its low sh bits are the top bits of the
// source word before it, unwanted), merged with the next long's under nm = -1 << sh:
// 60 + 2 sh cycles, ~76 a long against the C's ~90 (two variable shifts a long). From sh = 10
// the rotation is a swap and a ror.l by 16 - sh instead (64 + 2 (16 - sh)): 24 cycles a long
// less at sh = 15, up to ~24k of a pan frame's copy (measured 2026-12-12: 68-104k by sh).
#define CV_MERGE "\teor.l\t%%d7,%%d6\n\tand.l\t%%d5,%%d6\n\teor.l\t%%d7,%%d6\n\tmove.l\t%%d6,(%%a1)+\n"
#define CV_LONG "\tmove.l\t(%%a0)+,%%d7\n\trol.l\t%%d2,%%d7\n" CV_MERGE "\tmove.l\t%%d7,%%d6\n"
#define CV_LONG_SW "\tmove.l\t(%%a0)+,%%d7\n\tswap\t%%d7\n\tror.l\t%%d4,%%d7\n" CV_MERGE "\tmove.l\t%%d7,%%d6\n"
static void __attribute__((noinline)) cv_rows(const u8 *s, u8 *d, s16 rows, u16 sh, u16 stride)
{
    if (rows <= 0) return;
    {   // (bound only here, as bg_rows)
    register const u8 *a0 asm("%a0") = s;
    register u8 *a1 asm("%a1") = d;
    register s16 d0 asm("%d0") = rows;
    register u16 d2 asm("%d2") = sh;
    register u16 d3 asm("%d3") = (u16)(stride - 20);    // the source row's rest
    register u32 d5 asm("%d5") = 0xFFFFFFFFUL << sh;
    if (sh >= 10) {
    register u16 d4 asm("%d4") = (u16)(16 - sh);
    asm volatile(
        "1:\tmove.l\t(%%a0)+,%%d6\n"
        "\tswap\t%%d6\n"
        "\tror.l\t%%d4,%%d6\n"
        CV_LONG_SW CV_LONG_SW CV_LONG_SW CV_LONG_SW
        "\tmove.w\t(%%a0),%%d7\n"                     /* swap twice: the word stays low */
        "\tror.l\t%%d4,%%d7\n"
        CV_MERGE
        "\tadda.w\t%%d3,%%a0\n"
        "\tlea\t10(%%a1),%%a1\n"
        "\tsubq.w\t#1,%%d0\n"
        "\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+d"(d0)
        : "d"(d4), "d"(d3), "d"(d5)
        : "d6", "d7", "memory", "cc");
    return;
    }
    asm volatile(
        "1:\tmove.l\t(%%a0)+,%%d6\n"
        "\trol.l\t%%d2,%%d6\n"
        CV_LONG CV_LONG CV_LONG CV_LONG
        "\tmove.w\t(%%a0),%%d7\n"                     /* the last long's next word, alone */
        "\tswap\t%%d7\n"
        "\trol.l\t%%d2,%%d7\n"
        CV_MERGE
        "\tadda.w\t%%d3,%%a0\n"
        "\tlea\t10(%%a1),%%a1\n"
        "\tsubq.w\t#1,%%d0\n"
        "\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+d"(d0)
        : "d"(d2), "d"(d3), "d"(d5)
        : "d6", "d7", "memory", "cc");
    }
}
#undef CV_MERGE
#undef CV_LONG
#undef CV_LONG_SW

// n bytes from s to d; both even, else AMS's memcpy (n may be odd)
static void __attribute__((noinline)) fcopy(void *d, const void *s, u16 n)
{
    if (((u16)(u32)d | (u16)(u32)s) & 1) { memcpy(d, s, n); return; }
    {
    register u8 *a asm("%a1") = d;
    register const u8 *b asm("%a0") = s;
    register u16 c asm("%d0") = n;
    asm volatile(
        "\tsub.w\t#44,%%d0\n"
        "\tjbcs\t2f\n"
        "1:\tmovem.l\t(%%a0)+,%%d1-%%d7/%%a2-%%a5\n"    /* 44 bytes a turn */
        "\tmovem.l\t%%d1-%%d7/%%a2-%%a5,(%%a1)\n"
        "\tlea\t44(%%a1),%%a1\n"
        "\tsub.w\t#44,%%d0\n"
        "\tjbcc\t1b\n"
        "2:\tadd.w\t#44,%%d0\n"                         /* 0 .. 43 left */
        "\tmove.w\t%%d0,%%d1\n"
        "\tlsr.w\t#1,%%d0\n"
        "\tjbra\t4f\n"
        "3:\tmove.w\t(%%a0)+,(%%a1)+\n"
        "4:\tdbra\t%%d0,3b\n"
        "\tbtst\t#0,%%d1\n"
        "\tjbeq\t5f\n"
        "\tmove.b\t(%%a0),(%%a1)\n"
        "5:\n"
        : "+a"(a), "+a"(b), "+d"(c) :
        : "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a2", "a3", "a4", "a5", "memory", "cc");
    }
}

// The rows a word at a time, each word read once: d7/d3 hold the light/dark long word of the
// two scene words under the screen word, slid along the row with a swap and the next word.
static void __attribute__((noinline)) bg_rows(const u8 *sl, u8 *bl, s16 rows, s16 words, u16 sh, u16 sb, u16 splane, u16 boff)
{
    if (rows <= 0 || words <= 0) return;
    {   // (bound only here: GCC uses these registers for the C above and would not reload them)
    register const u8 *a0 asm("%a0") = sl;
    register u8 *a1 asm("%a1") = bl;
    register s16 d0 asm("%d0") = rows;
    register s16 d1 asm("%d1") = (s16)(words - 1);
    register u16 d2 asm("%d2") = sh;
    register const u8 *a2 asm("%a2") = sl + splane;
    register u8 *a3 asm("%a3") = bl + boff;
    register long a4 asm("%a4") = (s16)(sb - 2 * (words + 1));     // the source rows' rest
    register long a5 asm("%a5") = (s16)(RT_W / 8 - 2 * words);     // the copy's
    asm volatile(
        "1:\tmove.w\t%%d1,%%d5\n"
        "\tmove.w\t(%%a0)+,%%d7\n"
        "\tmove.w\t(%%a2)+,%%d3\n"
        "2:\tswap\t%%d7\n"
        "\tmove.w\t(%%a0)+,%%d7\n"
        "\tmove.l\t%%d7,%%d6\n"
        "\tlsl.l\t%%d2,%%d6\n"
        "\tswap\t%%d6\n"
        "\tmove.w\t%%d6,(%%a1)+\n"
        "\tswap\t%%d3\n"
        "\tmove.w\t(%%a2)+,%%d3\n"
        "\tmove.l\t%%d3,%%d6\n"
        "\tlsl.l\t%%d2,%%d6\n"
        "\tswap\t%%d6\n"
        "\tmove.w\t%%d6,(%%a3)+\n"
        "\tdbra\t%%d5,2b\n"
        "\tadda.w\t%%a4,%%a0\n"
        "\tadda.w\t%%a4,%%a2\n"
        "\tadda.w\t%%a5,%%a1\n"
        "\tadda.w\t%%a5,%%a3\n"
        "\tsubq.w\t#1,%%d0\n"
        "\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+d"(d0), "+a"(a2), "+a"(a3)
        : "d"(d1), "d"(d2), "a"(a4), "a"(a5)
        : "d3", "d5", "d6", "d7", "memory", "cc");
    }
}
#else
#define fcopy memcpy
#define bg_rows bg_rows_c
#define cv_rows cv_rows_c
#endif
