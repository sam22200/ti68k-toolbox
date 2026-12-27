// A tile's marker (the cursor, a reach tile on the rows a view's window cuts) on the screen:
// scene x, y, up to 24 px a row left-aligned in 32 bits, black and white (both planes alike)
// through the mask m; inv: as its inverse, black with a white edge. Clipped to the screen.
// In 68000 on the TI (it took over from a general 24 px blit, 516 bytes of a full resident),
// the C beside it on the PC; `make dots-asm-test` compares both on the TI binary.
#if RT_PBYTES != 30 || RT_W != 160 || RT_H != 100
#error tile_blit's asm steps 30 bytes a row and clips to 160 x 100
#endif
#if !defined(__m68k__) || defined(DOTS_TEST)
static void tile_blit_c(const Marker *mk, const PlaneWord *m, u8 inv)
{
    s16 x = mk->x - st.camx, y = mk->y - st.camy, r, k;
    for (r = 0; r < mk->rows; r++, y++) {
        u32 c = inv ? ~mk->l[r] : mk->l[r];
        if ((u16)y >= RT_H) continue;
        for (k = 0; k < 24; k++) {
            s16 px = x + k, o = y * RT_PBYTES + (px >> 3);
            u8 b = (u8)(0x80 >> (px & 7));
            if ((u16)px >= RT_W || !(m[r] << k & 0x80000000UL)) continue;
            if (c << k & 0x80000000UL) { ((u8 *)rt_light)[o] |= b; ((u8 *)rt_dark)[o] |= b; }
            else { ((u8 *)rt_light)[o] &= (u8)~b; ((u8 *)rt_dark)[o] &= (u8)~b; }
        }
    }
}
#endif
#ifdef __m68k__
static void __attribute__((noinline)) tile_blit(const Marker *mk, const PlaneWord *m, u8 inv)
{
    s16 x = mk->x - st.camx, y = mk->y - st.camy, n = mk->rows;
    const PlaneWord *l = mk->l;
    u32 keep = 0xFFFFFFFFUL;            // the columns on the screen
    if ((u16)(x + 23) >= RT_W + 23) return;
    if (y < 0) { n += y; l -= y; m -= y; y = 0; }
    if (n > RT_H - y) n = RT_H - y;
    if (n <= 0) return;
    if (x < 0) keep >>= -x;
    if (x > RT_W - 24) keep <<= x - (RT_W - 32);
    {
    u16 o = (u16)(y * RT_PBYTES + ((x >> 4) << 1));
    register const PlaneWord *a0 asm("%a0") = l;
    register const PlaneWord *a1 asm("%a1") = m;
    register u8 *a2 asm("%a2") = (u8 *)rt_light + (s16)o;
    register u8 *a3 asm("%a3") = (u8 *)rt_dark + (s16)o;
    register u32 a4 asm("%a4") = inv ? 0xFFFFFFFFUL : 0;
    register u16 d4 asm("%d4") = x & 15;
    register u16 d5 asm("%d5") = 16 - (x & 15);
    register u32 d6 asm("%d6") = keep;
    register u16 d7 asm("%d7") = (u16)(n - 1);
    asm volatile("1:\tmove.l\t(%%a1)+,%%d0\n\tand.l\t%%d6,%%d0\n"             // the mask, the colour in it
                 "\tmove.l\t(%%a0)+,%%d1\n\tmove.l\t%%a4,%%d2\n\teor.l\t%%d2,%%d1\n\tand.l\t%%d0,%%d1\n"
                 "\tmove.l\t%%d0,%%d2\n\tlsl.l\t%%d5,%%d2\n\tnot.w\t%%d2\n"    // the third word
                 "\tmove.l\t%%d1,%%d3\n\tlsl.l\t%%d5,%%d3\n"
                 "\tlsr.l\t%%d4,%%d0\n\tnot.l\t%%d0\n\tlsr.l\t%%d4,%%d1\n"    // the first two
                 "\tand.l\t%%d0,(%%a2)\n\tor.l\t%%d1,(%%a2)+\n\tand.w\t%%d2,(%%a2)\n\tor.w\t%%d3,(%%a2)\n"
                 "\tand.l\t%%d0,(%%a3)\n\tor.l\t%%d1,(%%a3)+\n\tand.w\t%%d2,(%%a3)\n\tor.w\t%%d3,(%%a3)\n"
                 "\tlea\t26(%%a2),%%a2\n\tlea\t26(%%a3),%%a3\n\tdbra\t%%d7,1b\n"
                 : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d7) : "a"(a4), "d"(d4), "d"(d5), "d"(d6)
                 : "d0", "d1", "d2", "d3", "memory", "cc");
    }
}
#else
#define tile_blit tile_blit_c
#endif
