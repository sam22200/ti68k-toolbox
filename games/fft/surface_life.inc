// The second wave's water life (surface_fx.inc; campaign/SURFACE_FX.md): striders (54), the
// frog and its pad (55), reeds at the banks (55b, the marsh 56), dragonflies (56e), the sun's
// glare (57), a drifting branch (58), light steam and hot springs (33b, 36b). The mock-ups:
// x/studio-review/water10/new5.py and new6.py. Each effect is compiled only when the map's set
// names it (SURF_USE), its sprites are surface_data.h's SHP_ groups (tools/surface_fx.py).

// a pixel of colour v at screen (x, y), no mask (what rises above the water: steam)
static void surf_px(s16 x, s16 y, u8 v)
{
    u8 *l, *d, b;
    if ((u16)x >= RT_W || (u16)y >= RT_H) return;
    b = (u8)(0x80 >> (x & 7));
    l = (u8 *)rt_light + SURF_SC_ROW(y) + (x >> 3); d = (u8 *)rt_dark + SURF_SC_ROW(y) + (x >> 3);
    if (v & 1) *l |= b; else *l &= (u8)~b;
    if (v & 2) *d |= b; else *d &= (u8)~b;
}
#define SURF_SHORE(k) ((s->shore[(k) >> 5] >> ((k) & 31)) & 1)
static s16 ABS16(s16 v) { return v < 0 ? (s16)-v : v; }

// A shape at (x, y) on the water: the plane, or (a pan) the tiles of anchor k's neighbourhood
static void surf_wspr(Surf *s, u8 k, u8 id, s16 x, s16 y)
{
    SURF_CTN8(k, id, x, y);
    surf_spr(id, x, y, s->wet);
}
// ...a shape that travels: every tile under it
static void surf_mspr(Surf *s, u8 id, s16 x, s16 y)
{
    if (surf_tc) surf_ct_under(s, id, x, y);
    surf_spr(id, x, y, s->wet);
}

#if SURF_USE(SURF_54) || SURF_USE(SURF_56E)
// a ring opening at (x, y): r 1..3 white, then grey
static void surf_ring_at(Surf *s, u8 k, s16 x, s16 y, u16 age)
{
    u8 r = (u8)(age < 6 ? 1 : age < 10 ? 2 : 3);
    surf_wspr(s, k, (u8)(SHP_RING + 2 * r + (age >= 10)), x, y);
}
#endif

#if SURF_USE(SURF_54)
// 54: a strider on one anchor in `every`, turning a little back and forth, twitching now and
// then (a small ring) -- new6.py striders
static void fx_striders(Surf *s, u16 t, u8 every)
{
    u8 k;
    EACH_W(k, every) {
        u8 a = (u8)((t * 8 / 15 + k * 13) & 63), o;
        u16 age = (u16)((t + k * 37) % 120);
        s16 o32 = (s16)(((k * 3) & 7) * 32 + (SURF_SIN[a] * 18 >> 7) + (SURF_SIN[(u8)(2 * a + k * 7) & 63] * 10 >> 7) + 16);
        s16 x = (s16)(WX(k) + (s16)(k * 5 % 11) - 5), y = (s16)(WY(k) + (s16)(k * 3 % 5) - 2);
        if (age < 4) o32 += 16;
        o = (u8)((o32 >> 5) & 7);
        if (age >= 2 && age < 16) surf_ring_at(s, k, x, y, (u16)(age - 2));
        surf_wspr(s, k, (u8)(SHP_STRIDER + o), x, y);
    }
}
#endif

