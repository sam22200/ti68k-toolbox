// The Move's dots drawn again over the units (fft.c dots_over_units; dot_under_units lists
// them): n entries of scene x, y (x | 1: inverted, a dot's x being even), each the 8 x 4 dot
// at screen x + 8 - camx, y - camy, both planes alike; one across a screen edge is not drawn.
// In 68000 on the TI (asm by default, CLAUDE.md: a per-frame path; ~half the C's bytes, which
// the surface parts' heap needs), the C beside it on the PC; `make dots-asm-test` runs both
// on the TI binary under ti-cycles and compares the planes. Per row a byte of mask and of
// plain black: inverted = mask ^ plain.
#if RT_PBYTES != 30 || RT_W != 160 || RT_H != 100
#error dots_blit's asm steps 30 bytes a row and bounds x <= 152, y <= 96
#endif
#if !defined(__m68k__) || defined(DOTS_TEST)
static void dots_blit_c(const s16 *d, u8 n, s16 ox, s16 oy, u8 *light, u8 *dark)
{   // ox = camx - 8, oy = camy
    static const u8 m8[4] = { 0x3C, 0xFF, 0xFF, 0x3C }, c8[2][4] = { { 0x3C, 0xC3, 0xC3, 0x3C }, { 0, 0x3C, 0x3C, 0 } };
    u8 r;
    for (; n; n--, d += 2) {                    // a byte pair a row and plane, ~2x cheaper than a 24 px blit
        s16 x = (d[0] & ~1) - ox, y = d[1] - oy;
        u8 sh = (u8)(x & 7), *pl, *pd;
        const u8 *c = c8[d[0] & 1];
        if ((u16)x > RT_W - 8 || (u16)y > RT_H - 4) continue;
        pl = light + y * RT_PBYTES + (x >> 3); pd = dark + y * RT_PBYTES + (x >> 3);
        for (r = 0; r < 4; r++, pl += RT_PBYTES, pd += RT_PBYTES) {
            u16 m = (u16)~((u16)(m8[r] << 8) >> sh), v = (u16)(c[r] << 8) >> sh;
            pl[0] = (u8)((pl[0] & (m >> 8)) | (v >> 8)); pd[0] = (u8)((pd[0] & (m >> 8)) | (v >> 8));
            pl[1] = (u8)((pl[1] & m) | v); pd[1] = (u8)((pd[1] & m) | v);
        }
    }
}
#endif
#ifdef __m68k__
static inline __attribute__((always_inline)) void dots_blit(const s16 *d, u8 n, s16 ox, s16 oy, u8 *light, u8 *dark)
{   // n >= 1
    register const s16 *a0 asm("%a0") = d;
    register u8 *a1 asm("%a1") = light;
    register s32 a2 asm("%a2") = dark - light;
    register s16 d5 asm("%d5") = ox;
    register s16 d4 asm("%d4") = oy;
    register u16 d7 asm("%d7") = (u16)(n - 1);
    asm volatile("1:\tmove.w\t(%%a0)+,%%d0\n\tmoveq\t#1,%%d6\n\tand.w\t%%d0,%%d6\n\tsub.w\t%%d6,%%d0\n"   // x, inverted
                 "\tmove.w\t(%%a0)+,%%d1\n"   // scene x, y -> screen
                 "\tsub.w\t%%d5,%%d0\n\tsub.w\t%%d4,%%d1\n"
                 "\tcmp.w\t#152,%%d0\n\tbhi.s\t4f\n\tcmp.w\t#96,%%d1\n\tbhi.s\t4f\n"   // (across an edge: not drawn)
                 "\tmove.w\t%%d1,%%d2\n\tlsl.w\t#4,%%d1\n\tsub.w\t%%d2,%%d1\n\tadd.w\t%%d1,%%d1\n"   // y * 30
                 "\tmoveq\t#7,%%d2\n\tand.w\t%%d0,%%d2\n\tlsr.w\t#3,%%d0\n\tadd.w\t%%d0,%%d1\n"
                 "\tlea\t0(%%a1,%%d1.w),%%a3\n\tlea\t5f(%%pc),%%a4\n\tmoveq\t#3,%%d3\n"
                 "2:\tmoveq\t#0,%%d0\n\tmove.b\t(%%a4)+,%%d0\n\tmoveq\t#0,%%d1\n\tmove.b\t(%%a4)+,%%d1\n"
                 "\tbtst\t#0,%%d6\n\tbeq.s\t3f\n\teor.b\t%%d0,%%d1\n"
                 "3:\tlsl.w\t#8,%%d0\n\tlsr.w\t%%d2,%%d0\n\tnot.w\t%%d0\n\tlsl.w\t#8,%%d1\n\tlsr.w\t%%d2,%%d1\n"
                 "\tand.b\t%%d0,1(%%a3)\n\tor.b\t%%d1,1(%%a3)\n\tand.b\t%%d0,1(%%a3,%%a2.l)\n\tor.b\t%%d1,1(%%a3,%%a2.l)\n"
                 "\tlsr.w\t#8,%%d0\n\tlsr.w\t#8,%%d1\n"
                 "\tand.b\t%%d0,(%%a3)\n\tor.b\t%%d1,(%%a3)\n\tand.b\t%%d0,0(%%a3,%%a2.l)\n\tor.b\t%%d1,0(%%a3,%%a2.l)\n"
                 "\tlea\t30(%%a3),%%a3\n\tdbra\t%%d3,2b\n"
                 "4:\tdbra\t%%d7,1b\n\tbra.s\t6f\n"
                 "5:\t.byte\t0x3C,0x3C,0xFF,0xC3,0xFF,0xC3,0x3C,0x3C\n6:\n"
                 : "+a"(a0), "+d"(d7) : "a"(a1), "a"(a2), "d"(d5), "d"(d4)
                 : "d0", "d1", "d2", "d3", "d6", "a3", "a4", "memory", "cc");
}
#else
#define dots_blit dots_blit_c
#endif
