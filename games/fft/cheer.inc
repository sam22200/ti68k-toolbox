// The level-up cheer in the air (fft.h: FFT_CHEER; the user's "hourra", 2026-12-20): the
// blow frame lifted 1-8 rows, the shadow left on the ground. The resident picks the frame
// (unit_frame, cheer_t, cheer_air) and asks for this drawing (CHEER_DRAW) on the 22 frames in
// the air, which checks the clock again; the drawing lives here, in MOD_BODY (the companion block's renderer, op 251, fft.c:
// companion_body), so the resident keeps only the decision (the battle's RAM: every resident
// byte is a byte of heap less). On the PC (no modules) the resident compiles it.
#if !MOD_CORE || !defined(FFT_MODULES)
// A cheering unit in the air: its body lifted, its shadow left on the ground (the user,
// 2026-12-20: "ombre au sol", as the source). The record carries the shadow under the feet
// (units.frame_record: art.SHADOW where the body is transparent), so it is taken out of the
// lifted body: the pattern's dark grey pixels (either mirror) reached from the transparent
// ones without crossing the white outline every body wears (exact on 571 of the 576 blow
// frames of the 154 sheets, mirrors included; the 5 others keep one pixel shut in between
// the feet's outlines). g is the record, o the composed rows in the record's own layout
// (light, dark, mask, UNIT_SH rows each): their rows UNIT_FOOT - 1 .. + 1 lose the shadow.
// Asm: once a frame for the cheering unit, 22 frames of a levelling action (FFT's rule).
static void cheer_strip(const u8 *g, u16 *o)
{
#ifdef __m68k__
    register const u8 *a0 asm("%a0") = g + 2 * (UNIT_FOOT - 1);    // light row FOOT - 1
    register u16 *a1 asm("%a1") = o + UNIT_FOOT - 1;
    asm volatile(
        /* the candidates, d0-d2: the pattern's opaque dark grey pixels */
        "\tmove.w\t%c[m](%%a0),%%d0\n\tor.w\t(%%a0),%%d0\n\tnot.w\t%%d0\n"
        "\tand.w\t%c[d](%%a0),%%d0\n\tand.w\t#0x1FF8,%%d0\n"
        "\tmove.w\t%c[m]+2(%%a0),%%d1\n\tor.w\t2(%%a0),%%d1\n\tnot.w\t%%d1\n"
        "\tand.w\t%c[d]+2(%%a0),%%d1\n\tand.w\t#0x3FFC,%%d1\n"
        "\tmove.w\t%c[m]+4(%%a0),%%d2\n\tor.w\t4(%%a0),%%d2\n\tnot.w\t%%d2\n"
        "\tand.w\t%c[d]+4(%%a0),%%d2\n\tand.w\t#0x1FF8,%%d2\n"
        /* d3-d5: the transparent pixels, grown through the candidates until nothing
           changes (a2: changed); rows FOOT - 2 and FOOT + 2 stay as they are */
        "\tmove.w\t%c[m](%%a0),%%d3\n\tmove.w\t%c[m]+2(%%a0),%%d4\n\tmove.w\t%c[m]+4(%%a0),%%d5\n"
        "1:\tsuba.l\t%%a2,%%a2\n"
        "\tmove.w\t%%d3,%%d6\n\tadd.w\t%%d6,%%d6\n\tmove.w\t%%d3,%%d7\n\tlsr.w\t#1,%%d7\n"
        "\tor.w\t%%d7,%%d6\n\tor.w\t%c[m]-2(%%a0),%%d6\n\tor.w\t%%d4,%%d6\n\tand.w\t%%d0,%%d6\n"
        "\tor.w\t%%d3,%%d6\n\tcmp.w\t%%d6,%%d3\n\tjbeq\t2f\n\tmove.w\t%%d6,%%d3\n\tmovea.w\t#1,%%a2\n"
        "2:\tmove.w\t%%d4,%%d6\n\tadd.w\t%%d6,%%d6\n\tmove.w\t%%d4,%%d7\n\tlsr.w\t#1,%%d7\n"
        "\tor.w\t%%d7,%%d6\n\tor.w\t%%d3,%%d6\n\tor.w\t%%d5,%%d6\n\tand.w\t%%d1,%%d6\n"
        "\tor.w\t%%d4,%%d6\n\tcmp.w\t%%d6,%%d4\n\tjbeq\t3f\n\tmove.w\t%%d6,%%d4\n\tmovea.w\t#1,%%a2\n"
        "3:\tmove.w\t%%d5,%%d6\n\tadd.w\t%%d6,%%d6\n\tmove.w\t%%d5,%%d7\n\tlsr.w\t#1,%%d7\n"
        "\tor.w\t%%d7,%%d6\n\tor.w\t%%d4,%%d6\n\tor.w\t%c[m]+6(%%a0),%%d6\n\tand.w\t%%d2,%%d6\n"
        "\tor.w\t%%d5,%%d6\n\tcmp.w\t%%d6,%%d5\n\tjbeq\t4f\n\tmove.w\t%%d6,%%d5\n\tmovea.w\t#1,%%a2\n"
        "4:\tmove.l\t%%a2,%%d6\n\tjbne\t1b\n"
        /* the shadow = what was reached among the candidates: transparent, no colour */
        "\tand.w\t%%d0,%%d3\n\tand.w\t%%d1,%%d4\n\tand.w\t%%d2,%%d5\n"
        "\tor.w\t%%d3,%c[m](%%a1)\n\tor.w\t%%d4,%c[m]+2(%%a1)\n\tor.w\t%%d5,%c[m]+4(%%a1)\n"
        "\tnot.w\t%%d3\n\tnot.w\t%%d4\n\tnot.w\t%%d5\n"
        "\tand.w\t%%d3,(%%a1)\n\tand.w\t%%d4,2(%%a1)\n\tand.w\t%%d5,4(%%a1)\n"
        "\tand.w\t%%d3,%c[d](%%a1)\n\tand.w\t%%d4,%c[d]+2(%%a1)\n\tand.w\t%%d5,%c[d]+4(%%a1)\n"
        : "+a"(a0), "+a"(a1)
        : [d] "i"(2 * UNIT_SH), [m] "i"(4 * UNIT_SH)
        : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a2", "memory", "cc");
#else
    static const u16 pat[3] = { 0x1FF8, 0x3FFC, 0x1FF8 };
    u16 c[3], f[5], n;
    u8 r, grew;
    for (r = 0; r < 5; r++) f[r] = RD16(g, 2 * UNIT_SH + UNIT_FOOT - 2 + r);
    for (r = 0; r < 3; r++) {
        u8 y = UNIT_FOOT - 1 + r;
        c[r] = pat[r] & RD16(g, UNIT_SH + y) & (u16)~(RD16(g, y) | f[r + 1]);
    }
    do {
        grew = 0;
        for (r = 0; r < 3; r++) {
            n = (c[r] & (u16)(f[r + 1] << 1 | f[r + 1] >> 1 | f[r] | f[r + 2])) | f[r + 1];
            if (n != f[r + 1]) { f[r + 1] = n; grew = 1; }
        }
    } while (grew);
    for (r = 0; r < 3; r++) {
        u16 *q = o + UNIT_FOOT - 1 + r, sh = f[r + 1] & c[r];
        q[2 * UNIT_SH] |= sh; q[0] &= (u16)~sh; q[UNIT_SH] &= (u16)~sh;
    }
#endif
}
// The blow frame's lift (clock - CHEER_UP): the SEQ's -2, -6, -12, -14, -12, -6, -2 PS1 pixels
// x units.SCALE, for 2, 2, 4, 6, 4, 2, 2 frames.
static const u8 cheer_lift[CHEER_DOWN - CHEER_UP] = { 1, 1, 4, 4, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8,
                                                      7, 7, 7, 7, 4, 4, 1, 1 };
// The shadow (art.SHADOW, then its mirror) and their masks.
static const u16 cheer_shadow[4][3] = { { 0x0FF8, 0x1FFC, 0x0FF8 }, { 0x1FF0, 0x3FF8, 0x1FF0 },
                                        { 0xF007, 0xE003, 0xF007 }, { 0xE00F, 0xC007, 0xE00F } };
// Unit i, the user of a levelling action, its blow frame in the air (CHEER_UP .. CHEER_DOWN,
// checked here again: the resident's cheer_air is only unit_frame's last word), drawn from
// the frame unit_frame resolved (else 0: drawn as usual). Its rows are composed as unit_rows
// does without a flash (the record's planes, cover c's rows r0..r1 taking the body away, the
// inner mask when plain, the resident's FX_PLAIN_UNIT): a copy of those lines, so that the
// resident keeps none of this. The shadow is drawn on the ground in the record's own columns,
// then the body without the record's shadow, lifted (its cover rows lifted with it).
static u8 draw_unit_cheer(s16 sx, s16 sy, u8 i, u8 plain, const Cover *c)
{
    static const u16 zero[3];
    RtSprite s;
    u16 o[3 * UNIT_SH];
    const u8 *g;
    u8 r, e = W->actor_ent[i], m, r0 = 0, r1 = 255, a;
    r = (u8)(st.act_t - CHEER_T - CHEER_UP);   // the lift's clock: still in the air?
    if (st.mode != M_ACT || !st.lvup || i != st.atk || r >= CHEER_DOWN - CHEER_UP
        || ac_key[e] != W->actor_key[i]) return 0;
    a = cheer_lift[r];
    g = (const u8 *)acache[e];
    m = (u8)(W->actor_key[i] >> 15);
    if (c) { r0 = c->r0; r1 = c->r1; }
    for (r = 0; r < UNIT_SH; r++) {
        u16 g3 = RD16(g, 3 * UNIT_SH + r), k = c && r >= r0 && r <= r1 ? c->cm[r] & g3 : 0;
        o[2 * UNIT_SH + r] = (plain ? (u16)~g3 : RD16(g, 2 * UNIT_SH + r)) | (r >= UNIT_FOOT ? k : 0);
        o[r] = RD16(g, r) & (u16)~k;
        o[UNIT_SH + r] = RD16(g, UNIT_SH + r) & (u16)~k;
    }
    s.w = 16; s.h = 3; s.light = zero; s.dark = cheer_shadow[m]; s.mask = cheer_shadow[m + 2];
    draw_sprite(sx - 8, sy - 1, &s);
    cheer_strip(g, o);
    s.h = UNIT_SH; s.light = o; s.dark = o + UNIT_SH; s.mask = o + 2 * UNIT_SH;
    draw_sprite(sx - 8, sy - UNIT_FOOT - a, &s);
    W->left -= HUMAN_MISS_K;
    return 1;
}
#endif
#if MOD_CORE
#ifdef FFT_MODULES
#define CHEER_DRAW(sx, sy, i, c) companion_body(251, (sx), (sy), FX_PLAIN_UNIT(i), (i), (c))
#else
#define CHEER_DRAW(sx, sy, i, c) draw_unit_cheer((sx), (sy), (i), FX_PLAIN_UNIT(i), (c))
#endif
#endif