#if SURF_USE(SURF_55B) || SURF_USE(SURF_56)
// 55b / 56: clumps of reeds on the anchors at the banks; `live` one clump in so many sways
// (1: all), `two` two clumps an anchor (the marsh) -- new5.py reeds, new6.py marsh
// At most `most` banks of the scene get a clump, drawn by a hash of the anchor and the view
// (fixed for the view, so they stay put while the camera pans; spaced irregularly, user
// 2026-12-15: one bank in `step` read as a row), drawn whole like new5.py's (they rise above
// the water; uncut, the asm rows) -- every bank anchor, cut by its tiles, was 557k a frame on
// Gariland, whose canals are all bank. Each clump's four frames are a sway cycle in which every
// stem has its own phase (surface_fx.py REED), each clump on its own phase too.
// The clumps are chosen once a view (orientation, anchors kept so far, caller): the shore count,
// the hashes and the divisions were ~6k a frame on Orbonne (2026-12-16), the same every frame.
#define REED_MAX 10                      // most 10 (the callers' one clump an anchor)
static struct { u8 k, id, ph; s8 dx, dy; } reed[REED_MAX];   // ph: 0xFF a still clump
static u8 reed_n, reed_rot = 0xFF, reed_np, reed_key;
static void fx_reeds(Surf *s, u16 t, u8 live, u8 two, u8 most)
{
    u8 k, j, tc = surf_tc, rk = (u8)(most | live << 4 | two << 7);
    u16 ts = (u16)(t / 15);
    if (reed_rot != s->rot || reed_np != s->npts || reed_key != rk) {
        u8 nb = 0, drawn = 0, p;
        reed_rot = s->rot; reed_np = s->npts; reed_key = rk; reed_n = 0;
        for (k = 0; k < WN; k++) nb = (u8)(nb + SURF_SHORE(k));
        p = (u8)(nb <= most ? 255 : (u16)most * 255 / nb);
        for (k = 0; k < WN && drawn < most; k++) {
            u16 h;
            if (!SURF_SHORE(k)) continue;
            h = surf_mix((u16)(k * 61u + s->rot * 17u + 5));
            if ((u8)h > p) continue;
            drawn++;
            for (j = 0; j <= two && reed_n < REED_MAX; j++) {
                u16 hj = j ? surf_mix(h) : h;
                u8 n = (u8)(hj >> 8);
                reed[reed_n].k = k; reed[reed_n].id = (u8)(SHP_REED + 4 * (n & 3));
                reed[reed_n].dx = (s8)(n * 5 % 13 - 6); reed[reed_n].dy = (s8)(n * 3 % 5 - 2);
                reed[reed_n].ph = n % live == 0 ? (u8)((hj >> 4) & 3) : 0xFF;
                reed_n++;
            }
        }
    }
    surf_tc = 0;
    for (j = 0; j < reed_n; j++) {
        s16 x, y;
        k = reed[j].k; x = WX(k); y = WY(k);
        if (!NEAR_SCREEN(x, y)) continue;
        surf_spr((u8)(reed[j].id + (reed[j].ph == 0xFF ? 0 : (u8)((ts + reed[j].ph) & 3))),
                 (s16)(x + reed[j].dx), (s16)(y + reed[j].dy), RT_NULL);
    }
    surf_tc = tc;
}
#endif

