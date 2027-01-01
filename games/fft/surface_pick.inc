// THE SURFACE EFFECTS DRAWN AT BATTLE START (user 2026-12-13: "il faut que ça tourne sur TI,
// surtout dans le moteur"; campaign/SURFACE_FX.md, "Drawn on the TI").
//
// The map's SURF_FX block lists its candidates (bit 7 of its zones byte: tools/surface_fx.py
// effects_block, studio/fxpick.py pool): each already placed, priced on this map (k cycles a
// frame) and weighted. The draw takes the weather (the Settings' option, else the scenario's
// rain or storm as if forced, else a dry one the candidates have an effect of their own for),
// then one to four effects: the first shows the weather (a falling one's own sky first: 66b for a
// storm, the straight rain for rain, 48 for snow), each in a free slot (one water layer, two water points, one
// ground, sky and wall effect), one per variant group, no pair the TI cannot run, the whole
// within SURF_PICK_LIMIT (less rain.inc's drops when it may rain) and, every effect drawn while
// the camera pans, SURF_PICK_PAN_LIMIT at its pan prices (user 2026-12-18: no effect hidden on a
// pan), the scroll option's levels.
// It is studio/fxpick.py's pick, step for step and draw for draw (xorshift16), so a seed gives
// the same set on the Studio and the calculator (make fxpick-test). Cold: once per battle.
// SURF_CARRIED(fx): the effects this build holds (MOD_SURF: SURF_USE); the others are ignored.
// The moment comes first (user 2026-12-14: night drawn from the pool, the maps ripped by day):
// the Settings' option (0 auto, 1 day, 2 night), a night battle's (bit 6 of the block's zones
// byte), never a forced sun, else one battle in SURF_NIGHT_IN by night; the effects of the other
// light (SURF_PICK_F bits 6-7) leave the candidates, and no sun is drawn by night.
// The RAM (user 2026-12-15, campaign/SURFACE_FX.md "A draw that installs"): with `ram` given, an
// effect is drawn only when the set with it installs whole in the RAM the battle has -- the
// Surf block for what the set reads (surface.inc surf_begin) and each part it needs, read from
// the banks, every heap block with its header and the last leaving SURF_RAM_KEEP bytes
// (surface_door.inc): the draw stays at random among the sets that fit, a fixed Design too,
// and the engine never drops an effect it drew (fx_worst.py, ram-check). Before, about one draw
// in six on Gariland lost effects at installation, the costliest ones first.
#include "surface_pick.h"

#ifndef SN_WET                           // (surface.inc's, for the PC checks that include this alone)
#define SN_WET 1
#define SN_EDGE 2
#define SN_NEAR 4
#define SN_ZONE 8
#define SN_WPTS 16
#define SN_ZPTS 32
#define SN_TILE 64
static const u8 surf_pcosts[SURF_COUNT] = SURF_PAN_COSTS;   // (surface.inc's)
#endif
#define SURF_RAM_HEAP 4                  // an AMS heap block's header (tools/surface_report.py)
#define SURF_RAM_KEEP 256                // what a part must leave (surface_door.inc SURF_DOOR_KEEP)
typedef struct {
    u16 avail;                           // the free block the block and the parts go in (0: no rule)
    u16 nw;                              // the map's water tiles
    u16 surf, tile, plane, ztab, zpts;   // sizeof(Surf), sizeof(SurfTile), SURF_PLANE, SURF_ZTAB +
                                         // SURF_ZBUF, SURF_PTS * 4 (surface.inc surf_begin)
    u8 lend;                             // the tiles may go into the pose cache's tail (surf_begin)
    u8 p_spr, p_edge, p_near, p_zpts, p_zone;   // surface_parts.h's mask and sprite parts
    const u8 *needs, *part, *spr;        // per catalogue number: surf_needs, SURF_FX_PART, SURF_FX_SPR
    const u16 *psize;                    // per part number: its RAM bytes (the banks' headers)
} SurfPickRam;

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

// the candidates: fx, zone, at (u16), cost, weight (0: drawn only under a forced weather);
// 6 bytes each after a count and the cores the map's wide water carries (studio/effects.py
// cores: 0 no rule, the pool then holds no core-only effect)
#define SP_E(b, k) ((b) + 6 + 4 * (b)[0] + 2 + 6 * (k))
#define SP_N(b) ((b)[1] & 0x80 ? (b)[6 + 4 * (b)[0]] : 0)
#define SP_CORES(b) ((b)[6 + 4 * (b)[0] + 1])

