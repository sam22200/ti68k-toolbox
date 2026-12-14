// Proportional text in the shared font (ffcu ADV/FONT), any colour; shared by the battle
// engine and the scene player.
#if !defined(SCENE_ASM) || defined(SCENE_TEST)
#ifdef SCENE_TEST                       // test_scene_asm.c: both, the C one beside the asm
#define UI_TEXT_C ui_text_c
#else                                   // the PC and the other builds: the C one is ui_text,
#define UI_TEXT_C ui_text               // which fft.c declares before this file
#endif
static void UI_TEXT_C(s16 x, s16 y, const char *s, u8 color, s16 limit)
{
    while (*s) {
        u8 c = (u8)*s++, adv, r, shift = 24 - (x & 15);
        const u8 *g;
        u8 *l, *d;
        if (c < 32 || c > 126) c = '?';
        c -= 32; adv = UI_SHARED(ADV)[c];
        if (x + adv > limit) break;
        g = UI_SHARED(FONT) + (u16)c * 5;
        l = (u8 *)rt_light + y * RT_PBYTES + ((x >> 3) & ~1);
        d = (u8 *)rt_dark + y * RT_PBYTES + ((x >> 3) & ~1);
        for (r = 0; r < 5; r++, l += RT_PBYTES, d += RT_PBYTES) {
            u32 bits = (u32)*g++ << shift;
            u16 a = (u16)(bits >> 16), b = (u16)bits;
            if (color & 1) WR16(l, 0, RD16(l, 0) | a);
            else WR16(l, 0, RD16(l, 0) & ~a);
            if (color & 2) WR16(d, 0, RD16(d, 0) | a);
            else WR16(d, 0, RD16(d, 0) & ~a);
            if (b && x < 144) {
                if (color & 1) WR16(l, 1, RD16(l, 1) | b);
                else WR16(l, 1, RD16(l, 1) & ~b);
                if (color & 2) WR16(d, 1, RD16(d, 1) | b);
                else WR16(d, 1, RD16(d, 1) & ~b);
            }
        }
        x += adv;
    }
}
#endif

#ifdef SCENE_ASM
#if RT_PBYTES != 30
#error ui_text steps rows of 30 bytes
#endif
// The same loop with the colour chosen once (four bodies) and the dark plane reached from the
// light pointer through one index: a plate's strings cost ~29k in C on their first frame.
// a0 the string, a1 ADV, a2 FONT, a3 the light row y, a4 the glyph, a5 the light word;
// d0 x, d1 limit, d2 the shift, d3 the glyph row, d4 the advance, d5 ~a, d6 rows, d7 dark - light.
#define UT_BODY(n, LIGHT, DARK, LIGHT2, DARK2) \
    #n "0:\tmoveq\t#0,%%d3\n\tmove.b\t(%%a0)+,%%d3\n\tjbeq\t9f\n" \
    "\tcmp.b\t#32,%%d3\n\tjbcs\t" #n "1f\n\tcmp.b\t#126,%%d3\n\tjbls\t" #n "2f\n" \
    #n "1:\tmoveq\t#63,%%d3\n" \
    #n "2:\tsub.w\t#32,%%d3\n" \
    "\tmoveq\t#0,%%d4\n\tmove.b\t0(%%a1,%%d3.w),%%d4\n" \
    "\tmove.w\t%%d0,%%d5\n\tadd.w\t%%d4,%%d5\n\tcmp.w\t%%d1,%%d5\n\tjbgt\t9f\n" \
    "\tmove.w\t%%d3,%%d5\n\tlsl.w\t#2,%%d5\n\tadd.w\t%%d3,%%d5\n\tlea\t0(%%a2,%%d5.w),%%a4\n" \
    "\tmove.w\t%%d0,%%d5\n\tasr.w\t#3,%%d5\n\tand.w\t#-2,%%d5\n\tlea\t0(%%a3,%%d5.w),%%a5\n" \
    "\tmoveq\t#15,%%d2\n\tand.w\t%%d0,%%d2\n\tneg.w\t%%d2\n\tadd.w\t#24,%%d2\n" \
    "\tmoveq\t#4,%%d6\n" \
    #n "3:\tmoveq\t#0,%%d3\n\tmove.b\t(%%a4)+,%%d3\n\tlsl.l\t%%d2,%%d3\n\tswap\t%%d3\n" \
    "\tmove.w\t%%d3,%%d5\n\tnot.w\t%%d5\n" LIGHT DARK \
    "\tswap\t%%d3\n\ttst.w\t%%d3\n\tjbeq\t" #n "4f\n\tcmp.w\t#144,%%d0\n\tjbge\t" #n "4f\n" \
    "\tmove.w\t%%d3,%%d5\n\tnot.w\t%%d5\n" LIGHT2 DARK2 \
    #n "4:\tlea\t30(%%a5),%%a5\n\tdbra\t%%d6," #n "3b\n" \
    "\tadd.w\t%%d4,%%d0\n\tjbra\t" #n "0b\n"
