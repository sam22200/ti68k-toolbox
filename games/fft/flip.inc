// n + 1 pairs of 16-column rows mirrored in place (an actor: its four planes' 104), by the 256
// mirrored bytes ahead of ffca's streams (common_actors.py REV): ~6.5k cycles an actor
// (SpriteX8_MIRROR_H_R took 22.9k, and a copy on the stack).
static void actor_flip(u8 *p, u16 n)
{
#if defined(__m68k__) && !defined(FLIP_PORTABLE)
    register u8 *a0 asm("%a0") = p;
    register const u8 *a1 asm("%a1") = abank[0] + 2 + 2 * RD16(abank[0], 0);
    register u16 d2 asm("%d2") = n;
    asm volatile(
        "\tmoveq\t#0,%%d0\n\tmoveq\t#0,%%d1\n\n"
        "1:\tmove.b\t(%%a0),%%d0\n\tmove.b\t1(%%a0),%%d1\n"
        "\tmove.b\t(%%a1,%%d1.w),(%%a0)+\n\tmove.b\t(%%a1,%%d0.w),(%%a0)+\n"
        "\tmove.b\t(%%a0),%%d0\n\tmove.b\t1(%%a0),%%d1\n"
        "\tmove.b\t(%%a1,%%d1.w),(%%a0)+\n\tmove.b\t(%%a1,%%d0.w),(%%a0)+\n"
        "\tdbra\t%%d2,1b\n"
        : "+a"(a0), "+d"(d2) : "a"(a1) : "d0", "d1", "memory", "cc");
#else
    static const u8 rev[16] = {0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
    for (n = (u16)(2 * n + 2); n; n--, p += 2) {
        u8 a = p[0], c = p[1];
        p[0] = (u8)(rev[c & 15] << 4 | rev[c >> 4]);
        p[1] = (u8)(rev[a & 15] << 4 | rev[a >> 4]);
    }
#endif
}
