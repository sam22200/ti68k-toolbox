// 59c / 59e: the falls (campaign/SURFACE_FX.md), drawn on the map's own fall faces. The
// descriptor's falls block (tools/surface_fx.py falls_block) holds each view's sheet and churn
// runs, foam blocks and ring centres in scene coordinates; when the camera stands they are cut
// for its window into lists of screen longs and foam bytes (surf_falls_cut, three cut frames of
// 44k at most on Zirekile), then drawn every frame by x/fxbench/falls.c's asm kernels (Zirekile
// +49k / +50.5k a frame). Held while the camera moves: the lists are the window's.
//   59c  the falling sheet: two-pixel columns, white dashes sliding down (new6.py falls_base)
//   59e  the ropes: white strands swaying on light grey, a pixel down every two frames
//        (WATERFALL.md C, the scene player's)
//   both the foam boiling up in the basin below (2x2 blocks, each on its own 24-frame cycle,
//        a roll per cycle parity), the churn right under the fall, four rings
#define SURF_FALLS_K 45                  // a frame of the cut (surf_falls_cut: 3 of them, Zirekile 44k max)

typedef struct SurfFalls_ {
    const u8 *src;                       // the falls block (descriptor, in place)
    u8 rot, ok, fresh, nrow;             // the view the lists hold; cut for (cx, cy); cut this frame
    s16 cx, cy;
    u8 c0, nring, has_sheet, has_rope;          // 59e: the window's first scene column, mod 112; which draw
    u8 step, pad_;                       // the cut's frame: the sheet's first rows, the rest, the others
    u16 fh, fst[2];                      // ...its first run of the second half; used, rows so far
    u16 *fq;                             // ...where the sheet goes on
    u16 nch, cap_fall, cap_rows, cap_ch, cap_foam;
    u16 fgs[2][25];                      // the foam's groups: parity, phase -> first entry
    s16 rx[4], ry[4];                    // the rings' centres on the screen
    u16 *sheet;                          // rows: n - 1, then n x {o, byte in the row, mask (2 words)}
    u8 *rowy;                            // each sheet row's screen row
    const u8 **pp;                       // per sheet row, this frame: light and dark pattern rows
    u16 *churn;                          // {o, mask (2 words)}
    u8 *foam;                            // {o (word), ~top pixels, ~bottom pixels}
    u8 *pat;                             // 59c: [10][2][20] sheet rows; then 59e: two rope copies
} SurfFalls;
#define SURF_ROPE_N 136                  // a rope copy: 112 columns + a row's 20 bytes, even

#ifdef __m68k__
#define SURF_PUT32(q, v) (*(u32 *)(q) = (v))
#else
#define SURF_PUT32(q, v) do { u32 v_ = (v); memcpy((q), &v_, 4); } while (0)
#endif

// The descriptor's falls block (a zone-4 entry's): the forcing (DEBUG page, bench) reads it too.
static const u8 *surf_falls_src(void)
{
    const u8 *b;
    u8 i, n;
    if (!CD(SURF_FX)) return RT_NULL;
    b = cdesc + CD(SURF_FX);
    n = b[0] > SURF_MAX ? SURF_MAX : b[0];
    for (i = 0; i < n; i++) {
        const u8 *e = b + 6 + 4 * i;
        if (e[1] == 4 && RD16(e, 1)) return b + RD16(e, 1);
    }
    return RT_NULL;
}

// What the window's lists take (the worst window of every view, from the block), and the patterns.
static u16 surf_falls_bytes(const u8 *src, u8 sheet, u8 rope, u16 *cap)
{
    u8 r;
    cap[0] = cap[1] = cap[2] = cap[3] = 0;
    for (r = 0; r < 4; r++) if (RD16(src, r)) {
        const u8 *d = src + RD16(src, r);
        u8 k;
        for (k = 0; k < 4; k++) if (RD16(d, 4 + k) > cap[k]) cap[k] = RD16(d, 4 + k);
    }
    if (cap[1] > RT_H) cap[1] = RT_H;
    return (u16)(sizeof(SurfFalls) + cap[0] * 8u + cap[1] * 2u + ((cap[1] + 1u) & ~1u) + cap[1] * 2u * sizeof(const u8 *)
                 + cap[2] * 6u + cap[3] * 4u + (sheet ? 400u : 0u) + (rope ? 2u * SURF_ROPE_N : 0u));
}

