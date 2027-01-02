// The effect of a random encounter on the world map, the original's
// (wldcore_menu_step_event_transition_level, mode 0; filmed on the disc, 2026-12-26): the
// picture spins and shrinks over its own trail, then comes back out of it, turning the other way and past its own size, as light added to the
// trail (the source keeps its blue alone), until only the ink is left, and goes to black.
// It is drawn into the party's place (the user, 2027-01-01: "elle doit atterrir dans le point où on
// est"); the source turns about a fixed point of its screen and drifts to a random corner.
// A story battle's (mode 1): drawn in, and to black from there, without the way back.
// Its 28 steps (encounter_steps.h). The picture is kept a byte a point (light plane bit 0, dark
// plane bit 4: four points shifted together make a nibble of each plane), the screen's two planes
// after it: the trail is what the earlier steps left there. The source mixes each picture half and
// half with what is under it; four greys turn that to mud, so each one is whole, a grey darker as
// it goes, and a black edge keeps the turns of the trail apart.
#include "encounter_steps.h"
enum { ENC_IN = 16, ENC_STEPS = 28, ENC_SHOWN = 26, ENC_DARK = 4, ENC_FRAMES = 2, ENC_W = 160, ENC_H = 100,
       ENC_ROW = 20, ENC_PLANE = ENC_ROW * ENC_H, ENC_PIC = ENC_W * ENC_H, ENC_BYTES = ENC_PIC + 2 * ENC_PLANE,
       ENC_MX = 24, ENC_MY = 15,         // what is left around the turning picture
       ENC_END = ENC_SHOWN + ENC_DARK };
static u8 *enc_pic;                      // the byte picture, then the two planes
static u8 enc_step_n, enc_wait;          // the steps drawn, the frames since the last
static u8 enc_spin;                      // turning left or right: random
static s16 enc_px, enc_py;               // the pivot: the place on the screen

// `bytes` times eight points of the picture, through the step's table of column offsets; the points
// of m1, then of m2, a grey darker.
static void enc_row(const u8 *p, const s16 *off, u8 bytes, u8 *l, u8 *d, u8 m1, u8 m2)
{
#ifdef __m68k__
    register const u8 *a0 asm("a0") = p; register const s16 *a1 asm("a1") = off;
    register u8 *a2 asm("a2") = l; register u8 *a3 asm("a3") = d;
    register u16 n asm("d2") = (u16)(bytes - 1); register u16 r1 asm("d5") = m1, r2 asm("d6") = m2;
#define ENC_PT(r) "move.w (%%a1)+,%%d0;add.b " r "," r ";or.b (%%a0,%%d0.w)," r ";"
#define ENC_4(r) "moveq #0," r ";" ENC_PT(r) ENC_PT(r) ENC_PT(r) ENC_PT(r)
#define ENC_8 "0:" ENC_4("%%d1") ENC_4("%%d3") /* D1L1, D2L2: the nibbles of the two planes */ \
        "ror.b #4,%%d3;move.b %%d1,%%d4;eor.b %%d3,%%d4;and.b #15,%%d4;eor.b %%d4,%%d1;eor.b %%d4,%%d3;ror.b #4,%%d3;"
#define ENC_DK(m) "move.b %%d3,%%d4;and.b %%d1,%%d4;not.b %%d4;and.b " m ",%%d4;" \
        "move.b %%d1,%%d0;not.b %%d0;and.b %%d3,%%d0;and.b " m ",%%d0;eor.b %%d4,%%d3;eor.b %%d0,%%d1;"
#define ENC_OUT "move.b %%d3,(%%a2)+;move.b %%d1,(%%a3)+;dbra %%d2,0b"
#define ENC_REGS : "+a"(a1), "+a"(a2), "+a"(a3), "+d"(n) : "a"(a0), "d"(r1), "d"(r2) : "d0", "d1", "d3", "d4", "cc", "memory"
    if (m1) asm volatile(ENC_8 ENC_DK("%%d5") ENC_DK("%%d6") ENC_OUT ENC_REGS);
    else asm volatile(ENC_8 ENC_OUT ENC_REGS);
#else
    while (bytes--) {
        u8 a = 0, b = 0, i, t;
        for (i = 0; i < 8; i++) {
            const u8 *q = p + *off++;     // outside its span a row reads past the picture: masked after
            u8 v = q >= enc_pic && q < enc_pic + ENC_PIC ? *q : 0;
            a = (u8)(a << 1 | (v & 1)); b = (u8)(b << 1 | (v >> 4 & 1));
        }
        t = (u8)(~(a & b) & m1); b ^= (u8)(a & ~b & m1); a ^= t;
        t = (u8)(~(a & b) & m2); b ^= (u8)(a & ~b & m2); a ^= t;
        *l++ = a; *d++ = b;
    }
#endif
}

