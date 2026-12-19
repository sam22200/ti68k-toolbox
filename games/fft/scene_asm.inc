// Small 68000 routines of the battle's scene and HUD, each beside its C reference (the PC and
// the other builds run the C). Included by fft.c; test_scene_asm.c checks them under ti-cycles
// (`make scene-asm-test`), with text.inc's ui_text.
//
// fcopy: memcpy for big even blocks (the modules installed, the scene rows backed up): eleven
// registers a movem, ~5 cycles a byte; AMS's memcpy took 109k in the frame Move opens.
// bg_rows: bg_patch's rows, the scene shifted by sh pixels into the screen's copy, both planes.
// cv_rows: copy_view's rows, the camera's window of one scene plane on the screen.
// glint_rows: draw_glints' loop, a phase's water glints (x / 2, y byte pairs) put white on both
// planes as 2-pixel dashes where they fall on the screen.
// fzero: memset to 0 for even blocks (make_panel's 870 bytes).
// panel_rows: draw_panel's rows, a packed plate through its mask (every frame a plate shows).
// outline_rows: outlined_text's rows, the plate's black text with its one-pixel white outline.
// cover_row: cover_bytes' bytes, the pixels of a depth row with something in front of a depth.
// depth_xor: depth_rows' mask words XORed back with the row above, both masks.
// blit_rows: unit_blit_covered's cached rows onto the planes (a unit's cache hit).
// shade_longs: bn_shade's whole longs, the scenery a grey darker on both planes.
// mask_words: bn_draw's words, a banner picture through its mask onto both planes.

#ifndef FFT_SCENE_ASM_INC              // banners.inc includes it in MOD_ORDER's image too
#define FFT_SCENE_ASM_INC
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
// (rows of d dpitch bytes apart: the screen's RT_PBYTES, or W->bg's 20 when it is kept)
static void cv_rows_c(const u8 *s, u8 *d, s16 rows, u16 sh, u16 stride, u16 dpitch)
{
    s16 k;
    for (; rows > 0; rows--, s += stride, d += dpitch)
        for (k = 0; k < 5; k++)
            WR32(d, 2 * k, RD32(s, 2 * k) << sh | (u16)(RD16(s, 2 * k + 2) >> (16 - sh)));
}
#endif

static const u8 GLINT_MASK[8] = { 0x3F, 0x9F, 0xCF, 0xE7, 0xF3, 0xF9, 0xFC, 0xFE };
#if !defined(SCENE_ASM) || defined(SCENE_TEST)
static void glint_rows_c(const u8 *p, u16 n, s16 camx, s16 camy, u8 *l, u8 *d)
{
    for (; n; n--, p += 2) {
        s16 x = (s16)(p[0] << 1) - camx, y = (s16)p[1] - camy;
        u16 o;
        u8 b;
        if ((u16)y >= RT_H || (u16)x >= RT_W - 1) continue;
        o = (u16)y * RT_PBYTES + ((u16)x >> 3);
        b = GLINT_MASK[x & 7];
        l[o] &= b; d[o] &= b;
        if ((x & 7) == 7) { l[o + 1] &= 0x7F; d[o + 1] &= 0x7F; }
    }
}
#endif