static void surf_falls_init(struct SurfFalls_ *f, const u8 *src, const u16 *cap, u8 sheet, u8 rope)
{
    u8 *p = (u8 *)(f + 1);
    memset(f, 0, sizeof *f);
    f->src = src; f->rot = 0xFF; f->has_sheet = sheet; f->has_rope = rope;
    f->cap_fall = cap[0]; f->cap_rows = cap[1]; f->cap_ch = cap[2]; f->cap_foam = cap[3];
    f->sheet = (u16 *)p; p += cap[0] * 8u + cap[1] * 2u;
    f->pp = (const u8 **)p; p += cap[1] * 2u * sizeof(const u8 *);
    f->churn = (u16 *)p; p += cap[2] * 6u;
    f->foam = p; p += cap[3] * 4u;
    f->rowy = p; p += (cap[1] + 1u) & ~1u;
    f->pat = p;
}

// A view's runs cut for the window: each screen row holding pixels as its longs (bit 31 the
// leftmost pixel, memory order). The sheet's rows (rowy given) start with n - 1 and carry each
// long's byte in the row, for its pattern; the churn's are bare {o, mask}. Stops at the room.
static const u32 surf_lm[33] = {         // 0xFFFFFFFF >> i: a long's pixels from i on
    0xFFFFFFFFUL,0x7FFFFFFFUL,0x3FFFFFFFUL,0x1FFFFFFFUL,0x0FFFFFFFUL,0x07FFFFFFUL,0x03FFFFFFUL,0x01FFFFFFUL,0x00FFFFFFUL,0x007FFFFFUL,0x003FFFFFUL,0x001FFFFFUL,0x000FFFFFUL,0x0007FFFFUL,0x0003FFFFUL,0x0001FFFFUL,0x0000FFFFUL,0x00007FFFUL,0x00003FFFUL,0x00001FFFUL,0x00000FFFUL,0x000007FFUL,0x000003FFUL,0x000001FFUL,0x000000FFUL,0x0000007FUL,0x0000003FUL,0x0000001FUL,0x0000000FUL,0x00000007UL,0x00000003UL,0x00000001UL,0x00000000UL };