static void enc_span(u8 *row, s16 x0, s16 x1, u8 tone)   // x0..x1 in one tone on both planes
{
    u8 b = (u8)((u16)x0 >> 3), e = (u8)((u16)x1 >> 3), m = (u8)(0xFFU >> ((u16)x0 & 7));
    if (x0 > x1) return;
    for (row += b; b <= e; b++, row++, m = 0xFF) {
        if (b == e) m &= (u8)(0xFFU << (7 - ((u16)x1 & 7)));
        row[0] = (u8)((row[0] & ~m) | (tone & m));
        row[ENC_PLANE] = (u8)((row[ENC_PLANE] & ~m) | (tone & m));
    }
}

// The same points as light: where the picture is white, and light grey on m1's points, what is
// under it gets a grey lighter; its white on m2's points, two.
static void enc_light(const u8 *p, const s16 *off, u8 bytes, u8 *l, u8 *d, u8 m1, u8 m2)
{
#ifdef __m68k__
    register const u8 *a0 asm("a0") = p; register const s16 *a1 asm("a1") = off;
    register u8 *a2 asm("a2") = l; register u8 *a3 asm("a3") = d;
    register u16 n asm("d2") = (u16)(bytes - 1); register u16 r1 asm("d5") = m1, r2 asm("d6") = m2;
#define ENC_UP(m) "move.b %%d0,%%d7;or.b %%d1,%%d7;and.b " m ",%%d7;not.b " m ";or.b %%d0," m ";and.b " m ",%%d1;eor.b %%d7,%%d0;"
    asm volatile(ENC_8
        "move.b %%d3,%%d4;or.b %%d1,%%d4;not.b %%d4;and.b %%d6,%%d4;"
        "not.b %%d3;or.b %%d5,%%d3;not.b %%d1;and.b %%d1,%%d3;"
        "move.b (%%a2),%%d0;move.b (%%a3),%%d1;" ENC_UP("%%d3") ENC_UP("%%d4")
        "move.b %%d0,(%%a2)+;move.b %%d1,(%%a3)+;dbra %%d2,0b"
        : "+a"(a1), "+a"(a2), "+a"(a3), "+d"(n) : "a"(a0), "d"(r1), "d"(r2) : "d0", "d1", "d3", "d4", "d7", "cc", "memory");
#else
    while (bytes--) {
        u8 a = 0, b = 0, i, m, t;
        for (i = 0; i < 8; i++) {
            const u8 *q = p + *off++;
            u8 v = q >= enc_pic && q < enc_pic + ENC_PIC ? *q : 0;
            a = (u8)(a << 1 | (v & 1)); b = (u8)(b << 1 | (v >> 4 & 1));
        }
        for (i = 0; i < 2; i++) {
            m = i ? (u8)(~(a | b) & m2) : (u8)(~b & (~a | m1));
            t = (u8)((*l | *d) & m); *d &= (u8)(*l | ~m); *l ^= t;
        }
        l++; d++;
    }
#endif
}

