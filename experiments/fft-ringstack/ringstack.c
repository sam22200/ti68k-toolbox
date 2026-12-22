/* ringstack.c: see ringstack.h. Portable C (the PC test and the 68000 build are the
 * same source); every product is a 16 x 16 -> 32 `muls`, no division, no float.
 *
 * What the original does (fft_decomp effect_e167_update_ring_stack_mesh_state.c),
 * and what this keeps:
 *   - the lattice, as transcribed: five curve-driven lerps, nine rows growing by
 *     per-row steps, the spin and the radius drift carried from frame to frame;
 *   - the camera folded into the trigonometry: the battle camera's rows at the
 *     isometric yaw make x - z and x + z of a ring point r*sqrt2*cos and sin of
 *     (angle + 45 degrees), so a row of eight points is eight products, not 32;
 *   - the 64 quads filled flat, each band in the grey of its brighter row. The
 *     original's texture (the v scroll's stripes) and Gouraud are not drawn: in
 *     four greys at 160 px a band is a few pixels tall.
 * Additive light in four greys is `min(darkness)`, so the quads need no sort. */
#include "ringstack.h"
#include "sintab.h"
#ifdef RS_BENCH
#include "../../tools/m68kbench/bench.h"
#define RS_Z(b, id) (b ? BENCH_BEGIN(id) : BENCH_END(id))
#else
#define RS_Z(b, id) ((void)0)
#endif

/* 16 x 16 -> 32 as ONE instruction: gcc 4.1 turns `(long)(short)a * (short)b` into
 * a `__mulsi3` call whenever an operand comes from a byte or a sum (games/fft/base.inc). */