static void __attribute__((noinline)) surf_fspans(const u8 *run, u16 n, s16 cx, s16 cy, u16 **qp, u16 cap, u8 *rowy, u16 caprows, u16 *sv)
{
#ifdef __m68k__
    u32 w[8];                            // the row's five longs, then cy, cap, caprows, used, nr
    u16 *v = (u16 *)(w + 5);
    v[0] = (u16)cy; v[1] = cap; v[2] = caprows; v[3] = sv[0]; v[4] = sv[1];
    if (n) {
        register const u8 *a0 asm("a0") = run;
        register u16 *a1 asm("a1") = *qp;
        register u8 *a2 asm("a2") = rowy;
        register const u32 *a3 asm("a3") = surf_lm;
        register u32 *a4 asm("a4") = w;
        register u16 d0 asm("d0") = n;
        register s16 d1 asm("d1") = cx;
        asm volatile(
            "0:\tmove.b\t(%%a0),%%d2\n"                     /* a row: yy, y = yy - cy */
            "\tmoveq\t#0,%%d5\n\tmove.b\t%%d2,%%d5\n\tsub.w\t20(%%a4),%%d5\n"
            "\tclr.l\t(%%a4)\n\tclr.l\t4(%%a4)\n\tclr.l\t8(%%a4)\n\tclr.l\t12(%%a4)\n\tclr.l\t16(%%a4)\n"
            "1:\tcmp.b\t(%%a0),%%d2\n\tbne\t5f\n"         /* its runs */
            "\tcmp.w\t#100,%%d5\n\tbcc\t4f\n"
            "\tmove.w\t2(%%a0),%%d6\n\tsub.w\t%%d1,%%d6\n"   /* a */
            "\tmoveq\t#0,%%d7\n\tmove.b\t1(%%a0),%%d7\n\tadd.w\t%%d6,%%d7\n"   /* b */
            "\ttst.w\t%%d6\n\tbge\t2f\n\tmoveq\t#0,%%d6\n"
            "2:\tcmp.w\t#160,%%d7\n\tble\t3f\n\tmove.w\t#160,%%d7\n"
            "3:\tcmp.w\t%%d7,%%d6\n\tbge\t4f\n"
            "6:\tmove.w\t%%d6,%%d4\n\tand.w\t#31,%%d4\n"     /* a long at a time */
            "\tmove.w\t%%d7,%%d3\n\tsub.w\t%%d6,%%d3\n\tadd.w\t%%d4,%%d3\n"
            "\tcmp.w\t#32,%%d3\n\tbls\t7f\n\tmoveq\t#32,%%d3\n"
            "7:\tadd.w\t%%d4,%%d4\n\tadd.w\t%%d4,%%d4\n\tmove.l\t(%%a3,%%d4.w),%%d4\n"
            "\tadd.w\t%%d3,%%d3\n\tadd.w\t%%d3,%%d3\n\tmove.l\t(%%a3,%%d3.w),%%d3\n"
            "\tnot.l\t%%d3\n\tand.l\t%%d3,%%d4\n"
            "\tmove.w\t%%d6,%%d3\n\tlsr.w\t#3,%%d3\n\tand.w\t#-4,%%d3\n"
            "\tor.l\t%%d4,(%%a4,%%d3.w)\n"
            "\tor.w\t#31,%%d6\n\taddq.w\t#1,%%d6\n\tcmp.w\t%%d7,%%d6\n\tblt\t6b\n"
            "4:\taddq.l\t#4,%%a0\n\tsubq.w\t#1,%%d0\n\tbne\t1b\n"
            "5:\tcmp.w\t#100,%%d5\n\tbcc\t9f\n"            /* the row out: its longs counted */
            "\tmoveq\t#0,%%d3\n"
            "\ttst.l\t(%%a4)\n\tbeq\t10f\n\taddq.w\t#1,%%d3\n"
            "10:\ttst.l\t4(%%a4)\n\tbeq\t11f\n\taddq.w\t#1,%%d3\n"
            "11:\ttst.l\t8(%%a4)\n\tbeq\t12f\n\taddq.w\t#1,%%d3\n"
            "12:\ttst.l\t12(%%a4)\n\tbeq\t13f\n\taddq.w\t#1,%%d3\n"
            "13:\ttst.l\t16(%%a4)\n\tbeq\t14f\n\taddq.w\t#1,%%d3\n"
            "14:\ttst.w\t%%d3\n\tbeq\t9f\n"
            "\tmove.w\t26(%%a4),%%d4\n\tadd.w\t%%d3,%%d4\n\tcmp.w\t22(%%a4),%%d4\n\tbhi\t9f\n"
            "\tmove.l\t%%a2,%%d7\n\tbeq\t15f\n"              /* a sheet row: rowy, n - 1 */
            "\tmove.w\t28(%%a4),%%d7\n\tcmp.w\t24(%%a4),%%d7\n\tbcc\t9f\n"
            "\tmove.b\t%%d5,(%%a2,%%d7.w)\n\taddq.w\t#1,28(%%a4)\n"
            "\tsubq.w\t#1,%%d3\n\tmove.w\t%%d3,(%%a1)+\n"
            "15:\tmove.w\t%%d4,26(%%a4)\n"                  /* used += k */
            "\tmove.w\t%%d5,%%d3\n\tlsl.w\t#4,%%d3\n\tsub.w\t%%d5,%%d3\n\tadd.w\t%%d3,%%d3\n"   /* y * 30 */
            "\tmoveq\t#0,%%d4\n"
            "16:\tmove.l\t(%%a4,%%d4.w),%%d6\n\tbeq\t17f\n"
            "\tmove.w\t%%d3,%%d7\n\tadd.w\t%%d4,%%d7\n\tmove.w\t%%d7,(%%a1)+\n"
            "\tmove.l\t%%a2,%%d7\n\tbeq\t18f\n\tmove.w\t%%d4,(%%a1)+\n"
            "18:\tmove.l\t%%d6,(%%a1)+\n"
            "17:\taddq.w\t#4,%%d4\n\tcmp.w\t#20,%%d4\n\tbne\t16b\n"
            "9:\ttst.w\t%%d0\n\tbne\t0b\n"
            : "+a"(a0), "+a"(a1), "+d"(d0) : "a"(a2), "a"(a3), "a"(a4), "d"(d1)
            : "d2", "d3", "d4", "d5", "d6", "d7", "memory", "cc");
        *qp = a1;
    }
    sv[0] = v[3]; sv[1] = v[4];
#else
    u16 used = sv[0], nr = sv[1], *q = *qp;
    while (n) {
        u8 yy = run[0], j, k = 0;
        s16 y = (s16)(yy - cy);
        u32 m[5];
        m[0] = m[1] = m[2] = m[3] = m[4] = 0;   // (no initializer: the image cannot call memset)
        for (; n && run[0] == yy; n--, run += 4) {
            s16 a, b;
            if ((u16)y >= RT_H) continue;
            a = (s16)(RD16(run, 1) - cx); b = (s16)(a + run[1]);
            if (a < 0) a = 0;
            if (b > RT_W) b = RT_W;
            while (a < b) {                                    // a long at a time
                s16 e = (s16)((a | 31) + 1);
                if (e > b) e = b;
                m[a >> 5] |= (0xFFFFFFFFUL >> (a & 31)) & ~((e & 31) ? 0xFFFFFFFFUL >> (e & 31) : 0UL);
                a = e;
            }
        }
        if ((u16)y >= RT_H) continue;
        for (j = 0; j < 5; j++) k += m[j] != 0;
        if (!k || used + k > cap || (rowy && nr >= caprows)) continue;
        if (rowy) { rowy[nr++] = (u8)y; *q++ = (u16)(k - 1); }
        for (j = 0; j < 5; j++) if (m[j]) {
            *q++ = (u16)(SURF_SC_ROW(y) + 4 * j);
            if (rowy) *q++ = (u16)(4 * j);
            SURF_PUT32(q, SURF_NAT(m[j])); q += 2; used++;
        }
    }
    sv[0] = used; sv[1] = nr; *qp = q;
#endif
}