#ifdef SCENE_ASM
#if RT_PBYTES != 30
#error glint_rows computes y * 30 with shifts
#endif
// A glint off the screen's rows costs 52 cycles (the C's ~108: it reloaded W and the camera for
// each one), one drawn ~200 (~260): Gariland's 181 glints a phase, ~50 drawn, ~25k -> ~15k a
// frame, every frame of a map with water (2026-12-14, ti3ds_prof.py).
static void __attribute__((noinline)) glint_rows(const u8 *p, u16 n, s16 camx, s16 camy, u8 *l, u8 *d)
{
    if (!n) return;
    {   // (bound only here, as cv_rows)
    register const u8 *a0 asm("%a0") = p;
    register u8 *a1 asm("%a1") = l;
    register u8 *a2 asm("%a2") = d;
    register const u8 *a3 asm("%a3") = GLINT_MASK;
    register u16 d0 asm("%d0") = (u16)(n - 1);
    register s16 d2 asm("%d2") = camx;
    register s16 d3 asm("%d3") = camy;
    register u16 d6 asm("%d6") = RT_H;
    register u16 d7 asm("%d7") = RT_W - 1;
    asm volatile(
        "1:\tmoveq\t#0,%%d1\n"
        "\tmove.b\t1(%%a0),%%d1\n"                  /* y on the screen */
        "\tsub.w\t%%d3,%%d1\n"
        "\tcmp.w\t%%d6,%%d1\n"
        "\tjbcc\t9f\n"
        "\tmoveq\t#0,%%d4\n"
        "\tmove.b\t(%%a0),%%d4\n"                   /* x */
        "\tadd.w\t%%d4,%%d4\n"
        "\tsub.w\t%%d2,%%d4\n"
        "\tcmp.w\t%%d7,%%d4\n"
        "\tjbcc\t9f\n"
        "\tmove.w\t%%d1,%%d5\n"                     /* y * 30 + x / 8 */
        "\tlsl.w\t#5,%%d5\n"
        "\tadd.w\t%%d1,%%d1\n"
        "\tsub.w\t%%d1,%%d5\n"
        "\tmove.w\t%%d4,%%d1\n"
        "\tlsr.w\t#3,%%d1\n"
        "\tadd.w\t%%d1,%%d5\n"
        "\tand.w\t#7,%%d4\n"
        "\tmove.b\t0(%%a3,%%d4.w),%%d1\n"
        "\tand.b\t%%d1,0(%%a1,%%d5.w)\n"
        "\tand.b\t%%d1,0(%%a2,%%d5.w)\n"
        "\tsubq.w\t#7,%%d4\n"                       /* the dash's second pixel in the next byte */
        "\tjbne\t9f\n"
        "\tand.b\t#127,1(%%a1,%%d5.w)\n"
        "\tand.b\t#127,1(%%a2,%%d5.w)\n"
        "9:\taddq.l\t#2,%%a0\n"
        "\tdbra\t%%d0,1b\n"
        : "+a"(a0), "+d"(d0)
        : "a"(a1), "a"(a2), "a"(a3), "d"(d2), "d"(d3), "d"(d6), "d"(d7)
        : "d1", "d4", "d5", "memory", "cc");
    }
}
#else
#define glint_rows glint_rows_c
#endif

#if !defined(SCENE_ASM) || defined(SCENE_TEST)
// draw_panel's rows: a packed panel row (light bytes 0-9, dark 10-19, mask 20-29) put over
// the screen's ten bytes at p (light) and q (dark) through its mask
static void panel_rows_c(const u8 *s, u8 *p, u8 *q, u16 rows)
{
    for (; rows; rows--, s += RT_PBYTES, p += RT_PBYTES, q += RT_PBYTES) {
        u32 a = ~RD32(s, 10), b = ~RD32(s, 12);
        u16 c = (u16)~RD16(s, 14);
        WR32(p, 0, (RD32(p, 0) & a) | RD32(s, 0)); WR32(q, 0, (RD32(q, 0) & a) | RD32(s, 5));
        WR32(p, 2, (RD32(p, 2) & b) | RD32(s, 2)); WR32(q, 2, (RD32(q, 2) & b) | RD32(s, 7));
        WR16(p, 4, (u16)((RD16(p, 4) & c) | RD16(s, 4))); WR16(q, 4, (u16)((RD16(q, 4) & c) | RD16(s, 9)));
    }
}
#endif

#ifdef SCENE_ASM
// Each mask long read and inverted once for both planes, the panel's three fields at fixed
// offsets of one pointer: ~350 cycles a row against the C's ~455 (29 rows, every frame a
// plate shows, twice with the target's).
#define PANEL_FIELD(mo, lo, dof) \
    "\tmove.l\t" #mo "(%%a0),%%d0\n\tnot.l\t%%d0\n" \
    "\tmove.l\t(%%a1),%%d1\n\tand.l\t%%d0,%%d1\n\tor.l\t" #lo "(%%a0),%%d1\n\tmove.l\t%%d1,(%%a1)+\n" \
    "\tmove.l\t(%%a2),%%d1\n\tand.l\t%%d0,%%d1\n\tor.l\t" #dof "(%%a0),%%d1\n\tmove.l\t%%d1,(%%a2)+\n"