#if SURF_USE(SURF_55)
// 55: a frog sits on its pad, throat pulsing; hops into the water, swims an arc back (legs
// kicking, a V wake), climbs back on: a loop of 120 frames -- new6.py frog
static u8 frog_a, frog_b, frog_rot = 0xFF, frog_n;   // its anchors, chosen once an orientation
static void frog_pick(Surf *s)
{
    u8 k, best = 0, bn = 0;
    for (k = 0; k < WNC && k < s->nwt; k++)   // the wide water's open anchor with the most neighbours
        if ((u8)(s->wt[k].nn + (SURF_SHORE(k) ? 0 : 16)) >= bn) { best = k; bn = (u8)(s->wt[k].nn + (SURF_SHORE(k) ? 0 : 16)); }
    frog_a = best; frog_b = best;
    {
        const SurfTile *a = &s->wt[best];
        s16 far = -1;
        for (k = 0; k < a->nn; k++) {        // b: its farthest neighbour, in open water if it can
            u8 q = a->nb[k];
            s16 d;
            if (q >= WNC) continue;
            d = (s16)(ABS16(WX(q) - WX(best)) / 2 + ABS16(WY(q) - WY(best)) + (SURF_SHORE(q) ? 0 : 8));
            if (d > far) { far = d; frog_b = q; }
        }
    }
}
static void fx_frog(Surf *s, u16 t)
{
    s16 ax, ay, bx, by, ex, ey, cx, cy, x, y, vx = 0, vy = 0;
    u8 i, marsh = 0, mode, id;
    t = (u16)(t % 120);
    if (!WNC) return;
    if (frog_rot != s->rot || frog_n != s->npts) { frog_rot = s->rot; frog_n = s->npts; frog_pick(s); }
    if (!NEAR_SCREEN(WX(frog_a), WY(frog_a))) return;
    for (i = 0; i < s->n; i++) marsh |= s->fx[i] == SURF_56;
    ax = WX(frog_a); ay = (s16)(WY(frog_a) - 1); bx = WX(frog_b); by = (s16)(WY(frog_b) - 1);
    ex = (s16)(ax + (s16)(bx - ax) * 3 / 10); ey = (s16)(ay + (s16)(by - ay) * 3 / 10);
    cx = (s16)((ax + bx) / 2 - (s16)(by - ay) * 9 / 10); cy = (s16)((ay + by) / 2 + (s16)(bx - ax) * 9 / 40);
    surf_wspr(s, frog_a, (u8)(SHP_LPAD + marsh), ax, (s16)(ay + 1));
    if (t < 24 || t >= 110) { x = ax; y = ay; mode = 0; }
    else if (t < 36) {                   // the hop into the water
        s16 f = (s16)((t - 24) * 16 / 3);   // 0..58 of 64
        x = (s16)(ax + (s16)(muls16((s16)(bx - ax), f) >> 6));
        y = (s16)(ay + (s16)(muls16((s16)(by - ay), f) >> 6) - (SURF_SIN[(u8)(f >> 1)] * 6 >> 7));
        mode = 1;
    } else if (t < 100) {                // the swim: a quadratic arc b -> e, eased
        // smoothstep of 0..63 in 64ths (was 32-bit products: the image over the zone)
        static const u8 EASE[64] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17,
            19, 20, 22, 23, 25, 26, 28, 29, 31, 32, 33, 35, 36, 38, 39, 41, 42, 44, 45, 47, 48, 49, 50, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 61, 62, 62, 63, 63, 64, 64, 64 };
        s16 f = EASE[t - 36], g = (s16)(64 - f), wa = (s16)(g * g >> 6), wb = (s16)(g * f >> 5), wc = (s16)(f * f >> 6);
        x = (s16)((muls16(wa, bx) + muls16(wb, cx) + muls16(wc, ex)) >> 6);
        y = (s16)((muls16(wa, by) + muls16(wb, cy) + muls16(wc, ey)) >> 6);
        vx = (s16)((g * (s16)(cx - bx) + f * (s16)(ex - cx)) >> 4); vy = (s16)((g * (s16)(cy - by) + f * (s16)(ey - cy)) >> 4);
        mode = 2;
        if (t < 56) surf_wspr(s, frog_b, (u8)(SHP_RING + 2 * (3 + (t - 36) / 7) + (t - 36 >= 12)), bx, (s16)(by + 1));
    } else {                             // climbing back on the pad
        s16 f = (s16)((t - 100) * 32 / 5);  // 0..57 of 64
        x = (s16)(ex + (s16)(muls16((s16)(ax - ex), f) >> 6));
        y = (s16)(ey + (s16)(muls16((s16)(ay - ey), f) >> 6) - (SURF_SIN[(u8)(f >> 1)] * 3 >> 7));
        mode = 1;
    }
    if (mode == 2) {                     // the wake: a V of dashes behind, the ground 2:1
        s16 hx = (s16)-vx, hy = (s16)(-vy * 2), n = (s16)(ABS16(hx) + ABS16(hy)), k;
        if (n) {                         // cut by the tiles under the V (it crosses tile edges)
            if (surf_tc) {
                s16 ux = (s16)(hx * 14 / n), uy = (s16)(hy * 7 / n), r = 8;
                surf_ct_box(s, (s16)(x + (ux < 0 ? ux : 0) - r + st.camx), (s16)(x + (ux > 0 ? ux : 0) + r + st.camx),
                            (s16)(y + (uy < 0 ? uy : 0) - r + st.camy), (s16)(y + (uy > 0 ? uy : 0) + r + 1 + st.camy));
            }
            for (k = 4; k < 15; k += 2) {
                s16 px = (s16)(hx * k / n), py = (s16)(hy * k / n), qx = (s16)(-py * 12 / 25), qy = (s16)(px * 12 / 25);
                u8 v = (u8)(k < 9 ? 0 : 1);
                surf_plot((s16)(x + px + qx), (s16)(y + (py + qy) / 2), v, s->wet);
                surf_plot((s16)(x + px + qx), (s16)(y + (py + qy) / 2 + 1), 2, s->wet);
                surf_plot((s16)(x + px - qx), (s16)(y + (py - qy) / 2), v, s->wet);
                surf_plot((s16)(x + px - qx), (s16)(y + (py - qy) / 2 + 1), 2, s->wet);
            }
        }
        id = (u8)(SHP_FROG + 2 + 2 * (vx < 0) + ((t / 5) & 1));
    } else id = (u8)(SHP_FROG + (mode == 0 && (t / 10) % 3 == 0));
    surf_mspr(s, id, x, y);
}
#endif