#define UT_OR_L   "\tor.w\t%%d3,(%%a5)\n"
#define UT_AND_L  "\tand.w\t%%d5,(%%a5)\n"
#define UT_OR_D   "\tor.w\t%%d3,0(%%a5,%%d7.l)\n"
#define UT_AND_D  "\tand.w\t%%d5,0(%%a5,%%d7.l)\n"
#define UT_OR_L2  "\tor.w\t%%d3,2(%%a5)\n"
#define UT_AND_L2 "\tand.w\t%%d5,2(%%a5)\n"
#define UT_OR_D2  "\tor.w\t%%d3,2(%%a5,%%d7.l)\n"
#define UT_AND_D2 "\tand.w\t%%d5,2(%%a5,%%d7.l)\n"
static void __attribute__((noinline)) ui_text(s16 x, s16 y, const char *s, u8 color, s16 limit)
{
    register const char *a0 asm("%a0") = s;
    register const u8 *a1 asm("%a1") = UI_SHARED(ADV);
    register const u8 *a2 asm("%a2") = UI_SHARED(FONT);
    register u8 *a3 asm("%a3") = (u8 *)rt_light + y * RT_PBYTES;
    register s16 d0 asm("%d0") = x;
    register s16 d1 asm("%d1") = limit;
    register long d7 asm("%d7") = (long)(u32)rt_dark - (long)(u32)rt_light;
    switch (color & 3) {
    case 0: asm volatile(UT_BODY(1, UT_AND_L, UT_AND_D, UT_AND_L2, UT_AND_D2) "9:\n"
                         : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a2), "a"(a3), "d"(d1), "d"(d7)
                         : "d2", "d3", "d4", "d5", "d6", "a4", "a5", "memory", "cc"); break;
    case 1: asm volatile(UT_BODY(1, UT_OR_L, UT_AND_D, UT_OR_L2, UT_AND_D2) "9:\n"
                         : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a2), "a"(a3), "d"(d1), "d"(d7)
                         : "d2", "d3", "d4", "d5", "d6", "a4", "a5", "memory", "cc"); break;
    case 2: asm volatile(UT_BODY(1, UT_AND_L, UT_OR_D, UT_AND_L2, UT_OR_D2) "9:\n"
                         : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a2), "a"(a3), "d"(d1), "d"(d7)
                         : "d2", "d3", "d4", "d5", "d6", "a4", "a5", "memory", "cc"); break;
    default: asm volatile(UT_BODY(1, UT_OR_L, UT_OR_D, UT_OR_L2, UT_OR_D2) "9:\n"
                         : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a2), "a"(a3), "d"(d1), "d"(d7)
                         : "d2", "d3", "d4", "d5", "d6", "a4", "a5", "memory", "cc"); break;
    }
}
#undef UT_BODY
#undef UT_OR_L
#undef UT_AND_L
#undef UT_OR_D
#undef UT_AND_D
#undef UT_OR_L2
#undef UT_AND_L2
#undef UT_OR_D2
#undef UT_AND_D2
#endif
#undef UI_TEXT_C
