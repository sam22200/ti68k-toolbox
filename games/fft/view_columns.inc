// The battle views' packed bytes turned back into rows (included by fft.c). RC/RD views
// (tools/band_views.py) store the colours by byte columns and the depth by word columns, each
// word XORed with the one above it: scenery repeats downwards, so LZSA1 packs them a quarter
// smaller than by rows. The scene, vbuf and every reader keep their layout. Read only when a
// view loads (a turn, the battle's start) or many rings go at once, never on a steady frame.
#ifdef __m68k__
// n (>= 1) bytes a row apart on both planes, l and d packed one after the other
static inline void turn_run(const u8 *l, const u8 *d, u8 *o, u16 n, u16 stride, s32 plane)
{
    n--;
    asm volatile("1:\tmove.b\t(%0)+,(%2)\n\tmove.b\t(%1)+,0(%2,%5.l)\n\tadd.w\t%4,%2\n\tdbra\t%3,1b"
        : "+a"(l), "+a"(d), "+a"(o), "+d"(n) : "d"(stride), "d"(plane) : "cc", "memory");
}
// n (>= 1) words of two planes v2 bytes apart, each at its row's offset, XORed with the one above
static inline void depth_run(const u8 *a, const u8 *b, u8 *o, u16 v2, const u16 *off, u16 n)
{
    n--;
    asm volatile("\tmoveq\t#0,%%d1\n\tmoveq\t#0,%%d2\n"
        "1:\tmove.w\t(%2)+,%%d0\n\tmove.w\t(%0)+,%%d3\n\teor.w\t%%d3,%%d1\n\tmove.w\t%%d1,0(%4,%%d0.w)\n"
        "\tadd.w\t%5,%%d0\n\tmove.w\t(%1)+,%%d3\n\teor.w\t%%d3,%%d2\n\tmove.w\t%%d2,0(%4,%%d0.w)\n\tdbra\t%3,1b"
        : "+a"(a), "+a"(b), "+a"(off), "+d"(n) : "a"(o), "d"(v2) : "d0", "d1", "d2", "d3", "cc", "memory");
}
#else
static void turn_run(const u8 *l, const u8 *d, u8 *o, u16 n, u16 stride, s32 plane)
{ for (; n; n--, o += stride) { *o = *l++; o[plane] = *d++; } }
static void depth_run(const u8 *a, const u8 *b, u8 *o, u16 v2, const u16 *off, u16 n)
{
    u8 x[4] = { 0, 0, 0, 0 };
    for (; n; n--, off++) {
        u8 *p = o + (s16)*off;               // (the offset less x0: below 0 on a first row)
        *p = x[0] ^= *a++; p[1] = x[1] ^= *a++; p[v2] = x[2] ^= *b++; p[v2 + 1] = x[3] ^= *b++;
    }
}
#endif
// `take` rows of a decoded band of n: a column is n light bytes then n dark ones
static void __attribute__((noinline)) band_turn(const u8 *s, u8 *o, u16 n, u16 take)
{
    u16 c, sb = SC_BYTES;
    for (c = sb; c; c--, s += 2 * n, o++) turn_run(s, s + n, o, take, sb, (s32)SC_PLANE);
}
// The depth: two streams, each unpacked in the scene's planes (the colours fill them next) and
// turned into vbuf. The first: x0 of every row, w of every row, the length of the runs, the
// runs (for each word column their count, then first row and length), depth planes 0 and 2.
// The second, over those planes: the masks 1 and 3.
static void depth_columns(u8 rot)
{
    const u8 *t = views[rot] + 12 + RD16(views[rot], 4), *runs = scene_l + 2 * SC_H;
    u16 *offs = (u16 *)(scene_l + 2 * (SC_PLANE - SC_H)), y, off = (u16)(SC_H * sizeof(DepthRow));
    DepthRow *r = (DepthRow *)vbuf;
    const u8 *planes;
    u8 *o = vbuf;
    u8 k;
    lzsa1_asm(t, scene_l);
    for (y = 0; y < SC_H; y++, r++) {
        r->x0 = scene_l[y]; r->w = scene_l[SC_H + y];
        offs[y] = r->off = (u16)(off - r->x0); off += r->w;
    }
    vplane = (u16)(off - SC_H * sizeof(DepthRow));
    planes = runs + 2 + RD16(runs, 0);
    for (k = 0; k < 2; k++, o += vplane - SC_BYTES) {
        const u8 *q = runs + 2, *a = planes;
        u8 c, m;
        for (c = 0; c < SC_BYTES; c += 2, o += 2)
            for (m = *q++; m; m--, q += 2) {
                depth_run(a, a + vplane, o, 2 * vplane, offs + q[0], q[1]);
                a += 2 * q[1];
            }
        if (!k) lzsa1_asm(t + (u16)((u16)t[-2] << 8 | t[-1]), (u8 *)planes);   // (t may be odd)
    }
}