#if SURF_USE(SURF_56)
// 56: the marsh's live part -- reeds all along the banks, one clump in five swaying, and a
// stump (its murky water, duckweed and mud are the map's look, baked in the view)
static void fx_marsh(Surf *s, u16 t)
{
    u8 k;
    fx_reeds(s, t, 5, 0, 10);   // (two clumps an anchor: 87k, pass 3)
    for (k = 0; k < WN; k++)             // the stump: the first open-water anchor on screen
        if (!SURF_SHORE(k) && (u16)WX(k) < RT_W && (u16)WY(k) < RT_H) { surf_wspr(s, k, SHP_STUMP, (s16)(WX(k) + 5), (s16)(WY(k) - 1)); break; }
}
#endif

#if SURF_USE(SURF_56E)
// 56e: two dragonflies, each hovering at a stop (a pixel of bob), darting to the next of its
// four in four frames; on one stop of four it dips and touches the water -- new6.py dragonflies
static void fx_dragons(Surf *s, u16 t)
{
    u8 k, d;
    for (d = 0, k = 0; k < WN && d < 2; k = (u8)(k + 9), d++) {
        const SurfTile *a = &s->wt[k];
        u16 u = (u16)((t + d * 13) % 120), i = u / 30, w = u % 30;
        u8 stop[4], j;
        s16 x, y, px, py, qx, qy, f;
        if (!NEAR_SCREEN(WX(k), WY(k))) continue;
        stop[0] = k;
        for (j = 1; j < 4; j++) stop[j] = a->nn ? a->nb[(j - 1) % a->nn] : k;
        for (j = 0; j < 4; j++) if (stop[j] >= WN) stop[j] = k;
        px = (s16)(WX(stop[i]) + (s16)(i * 7 % 9) - 4); py = (s16)(WY(stop[i]) - 3);
        qx = (s16)(WX(stop[(i + 1) & 3]) + (s16)(((i + 1) & 3) * 7 % 9) - 4); qy = (s16)(WY(stop[(i + 1) & 3]) - 3);
        if (w < 26) {
            s16 ox = (s16)(WX(stop[(i + 3) & 3]) + (s16)(((i + 3) & 3) * 7 % 9) - 4);
            x = px; y = (s16)(py - (SURF_SIN[(u8)((t + d * 13) * 3) & 63] > 38));
            f = px >= ox;
            if (i == (u16)(d + 1) && w >= 8 && w < 22) {   // it touches the water
                y = (s16)(py + 1);
                surf_ring_at(s, stop[i], px, (s16)(py + 2), (u16)((w - 8) * 3 / 4));
            }
        } else {                         // the dart: straight, fast
            u16 g = (u16)((w - 25) * 51);
            x = (s16)(px + (s16)((s32)(qx - px) * g >> 8)); y = (s16)(py + (s16)((s32)(qy - py) * g >> 8));
            f = qx >= px;
        }
        surf_mspr(s, (u8)(SHP_DRAGON + 2 * !f + ((t >> 1) & 1)), x, y);
    }
}
#endif