// The window's lists for view rot at (cx, cy), over three frames (each a cut's frame): the
// sheet's first rows, the rest, then churn, foam groups, rings and patterns. 1 once done.
static u8 __attribute__((noinline)) surf_falls_cut(SurfFalls *f, u8 rot, s16 cx, s16 cy)
{
    const u8 *d = RD16(f->src, rot) ? f->src + RD16(f->src, rot) : RT_NULL;
    if (f->rot != rot || f->cx != cx || f->cy != cy) f->step = 0;   // another window: start again
    if (!f->step) {
        f->rot = rot; f->cx = cx; f->cy = cy; f->ok = 0; f->nrow = 0; f->nch = 0; f->nring = 0;
        memset(f->fgs, 0, sizeof f->fgs);
        if (!d) { f->ok = 1; return 1; }  // this view shows no fall
        {
            u16 nf = RD16(d, 0), h = nf >> 1;
            const u8 *run = d + 16;
            if (h) while (h < nf && run[4u * h] == run[4u * (h - 1)]) h++;   // a row stays whole
            f->fh = h; f->fq = f->sheet; f->fst[0] = f->fst[1] = 0;
        }
    }
    {
        u16 nf = RD16(d, 0), nc = RD16(d, 1), nb = RD16(d, 2), i, total, c, g, at[2][24], cs[2];
        const u8 *run = d + 16, *foam = run + 4u * (nf + nc), *ring = foam + 4u * nb, *b;
        u16 *cq = f->churn;
        if (f->step < 2) {
            u16 a = f->step ? f->fh : 0, e = f->step ? nf : f->fh;
            SZB(62);
            surf_fspans(run + 4u * a, (u16)(e - a), cx, cy, &f->fq, f->cap_fall, f->rowy, f->cap_rows, f->fst);
            SZE(62);
            f->nrow = (u8)f->fst[1]; f->step++;
            return 0;
        }
        f->step = 0; f->ok = 1;
        cs[0] = cs[1] = 0;
        surf_fspans(run + 4u * nf, nc, cx, cy, &cq, f->cap_ch, RT_NULL, 0, cs);
        f->nch = cs[0];
        SZB(63);
        memset(at, 0, sizeof at);        // the foam: counted by (parity, phase), then placed
        for (i = 0, total = 0, b = foam; i < nb; i++, b += 4) {
            s16 sy = (s16)(b[2] - cy), sx = (s16)(((s16)(RD16(b, 0) & 0xFFF) - cx) & ~1);
            if (sy >= RT_H) break;       // (by row)
            if (sy < 0 || (u16)sx > RT_W - 2) continue;
            for (c = 0; c < 2; c++) if ((b[3] >> (5 + c) & 1) && total < f->cap_foam) { at[c][b[3] & 31]++; total++; }
        }
        for (c = 0, total = 0; c < 2; c++) for (g = 0; g < 24; g++) {
            u16 n = at[c][g];
            f->fgs[c][g] = total; at[c][g] = total; total = (u16)(total + n);
        }
        f->fgs[0][24] = f->fgs[1][0]; f->fgs[1][24] = total;
        for (i = 0, total = 0, b = foam; i < nb; i++, b += 4) {
            s16 sy = (s16)(b[2] - cy), sx = (s16)(((s16)(RD16(b, 0) & 0xFFF) - cx) & ~1);
            u8 sh, top, bot;
            u16 o;
            if (sy >= RT_H) break;
            if (sy < 0 || (u16)sx > RT_W - 2) continue;
            sh = (u8)(6 - (sx & 7)); top = (u8)(b[0] >> 6 & 3); bot = (u8)(b[0] >> 4 & 3);
            o = (u16)(SURF_SC_ROW(sy) + (sx >> 3));
            for (c = 0; c < 2; c++) if ((b[3] >> (5 + c) & 1) && total < f->cap_foam) {
                u8 *e = f->foam + 4u * at[c][b[3] & 31]++;
                e[0] = (u8)(o >> 8); e[1] = (u8)o;         // (big-endian: the kernel reads a word)
#ifndef __m68k__
                e[0] = (u8)o; e[1] = (u8)(o >> 8);
#endif
                e[2] = (u8)~(top << sh); e[3] = sy == RT_H - 1 ? 0xFF : (u8)~(bot << sh);
                total++;
            }
        }
        for (i = 0; i < RD16(d, 3) && i < 4; i++, ring += 4) {
            f->rx[i] = (s16)(RD16(ring, 0) - cx); f->ry[i] = (s16)(RD16(ring, 1) - cy);
        }
        f->nring = (u8)i;
        SZE(63);
    }
#if SURF_USE(SURF_59C)
    if (f->has_sheet) {                    // the sheet's rows for this column: 3 bytes a phase-plane
        const u8 *src = &SURF_SHEET_B[0][0][0];
        u8 *r = f->pat, k0, k1, k2, i, j;
        s16 o = (s16)(cx % 24);
        if (o < 0) o += 24;
        k0 = (u8)o; k1 = (u8)(k0 + 8); if (k1 >= 24) k1 -= 24; k2 = (u8)(k1 + 8); if (k2 >= 24) k2 -= 24;
        for (i = 0; i < 20; i++, src += 24, r += 20) {   // [ph][pl], 20 bytes each
            u8 x0 = src[k0], x1 = src[k1], x2 = src[k2];
            for (j = 0; j < 18; j += 3) { r[j] = x0; r[j + 1] = x1; r[j + 2] = x2; }
            r[18] = x0; r[19] = x1;
        }
    }
#endif
#if SURF_USE(SURF_59E)
    if (f->has_rope) {                     // the ropes' column stream shifted to the window, twice
        u8 *c0 = f->pat + (f->has_sheet ? 400 : 0), *c1 = c0 + SURF_ROPE_N, s = (u8)(cx & 7), t = (u8)(8 - s), prev, nx, g;
        s16 col = (s16)(cx >> 3) % 112;
        u16 b;
        if (col < 0) col += 112;
        f->c0 = (u8)col;
#ifdef __m68k__
        {   // c0[b] = low byte of (G[b] << 8 | G[b + 1]) >> 8 - s, also written to c1[b - 1]
            // (c1 - 1 is c0's last byte: written first with c0[0], then right at the end)
            register const u8 *a0 asm("a0") = SURF_ROPE_G;
            register u8 *a1 asm("a1") = c0;
            register u8 *a2 asm("a2") = c0 + SURF_ROPE_N - 1;
            register u16 d1 asm("d1") = t;
            (void)prev; (void)nx; (void)g; (void)b; (void)s;
            asm volatile(
                "\tmoveq\t#0,%%d2\n\tmove.b\t(%%a0)+,%%d2\n"
                "\tmoveq\t#110,%%d0\n"                    /* G[1..111] */
                "1:\tlsl.w\t#8,%%d2\n\tmove.b\t(%%a0)+,%%d2\n"
                "\tmove.w\t%%d2,%%d3\n\tlsr.w\t%%d1,%%d3\n\tmove.b\t%%d3,(%%a1)+\n\tmove.b\t%%d3,(%%a2)+\n"
                "\tdbra\t%%d0,1b\n"
                "\tlea\t-112(%%a0),%%a0\n\tmoveq\t#24,%%d0\n"   /* then G[0..24] */
                "2:\tlsl.w\t#8,%%d2\n\tmove.b\t(%%a0)+,%%d2\n"
                "\tmove.w\t%%d2,%%d3\n\tlsr.w\t%%d1,%%d3\n\tmove.b\t%%d3,(%%a1)+\n\tmove.b\t%%d3,(%%a2)+\n"
                "\tdbra\t%%d0,2b\n"
                : "+a"(a0), "+a"(a1), "+a"(a2) : "d"(d1) : "d0", "d2", "d3", "memory", "cc");
        }
#else
        prev = SURF_ROPE_G[0]; g = 1;
        for (b = 0; b < SURF_ROPE_N; b++) {  // c0[b] = G[b mod 112] << s | G[b + 1 mod 112] >> 8 - s
            nx = SURF_ROPE_G[g]; if (++g == 112) g = 0;
            c0[b] = (u8)(prev << s | nx >> t); prev = nx;
        }
        for (b = 0; b + 1 < SURF_ROPE_N; b++) c1[b] = c0[b + 1];
#endif
    }
#endif
    return 1;
}