#ifdef __m68k__
static inline long muls16(short a, short b)
{ long r; asm("muls.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b)); return r; }
static inline unsigned long mulu16(unsigned short a, unsigned short b)
{ unsigned long r; asm("mulu.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b)); return r; }
#else
static inline long muls16(short a, short b) { return (long)a * b; }
static inline unsigned long mulu16(unsigned short a, unsigned short b) { return (unsigned long)a * b; }
#endif
#define MULS(a, b) muls16((short)(a), (short)(b))

static short rs_sin(unsigned short a)          /* a: 4096 a turn; Q14 */
{
    unsigned short i = (unsigned short)((a >> 2) & 1023);
    if (i < 256) return rs_sin_q[i];
    if (i < 512) return rs_sin_q[512 - i];
    if (i < 768) return (short)-rs_sin_q[i - 512];
    return (short)-rs_sin_q[1024 - i];
}
#define rs_cos(a) rs_sin((unsigned short)((a) + 1024))

/* READ_CURVE once pack.py took the nibble's - 1, and palette() for the colour rows:
 * both read row[f % 160], and a missing row reads 0. */
static unsigned char rs_curve(const unsigned char *const *curves, unsigned char row, unsigned short f)
{
    const unsigned char *r;
    if (row == 0xFF || !(r = curves[row])) return 0;
    while (f >= 160) f -= 160;
    return r[f];
}

static short rs_lerp(short s, short e, unsigned char f)
{
    return (short)((MULS(e - s, f) >> 8) + s);
}

void rs_lattice(const RsActor *a, const unsigned char *const *curves, RsState *s,
                unsigned short step, RsLattice *out)
{
    const short *p = a->p;
    unsigned char j;
    short radius, gx, sx, ox, oy, oz;
    long gy, gz, sy, sz, n = 0, k = 0;
    short fxA, fxB, fsA, fsB, fyA, fyB, fcA, fcB, x0, y0;
    unsigned short A, i;

    j = rs_curve(curves, a->cur[0], step);                 /* where it is measured from */
    ox = rs_lerp(a->spawn[0], a->spawn[3], j);
    oy = rs_lerp(a->spawn[1], a->spawn[4], j);
    oz = rs_lerp(a->spawn[2], a->spawn[5], j);
    j = rs_curve(curves, a->cur[1], step);
    radius = rs_lerp(p[0], p[1], j);
    j = rs_curve(curves, a->cur[3], step);
    gx = rs_lerp(p[2], p[3], j);
    gy = rs_lerp(p[4], p[5], j);
    gz = rs_lerp(p[6], p[7], j);
    j = rs_curve(curves, a->cur[4], step);
    sx = rs_lerp(p[8], p[9], j);
    sy = rs_lerp(p[10], p[11], j);
    sz = rs_lerp(p[12], p[13], j);
    j = rs_curve(curves, a->cur[5], step);
    s->spin = (unsigned short)((s->spin + rs_lerp(p[14], p[15], j)) & 0xFFF);

    /* The camera, at the TI's 0.55: x16 = 8.8 r cos(t), y16 = 7.87 y - 3.93 r sin(t),
     * t = spin + 45 deg + 45 deg * point. Two angles a row; the six others are
     * quarter turns of them (cos t+90 = -sin t). Scaled Q14 -> 1/16 px >> 10. */
    A = (unsigned short)(s->spin + 512);
    fxA = (short)(MULS(rs_cos(A), 563) >> 10);         /* 0.55 cos, Q14 */
    fxB = (short)(MULS(rs_cos(A + 512), 563) >> 10);
    fsA = (short)(MULS(rs_sin(A), 563) >> 10);
    fsB = (short)(MULS(rs_sin(A + 512), 563) >> 10);
    fyA = (short)(MULS(rs_sin(A), 251) >> 10);         /* 0.2455 sin */
    fyB = (short)(MULS(rs_sin(A + 512), 251) >> 10);
    fcA = (short)(MULS(rs_cos(A), 251) >> 10);
    fcB = (short)(MULS(rs_cos(A + 512), 251) >> 10);
    x0 = (short)(MULS(ox - oz, 1593) >> 8);            /* 16 x 0.55 x 0.707 (ox - oz) */
    y0 = (short)((MULS(oy, 2014) - MULS(ox + oz, 711)) >> 8);

    for (i = 0; i < 9; i++) {
        short r = (short)(radius + ((k + s->radius_offset) >> 8));
        short yy = (short)(y0 + (MULS((short)(n >> 8), 2014) >> 8));
        /* r x (0.55 cos, Q14) x 16 / 16384: 1/16 px is >> 10 */
        short cxA = (short)(MULS(r, fxA) >> 10), cxB = (short)(MULS(r, fxB) >> 10);
        short sxA = (short)(MULS(r, fsA) >> 10), sxB = (short)(MULS(r, fsB) >> 10);
        short syA = (short)(MULS(r, fyA) >> 10), syB = (short)(MULS(r, fyB) >> 10);
        short cyA = (short)(MULS(r, fcA) >> 10), cyB = (short)(MULS(r, fcB) >> 10);
        short *X = out->x[i], *Y = out->y[i];
        X[0] = x0 + cxA; X[1] = x0 + cxB; X[2] = x0 - sxA; X[3] = x0 - sxB;
        X[4] = x0 - cxA; X[5] = x0 - cxB; X[6] = x0 + sxA; X[7] = x0 + sxB;
        Y[0] = yy - syA; Y[1] = yy - syB; Y[2] = yy - cyA; Y[3] = yy - cyB;
        Y[4] = yy + syA; Y[5] = yy + syB; Y[6] = yy + cyA; Y[7] = yy + cyB;
        gy += sy;
        gz += sz;
        n += gy;
        k += gz;
    }
    s->radius_speed += sx;
    s->radius_offset += gx + s->radius_speed;
}

/* ---------------------------------------------------------------- the fill */

static short rs_xl[RS_H], rs_xr[RS_H];
static const unsigned char rs_lmask[8] = { 0xFF, 0x7F, 0x3F, 0x1F, 0x0F, 0x07, 0x03, 0x01 };
static const unsigned char rs_rmask[8] = { 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE, 0xFF };
static const short rs_recip[256] = {     /* 32768 / dy, Q15 */
#include "recip.h"
};

static void rs_edge(short x0, short y0, short x1, short y1)   /* whole px, y0 != y1 */
{
    long xf, st;
    short y, ye, dy, dx;
    if (y0 > y1) { short t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (y1 <= 0 || y0 >= RS_H) return;
    dy = (short)(y1 - y0);
    dx = (short)(x1 - x0);
    if (dy >= 256) st = MULS(dx, rs_recip[dy >> 1]);    /* a 256-row edge: 1/2 px off at most */
    else if (dy == 1) st = (long)dx << 16;
    else st = MULS(dx, rs_recip[dy]) << 1;
    xf = ((long)x0 << 16) + 0x8000;
    y = y0;
    if (y < 0) {                                        /* st * -y0: two 16-bit products */
        short m = (short)-y;
        xf += (MULS((short)(st >> 16), m) << 16) + (long)mulu16((unsigned short)st, (unsigned short)m);
        y = 0;
    }
    ye = y1 < RS_H ? y1 : RS_H;
    if (y >= ye) return;
    {
        short *pl = rs_xl + y, *pr = rs_xr + y, n = (short)(ye - y - 1);
#ifdef __m68k__
        /* ~80 cycles a row against ~130 for the C: the pointers stay in registers
         * and `dbra` counts (FFT's hot loops are asm by default, CLAUDE.md). */
        asm volatile(
            "1: move.l %0,%%d0\n"
            "   swap %%d0\n"
            "   cmp.w (%1),%%d0\n"
            "   bge.s 2f\n"
            "   move.w %%d0,(%1)\n"
            "2: cmp.w (%2),%%d0\n"
            "   ble.s 3f\n"
            "   move.w %%d0,(%2)\n"
            "3: addq.l #2,%1\n"
            "   addq.l #2,%2\n"
            "   add.l %4,%0\n"
            "   dbra %3,1b\n"
            : "+d"(xf), "+a"(pl), "+a"(pr), "+d"(n) : "d"(st) : "d0", "cc", "memory");
#else
        for (; n >= 0; n--, pl++, pr++, xf += st) {
            short x = (short)(xf >> 16);
            if (x < *pl) *pl = x;
            if (x > *pr) *pr = x;
        }
#endif
    }
}

/* Lightening a row to darkness t (rs_close): t 0 clears both planes, t 1 leaves
 * light = l | d and clears dark, t 2 turns black (l & d) into dark grey. */
/* One band, or one quad: its corners' rows into rs_xl/rs_xr by min/max, so a band is
 * the union of its eight quads row by row -- one span a row instead of eight. That
 * union is one interval a row unless the band is an annulus seen from above (one rim
 * inside the other): rs_draw sends those quad by quad. */
static short rs_y0, rs_y1;                             /* rows touched, [y0, y1) */

static void rs_open(short ymin, short ymax)
{
    short y;
    if (ymin < 0) ymin = 0;
    if (ymax > RS_H) ymax = RS_H;
    rs_y0 = ymin; rs_y1 = ymax;
    for (y = ymin; y < ymax; y++) { rs_xl[y] = 0x7FFF; rs_xr[y] = -0x7FFF; }
}

static void rs_line(short x0, short y0, short x1, short y1)   /* 1/16 px */
{
    x0 = (short)((x0 + 8) >> 4); y0 = (short)((y0 + 8) >> 4);
    x1 = (short)((x1 + 8) >> 4); y1 = (short)((y1 + 8) >> 4);
    if (y0 != y1) rs_edge(x0, y0, x1, y1);
    else if (y0 >= 0 && y0 < RS_H) {                   /* a flat edge: its two ends */
        short a = x0 < x1 ? x0 : x1, b = x0 < x1 ? x1 : x0;
        if (a < rs_xl[y0]) rs_xl[y0] = a;
        if (b > rs_xr[y0]) rs_xr[y0] = b;
    }
}

/* The run's rows, one span each. The span is written here and not called: at two
 * or three bytes a row, a call was most of the row's cost. */
static void rs_close(unsigned char t, unsigned char *light, unsigned char *dark)
{
    short n = (short)(rs_y1 - rs_y0);
    const short *pl = rs_xl + rs_y0, *pr = rs_xr + rs_y0;
    unsigned char *lp = light + MULS(rs_y0, RS_STRIDE), *dp = dark + MULS(rs_y0, RS_STRIDE);
    for (; n > 0; n--, pl++, pr++, lp += RS_STRIDE, dp += RS_STRIDE) {
        short x0 = *pl, x1 = *pr, b0, b1;
        unsigned char m0, m1, *l, *d;
        if (x0 < 0) x0 = 0;
        if (x1 > RS_W - 1) x1 = RS_W - 1;
        if (x0 > x1) continue;
        b0 = x0 >> 3;
        b1 = (short)((x1 >> 3) - b0);                  /* bytes after the first */
        m0 = rs_lmask[x0 & 7];
        m1 = rs_rmask[x1 & 7];
        if (!b1) m0 &= m1;
        l = lp + b0; d = dp + b0;
        if (t == 0) {                                  /* white: both planes clear */
            *l &= (unsigned char)~m0; *d &= (unsigned char)~m0;
            if (b1) {
                while (--b1) { *++l = 0; *++d = 0; }
                *++l &= (unsigned char)~m1; *++d &= (unsigned char)~m1;
            }
        } else if (t == 1) {                           /* light grey: l |= d, d = 0 */
            *l |= (unsigned char)(*d & m0); *d &= (unsigned char)~m0;
            if (b1) {
                while (--b1) { ++l; ++d; *l |= *d; *d = 0; }
                ++l; ++d; *l |= (unsigned char)(*d & m1); *d &= (unsigned char)~m1;
            }
        } else {                                       /* dark grey: black -> dark grey */
            *l &= (unsigned char)~(*d & m0);
            if (b1) {
                while (--b1) { ++l; ++d; *l &= (unsigned char)~*d; }
                ++l; ++d; *l &= (unsigned char)~(*d & m1);
            }
        }
    }
}

#ifndef RS_ALL_RIMS
#define RS_ALL_RIMS 0     /* 1: every rim's octagon too (the exact union; measured below) */
#endif
static RsLattice rs_lat;

/* A RUN of bands that take the same grey is one shape: its rims are similar
 * octagons on one vertical axis, so the union of the bands is, row by row, the
 * span between the rims' outlines and the two chains joining each rim's leftmost
 * and rightmost points. Its long edges are walked once, not once a band: E167's
 * column went from 24 edges a band to two chains and nine small octagons. */
void rs_draw(const RsActor *a, const unsigned char *const *curves, RsState *s,
             unsigned short step, short ax, short ay, unsigned char *light, unsigned char *dark)
{
    unsigned char col = 0x80, band, seg, i;
    unsigned char t[8];                                 /* grey a band, 0x80: an annulus, 0xFF: none */
    short top[9], bot[9], ymin[9], ymax[9];
    signed char kl[9], kr[9];
    short ox = (short)(ax << 4), oy = (short)(ay << 4);
    RS_Z(1, 2);
    rs_lattice(a, curves, s, step, &rs_lat);
    RS_Z(0, 2);
    if (a->col[0] != 0xFF) {                           /* the brightest channel tints */
        unsigned char r = rs_curve(curves, a->col[0], step), g = rs_curve(curves, a->col[1], step),
                      b = rs_curve(curves, a->col[2], step);
        col = r > g ? r : g;
        if (b > col) col = b;
    }
    RS_Z(1, 3);
    for (i = 0; i < 9; i++) {                          /* each rim's extent and extremes */
        const short *X = rs_lat.x[i], *Y = rs_lat.y[i];
        short lo = Y[0], hi = Y[0], xl = X[0], xr = X[0];
        kl[i] = kr[i] = 0;
        for (seg = 1; seg < 8; seg++) {
            if (Y[seg] < lo) lo = Y[seg];
            if (Y[seg] > hi) hi = Y[seg];
            if (X[seg] < xl) xl = X[seg], kl[i] = (signed char)seg;
            if (X[seg] > xr) xr = X[seg], kr[i] = (signed char)seg;
        }
        top[i] = lo; bot[i] = hi;
        ymin[i] = (short)((lo + oy + 8) >> 4);
        ymax[i] = (short)(((hi + oy + 8) >> 4) + 1);
    }
    for (band = 0; band < 8; band++) {
        unsigned char k = a->bright[band] > a->bright[band + 1] ? a->bright[band] : a->bright[band + 1];
        /* light = row x tint x texture, 128 a neutral full-white texel */
        short cc = (short)(MULS((short)(MULS(k, col) >> 8), a->gain) >> 8);
        t[band] = cc >= 77 ? 0 : cc >= 38 ? 1 : cc >= 15 ? 2 : 0xFF;
        /* one rim inside the other, seen from above: an annulus, its hole kept open */
        if (t[band] != 0xFF && ((top[band + 1] > top[band] && bot[band + 1] < bot[band])
                                || (top[band] > top[band + 1] && bot[band] < bot[band + 1])))
            t[band] |= 0x80;
    }
    RS_Z(0, 3);
    for (band = 0; band < 8;) {
        unsigned char tb = t[band], end;
        short lo, hi;
        if (tb == 0xFF) { band++; continue; }
        if (tb & 0x80) {                               /* the annulus, quad by quad */
            const short *X0 = rs_lat.x[band], *Y0 = rs_lat.y[band];
            const short *X1 = rs_lat.x[band + 1], *Y1 = rs_lat.y[band + 1];
            RS_Z(1, 3);
            for (seg = 0; seg < 8; seg++) {
                unsigned char nx = (unsigned char)((seg + 1) & 7);
                short q0 = Y0[seg], q1 = Y0[nx], q2 = Y1[nx], q3 = Y1[seg], l = q0, h = q0;
                if (q1 < l) l = q1;
                if (q1 > h) h = q1;
                if (q2 < l) l = q2;
                if (q2 > h) h = q2;
                if (q3 < l) l = q3;
                if (q3 > h) h = q3;
                rs_open((short)((l + oy + 8) >> 4), (short)(((h + oy + 8) >> 4) + 1));
                rs_line(ox + X0[seg], oy + q0, ox + X0[nx], oy + q1);
                rs_line(ox + X0[nx], oy + q1, ox + X1[nx], oy + q2);
                rs_line(ox + X1[nx], oy + q2, ox + X1[seg], oy + q3);
                rs_line(ox + X1[seg], oy + q3, ox + X0[seg], oy + q0);
                RS_Z(0, 3); RS_Z(1, 4);
                rs_close(tb & 3, light, dark);
                RS_Z(0, 4); RS_Z(1, 3);
            }
            RS_Z(0, 3);
            band++;
            continue;
        }
        for (end = band; end + 1 < 8 && t[end + 1] == tb; end++) ;
        lo = ymin[band]; hi = ymax[band];
        for (i = band + 1; i <= end + 1; i++) {
            if (ymin[i] < lo) lo = ymin[i];
            if (ymax[i] > hi) hi = ymax[i];
        }
        if (hi <= 0 || lo >= RS_H) { band = (unsigned char)(end + 1); continue; }
        RS_Z(1, 3);
        rs_open(lo, hi);
        for (i = band; i <= end + 1; i++) {
            const short *X = rs_lat.x[i], *Y = rs_lat.y[i];
            if ((RS_ALL_RIMS || i == band || i == end + 1)  /* the run's end rims' octagons */
                && ymax[i] > 0 && ymin[i] < RS_H)
                for (seg = 0; seg < 8; seg++) {
                    unsigned char nx = (unsigned char)((seg + 1) & 7);
                    rs_line(ox + X[seg], oy + Y[seg], ox + X[nx], oy + Y[nx]);
                }
            if (i <= end) {                            /* the chains down to the next rim */
                const short *X1 = rs_lat.x[i + 1], *Y1 = rs_lat.y[i + 1];
                rs_line(ox + X[kl[i]], oy + Y[kl[i]], ox + X1[kl[i + 1]], oy + Y1[kl[i + 1]]);
                rs_line(ox + X[kr[i]], oy + Y[kr[i]], ox + X1[kr[i + 1]], oy + Y1[kr[i + 1]]);
            }
        }
        RS_Z(0, 3);
        RS_Z(1, 4);
        rs_close(tb, light, dark);
        RS_Z(0, 4);
        band = (unsigned char)(end + 1);
    }
}