#if SURF_USE(SURF_57)
// 57: the sun low over the water, its glare a light disc (what it hides of the bottom) with a
// rippling white edge, under the visible anchor nearest the screen's top middle -- new6.py sun
// Row y's pixels x0..x1 (clipped) under the pattern p and the mask plane set to grey v, a long
// at a time (the disc was ~760 surf_plot a frame: 317k on Gariland, ti-cycles 2026-12-12)
static void surf_mset(s16 y, s16 x0, s16 x1, u32 p, const u8 *mask, u8 v)
{
    u32 *PL, *PD;
    const u32 *PM;
    s16 a, b, w;
    if ((u16)y >= RT_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= RT_W) x1 = RT_W - 1;
    if (x0 > x1) return;
    a = (s16)(x0 >> 5); b = (s16)(x1 >> 5);
    PL = (u32 *)((u8 *)rt_light + SURF_SC_ROW(y)); PD = (u32 *)((u8 *)rt_dark + SURF_SC_ROW(y));
    PM = (const u32 *)(mask + (u16)y * SURF_PB);
    for (w = a; w <= b; w++) {
        u32 m = p;
        if (w == a) m &= 0xFFFFFFFFUL >> (x0 & 31);
        if (w == b) m &= 0xFFFFFFFFUL << (31 - (x1 & 31));
        m = SURF_NAT(m) & PM[w];
        if (!m) continue;
        PL[w] = v & 1 ? PL[w] | m : PL[w] & ~m;
        PD[w] = v & 2 ? PD[w] | m : PD[w] & ~m;
    }
}
static void fx_sun(Surf *s, u16 t)
{
    u8 k, best = 0xFF;
    s16 bd = 0x7FFF, cx, cy, r;
    for (k = 0; k < WNC; k++) {          // the wide water's (user 2026-12-16), the most surrounded
        s16 x = WX(k), y = WY(k), d;     // first (the largest stretch: studio/effects.py CORE_MIN)
        if ((u16)x >= RT_W || (u16)y >= RT_H) continue;
        d = (s16)(ABS16(x - RT_W / 2) / 2 + y - 16 * s->wt[k].nn);
        if (d < bd) { bd = d; best = k; }
    }
    if (best == 0xFF) return;
    cx = WX(best); cy = WY(best);
    for (r = -9; r <= 9; r++) {          // the disc: half-width 2.2 sqrt(81 - r^2), each row wobbling
        static const u8 HALF[10] = { 20, 20, 19, 19, 18, 17, 15, 13, 10, 5 };
        s16 y = (s16)(cy + r), off = (s16)(SURF_SIN[(u8)((r * 8 - (s16)(t * 2 / 5)) & 63)] * 3 >> 8), h = HALF[r < 0 ? -r : r], x;
        s16 xa = (s16)(cx - h + off), xb = (s16)(cx + h + off);
        u8 e = (u8)((xa + y + (t >> 2)) & 1);   // the edges' white: (x + y + t/4) odd
        if ((u16)y >= RT_H) continue;
        surf_mset(y, xa, xb, 0xFFFFFFFFUL, s->wet, 1);
        surf_plot((s16)(xa + !e), y, 0, s->wet);   // the rippling edge: a pixel of two each side
        surf_plot((s16)(xb - ((xb - xa + 1 + e) & 1)), y, 0, s->wet);   // (was two spans: 2026-12-12 pass 2)
        if ((r & 3) == 1)                // a glint in seven, one row in four (was every other)
            for (x = (s16)(xa + 2 + (7 - (xa + 2 + 2 * y + (t >> 3)) % 7) % 7); x <= xb - 2; x = (s16)(x + 7))
                surf_plot(x, y, 0, s->wet);
    }
}
#endif

