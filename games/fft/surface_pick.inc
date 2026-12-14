// THE SURFACE EFFECTS DRAWN AT BATTLE START (user 2026-12-13: "il faut que ça tourne sur TI,
// surtout dans le moteur"; campaign/SURFACE_FX.md, "Drawn on the TI").
//
// The map's SURF_FX block lists its candidates (bit 7 of its zones byte: tools/surface_fx.py
// effects_block, studio/fxpick.py pool): each already placed, priced on this map (k cycles a
// frame) and weighted. The draw takes the weather (the Settings' option, the scenario's rain or
// storm, or one the candidates have an effect of their own for), then one to four effects:
// the first shows the weather, each in a free slot (one water layer, two water points, one
// ground, sky and wall effect), one per variant group, no pair the TI cannot run, the whole
// within SURF_PICK_LIMIT (less rain.inc's drops when it may rain), the scroll option's levels.
// It is studio/fxpick.py's pick, step for step and draw for draw (xorshift16), so a seed gives
// the same set on the Studio and the calculator (make fxpick-test). Cold: once per battle.
// SURF_CARRIED(fx): the effects this build holds (MOD_SURF: SURF_USE); the others are ignored.
// The moment comes first (user 2026-12-14: night drawn from the pool, the maps ripped by day):
// the Settings' option (0 auto, 1 day, 2 night), a night battle's (bit 6 of the block's zones
// byte), never a forced sun, else one battle in SURF_NIGHT_IN by night; the effects of the other
// light (SURF_PICK_F bits 6-7) leave the candidates, and no sun is drawn by night.
#include "surface_pick.h"

typedef struct {
    u8 n, w, rain, night;                // effects drawn; the weather (0xFF none); rain.inc on; by night
    u8 fx[SURF_MAX], zone[SURF_MAX];
    u16 at[SURF_MAX];                    // tiles / falls block offset in the block (0: none)
} SurfPick;

static u16 surf_rx;
static u16 surf_rnd(u16 n)               // 0 .. n-1 (fxpick.Rng.next)
{
    u16 x = surf_rx;
    x ^= (u16)(x << 7); x ^= (u16)(x >> 9); x ^= (u16)(x << 8);
    surf_rx = x;
    return n ? (u16)(x % n) : 0;
}

static u8 surf_lvl_ok(u8 f, u8 scroll)   // the scroll option against an effect's level
{
    u8 l = (u8)(f >> 3 & 3);
    return !scroll || l < 2 || (scroll == 2 && l == 2);
}

// the candidates: fx, zone, at (u16), cost, weight; 6 bytes each after a count and a pad
#define SP_E(b, k) ((b) + 6 + 4 * (b)[0] + 2 + 6 * (k))
#define SP_N(b) ((b)[1] & 0x80 ? (b)[6 + 4 * (b)[0]] : 0)

// one effect drawn among the candidates that fit beside the picks (fxpick.pick's fits and
// choose); mode 1 the first (the weather's own first), 2 the extra one (no subtle, no baked)
static u8 surf_choose(const u8 *b, const u8 *cand, u8 nc, const u8 *pk, u8 np, const u8 *used,
                      u8 total, u8 limit, u8 scroll, u8 wbit, u8 mode)
{
    u8 ok[64], no = 0, j, q, t;
    u16 sum = 0, r, x;
    for (j = 0; j < nc; j++) {
        const u8 *e = SP_E(b, cand[j]);
        u8 fx = e[0], f = SURF_PICK_F[fx], s = (u8)(f & 7) < 2 ? 0 : (u8)(f & 7), fits = 1;
        if (used[s] >= (s == 2 ? 2 : 1) || total + e[4] > limit) continue;
        for (q = 0; q < np && fits; q++) {
            const u8 *p = SP_E(b, pk[q]);
            if (SURF_PICK_G[p[0]] == SURF_PICK_G[fx]) fits = 0;
            for (t = 0; t < SURF_PICK_NBAD; t++)
                if ((SURF_PICK_BAD[t][0] == p[0] && SURF_PICK_BAD[t][1] == fx)
                    || (SURF_PICK_BAD[t][1] == p[0] && SURF_PICK_BAD[t][0] == fx)) fits = 0;
            if (scroll == 1 && e[4] && p[4]) fits = 0;   // scroll OK: one drawn effect
        }
        if (!fits || (mode == 2 && ((f >> 5 & 1) || !e[4]))) continue;
        ok[no++] = cand[j];
    }
    if (mode == 1 && wbit) {             // the weather shows in the set itself
        u8 m = 0;
        for (j = 0; j < no; j++) if (SURF_PICK_W[SP_E(b, ok[j])[0]] & wbit) ok[m++] = ok[j];
        if (m) no = m;
    }
    if (!no) return 0xFF;
#define SP_WEIGHT(e) ((SURF_PICK_F[(e)[0]] >> 5 & 1) ? 1 : (u16)((e)[5] * ((SURF_PICK_W[(e)[0]] & wbit) ? 3 : 1)))
    for (j = 0; j < no; j++) sum = (u16)(sum + SP_WEIGHT(SP_E(b, ok[j])));
    r = surf_rnd(sum);
    for (j = 0; j + 1 < no; j++) {
        x = SP_WEIGHT(SP_E(b, ok[j]));
        if (r < x) break;
        r = (u16)(r - x);
    }
    return ok[j];
}