static void __attribute__((noinline)) panel_rows(const u8 *s, u8 *p, u8 *q, u16 rows)
{
    if (!rows) return;
    {
    register const u8 *a0 asm("%a0") = s;
    register u8 *a1 asm("%a1") = p;
    register u8 *a2 asm("%a2") = q;
    register u16 d2 asm("%d2") = (u16)(rows - 1);
    asm volatile(
        "1:\n"
        PANEL_FIELD(20, 0, 10)
        PANEL_FIELD(24, 4, 14)
        "\tmove.w\t28(%%a0),%%d0\n\tnot.w\t%%d0\n"
        "\tmove.w\t(%%a1),%%d1\n\tand.w\t%%d0,%%d1\n\tor.w\t8(%%a0),%%d1\n\tmove.w\t%%d1,(%%a1)\n"
        "\tmove.w\t(%%a2),%%d1\n\tand.w\t%%d0,%%d1\n\tor.w\t18(%%a0),%%d1\n\tmove.w\t%%d1,(%%a2)\n"
        "\tlea\t30(%%a0),%%a0\n\tlea\t22(%%a1),%%a1\n\tlea\t22(%%a2),%%a2\n"
        "\tdbra\t%%d2,1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2) :
        : "d0", "d1", "memory", "cc");
    }
}
#undef PANEL_FIELD
#else
#define panel_rows panel_rows_c
#endif

#if !defined(SCENE_ASM) || defined(SCENE_TEST)
// outlined_text's rows: seven scratch rows of black ink p (80 pixels, rows 0 and 6 empty) put
// on the panel's planes l and d with a one-pixel outline, the outline added to its mask
static void outline_rows_c(const u8 *p, u8 *l, u8 *d, u8 *mask)
{
    u8 r;
    for (r = 0; r < 7; r++, p += RT_PBYTES, l += RT_PBYTES, d += RT_PBYTES, mask += RT_PBYTES) {
        u32 a = RD32(p, 0), b = RD32(p, 2), oa, ob;
        u16 c = RD16(p, 4), oc;
        if (r) { a |= RD32(p - RT_PBYTES, 0); b |= RD32(p - RT_PBYTES, 2); c |= RD16(p - RT_PBYTES, 4); }
        if (r < 6) { a |= RD32(p + RT_PBYTES, 0); b |= RD32(p + RT_PBYTES, 2); c |= RD16(p + RT_PBYTES, 4); }
        oa = a | a << 1 | a >> 1 | b >> 31;
        ob = b | b << 1 | b >> 1 | a << 31 | c >> 15;
        oc = (u16)(c | c << 1 | c >> 1 | b << 15);
        WR32(l, 0, (RD32(l, 0) & ~oa) | RD32(p, 0));
        WR32(d, 0, (RD32(d, 0) & ~oa) | RD32(p, 0));
        WR32(l, 2, (RD32(l, 2) & ~ob) | RD32(p, 2));
        WR32(d, 2, (RD32(d, 2) & ~ob) | RD32(p, 2));
        WR16(l, 4, (u16)((RD16(l, 4) & ~oc) | RD16(p, 4)));
        WR16(d, 4, (u16)((RD16(d, 4) & ~oc) | RD16(p, 4)));
        WR32(mask, 0, RD32(mask, 0) | oa);
        WR32(mask, 2, RD32(mask, 2) | ob);
        WR16(mask, 4, RD16(mask, 4) | oc);
    }
}
#endif

#ifdef SCENE_ASM
// The 80-pixel row dilated as one 80-bit value: shifted left with add/addx and right with
// lsr/roxr, three registers each, instead of the C's six 32-bit shifts and carries.
#define OUTLINE_PLANE(an) \
    "\tmove.l\t(" an "),%%d0\n\tand.l\t%%d3,%%d0\n\tor.l\t%%d6,%%d0\n\tmove.l\t%%d0,(" an ")+\n" \
    "\tmove.l\t(" an "),%%d0\n\tand.l\t%%d4,%%d0\n\tor.l\t%%d7,%%d0\n\tmove.l\t%%d0,(" an ")+\n" \
    "\tmove.w\t(" an "),%%d0\n\tand.w\t%%d5,%%d0\n\tor.w\t%%d2,%%d0\n\tmove.w\t%%d0,(" an ")\n"