// p = (p & ~m) | (pattern & m) on both planes, for every long of every sheet row (falls.c sheet)
static void __attribute__((noinline)) surf_fsheet(const u16 *q, const u8 **pp, u16 nrow)
{
    u8 *fl = (u8 *)rt_light, *fd = (u8 *)rt_dark;
#ifdef __m68k__
    register const u16 *a0 asm("a0") = q;
    register const u8 **a1 asm("a1") = pp;
    register u8 *a2 asm("a2") = fl;
    register u8 *a3 asm("a3") = fd;
    register u16 d6 asm("d6") = (u16)(nrow - 1);
    asm volatile(
        "\tmove.l\t%%a5,-(%%sp)\n"
        "1:\tmove.w\t(%%a0)+,%%d0\n"                  /* n - 1 */
        "\tmovea.l\t(%%a1)+,%%a4\n"                    /* the row's light pattern */
        "\tmovea.l\t(%%a1)+,%%a5\n"                    /* ... and dark */
        "2:\tmove.w\t(%%a0)+,%%d1\n"                   /* screen offset */
        "\tmove.w\t(%%a0)+,%%d7\n"                     /* byte in the row */
        "\tmove.l\t(%%a0)+,%%d2\n"                     /* mask */
        "\tmove.l\t(%%a4,%%d7.w),%%d4\n"
        "\tmove.l\t(%%a2,%%d1.w),%%d3\n"
        "\teor.l\t%%d3,%%d4\n\tand.l\t%%d2,%%d4\n\teor.l\t%%d4,(%%a2,%%d1.w)\n"
        "\tmove.l\t(%%a5,%%d7.w),%%d4\n"
        "\tmove.l\t(%%a3,%%d1.w),%%d3\n"
        "\teor.l\t%%d3,%%d4\n\tand.l\t%%d2,%%d4\n\teor.l\t%%d4,(%%a3,%%d1.w)\n"
        "\tdbra\t%%d0,2b\n"
        "\tdbra\t%%d6,1b\n"
        "\tmove.l\t(%%sp)+,%%a5\n"
        : "+a"(a0), "+a"(a1), "+d"(d6) : "a"(a2), "a"(a3)
        : "d0", "d1", "d2", "d3", "d4", "d7", "a4", "memory", "cc");
#else
    do {
        u16 n = (u16)(*q++ + 1);
        const u8 *pl = *pp++, *pd = *pp++;
        do {
            u16 o = q[0], x = q[1];
            u32 m, a, b, im;
            memcpy(&m, q + 2, 4); im = ~m;
            memcpy(&a, fl + o, 4); memcpy(&b, pl + x, 4); a = (a & im) | (b & m); memcpy(fl + o, &a, 4);
            memcpy(&a, fd + o, 4); memcpy(&b, pd + x, 4); a = (a & im) | (b & m); memcpy(fd + o, &a, 4);
            q += 4;
        } while (--n);
    } while (--nrow);
#endif
}

