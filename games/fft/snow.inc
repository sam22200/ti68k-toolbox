// The snow in three sizes, the battle's (surface_fx.inc, effects 48b and 48c) and the scenes' (campaign/scene.c, a
// RAIN step): the includer has SURF_SIN, SURF_SC_ROW and a FlakeJob's picture (its rows as DepthRow, its two masks).
// SNOW IN THREE SIZES (the user, 2026-12-31: variants A and C of six): 48b falls straight and calm, 48c slants in the
// wind. A bigger flake falls faster, as the source's three sprites do. A flake is
// white on the map, even where the map is white, and light grey in the void around it (the user, 2026-12-31): the view's
// depth masks tell at its middle. Each row of a flake: its pixels in the high nibble of a word. A size at a time: the
// lattice (102, 83) mod the box, no two of the fifty under 18 pixels apart, walked by each size's own step.
typedef struct {                         // a size: its rows, the step to its next one
    u16 rows[4]; u8 *light, *dark; u16 sx, sy, last;
    const u8 *line, *mask, *mask2; u16 cx, cy, h;   // the view's depth rows and its two masks, the camera one pixel in
} FlakeJob;
static const u16 SURF_FLAKE[3][4] = { { 0xC000, 0xC000, 0, 0 }, { 0xC000, 0xE000, 0xC000, 0 }, { 0x6000, 0xF000, 0xF000, 0x6000 } };
#define FLAKE_W 168                      // they wrap in a box a little over the screen: none appears or leaves at once
#define FLAKE_H 108
#if defined(__m68k__) && (defined(FFT_VIEW_SPLIT) || defined(FLAKE_ROWS))
// Past the right side it writes in the row's hidden bytes (30 a row, 20 seen), left of the screen
// in the row above's: only the corner (y 0, x < 0) has none and is left out, on the PC too. The picture ends at row 99
// (RT_DRAW_ROWS 100): its rows are cut there.
static void __attribute__((noinline)) surf_flakes(const FlakeJob *job, u16 x, u16 y, u16 n, u8 a)
{
    register const FlakeJob *a4 asm("%a4") = job;
    register const s8 *a3 asm("%a3") = SURF_SIN;
    register u16 d4 asm("%d4") = x, d5 asm("%d5") = y, d6 asm("%d6") = (u16)(n - 1), d7 asm("%d7") = a;
    asm volatile("1:\tmoveq\t#63,%%d0\n\tand.w\t%5,%%d0\n\tmove.b\t0(%1,%%d0.w),%%d0\n\text.w\t%%d0\n\tasr.w\t#6,%%d0\n\tadd.w\t%2,%%d0\n\tsubq.w\t#4,%%d0\n"
                 "\tmove.l\t%0,%%a0\n\tmove.w\t20(%0),%%d1\n\tmove.w\t%3,%%d2\n\tsubq.w\t#4,%%d2\n\tbgt.s\t3f\n\tbeq.s\t2f\n"
                 "\tadd.w\t%%d2,%%d1\n\tbmi.w\t8f\n\tadd.w\t%%d2,%%d2\n\tsuba.w\t%%d2,%%a0\n\tmoveq\t#0,%%d2\n"   /* over the top: its rows from y 0 on */
                 "2:\ttst.w\t%%d0\n\tbmi.w\t8f\n"
                 "3:\tmoveq\t#99,%%d3\n\tsub.w\t%%d2,%%d3\n\tbmi.w\t8f\n\tcmp.w\t%%d1,%%d3\n\tbcc.s\t9f\n\tmove.w\t%%d3,%%d1\n"   /* past the bottom */
                 "9:\tswap\t%%d1\n\tmove.w\t%%d2,%%d3\n\tadd.w\t36(%0),%%d3\n\tcmp.w\t38(%0),%%d3\n\tbcc.s\t10f\n"   /* its middle's row of the view */
                 "\tadd.w\t%%d3,%%d3\n\tadd.w\t%%d3,%%d3\n\tmove.l\t22(%0),%%a2\n\tadd.w\t%%d3,%%a2\n"
                 "\tmove.w\t%%d0,%%d1\n\tadd.w\t34(%0),%%d1\n\tmove.w\t%%d1,%%d3\n\tasr.w\t#3,%%d3\n"
                 "\tsub.b\t2(%%a2),%%d3\n\tcmp.b\t3(%%a2),%%d3\n\tbcc.s\t10f\n\tadd.b\t2(%%a2),%%d3\n\tadd.w\t(%%a2),%%d3\n\tnot.w\t%%d1\n"
                 "\tmove.l\t26(%0),%%a1\n\tbtst\t%%d1,0(%%a1,%%d3.w)\n\tbne.s\t11f\n"
                 "\tmove.l\t30(%0),%%a1\n\tbtst\t%%d1,0(%%a1,%%d3.w)\n\tbne.s\t11f\n"
                 "10:\tmove.w\t#-1,%%d1\n\tbra.s\t12f\n11:\tclr.w\t%%d1\n12:\tswap\t%%d1\n"   /* d1 < 0: in the void */
                 "\tmove.w\t%%d2,%%d3\n\tlsl.w\t#4,%%d2\n\tsub.w\t%%d3,%%d2\n\tmove.w\t%%d0,%%d3\n\tasr.w\t#4,%%d3\n\tadd.w\t%%d3,%%d2\n\tadd.w\t%%d2,%%d2\n"   /* 30 y + 2 (x >> 4) */
                 "\tmove.l\t8(%0),%%a1\n\tadd.w\t%%d2,%%a1\n\tmove.l\t12(%0),%%a2\n\tadd.w\t%%d2,%%a2\n\tand.w\t#15,%%d0\n\tcmp.w\t#12,%%d0\n\tbhi.s\t5f\n"
                 "\ttst.l\t%%d1\n\tbmi.s\t13f\n"
                 "4:\tmove.w\t(%%a0)+,%%d2\n\tlsr.w\t%%d0,%%d2\n\tnot.w\t%%d2\n\tand.w\t%%d2,(%%a1)\n\tand.w\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,4b\n\tbra.s\t8f\n"
                 "13:\tmove.w\t(%%a0)+,%%d2\n\tlsr.w\t%%d0,%%d2\n\tor.w\t%%d2,(%%a1)\n\tnot.w\t%%d2\n\tand.w\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,13b\n\tbra.s\t8f\n"
                 "5:\ttst.l\t%%d1\n\tbmi.s\t15f\n"
                 "14:\tmove.w\t(%%a0)+,%%d2\n\tswap\t%%d2\n\tclr.w\t%%d2\n\tlsr.l\t%%d0,%%d2\n\tnot.l\t%%d2\n\tand.l\t%%d2,(%%a1)\n\tand.l\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,14b\n\tbra.s\t8f\n"
                 "15:\tmove.w\t(%%a0)+,%%d2\n\tswap\t%%d2\n\tclr.w\t%%d2\n\tlsr.l\t%%d0,%%d2\n\tor.l\t%%d2,(%%a1)\n\tnot.l\t%%d2\n\tand.l\t%%d2,(%%a2)\n"
                 "\tlea\t30(%%a1),%%a1\n\tlea\t30(%%a2),%%a2\n\tdbra\t%%d1,15b\n"
                 "8:\tadd.w\t16(%0),%2\n\tcmp.w\t%6,%2\n\tbcs.s\t6f\n\tsub.w\t%6,%2\n"
                 "6:\tadd.w\t18(%0),%3\n\tcmp.w\t%7,%3\n\tbcs.s\t7f\n\tsub.w\t%7,%3\n"
                 "7:\tadd.w\t#19,%5\n\tdbra\t%4,1b\n"
                 : "+a"(a4), "+a"(a3), "+d"(d4), "+d"(d5), "+d"(d6), "+d"(d7) : "i"(FLAKE_W), "i"(FLAKE_H)
                 : "d0", "d1", "d2", "d3", "a0", "a1", "a2", "memory", "cc");
}
typedef char flake_job_40[sizeof(FlakeJob) == 40 && RT_PBYTES == 30 && RT_H == 100 ? 1 : -1];
#else
static void surf_flakes(const FlakeJob *job, u16 x, u16 y, u16 n, u8 a)
{
    for (; n; n--, a = (u8)(a + 19)) {
        s16 sx = (s16)((s16)x - 4 + (SURF_SIN[a & 63] >> 6)), sy = (s16)((s16)y - 4);
        s16 my = (s16)((sy < 0 ? 0 : sy) + (s16)job->cy), mx = (s16)(sx + (s16)job->cx);
        u16 r, k, sky = 1;
        if ((u16)my < job->h) {
            const u8 *z; s16 z0, zw, zb = (s16)(mx >> 3);
            DEPTH_ROW(my, z, z0, zw);
            if (zb >= z0 && zb < z0 + zw && (z[DEPTH_STRIDE + zb] | z[3UL * DEPTH_STRIDE + zb]) & 0x80 >> (mx & 7)) sky = 0;
        }
        for (r = 0; r <= job->last; r++) if (sx >= 0 || sy > 0)
            for (k = 0; k < 4; k++) if (job->rows[r] >> (15 - k) & 1) {
                s16 px = (s16)(sx + k), py = (s16)(sy + r);
                u8 bit = (u8)(0x80 >> (px & 7)), *l, *d;
                if (px < 0 || px >= RT_W || py < 0 || py >= RT_H) continue;
                l = job->light + SURF_SC_ROW(py) + (px >> 3); d = job->dark + SURF_SC_ROW(py) + (px >> 3);
                if (sky) *l |= bit; else *l &= (u8)~bit;
                *d &= (u8)~bit;
            }
        x = (u16)(x + job->sx); if (x >= FLAKE_W) x = (u16)(x - FLAKE_W);
        y = (u16)(y + job->sy); if (y >= FLAKE_H) y = (u16)(y - FLAKE_H);
    }
}
#endif
// t the steps since it began; wind: 48c (32 flakes blown aside), else 48b (50, straight down); the picture's camera. The
// job's own part is the caller's: the picture's rows, masks and height, the camera one pixel in.
static void snow_fall(FlakeJob *job, u16 t, u8 wind, s16 camx, s16 camy)
{
    // half of them small, one in six big: the lattice's points by six, from these on
    static const u8 pass[4][3] = { { 0, 1, 2 }, { 1, 0, 6 }, { 1, 2, 6 }, { 2, 4, 6 } };   // the size, the first, the step
    u16 n = wind ? 32 : 50, down = (u16)(t % 270), side = (u16)(t % 252), j;
    job->light = (u8 *)rt_light; job->dark = (u8 *)rt_dark;
    for (j = 0; j < 4; j++) {            // a size's drift, exact at each wrap: 2/5, 4/5, 6/5 of a pixel a step, or 4/5, 6/5, 8/5
        u16 size = pass[j][0], at = pass[j][1], by = pass[j][2];
        u16 x = (u16)(FLAKE_W * 8 + at * 102 - camx - (wind ? (u16)(side * (2 * size + 2)) / 3 : 0)) % FLAKE_W;
        u16 y = (u16)(FLAKE_H * 8 + at * 83 - camy + (u16)(down * (2 * (size + wind) + 2)) / 5) % FLAKE_H;
        memcpy(job->rows, SURF_FLAKE[size], sizeof job->rows);
        job->last = (u16)(size + 1); job->sx = (u16)(by * 102 % FLAKE_W); job->sy = (u16)(by * 83 % FLAKE_H);
        surf_flakes(job, x, y, (u16)((n - at + by - 1) / by), (u8)((wind ? t : t >> 1) + at * 19));
    }
}