static void __attribute__((noinline)) outline_rows(const u8 *p, u8 *l, u8 *d, u8 *mask)
{
    register const u8 *a0 asm("%a0") = p;
    register u8 *a1 asm("%a1") = l;
    register u8 *a2 asm("%a2") = d;
    register u8 *a3 asm("%a3") = mask;
    asm volatile(
        "\tmovea.w\t#6,%%a4\n"                      /* rows left after this one */
        "1:\tmove.l\t(%%a0),%%d0\n\tmove.l\t4(%%a0),%%d1\n\tmove.w\t8(%%a0),%%d2\n"
        "\tcmpa.w\t#6,%%a4\n\tjbeq\t2f\n"
        "\tor.l\t-30(%%a0),%%d0\n\tor.l\t-26(%%a0),%%d1\n\tor.w\t-22(%%a0),%%d2\n"
        "2:\tcmpa.w\t#0,%%a4\n\tjbeq\t3f\n"
        "\tor.l\t30(%%a0),%%d0\n\tor.l\t34(%%a0),%%d1\n\tor.w\t38(%%a0),%%d2\n"
        "3:\tmove.w\t%%d2,%%d5\n\tadd.w\t%%d5,%%d5\n"  /* << 1 */
        "\tmove.l\t%%d1,%%d4\n\taddx.l\t%%d4,%%d4\n"
        "\tmove.l\t%%d0,%%d3\n\taddx.l\t%%d3,%%d3\n"
        "\tor.l\t%%d0,%%d3\n\tor.l\t%%d1,%%d4\n\tor.w\t%%d2,%%d5\n"
        "\tlsr.l\t#1,%%d0\n\troxr.l\t#1,%%d1\n\troxr.w\t#1,%%d2\n"  /* >> 1 */
        "\tor.l\t%%d0,%%d3\n\tor.l\t%%d1,%%d4\n\tor.w\t%%d2,%%d5\n"
        "\tor.l\t%%d3,(%%a3)+\n\tor.l\t%%d4,(%%a3)+\n\tor.w\t%%d5,(%%a3)\n"
        "\tnot.l\t%%d3\n\tnot.l\t%%d4\n\tnot.w\t%%d5\n"
        "\tmove.l\t(%%a0)+,%%d6\n\tmove.l\t(%%a0)+,%%d7\n\tmove.w\t(%%a0),%%d2\n"
        OUTLINE_PLANE("%%a1") OUTLINE_PLANE("%%a2")
        "\tlea\t22(%%a0),%%a0\n\tlea\t22(%%a1),%%a1\n\tlea\t22(%%a2),%%a2\n\tlea\t22(%%a3),%%a3\n"
        "\tsubq.w\t#1,%%a4\n\tcmpa.w\t#-1,%%a4\n\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3) :
        : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a4", "memory", "cc");
}
#undef OUTLINE_PLANE
#else
#define outline_rows outline_rows_c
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
static void __attribute__((noinline)) cv_rows(const u8 *s, u8 *d, s16 rows, u16 sh, u16 stride, u16 dpitch)
{
    if (rows <= 0) return;
    {   // (bound only here, as bg_rows)
    register const u8 *a0 asm("%a0") = s;
    register u8 *a1 asm("%a1") = d;
    register u16 d1 asm("%d1") = (u16)(dpitch - 20);    // the screen row's rest (0: W->bg)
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
        "\tadda.w\t%%d1,%%a1\n"
        "\tsubq.w\t#1,%%d0\n"
        "\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+d"(d0)
        : "d"(d4), "d"(d3), "d"(d5), "d"(d1)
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
        "\tadda.w\t%%d1,%%a1\n"
        "\tsubq.w\t#1,%%d0\n"
        "\tjbne\t1b\n"
        : "+a"(a0), "+a"(a1), "+d"(d0)
        : "d"(d2), "d"(d3), "d"(d5), "d"(d1)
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

// n zero bytes at d; d even, else AMS's memset (n may be odd). AMS's memset charged ~18-25k to
// a plate's first frames (outlined_text's seven rows a string, make_panel's 870 bytes).
static void __attribute__((noinline)) fzero(void *d, u16 n)
{
    if ((u16)(u32)d & 1) { memset(d, 0, n); return; }
    {
    register u8 *a asm("%a1") = d;
    register u16 c asm("%d0") = n;
    asm volatile(
        "\tmoveq\t#0,%%d1\n\tmoveq\t#0,%%d2\n\tmoveq\t#0,%%d3\n\tmoveq\t#0,%%d4\n"
        "\tmove.l\t%%d1,%%a0\n"
        "\tsub.w\t#20,%%d0\n"
        "\tjbcs\t2f\n"
        "1:\tmovem.l\t%%d1-%%d4/%%a0,(%%a1)\n"          /* 20 bytes a turn */
        "\tlea\t20(%%a1),%%a1\n"
        "\tsub.w\t#20,%%d0\n"
        "\tjbcc\t1b\n"
        "2:\tadd.w\t#20,%%d0\n"                         /* 0 .. 19 left */
        "\tmove.w\t%%d0,%%d1\n"
        "\tlsr.w\t#1,%%d0\n"
        "\tjbra\t4f\n"
        "3:\tclr.w\t(%%a1)+\n"
        "4:\tdbra\t%%d0,3b\n"
        "\tbtst\t#0,%%d1\n"
        "\tjbeq\t5f\n"
        "\tclr.b\t(%%a1)\n"
        "5:\n"
        : "+a"(a), "+d"(c) :
        : "d1", "d2", "d3", "d4", "a0", "memory", "cc");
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
#define fzero(d, n) memset(d, 0, n)
#define bg_rows bg_rows_c
#define cv_rows cv_rows_c
#endif

#if !defined(SCENE_ASM) || defined(SCENE_TEST)
// n (>= 1) bytes of a depth row from t, column j of its span of w: the masks v1 bytes on, the
// second depth v2 and its mask v3; a byte with a depth greater than `depth` gives its mask
static u32 cover_row_c(const u8 *t, u16 j, u16 w, u8 depth, u16 n, s32 v1, s32 v2, s32 v3)
{
    u32 m = 0;
    for (; n; n--, t++, j++) {
        m <<= 8;
        if (j < w) {
            if (t[0] > depth) m |= t[v1];
            if (t[v2] > depth) m |= t[v3];
        }
    }
    return m;
}
// n words of the first mask at p XORed with q's, and the second mask's v bytes on
static void depth_xor_c(u8 *p, const u8 *q, u16 n, s32 v)
{
    for (; n; n--, p += 2, q += 2) {
        WR16(p, 0, (u16)(RD16(p, 0) ^ RD16(q, 0)));
        WR16(p + v, 0, (u16)(RD16(p + v, 0) ^ RD16(q + v, 0)));
    }
}
// n longs of both planes a grey darker: light ~l | d, dark d | l
static void shade_longs_c(u8 *l, u8 *d, u16 n)
{
    for (; n; n--, l += 4, d += 4) {
        u32 a = RD32(l, 0), b = RD32(d, 0);
        WR32(l, 0, ~a | b); WR32(d, 0, b | a);
    }
}
// n words of a picture's light, dark and mask onto the planes at sl, sd: screen & ~m | p & m
static void mask_words_c(const u8 *l, const u8 *d, const u8 *m, u8 *sl, u8 *sd, u16 n)
{
    for (; n; n--, l += 2, d += 2, m += 2, sl += 2, sd += 2) {
        u16 k = RD16(m, 0);
        WR16(sl, 0, (u16)((RD16(sl, 0) & ~k) | (RD16(l, 0) & k)));
        WR16(sd, 0, (u16)((RD16(sd, 0) & ~k) | (RD16(d, 0) & k)));
    }
}
// n (>= 1) composed unit rows (unit_blit.inc: 10 bytes, light long, dark long, mask word)
// onto the planes: each plane long kept under ~(mask << shift), the row's long ORed in
static void blit_rows_c(const u8 *row, u8 *dl, u8 *dd, u16 n, u16 shift)
{
    for (; n; n--, row += 10, dl += RT_PBYTES, dd += RT_PBYTES) {
        u32 keep = ~((u32)RD16(row, 4) << shift);
        WR32(dl, 0, (RD32(dl, 0) & keep) | RD32(row, 0));
        WR32(dd, 0, (RD32(dd, 0) & keep) | RD32(row, 2));
    }
}
#endif

#ifdef SCENE_ASM
// ~100 cycles a byte against the C's ~170: cover() runs it for a unit's 26 rows whenever its
// feet, its depth or the view change (13 units after a turn, the walker on every frame)
static inline u32 cover_row(const u8 *t, u16 j, u16 w, u8 depth, u16 n, s32 v1, s32 v2, s32 v3)
{
    u32 m = 0;
    n--;
    asm("1:\tlsl.l\t#8,%0\n\tcmp.w\t%5,%2\n\tbcc.s\t3f\n"
        "\tcmp.b\t(%1),%4\n\tbcc.s\t2f\n\tor.b\t0(%1,%6.l),%0\n"
        "2:\tcmp.b\t0(%1,%7.l),%4\n\tbcc.s\t3f\n\tor.b\t0(%1,%8.l),%0\n"
        "3:\taddq.w\t#1,%2\n\taddq.l\t#1,%1\n\tdbra\t%3,1b"
        : "+d"(m), "+a"(t), "+d"(j), "+d"(n)
        : "d"(depth), "d"(w), "r"(v1), "r"(v2), "r"(v3)
        : "cc", "memory");
    return m;
}
// Two words of both masks a step, as longs (spans are even): ~45 cycles a word against ~85
static void __attribute__((noinline)) depth_xor(u8 *p, const u8 *q, u16 n, s32 v)
{
    asm volatile("\tlsr.w\t#1,%2\n\tbcc.s\t1f\n"
        "\tmove.w\t0(%1,%3.l),%%d1\n\teor.w\t%%d1,0(%0,%3.l)\n\tmove.w\t(%1)+,%%d1\n\teor.w\t%%d1,(%0)+\n"
        "1:\tsubq.w\t#1,%2\n\tbmi.s\t3f\n"
        "2:\tmove.l\t0(%1,%3.l),%%d1\n\teor.l\t%%d1,0(%0,%3.l)\n\tmove.l\t(%1)+,%%d1\n\teor.l\t%%d1,(%0)+\n"
        "\tdbra\t%2,2b\n3:"
        : "+a"(p), "+a"(q), "+d"(n) : "r"(v) : "d1", "cc", "memory");
}
static void __attribute__((noinline)) shade_longs(u8 *l, u8 *d, u16 n)
{
    if (!n) return;
    n--;
    asm volatile("1:\tmove.l\t(%0),%%d0\n\tmove.l\t(%1),%%d1\n\tor.l\t%%d0,(%1)+\n"
        "\tnot.l\t%%d0\n\tor.l\t%%d1,%%d0\n\tmove.l\t%%d0,(%0)+\n\tdbra\t%2,1b"
        : "+a"(l), "+a"(d), "+d"(n) : : "d0", "d1", "cc", "memory");
}
static void __attribute__((noinline)) mask_words(const u8 *l, const u8 *d, const u8 *m, u8 *sl, u8 *sd, u16 n)
{
    if (!n) return;
    n--;
    asm volatile("1:\tmove.w\t(%2)+,%%d0\n\tmove.w\t%%d0,%%d2\n\tnot.w\t%%d2\n"
        "\tmove.w\t(%0)+,%%d1\n\tand.w\t%%d0,%%d1\n\tand.w\t%%d2,(%3)\n\tor.w\t%%d1,(%3)+\n"
        "\tmove.w\t(%1)+,%%d1\n\tand.w\t%%d0,%%d1\n\tand.w\t%%d2,(%4)\n\tor.w\t%%d1,(%4)+\n"
        "\tdbra\t%5,1b"
        : "+a"(l), "+a"(d), "+a"(m), "+a"(sl), "+a"(sd), "+d"(n) : : "d0", "d1", "d2", "cc", "memory");
}
// ~156 + 2 shift cycles a row against the C's ~220: a unit's cache-hit blit, 25 rows
static inline void blit_rows(const u8 *row, u8 *dl, u8 *dd, u16 n, u16 shift)
{
    n--;
    asm volatile("1:\tmoveq\t#0,%%d2\n\tmove.w\t8(%0),%%d2\n\tlsl.l\t%4,%%d2\n\tnot.l\t%%d2\n"
        "\tmove.l\t(%1),%%d1\n\tand.l\t%%d2,%%d1\n\tor.l\t(%0)+,%%d1\n\tmove.l\t%%d1,(%1)\n"
        "\tmove.l\t(%2),%%d1\n\tand.l\t%%d2,%%d1\n\tor.l\t(%0)+,%%d1\n\tmove.l\t%%d1,(%2)\n"
        "\taddq.l\t#2,%0\n\tlea\t30(%1),%1\n\tlea\t30(%2),%2\n\tdbra\t%3,1b"
        : "+a"(row), "+a"(dl), "+a"(dd), "+d"(n) : "d"(shift) : "d1", "d2", "cc", "memory");
}
#else
#define blit_rows blit_rows_c
#define cover_row cover_row_c
#define depth_xor depth_xor_c
#define shade_longs shade_longs_c
#define mask_words mask_words_c
#endif
#endif