#if SURF_USE(SURF_58)
// 58: ONE branch at a time drifts along a channel from one end of the water to the other,
// turning slowly; then nothing for 30 s, and the next one takes a channel drawn afresh (user
// 2026-12-15: two at once on the same straight path, barely seen, came back too often). A
// channel: from a random anchor, the chain of neighbours down a random grid axis to the water's
// end (B), started back up that axis at its other end (A); the longest of four draws. Drawn
// once an appearance (a few hundred neighbour looks), not a frame.
#define BR_MAX 24
#define BR_SEG 48                        // frames a segment (~0.5 px a frame)
#define BR_GAP 840                       // frames between two branches (30 s at 28 fps)
static u8 br_path[BR_MAX], br_n, br_rot = 0xFF, br_np;
static u16 br_t0, br_len;                // the appearance's start (effect clock), its frames
static s16 surf_proj(Surf *s, u8 k, u8 ax)
{
    s16 x = s->pts[k][0], y = (s16)(s->pts[k][1] * 2);
    return ax == 0 ? x : ax == 1 ? y : ax == 2 ? (s16)(x + y) : (s16)(x - y);
}
// from anchor k, the neighbours that go furthest along axis ax (sign sg) one after the other;
// n anchors written to out, the last at the water's end that way
static u8 br_chain(Surf *s, u8 k, u8 ax, s8 sg, u8 *out, u8 max)
{
    u8 n = 0, j;
    while (n < max && k < s->nwt) {
        const SurfTile *a = &s->wt[k];
        u8 nx = 0xFF;
        s16 gain = 0;
        out[n++] = k;
        for (j = 0; j < a->nn; j++) {
            u8 q = a->nb[j];
            s16 g;
            if (q >= WN) continue;
            g = (s16)(surf_proj(s, q, ax) - surf_proj(s, k, ax));
            if (sg < 0) g = (s16)-g;
            if (g > gain) { gain = g; nx = q; }
        }
        if (nx == 0xFF) break;
        k = nx;
    }
    return n;
}
static void br_pick(Surf *s, u16 seed)
{
    u8 try_, tmp[BR_MAX], n;
    br_n = 0;
    for (try_ = 0; try_ < 4; try_++) {
        u16 h = surf_mix((u16)(seed * 61u + try_));
        u8 ax = (u8)(2 + (h & 1)), k = SURF_MIX_K(h), a;
        s8 sg = (h & 2) ? 1 : -1;
        n = br_chain(s, k, ax, (s8)-sg, tmp, BR_MAX);   // back up to A
        if (!n) continue;
        a = tmp[n - 1];
        n = br_chain(s, a, ax, sg, tmp, BR_MAX);        // then A down to B
        if (n > br_n) { br_n = n; memcpy(br_path, tmp, n); }
    }
    br_len = (u16)(br_n > 1 ? (br_n - 1) * BR_SEG : 0);
}
// the direction of (dx, dy) on the ground (y doubled), in sixteenths of a turn
static u8 surf_dir16(s16 dx, s16 dy)
{
    s16 ax = dx < 0 ? (s16)-dx : dx, ay = dy < 0 ? (s16)-dy : dy;
    u8 o = (u8)(ay * 5 < ax ? 0 : ay * 3 < ax * 2 ? 1 : ay * 2 < ax * 3 ? 2 : ay < ax * 5 ? 3 : 4);
    if (dx < 0) o = (u8)(8 - o);
    if (dy < 0) o = (u8)(16 - o);
    return (u8)(o & 15);
}
static void fx_branch(Surf *s, u16 t)
{
    u16 u, pos, seg, f;
    u8 p, q, o;
    s16 x, y;
    if (br_rot != s->rot || br_np != s->npts) {   // a new view: its anchors; the first one soon
        br_rot = s->rot; br_np = s->npts; br_pick(s, t); br_t0 = (u16)(t - br_len - BR_GAP + 60);
    }
    u = (u16)(t - br_t0);
    if (u >= (u16)(br_len + BR_GAP)) { br_pick(s, t); br_t0 = t; u = 0; }   // the next one
    if (br_n < 2 || u >= br_len) return;      // between two: nothing
    seg = (u16)(u / BR_SEG); f = (u16)(u - seg * BR_SEG);
    pos = (u16)(f * 16 / 3);                  // (f / 48 in 256ths)
    p = br_path[seg]; q = br_path[seg + 1];
    x = (s16)(WX(p) + (s16)(muls16((s16)(WX(q) - WX(p)), (s16)pos) >> 8));
    y = (s16)(WY(p) + (s16)(muls16((s16)(WY(q) - WY(p)), (s16)pos) >> 8));
    o = (u8)(surf_dir16((s16)(WX(q) - WX(p)), (s16)((WY(q) - WY(p)) * 2)) + 2 + (SURF_SIN[(u8)(u * 8 / 25) & 63] * 3 >> 7));
    surf_mspr(s, (u8)(SHP_BRANCH + (o & 15)), x, y);
}
#endif

