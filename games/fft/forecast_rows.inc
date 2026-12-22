// The forecast drawn each frame (fft.c draw_forecast): the prediction box, and under it the
// target's reaction tag when there is one (forecast_panel.inc). l is the forecast buffer: three
// planes of FC_ROWS rows (light, dark, mask, FC_PLANE bytes apart); the box is bytes 4..15 of
// its rows, the tag bytes FC_TAG..+9 of plane 0 (both screen planes alike) through plane 2,
// and plane 1's byte 0 is the tag's even screen byte + 1 (0: no tag, the box at its usual
// rows). p and q: the screen's light and dark planes at the rows just above the plates.
// In 68000 on the TI (asm by default, CLAUDE.md: a per-frame blit; it also takes fewer
// resident bytes than the C loop it replaced, which the heap's surface draw needs), the C
// beside it on the PC; `make forecast-asm-test` runs both on the TI binary under ti-cycles.
#if RT_PBYTES != 30 || FC_ROWS != 9 || FC_TAG != 16
#error forecast_draw's asm steps 30-byte rows, 9 of them, the tag at byte 16
#endif
#define FC_PLANE (FC_ROWS * RT_PBYTES)  // 270
#if !defined(__m68k__) || defined(FORECAST_ROWS_TEST)
// `words` words a row: light from s, dark from s + dark, mask from s + 2 * FC_PLANE
static void forecast_rows_c(const u8 *s, u16 dark, u8 *p, u8 *q, u8 words)
{
    u8 r, k;
    for (r = 0; r < FC_ROWS; r++, s += RT_PBYTES, p += RT_PBYTES, q += RT_PBYTES)
        for (k = 0; k < words; k++) {
            u16 a = (u16)~RD16(s + 2 * FC_PLANE, k);
            WR16(p, k, (u16)((RD16(p, k) & a) | RD16(s, k))); WR16(q, k, (u16)((RD16(q, k) & a) | RD16(s + dark, k)));
        }
}
static void forecast_draw_c(const u8 *l, u8 *p, u8 *q)
{
    u8 e = l[FC_PLANE];
    if (e) {
        forecast_rows_c(l + FC_TAG, 0, p + e - 1, q + e - 1, 5);
        p -= FC_PLANE; q -= FC_PLANE;
    }
    forecast_rows_c(l + 4, FC_PLANE, p + 4, q + 4, 6);   // the box stays within bytes 4..15 (96 px)
}
#endif
#ifdef __m68k__
static void forecast_draw(const u8 *l, u8 *p, u8 *q)
{   // every pointer even
    register const u8 *a0 asm("%a0") = l;
    register u8 *a2 asm("%a2") = p;
    register s32 d2 asm("%d2") = q - p;
    asm volatile("\tmoveq\t#0,%%d0\n\tmove.b\t270(%%a0),%%d0\n\tbeq.s\t3f\n"
                 "\tlea\t16(%%a0),%%a3\n\tlea\t-1(%%a2,%%d0.w),%%a4\n"     // the tag: 5 words, dark = light
                 "\tmoveq\t#0,%%d5\n\tmoveq\t#4,%%d7\n\tbsr.s\t4f\n"
                 "\tlea\t-270(%%a2),%%a2\n"                                // the box nine rows up
                 "3:\tlea\t4(%%a0),%%a3\n\tlea\t4(%%a2),%%a4\n"            // the box: 6 words
                 "\tmove.w\t#270,%%d5\n\tmoveq\t#5,%%d7\n\tbsr.s\t4f\n\tbra.s\t9f\n"
                 // a3 source, a4 screen (light; dark at d2), d5 dark source offset, d7 words - 1
                 "4:\tmoveq\t#28,%%d6\n\tsub.w\t%%d7,%%d6\n\tsub.w\t%%d7,%%d6\n"   // 30 - 2 * words
                 "\tmoveq\t#8,%%d3\n"
                 "1:\tmove.w\t%%d7,%%d4\n"
                 "2:\tmove.w\t540(%%a3),%%d0\n\tnot.w\t%%d0\n"             // the mask, inverted
                 "\tand.w\t%%d0,0(%%a4,%%d2.l)\n\tmove.w\t0(%%a3,%%d5.w),%%d1\n\tor.w\t%%d1,0(%%a4,%%d2.l)\n"
                 "\tand.w\t%%d0,(%%a4)\n\tmove.w\t(%%a3)+,%%d1\n\tor.w\t%%d1,(%%a4)+\n"
                 "\tdbra\t%%d4,2b\n"
                 "\tadda.w\t%%d6,%%a3\n\tadda.w\t%%d6,%%a4\n\tdbra\t%%d3,1b\n\trts\n"
                 "9:\n"
                 : "+a"(a2) : "a"(a0), "d"(d2)
                 : "d0", "d1", "d3", "d4", "d5", "d6", "d7", "a3", "a4", "memory", "cc");
}
#else
#define forecast_draw forecast_draw_c
#endif
