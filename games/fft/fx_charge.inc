// THE CASTING LIGHTS: what the original plays round a caster before the effect of a spell (streaks
// that converge on them) and of a summon (three orbs that turn round them), the same for every
// spell and every summon (battle_effect_spell_charge / _summon_charge_secondary_handler.c).
//
// gesture_start.inc says which one an ability has (W->gest[1], CHARGE_*) and monster_body_hold
// (fft.c) holds the action one tick short of the blow while it plays, so the picture is not dimmed
// yet: neither is the original's. W->body_t is its clock. Drawn after the units, from MOD_STAGE: the map
// beats' cold image has the room, MOD_FX (at the zone's size) has not.
#include "fx_charge.h"

// Three bytes a row at most: n rows of { drawn, light, dark }, left aligned, top left at (x, y).
static void charge_stamp(s16 x, s16 y, const u16 *g, u8 n)
{
#ifdef __m68k__
    // Off no side edge, whole words: about 220 cycles a row. The edges go through the C below.
    if ((u16)x < RT_W - 16) {
        u16 *lp, *dp;
        s16 rows, k = (s16)(16 - (x & 15));
        if (y < 0) { n = (u8)(y + n > 0 ? y + n : 0); g -= 3 * y; y = 0; }
        if (y + n > RT_H) n = (u8)(y < RT_H ? RT_H - y : 0);
        if (!n) return;
        rows = n;
        lp = (u16 *)rt_light + (u16)(y * (RT_PBYTES / 2)) + (x >> 4);
        dp = (u16 *)rt_dark + (u16)(y * (RT_PBYTES / 2)) + (x >> 4);
        asm volatile(
            "subq.w #1,%3\n"
            "0: moveq #0,%%d0\n move.w (%0)+,%%d0\n lsl.l %4,%%d0\n not.l %%d0\n"
            " moveq #0,%%d1\n move.w (%0)+,%%d1\n lsl.l %4,%%d1\n"
            " move.l (%1),%%d2\n and.l %%d0,%%d2\n or.l %%d1,%%d2\n move.l %%d2,(%1)\n lea 30(%1),%1\n"
            " moveq #0,%%d1\n move.w (%0)+,%%d1\n lsl.l %4,%%d1\n"
            " and.l (%2),%%d0\n or.l %%d1,%%d0\n move.l %%d0,(%2)\n lea 30(%2),%2\n"
            " dbra %3,0b"
            : "+a"(g), "+a"(lp), "+a"(dp), "+d"(rows), "+d"(k) : : "d0", "d1", "d2", "cc", "memory");
        return;
    }
#endif
    {
    s16 col = (s16)(x >> 3), sh = (s16)(8 - (x & 7));
    for (; n; n--, y++, g += 3) {
        u8 *lp, *dp;
        u32 m, l, d;
        s16 c;
        if ((u16)y >= RT_H) continue;
        lp = (u8 *)rt_light + (u16)(y * RT_PBYTES) + col + 2;
        dp = (u8 *)rt_dark + (u16)(y * RT_PBYTES) + col + 2;
        m = (u32)g[0] << sh; l = (u32)g[1] << sh; d = (u32)g[2] << sh;
        for (c = (s16)(col + 2); c >= col; c--, lp--, dp--, m >>= 8, l >>= 8, d >>= 8) {
            if ((u16)c >= RT_W / 8) continue;
            *lp = (u8)((*lp & ~(u8)m) | (u8)l);
            *dp = (u8)((*dp & ~(u8)m) | (u8)d);
        }
    }
    }
}