#if SURF_USE(SURF_33B) || SURF_USE(SURF_36B)
// 33b / 36b: slow white wisps from one anchor in `every`, two pixels wide, rising and growing
// to nine, dithered in their last third; 36b's anchors also bubble -- new6.py wisps, hot_spots
static void fx_wisps(Surf *s, u16 t, u8 every, u8 life, u8 spots)
{
    u8 k, n = spots ? WNC : WN;          // (36b a core: the wide water's anchors)
    for (k = 0; k < n; k = (u8)(k + EV(every))) if (NEAR_SCREEN(WX(k), WY(k))) {
        u16 age = (u16)((t + k * 29) % life), ln = (u16)(3 + age / 6), j;
        s16 cx = (s16)(WX(k) + (s16)(k * 5 % 9) - 4), cy = (s16)(WY(k) + (s16)(k * 3 % 5) - 2);
        u8 sw = (u8)(k * 37);
        if (spots) for (j = 0; j < 3; j++) {
            u16 a = (u16)((t + k * 11 + j * 7) % 21);
            surf_wspr(s, k, (u8)(SHP_RING + 2 * (a / 8) + (a >= 14)), (s16)(cx + 2 * ((s16)j - 1)), (s16)(cy + (s16)j - 1));
        }
        if (ln > 9) ln = 9;
        if (age > life / 2) ln--;
        for (j = 0; j < ln; j++) {
            s16 y = (s16)(cy - 1 - (s16)(age * 4 / 25) - (s16)j);
            s16 x = (s16)(cx + (SURF_SIN[(u8)((age + 3 * j) * 64 / 56 + sw) & 63] * (s16)(4 + j) >> 9));
            u8 late = (u8)(age >= life * 2 / 3);
            if (!late || !((x + y) & 1)) surf_px(x, y, 0);
            if (!late || ((x + y) & 1)) surf_px((s16)(x + 1), y, 0);
        }
    }
}
#endif