// The map's picture around the party, without its plates and markers, as the source hides them.
static u8 encounter_start(void)
{
    static const u32 spread[16] = { 0, 1, 0x100, 0x101, 0x10000, 0x10001, 0x10100, 0x10101, 0x1000000,
        0x1000001, 0x1000100, 0x1000101, 0x1010000, 0x1010001, 0x1010100, 0x1010101 };
    s16 cx = (s16)(wm.x - 80), cy = (s16)(wm.y - 50);
    u16 roll = wdraw();
    u8 y, k;
    rt_clamp_cam(&map, &cx, &cy);
    map_background(cx, cy, 0);
    enc_px = (s16)(wm.x - cx); enc_py = (s16)(wm.y - cy);
    release_map();
    enc_pic = malloc(ENC_BYTES);
    if (!enc_pic) return 0;              // no room: the battle, without its effect
    for (y = 0; y < ENC_H; y++) {
        const u8 *l = (const u8 *)rt_light + (u16)y * RT_PBYTES, *d = (const u8 *)rt_dark + (u16)y * RT_PBYTES;
        u8 *p = enc_pic + (u16)y * ENC_W, *s = enc_pic + ENC_PIC + (u16)y * ENC_ROW;
        for (k = 0; k < ENC_ROW; k++, p += 8) {
            WR32(p, 0, spread[l[k] >> 4] | spread[d[k] >> 4] << 4);
            WR32(p, 2, spread[l[k] & 15] | spread[d[k] & 15] << 4);
        }
        memcpy(s, l, ENC_ROW); memcpy(s + ENC_PLANE, d, ENC_ROW);
    }
    enc_spin = (u8)(roll & 1);
    return 1;
}