// A streak from its head to its tail: one pixel wide, white then light grey, a black shadow under
// it. Drawn from the top down, so the shadow never covers the streak itself.
static void charge_streak_draw(s16 x, s16 y, s16 tx, s16 ty)
{
    s16 dx = (s16)(tx - x), dy = (s16)(ty - y), n = dx < 0 ? (s16)-dx : dx, i, k, lit, step = 1;
    if (n < dy) n = dy;
    if (n < -dy) n = (s16)-dy;
    lit = (s16)(n - (n >> 2));
    k = 0;
    if (dy < 0) { x = tx; y = ty; dx = (s16)-dx; dy = (s16)-dy; k = n; step = -1; }
    x = (s16)((x << 6) + 32); y = (s16)((y << 6) + 32);
    if (n) { dx = (s16)((s16)(dx << 6) / n); dy = (s16)((s16)(dy << 6) / n); }
    for (i = n; i >= 0; i--, k += step, x += dx, y += dy) {
        u16 c = (u16)(x >> 6), r = (u16)(y >> 6), o;
        u8 b, *l, *d;
        if (c >= RT_W || r >= RT_H - 1) continue;
        o = (u16)(r * RT_PBYTES + (c >> 3)); b = (u8)(0x80 >> (c & 7));
        l = (u8 *)rt_light + o; d = (u8 *)rt_dark + o;
        if (k <= lit) *l &= (u8)~b; else *l |= b;
        *d &= (u8)~b;
        l[RT_PBYTES] |= b; d[RT_PBYTES] |= b;
    }
}

static void charge_spell(s16 x, s16 y, u8 t)
{
    static const u16 dot[9] = { 0x4000, 0x4000, 0x4000, 0xE000, 0xA000, 0xA000, 0x4000, 0x4000, 0x4000 };
    static const u8 in[5] = { 128, 107, 85, 64, 43 };      // a spark's way in, of 128
    const s8 *p = charge_streak;
    u8 i;
    for (i = 0; i < CHARGE_STREAKS; i++, p += 3) {
        s16 a = (s16)(t - p[0]), far, near;
        if (a < 0 || a > CHARGE_SPAN) continue;
        a <<= 1;                                           // the tail is six half ticks behind
        near = a > 32 ? 0 : charge_left[a];
        a = a < 6 ? 0 : (s16)(a - 6);
        far = charge_left[a];
        charge_streak_draw((s16)(x + (p[1] * near >> 8)), (s16)(y + (p[2] * near >> 8)),
                  (s16)(x + (p[1] * far >> 8)), (s16)(y + (p[2] * far >> 8)));
    }
    p = charge_spark;
    for (i = 0; i < CHARGE_SPARKS; i++, p += 3) {
        u8 a = (u8)(t - (u8)p[0]);
        if (a < 5) charge_stamp((s16)(x - 1 + (p[1] * in[a] >> 7)), (s16)(y - 1 + (p[2] * in[a] >> 7)), dot, 3);
    }
}