// the churn: light where the random long says, white elsewhere (falls.c churn)
static const u32 surf_churn_r[16] = {
    0x24924924UL, 0xBB2B7395UL, 0x51C5A2FEUL, 0xE8A0D267UL, 0x7F7C01D0UL, 0x16172139UL, 0xACB3509AUL, 0x434E8003UL,
    0xDA0AB06CUL, 0x70E5DFD5UL, 0x0781FF3EUL, 0x9E5C2EA7UL, 0x34F95E10UL, 0xCB967D79UL, 0x6232ACC2UL, 0xF8CDDC4BUL };
static void __attribute__((noinline)) surf_fchurn(const u16 *q, u16 n, u16 b)
{
    u8 *fl = (u8 *)rt_light, *fd = (u8 *)rt_dark;
#ifdef __m68k__
    register const u16 *a0 asm("a0") = q;
    register const u32 *a1 asm("a1") = surf_churn_r;
    register u8 *a2 asm("a2") = fl;
    register u8 *a3 asm("a3") = fd;
    register u16 d0 asm("d0") = (u16)(n - 1);
    register u16 d5 asm("d5") = (u16)((b & 15) * 4);
    asm volatile(
        "1:\tmove.w\t(%%a0)+,%%d1\n"
        "\tmove.l\t(%%a0)+,%%d2\n"
        "\tmove.l\t(%%a1,%%d5.w),%%d4\n"             /* r */
        "\taddq.w\t#4,%%d5\n"
        "\tand.w\t#60,%%d5\n"
        "\tmove.l\t(%%a2,%%d1.w),%%d3\n"
        "\teor.l\t%%d3,%%d4\n"
        "\tand.l\t%%d2,%%d4\n"
        "\teor.l\t%%d4,(%%a2,%%d1.w)\n"             /* light where r, white elsewhere */
        "\tnot.l\t%%d2\n"
        "\tand.l\t%%d2,(%%a3,%%d1.w)\n"
        "\tdbra\t%%d0,1b\n"
        : "+a"(a0), "+d"(d0), "+d"(d5) : "a"(a1), "a"(a2), "a"(a3)
        : "d1", "d2", "d3", "d4", "memory", "cc");
#else
    u16 k = b & 15;
    do {
        u16 o = q[0];
        u32 m, r = SURF_NAT(surf_churn_r[k]), a;
        memcpy(&m, q + 1, 4);
        memcpy(&a, fl + o, 4); a = (a & ~m) | (m & r); memcpy(fl + o, &a, 4);
        memcpy(&a, fd + o, 4); a &= ~m; memcpy(fd + o, &a, 4);
        k = (k + 1) & 15; q += 3;
    } while (--n);
#endif
}