static void surf_pick(const u8 *b, u8 wopt, u8 scroll, u16 seed, u8 original, u8 mopt, SurfPick *o)
{
    u8 ne = SP_N(b), i, k, w = 0xFF, wbit, limit, n, total = 0, np = 0, used[6], sub, night, leaves;
    u8 cand[64], nc = 0, pk[SURF_MAX];
    memset(used, 0, sizeof used);
    if (ne > 64) ne = 64;
    surf_rx = seed ? seed : 1;
    surf_rnd(0); surf_rnd(0);            // (fxpick.Rng: two steps in)
    if (mopt) night = mopt == 2;
    else if (b[1] & 0x40) night = 1;     // a night battle
    else if (wopt && wopt - 1 == SURF_SUN) night = 0;
    else night = !surf_rnd(SURF_NIGHT_IN);
    leaves = night ? 1 : 2;              // the light that leaves: day ones by night (SURF_PICK_F >> 6)
#define SP_LIT(fx) (SURF_PICK_F[fx] >> 6 != leaves)
    if (wopt) w = (u8)(wopt - 1);
    else if (original >= 2) w = original == 2 ? SURF_RAIN : SURF_STORM;
    else {
        u8 have[SURF_NWEATHER], nh = 0, bt;
        for (bt = 0; bt < SURF_NWEATHER; bt++) {
            if (night && bt == SURF_SUN) continue;
            for (k = 0; k < ne; k++) {
                const u8 *e = SP_E(b, k);
                if (e[0] < SURF_COUNT && SURF_CARRIED(e[0]) && SP_LIT(e[0]) && (SURF_PICK_W[e[0]] >> bt & 1)
                    && surf_lvl_ok(SURF_PICK_F[e[0]], scroll)) { have[nh++] = bt; break; }
            }
        }
        if (nh) w = have[surf_rnd(nh)];
    }
    wbit = w < SURF_NWEATHER ? (u8)(1 << w) : 0;
    limit = (u8)(w == SURF_RAIN || w == SURF_STORM ? SURF_PICK_LIMIT - SURF_RAIN_K : SURF_PICK_LIMIT);
    for (k = 0; k < ne; k++) {
        const u8 *e = SP_E(b, k);
        u8 fx = e[0];
        if (fx >= SURF_COUNT || !SURF_CARRIED(fx) || !SP_LIT(fx)) continue;
        if (SURF_PICK_W[fx] && !(SURF_PICK_W[fx] & wbit)) continue;
        if (!surf_lvl_ok(SURF_PICK_F[fx], scroll)) continue;
        if (original >= 2 && SURF_OWN_RAIN(fx)) continue;   // rain.inc already falls
        cand[nc++] = k;
    }
    n = (u8)(1 + surf_rnd(4));
    for (i = 0; i <= n && np < SURF_MAX; i++) {
        u8 c, f, s;
        if (i == n) {                    // only subtle (or baked) ones: one more that shows
            sub = np != 0;
            for (k = 0; k < np; k++) { const u8 *e = SP_E(b, pk[k]); if (!(SURF_PICK_F[e[0]] >> 5 & 1) && e[4]) sub = 0; }
            if (!sub) break;
        }
        c = surf_choose(b, cand, nc, pk, np, used, total, limit, scroll, wbit, i == n ? 2 : i == 0 ? 1 : 0);
        if (c == 0xFF) {
            if (i == n) break;
            i = (u8)(n - 1);             // nothing fits: straight to the extra one's question
            continue;
        }
        f = SURF_PICK_F[SP_E(b, c)[0]]; s = (u8)(f & 7) < 2 ? 0 : (u8)(f & 7);
        used[s]++; total = (u8)(total + SP_E(b, c)[4]); pk[np++] = c;
    }
    // catalogue order (the candidates are), the engine draws them so
    for (i = 1; i < np; i++) for (k = i; k && pk[k - 1] > pk[k]; k--) { u8 t = pk[k]; pk[k] = pk[k - 1]; pk[k - 1] = t; }
    o->n = np; o->w = w; o->rain = 0; o->night = night;
    if (w == SURF_RAIN || w == SURF_STORM) {
        o->rain = 1;
        if (original < 2) for (i = 0; i < np; i++) if (SURF_OWN_RAIN(SP_E(b, pk[i])[0])) o->rain = 0;
    }
    for (i = 0; i < np; i++) {
        const u8 *e = SP_E(b, pk[i]);
        o->fx[i] = e[0]; o->zone[i] = e[1]; o->at[i] = (u16)(e[2] << 8 | e[3]);
    }
}