static s16 enc_x(s32 x) { return x < 0 ? -1 : x >= (s32)ENC_W << 16 ? ENC_W : (s16)(x >> 16); }
static void enc_darken(void)             // each point a grey darker
{
    u32 *a = (u32 *)(enc_pic + ENC_PIC), *b = a + ENC_PLANE / 4; u16 n = ENC_PLANE / 4;
    do { u32 l = *a, d = *b; *a++ = ~l | d; *b++ = d | l; } while (--n);
}
// One step: the picture's middle turned and scaled about its pivot, whole on the way in, light on
// the way out. The user chose its size (2026-12-26); the source turns the whole screen.
static void enc_paint(u8 step)
{
    s16 off[ENC_W], c = enc_step[step][0], n = enc_step[step][1], px = enc_px, py = enc_py, i;
    u8 k = (u8)(step < ENC_IN ? step + 1 : 2 * ENC_IN - 1 - step), burst = (u8)(step >= ENC_IN), y;
    s32 u, v, x0[4], dx[4], rim, edge = burst ? 0 : (s32)2 << 16;
    u8 *row = enc_pic + ENC_PIC;
    if (enc_spin) n = (s16)-n;
    if (step < 3) enc_darken();                                    // what is around it goes
    // offsets from the pivot's column: short wherever the picture is, whatever its scale
    for (i = 0, u = -(s32)px * c, v = (s32)px * n; i < ENC_W; i++, u += c, v -= n)
        off[i] = (s16)((s16)(u >> 8) + (s16)(v >> 8) * ENC_W);
    u = ((s32)px << 8) - (s32)px * c - (s32)py * n + 128;          // the picture under the screen's corner
    v = ((s32)py << 8) + (s32)px * n - (s32)py * c + 128;
    // u + x c in [MX, W - MX[ and v - x n in [MY, H - MY[: the row's four bounds, 16.16, each a line down the rows.
    x0[0] = (((s32)ENC_MX << 8) - u) * 256 / c * 256; x0[1] = (((s32)(ENC_W - 1 - ENC_MX) << 8) - u) * 256 / c * 256;
    x0[2] = (v - ((s32)ENC_MY << 8)) * 256 / n * 256; x0[3] = (v - ((s32)(ENC_H - 1 - ENC_MY) << 8)) * 256 / n * 256;
    if (n > 0) { s32 t = x0[2]; x0[2] = x0[3]; x0[3] = t; }
    dx[0] = dx[1] = -((s32)n * 65536 / c); dx[2] = dx[3] = (s32)c * 65536 / n;
    if (burst) rim = 0; else rim = dx[2] < 0 ? -2 * dx[2] : 2 * dx[2];                      // the black edge: two points of the screen
    u += (s32)px * c; v -= (s32)px * n;                            // now under the pivot's column
    for (y = 0; y < ENC_H; y++, row += ENC_ROW, u += n, v += c) {
        s32 a = x0[0] + edge, b = x0[1] - edge;
        s16 lo = (s16)(enc_x(x0[0] > x0[2] ? x0[0] : x0[2]) + 1), hi = enc_x(x0[1] < x0[3] ? x0[1] : x0[3]);
        if (hi >= ENC_W) hi = ENC_W - 1;
        if (lo <= hi) {
            s16 il = (s16)(enc_x(a > x0[2] + rim ? a : x0[2] + rim) + 1), ih = enc_x(b < x0[3] - rim ? b : x0[3] - rim);
            if (ih >= ENC_W) ih = ENC_W - 1;
            if (il > ih) enc_span(row, lo, hi, 0xFF);
            else {
                enc_span(row, lo, (s16)(il - 1), 0xFF); enc_span(row, (s16)(ih + 1), hi, 0xFF);
                {
                    u8 b0 = (u8)((u16)il >> 3), b1 = (u8)((u16)ih >> 3), *l = row + b0, *r = row + b1;
                    u8 m0 = (u8)~(0xFFU >> ((u16)il & 7)), m1 = (u8)~(0xFFU << (7 - ((u16)ih & 7)));
                    u8 ll = (u8)(l[0] & m0), ld = (u8)(l[ENC_PLANE] & m0), rl = (u8)(r[0] & m1), rd = (u8)(r[ENC_PLANE] & m1);
                    u8 half = (y & 1) ? 0x55 : 0xAA;
                    const u8 *p = enc_pic + (s16)(u >> 8) + (s32)(s16)(v >> 8) * ENC_W;
                    if (burst) enc_light(p, off + 8 * b0, (u8)(b1 - b0 + 1), l, l + ENC_PLANE,
                            step < ENC_IN + 2 ? 0 : step < ENC_IN + 5 ? half : 0xFF, step < ENC_IN + 4 ? 0 : step < ENC_IN + 7 ? half : 0xFF);
                    else enc_row(p, off + 8 * b0, (u8)(b1 - b0 + 1), l, l + ENC_PLANE,
                            k < 5 ? 0 : k < 8 ? half : 0xFF, k < 11 ? 0 : k < 14 ? half : 0xFF);
                    l[0] = (u8)((l[0] & ~m0) | ll); l[ENC_PLANE] = (u8)((l[ENC_PLANE] & ~m0) | ld);
                    r[0] = (u8)((r[0] & ~m1) | rl); r[ENC_PLANE] = (u8)((r[ENC_PLANE] & ~m1) | rd);
                }
            }
        }
        for (i = 0; i < 4; i++) x0[i] += dx[i];
    }
}

static void encounter_draw(void)
{
    u8 step = enc_step_n, y, *s;
    if (!enc_pic && !encounter_start()) { enc_step_n = ENC_END; return; }
    s = enc_pic + ENC_PIC;
    if (step == ENC_IN && wm.screen == SC_STORY) step = enc_step_n = ENC_SHOWN;
    if ((!step || enc_wait >= ENC_FRAMES) && step < ENC_END) {
        enc_wait = 0; enc_step_n++;
        // the last steps, full screen and nearly alike, one in two
        if (step < ENC_SHOWN) enc_paint((u8)(step > 23 ? 2 * step - 23 : step));
        else if (step < ENC_SHOWN + 3) enc_darken();   // down to black
    }
    for (y = 0; y < ENC_H; y++, s += ENC_ROW) {
        memcpy((u8 *)rt_light + (u16)y * RT_PBYTES, s, ENC_ROW);
        memcpy((u8 *)rt_dark + (u16)y * RT_PBYTES, s + ENC_PLANE, ENC_ROW);
    }
}