// a foam group: k blocks of one age (falls.c foam's three kernels, the planes apart)
static void __attribute__((noinline)) surf_ffoam(const u8 *e, u16 k, u16 age)
{
    u8 *fl = (u8 *)rt_light, *fd = (u8 *)rt_dark;
#ifdef __m68k__
    register const u8 *a0 asm("a0") = e;
    register u8 *a1 asm("a1") = fl;
    register u8 *a3 asm("a3") = fd;
    register u16 d0 asm("d0") = (u16)(k - 1);
    if (age < 7)                                     // boils up white
        asm volatile(
            "\tmoveq\t#0,%%d1\n"
            "1:\tmove.w\t(%%a0)+,%%d1\n"
            "\tlea\t(%%a1,%%d1.l),%%a2\n"
            "\tlea\t(%%a3,%%d1.l),%%a4\n"
            "\tmove.b\t(%%a0)+,%%d2\n"
            "\tmove.b\t(%%a0)+,%%d3\n"
            "\tand.b\t%%d2,(%%a2)\n"
            "\tand.b\t%%d2,(%%a4)\n"
            "\tand.b\t%%d3,30(%%a2)\n"
            "\tand.b\t%%d3,30(%%a4)\n"
            "\tdbra\t%%d0,1b\n"
            : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a3) : "d1", "d2", "d3", "a2", "a4", "memory", "cc");
    else if (age < 12)                               // thins: white and light grey
        asm volatile(
            "\tmoveq\t#0,%%d1\n"
            "1:\tmove.w\t(%%a0)+,%%d1\n"
            "\tlea\t(%%a1,%%d1.l),%%a2\n"
            "\tlea\t(%%a3,%%d1.l),%%a4\n"
            "\tmove.b\t(%%a0)+,%%d2\n"
            "\tmove.b\t(%%a0)+,%%d3\n"
            "\tand.b\t%%d2,(%%a4)\n"
            "\tand.b\t%%d3,30(%%a4)\n"
            "\tmove.b\t(%%a2),%%d4\n"
            "\tand.b\t%%d2,%%d4\n"
            "\tnot.b\t%%d2\n"
            "\tandi.b\t#0x55,%%d2\n"
            "\tor.b\t%%d2,%%d4\n"
            "\tmove.b\t%%d4,(%%a2)\n"
            "\tmove.b\t30(%%a2),%%d4\n"
            "\tand.b\t%%d3,%%d4\n"
            "\tnot.b\t%%d3\n"
            "\tandi.b\t#0xAA,%%d3\n"
            "\tor.b\t%%d3,%%d4\n"
            "\tmove.b\t%%d4,30(%%a2)\n"
            "\tdbra\t%%d0,1b\n"
            : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a3) : "d1", "d2", "d3", "d4", "a2", "a4", "memory", "cc");
    else                                             // fades to light grey
        asm volatile(
            "\tmoveq\t#0,%%d1\n"
            "1:\tmove.w\t(%%a0)+,%%d1\n"
            "\tlea\t(%%a1,%%d1.l),%%a2\n"
            "\tlea\t(%%a3,%%d1.l),%%a4\n"
            "\tmove.b\t(%%a0)+,%%d2\n"
            "\tmove.b\t(%%a0)+,%%d3\n"
            "\tori.b\t#0x55,%%d2\n"
            "\tori.b\t#0xAA,%%d3\n"
            "\tand.b\t%%d2,(%%a4)\n"
            "\tand.b\t%%d3,30(%%a4)\n"
            "\tnot.b\t%%d2\n"
            "\tnot.b\t%%d3\n"
            "\tor.b\t%%d2,(%%a2)\n"
            "\tor.b\t%%d3,30(%%a2)\n"
            "\tdbra\t%%d0,1b\n"
            : "+a"(a0), "+d"(d0) : "a"(a1), "a"(a3) : "d1", "d2", "d3", "a2", "a4", "memory", "cc");