// The set pk[0..np) and candidate c installs whole in r->avail (fxpick.ram_fits): the Surf block
// as surf_begin makes it, then each part as the door copies it, each block with its header, the
// last one leaving SURF_RAM_KEEP bytes.
static u8 surf_ram_fits(const u8 *b, const u8 *pk, u8 np, u8 c, const SurfPickRam *r)
{
    u8 need = 0, zneed = 0, zpneed = 0, nplanes, i, q, n = 0, parts[2 * SURF_MAX + 6];
    u16 nw = r->nw, bytes, z;
    unsigned long total;
    for (i = 0; i <= np; i++) {
        const u8 *e = SP_E(b, i < np ? pk[i] : c);
        u8 k = r->needs[e[0]], zn = e[1];
        if (!nw && (k & (SN_EDGE | SN_NEAR))) return 0;   // no water tiles: no shore part (surf_link drops it)
        if (zn < 3) zn = zn && (b[2 * zn] | b[2 * zn + 1]) ? zn : 0;   // (surf_begin: a zone its block has)
        if (zn < 3 && (k & SN_ZONE)) zneed |= (u8)(1 << zn);
        if (zn < 3 && (k & SN_ZPTS)) zpneed |= (u8)(1 << zn);
        need |= k;
        if (r->part[e[0]]) parts[n++] = r->part[e[0]];
        if (r->spr[e[0]]) parts[n++] = r->p_spr;
    }
    if (!nw) need &= (u8)~(SN_WET | SN_EDGE | SN_NEAR | SN_WPTS);
    nplanes = (u8)((need & SN_WET) != 0) + ((need & SN_EDGE) != 0) + ((need & SN_NEAR) != 0);
    for (z = 0; z < 3; z++) nplanes += (zneed >> z) & 1;
    if (!(need & (SN_WET | SN_WPTS | SN_TILE))) nw = 0;
    bytes = (u16)(r->surf + (r->lend ? 0 : nw * r->tile) + nplanes * r->plane + (zneed ? r->ztab : 0));
    for (z = 0; z < 3; z++) if ((zpneed >> z) & 1) bytes = (u16)(bytes + r->zpts);
    if (need & SN_EDGE) parts[n++] = r->p_edge;
    if (need & SN_NEAR) parts[n++] = r->p_near;
    if (zpneed) parts[n++] = r->p_zpts;
    if (zneed) parts[n++] = r->p_zone;
    total = (unsigned long)bytes + SURF_RAM_HEAP + SURF_RAM_KEEP;
    for (i = 0; i < n; i++) {            // each part once
        for (q = 0; q < i && parts[q] != parts[i]; q++) ;
        if (q == i) total += (unsigned long)r->psize[parts[i]] + SURF_RAM_HEAP;
    }
    return total <= r->avail;
}