// One side of the ring: the orbs behind the caster, or those in front, their trails under them.
static void charge_orbs(s16 x, s16 y, u8 t, u8 front)
{
    // White glass: a black ring, the reflection, the flame and the lower edge in light grey. The
    // flame's tip (row 3) leans one way then the other, as the two frames of the original's orb.
    static const u16 orb[2][33] = {
#define ORB(tip) \
        0x0E00, 0x0E00, 0x0E00, 0x3F80, 0x3180, 0x3180, 0x7FC0, 0x4040, 0x4040, \
        0x7FC0, 0x7040 | (tip), 0x4040, 0xFFE0, 0xA620, 0x8020, 0xFFE0, 0x8620, 0x8020, \
        0xFFE0, 0x8F20, 0x8020, 0x7FC0, 0x4F40, 0x4040, 0x7FC0, 0x46C0, 0x4040, \
        0x3F80, 0x3380, 0x3180, 0x0E00, 0x0E00, 0x0E00
        { ORB(0x0200) }, { ORB(0x0400) } };
    static const u16 small[2][27] = {
#define SMALL(tip) \
        0x1C00, 0x1C00, 0x1C00, 0x7F00, 0x6300, 0x6300, 0x7F00, 0x6100 | (tip), 0x4100, \
        0xFF80, 0x8C80, 0x8080, 0xFF80, 0x8C80, 0x8080, 0xFF80, 0x9E80, 0x8080, \
        0x7F00, 0x4D00, 0x4100, 0x7F00, 0x6700, 0x6300, 0x1C00, 0x1C00, 0x1C00
        { SMALL(0x0400) }, { SMALL(0x0800) } };
    static const u16 spark[15] = { 0x2000, 0x2000, 0x2000, 0x7000, 0x5000, 0x5000, 0xF800, 0x8800, 0x8800,
        0x7000, 0x5000, 0x5000, 0x2000, 0x2000, 0x2000 };
    static const u16 trail[2][9] = {                       // near the orb white, then light grey
        { 0x6000, 0, 0x6000, 0xF000, 0, 0x9000, 0x6000, 0, 0x6000 },
        { 0x6000, 0, 0x6000, 0xF000, 0x6000, 0x9000, 0x6000, 0, 0x6000 } };
    s16 j = t < 43 ? 9 : t < 52 ? 6 : 0;
    for (; j >= 0; j--) {
        const s8 *p;
        u8 k;
        if (j > t || j == 1 || j == 2) continue;
        p = charge_orbit + 6 * (u8)(t - j);
        for (k = 0; k < 3; k++, p += 2) {
            s16 a = (s16)(x + p[0]), b = (s16)(y + p[1]);
            if ((p[1] >= 0) != front) continue;
            if (j) charge_stamp((s16)(a - 1), (s16)(b - 1), trail[j >= 6], 3);
            else if (t < 52) charge_stamp((s16)(a - 5), (s16)(b - 5), orb[t & 1], 11);
            else if (t < 57) charge_stamp((s16)(a - 4), (s16)(b - 4), small[t & 1], 9);
            else charge_stamp((s16)(a - 2), (s16)(b - 2), spark, 5);
        }
    }
}

#include "bolt.inc"
// An aimed weapon's shot (one picture for all, as the original's arrow and bolt) from the shooter's chest to the target's (two thirds and three quarters of their height), over the
// last ticks of the aim; the farther, the longer, as the original's 8 units a step. A bow's goes in an arc, the
// others straight.
static void charge_shot(s16 x, s16 y, u8 left)
{
    const Cover *c = &W->cover[st.tgt];
    s16 dx = (s16)(c->x - st.camx - x), dy = (s16)(c->y - st.camy - 16 - y);
    u16 n = (u16)(((dx < 0 ? -dx : dx) + 2 * (dy < 0 ? -dy : dy)) >> 3);
    n = n < 4 ? 4 : n > 12 ? 12 : n;
    if (left > n) return;
    if ((u8)(current_weapon(st.atk) - 83) < 9) {             // a bow: lifted by 4 h k (n - k) / n2, tilted along it
        s16 k = (s16)(n - left), h = (s16)((n + 4) << 2), up = (s16)(h * k * (s16)left / (s16)(n * n));
        s16 tilt = (s16)(dy - h * (s16)(left - k - 1) / (s16)n);
        y = (s16)(y - up + (dy - tilt) * k / (s16)n); dy = tilt;
    }
    bolt_draw(x, y, dx, dy, (u8)(n - left), (u8)n);
}

static void charge_draw(void)
{
    u8 who = st.atk, t = W->body_t;
    const Cover *c = &W->cover[who];            // the unit pass has just drawn them: their feet
    s16 x = (s16)(c->x - st.camx), y = (s16)(c->y - st.camy);
    if (st.mode != M_ACT || t >= W->body_need || x < -20 || x > RT_W + 20) return;
    if (W->gest[1] == CHARGE_SPELL) { charge_spell(x, (s16)(y - 13), t); return; }
    if (W->gest[1] != CHARGE_SUMMON) { charge_shot(x, (s16)(y - 14), (u8)(W->body_need - t)); return; }
    charge_orbs(x, (s16)(y - 13), t, 0);
    draw_unit_covered(x, y, st.rot, who, c);
    charge_orbs(x, (s16)(y - 13), t, 1);
}