#else
    do {
        u16 o = (u16)(e[0] | e[1] << 8);
        u8 *l = fl + o, *dk = fd + o, n0 = e[2], n1 = e[3];
        if (age < 7) { l[0] &= n0; dk[0] &= n0; l[RT_PBYTES] &= n1; dk[RT_PBYTES] &= n1; }
        else if (age < 12) {
            l[0] = (u8)((l[0] & n0) | (~n0 & 0x55)); dk[0] &= n0;
            l[RT_PBYTES] = (u8)((l[RT_PBYTES] & n1) | (~n1 & 0xAA)); dk[RT_PBYTES] &= n1;
        } else {
            u8 a0 = (u8)(~n0 & 0xAA), a1 = (u8)(~n1 & 0x55);
            l[0] |= a0; dk[0] &= (u8)~a0; l[RT_PBYTES] |= a1; dk[RT_PBYTES] &= (u8)~a1;
        }
        e += 4;
    } while (--k);
#endif
}

static const s8 surf_ring_d[16][2] = {   // 16 points round a ring: 64 cos, 32 sin (2:1, the ground)
    {64,0},{59,12},{45,23},{24,30},{0,32},{-24,30},{-45,23},{-59,12},{-64,0},{-59,-12},{-45,-23},{-24,-30},{0,-32},{24,-30},{45,-23},{59,-12} };

static void fx_falls(Surf *s, u8 fx, u16 t)
{
    SurfFalls *f = s->falls;
    u8 k;
    if (f->nrow) {                       // the sheet or the ropes: a pattern row per sheet row
        const u8 **pp = f->pp;
        const u8 *rowy = f->rowy;
        u8 n = f->nrow;
        SZB(54);
#if SURF_USE(SURF_59C)
        if (fx == SURF_59C) {
            s16 ph = (s16)((f->cy - 2 * (s16)(t % 5)) % 10), y = 0;   // (y - 2t) mod 10: 2t mod 10 = 2 (t mod 5)
            if (ph < 0) ph += 10;
            do {
                u8 dy = (u8)(*rowy++ - y);
                y = (s16)(y + dy);
                ph = (s16)(ph + dy);
                while (ph >= 10) ph -= 10;
                *pp++ = f->pat + ph * 40; *pp++ = f->pat + ph * 40 + 20;
            } while (--n);
        }
#endif
#if SURF_USE(SURF_59E)
        if (fx == SURF_59E) {
            static const u8 zero[20] = { 0 };
            const u8 *c0 = f->pat + (f->has_sheet ? 400 : 0), *c1 = c0 + SURF_ROPE_N;
            s16 yy = (s16)((f->cy - (s16)((t >> 1) % 112)) % 112), y = 0;
            u16 nn;
            if (yy < 0) yy += 112;
            nn = (u16)((yy * 45u + f->c0) % 112);   // the window's top row: (y - t/2) * 45 + column
            do {
                u8 dy = (u8)(*rowy++ - y);
                y = (s16)(y + dy);
                while (dy--) { nn += 45; if (nn >= 112) nn -= 112; }
                *pp++ = (nn & 1) ? c1 + nn - 1 : c0 + nn; *pp++ = zero;
            } while (--n);
        }
#endif
        surf_fsheet(f->sheet, f->pp, f->nrow);
        SZE(54);
    }
    SZB(59);
    if (f->nch) surf_fchurn(f->churn, f->nch, (u16)(t / 3));
    {                                    // the foam: the groups of the ages that draw
        u16 tm = t % 24, cy = t / 24, g;
        for (g = 0; g < 24; g++) {
            u16 age = (u16)(tm + g), c = cy, a, e;
            if (age >= 24) { age -= 24; c++; }
            if (age >= 18) continue;
            c &= 1; a = f->fgs[c][g]; e = f->fgs[c][g + 1];
            if (a != e) surf_ffoam(f->foam + 4u * a, (u16)(e - a), age);
        }
    }
    for (k = 0; k < f->nring; k++) {     // the rings: radius 1..5, light then dark grey
        u16 age = (u16)((t + k * 9u) % 36);
        u8 r = (u8)(1 + (age >> 3)), j;
        for (j = 0; j < 16; j++) {
            s16 x = (s16)(f->rx[k] + (surf_ring_d[j][0] * r >> 5)), y = (s16)(f->ry[k] + (surf_ring_d[j][1] * r >> 5));
            u8 *l, *dk, bit;
            if ((u16)x >= RT_W || (u16)y >= RT_H) continue;
            l = (u8 *)rt_light + SURF_SC_ROW(y) + (x >> 3); dk = (u8 *)rt_dark + SURF_SC_ROW(y) + (x >> 3);
            bit = (u8)(0x80 >> (x & 7));
            if (age < 22) { *l |= bit; *dk &= (u8)~bit; } else { *l &= (u8)~bit; *dk |= bit; }
        }
    }
    SZE(59);
}