// one effect drawn among the candidates that fit beside the picks (fxpick.pick's fits and
// choose); mode 1 the first (the weather's own first), 2 the extra one (no subtle, no baked),
// 3 the water's mover (SURF_PICK_MOVES)
static u8 surf_choose(const u8 *b, const u8 *cand, u8 nc, const u8 *pk, u8 np, const u8 *used,
                      u8 total, u8 limit, u8 scroll, u8 wbit, u8 mode, const SurfPickRam *ram)
{
    u8 ok[sizeof SURF_PICK_W], no = 0, j, q, t, nk = 0, pan = 0;   // (a pool holds each catalogue effect once at most)
    u8 plimit = (u8)(limit < SURF_PICK_LIMIT ? SURF_PICK_PAN_LIMIT - SURF_RAIN_K : SURF_PICK_PAN_LIMIT);
    u16 sum = 0, r, x;
    for (q = 0; q < np; q++) {
        const u8 *p = SP_E(b, pk[q]);
        nk += SURF_PICK_CORE(p[0]);      // the cores drawn
        if (p[4]) pan = (u8)(pan + surf_pcosts[p[0]]);   // the set's pan price (a baked one: none)
    }
    for (j = 0; j < nc; j++) {
        const u8 *e = SP_E(b, cand[j]);
        u8 fx = e[0], f = SURF_PICK_F[fx], s = (u8)(f & 7) < 2 ? 0 : (u8)(f & 7), fits = 1;
        if (used[s] >= (s == 2 ? 2 : 1) || total + e[4] > limit) continue;
        if (e[4] && pan + surf_pcosts[fx] > plimit) continue;   // the whole set on a pan (fxpick)
        for (q = 0; q < np && fits; q++) {
            const u8 *p = SP_E(b, pk[q]);
            if (SURF_PICK_G[p[0]] == SURF_PICK_G[fx]) fits = 0;
            for (t = 0; t < SURF_PICK_NBAD; t++)
                if ((SURF_PICK_BAD[t][0] == p[0] && SURF_PICK_BAD[t][1] == fx)
                    || (SURF_PICK_BAD[t][1] == p[0] && SURF_PICK_BAD[t][0] == fx)) fits = 0;
            if (scroll == 1 && e[4] && p[4]) fits = 0;   // scroll OK: one drawn effect
        }
        if (SP_CORES(b) && SURF_PICK_CORE(fx) && nk >= SP_CORES(b)) fits = 0;   // the wide water's cores
        if (!fits || (mode == 2 && ((f >> 5 & 1) || !e[4])) || (mode == 3 && !SURF_PICK_MOVES(fx))) continue;
        if (ram && ram->avail && !surf_ram_fits(b, pk, np, cand[j], ram)) continue;
        ok[no++] = cand[j];
    }
    if (mode == 1 && wbit) {             // the weather shows in the set itself: by an effect of
        u8 m = 0, g = 0, sky = 0;        // its own, a falling weather's sky first, then the
        for (j = 0; j < no; j++) if (SURF_PICK_W[SP_E(b, ok[j])[0]] & wbit) ok[m++] = ok[j];   // ground,
        if (wbit & SURF_FALLING)         // sky or wall slot (fxpick)
            for (j = 0; j < m; j++) if ((SURF_PICK_F[SP_E(b, ok[j])[0]] & 7) == 4) sky++;
        for (j = 0; j < m; j++) {
            u8 sl = (u8)(SURF_PICK_F[SP_E(b, ok[j])[0]] & 7);
            if (sky ? sl == 4 : sl >= 3) ok[g++] = ok[j];
        }
        if (g) no = g; else if (m) no = m;
        if (g || m) {                    // the most specific first: the fewest weathers allowed
            u8 lo = 8, c, w;             // (user 2026-12-15: Fog drew the crows, 4 weathers, over
            for (j = 0; j < no; j++) {   // the hollows' mist, 2)
                for (w = SURF_PICK_W[SP_E(b, ok[j])[0]], c = 0; w; w &= (u8)(w - 1)) c++;
                if (c < lo) lo = c;
            }
            for (j = 0, g = 0; j < no; j++) {
                for (w = SURF_PICK_W[SP_E(b, ok[j])[0]], c = 0; w; w &= (u8)(w - 1)) c++;
                if (c == lo) ok[g++] = ok[j];
            }
            no = g;
        }
        for (j = 0; j < no; j++)         // rain's own: the straight rain (rain.inc, 6k; fxpick)
            if (SP_E(b, ok[j])[0] == SURF_STRAIGHT_RAIN) { ok[0] = ok[j]; no = 1; break; }
    }
    if (!no) return 0xFF;
// the entry's weight (fxpick.pool: places x rating x the user's pick), x3 when it bears the weather
// drawn -- not a subtle one's (fxpick.pick choose)
#define SP_WEIGHT(e) ((u16)(((e)[5] ? (e)[5] : 1) * ((!(SURF_PICK_F[(e)[0]] >> 5 & 1) && (SURF_PICK_W[(e)[0]] & wbit)) ? 3 : 1)))
    for (j = 0; j < no; j++) sum = (u16)(sum + SP_WEIGHT(SP_E(b, ok[j])));
    r = surf_rnd(sum);
    for (j = 0; j + 1 < no; j++) {
        x = SP_WEIGHT(SP_E(b, ok[j]));
        if (r < x) break;
        r = (u16)(r - x);
    }
    return ok[j];
}

static void surf_pick(const u8 *b, u8 wopt, u8 scroll, u16 seed, u8 original, u8 mopt, SurfPick *o,
                      const SurfPickRam *ram)
{
    u8 ne = SP_N(b), i, k, w = 0xFF, wbit, limit, n, total = 0, np = 0, used[6], sub, night, leaves, dry = original == 9;
    u8 cand[sizeof SURF_PICK_W], nc = 0, pk[SURF_MAX];
    memset(used, 0, sizeof used);
    if (wopt || dry) original = 0;              // a forced weather replaces the scenario's (rain.inc, 66b)
    else if (original >= 2) wopt = (u8)(1 + (original == 2 ? SURF_RAIN : SURF_STORM));   // ...which is one
    if (ne > sizeof SURF_PICK_W) ne = sizeof SURF_PICK_W;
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
        // a map with no weather of its own draws a dry one, the sun SURF_SUN_WEIGHT times as
        // likely; one battle in SURF_WET_IN rain, storm or snow, among those the pool has an
        // effect for (user 2026-12-17, fxpick.WET_IN)
        u8 have[SURF_NWEATHER + SURF_SUN_WEIGHT], wets[3], nh = 0, nw = 0, bt, j;
        for (bt = 0; bt < SURF_NWEATHER; bt++) {
            if (night && bt == SURF_SUN) continue;
            for (k = 0; k < ne; k++) {
                const u8 *e = SP_E(b, k);
                if (e[0] < SURF_COUNT && e[5] && SURF_CARRIED(e[0]) && SP_LIT(e[0]) && (SURF_PICK_W[e[0]] >> bt & 1)
                    && surf_lvl_ok(SURF_PICK_F[e[0]], scroll)) {
                    if (bt == SURF_RAIN || bt == SURF_STORM || bt == SURF_SNOW) wets[nw++] = bt;
                    else for (j = bt == SURF_SUN ? SURF_SUN_WEIGHT : 1; j; j--) have[nh++] = bt;
                    break;
                }
            }
        }
        if (nw && !dry && !surf_rnd(SURF_WET_IN)) w = wets[surf_rnd(nw)];
        else if (nh) w = have[surf_rnd(nh)];
    }
    wbit = w < SURF_NWEATHER ? (u8)(1 << w) : 0;
    limit = (u8)(w == SURF_RAIN || w == SURF_STORM ? SURF_PICK_LIMIT - SURF_RAIN_K : SURF_PICK_LIMIT);
    for (k = 0; k < ne; k++) {
        const u8 *e = SP_E(b, k);
        u8 fx = e[0];
        if (fx >= SURF_COUNT || !SURF_CARRIED(fx) || !SP_LIT(fx)) continue;
        if (!e[5] && !wopt) continue;    // weight 0: a forced weather's only (fxpick.pool)
        if (SURF_PICK_W[fx] && !(SURF_PICK_W[fx] & wbit)) continue;
        if (!surf_lvl_ok(SURF_PICK_F[fx], scroll)) continue;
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
        c = 0xFF;
        if (i == (u8)(wbit ? 1 : 0) && i < n) {   // the water keeps moving (user 2026-12-15): a mover
            for (k = 0; k < np && !SURF_PICK_MOVES(SP_E(b, pk[k])[0]); k++) ;   // right after the
            if (k == np) c = surf_choose(b, cand, nc, pk, np, used, total, limit, scroll, wbit, 3, ram);   // weather's own
        }
        if (c == 0xFF) c = surf_choose(b, cand, nc, pk, np, used, total, limit, scroll, wbit, i == n ? 2 : i == 0 ? 1 : 0, ram);
        if (c == 0xFF) {
            if (i == n) break;
            i = (u8)(n - 1);             // nothing fits: straight to the extra one's question
            continue;
        }
        f = SURF_PICK_F[SP_E(b, c)[0]]; s = (u8)(f & 7) < 2 ? 0 : (u8)(f & 7);
        used[s]++; total = (u8)(total + SP_E(b, c)[4]); pk[np++] = c;
    }
    // the water keeps moving (user 2026-12-15: fixed 1, 2 and 6 froze it): a set still with no
    // water effect that moves (n was 1 under a weather) takes one more, if one fits (fxpick.moving)
    for (i = 0; i < np && !SURF_PICK_MOVES(SP_E(b, pk[i])[0]); i++) ;
    if (i == np && np < SURF_MAX) {
        u8 c = surf_choose(b, cand, nc, pk, np, used, total, limit, scroll, wbit, 3, ram);
        if (c != 0xFF) { total = (u8)(total + SP_E(b, c)[4]); pk[np++] = c; }
    }
    // catalogue order (the candidates are), the engine draws them so
    for (i = 1; i < np; i++) for (k = i; k && pk[k - 1] > pk[k]; k--) { u8 t = pk[k]; pk[k] = pk[k - 1]; pk[k - 1] = t; }
    o->w = w; o->rain = 0; o->night = night;
    if (w == SURF_RAIN || w == SURF_STORM) {
        o->rain = 1;
        for (i = 0; i < np; i++) if (SURF_OWN_RAIN(SP_E(b, pk[i])[0])) o->rain = 0;
    }
    for (i = k = 0; i < np; i++) {       // the straight rain is rain.inc's: out of the set, rain on
        const u8 *e = SP_E(b, pk[i]);
        if (e[0] == SURF_STRAIGHT_RAIN) continue;
        o->fx[k] = e[0]; o->zone[k] = e[1]; o->at[k] = (u16)(e[2] << 8 | e[3]); k++;
    }
    o->n = k;
}
