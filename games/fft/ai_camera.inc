// How much of unit i view rot hides (the AI's camera): the tiles in front of it (greater
// diagonals) whose top face rises over its sprite, from the map's corner heights (the other
// views' depth is not unpacked), at four of the sprite's columns: the rows hidden, 0..4 * VIS_H
// (the tests: as the view's depth says half hidden or not on 558 of 560 tiles and views)
#define VIS_H 22
#define HIDE(j, r) do { s16 r_ = (r); if (r_ > hid[j]) hid[j] = r_; } while (0)
u8 view_hides(u8 rot, u8 i)
{
    static const s8 wdx[4] = { 1, 0, -1, 0 }, wdz[4] = { 0, -1, 0, 1 };   // world step of view +u
    const Unit *un = &st.unit[i];
    s16 u, v, k, d, base, x, z, hid[4] = { 0, 0, 0, 0 };
    s8 sx = (s8)(wdx[rot] + wdx[(rot + 3) & 3]), sz = (s8)(wdz[rot] + wdz[(rot + 3) & 3]);   // +u +v
    u8 j, n = 0, c0 = (u8)(-rot & 3), c1 = (u8)((1 - rot) & 3), c3 = (u8)((3 - rot) & 3);
    view_of(rot, un->x, un->z, &u, &v);
    base = HH - map_tiles[UNIT_CELL(un)].stand * (HU / 2);
    for (k = -1; k <= 1; k++) {                     // the three columns of tiles over the sprite
        d = k ? 1 : 2;                              // (d: diagonals in front), from the nearest:
        world_of(rot, u + ((d + k) >> 1), v + ((d - k) >> 1), &x, &z);   // a step is +u +v
        for (; d * HH <= base + MAXH * HU; d += 2, x += sx, z += sz) {
            const u8 *c;
            s16 h0, top, l, r;
            if ((u16)x >= MAP_W || (u16)z >= MAP_H) continue;
            { const Tile *tile=tile_at(x,z); if(!tile)continue; c=tile->c; }
            h0 = c[c0];                             // its top face's upper edges: from the left
            top = base - d * HH + h0 * HU;          // corner up to the top one (rows above the
            l = (s16)c[c3] - h0 - 1;                // feet), down to the right one; the sprite's
            r = (s16)c[c1] - h0 - 1;                // columns -5 -2 2 5 against the tile's centre
            if (!k) {
                HIDE(0, top + (l * 5 >> 1)); HIDE(1, top + l); HIDE(2, top + r); HIDE(3, top + (r * 5 >> 1));
            } else if (k > 0) {                     // the tile to the right (centre +HW)
                HIDE(2, top + l * 5); HIDE(3, top + (l * 7 >> 1));
            } else {
                HIDE(0, top + (r * 7 >> 1)); HIDE(1, top + r * 5);
            }
        }
    }
    for (j = 0; j < 4; j++) n += (u8)(hid[j] > VIS_H ? VIS_H : hid[j]);
    return n;
}

#ifndef __m68k__
// the same rows read from the current view's depth (the tests; 0xFF: the view not unpacked)
u8 view_hides_now(u8 i)
{
    static const s8 col[4] = { -5, -2, 2, 5 };
    Feet f;
    u8 j, n = 0;
    s16 y;
    if (vbuf_rot != st.rot) return 0xFF;
    f = unit_feet(st.rot, i);
    for (j = 0; j < 4; j++) {
        s16 x = f.x + col[j];
        u8 bit = (u8)(0x80 >> (x & 7));
        for (y = f.y - VIS_H; y < f.y; y++) {
            const u8 *t; u16 x0, w, o = (u16)(x >> 3);
            if ((u16)y >= SC_H) continue;
            DEPTH_ROW(y, t, x0, w);
            if ((u16)(o - x0) >= w) continue;
            t += o;
            if ((t[0] > f.depth && t[DEPTH_STRIDE] & bit) || (t[2 * DEPTH_STRIDE] > f.depth && t[3 * DEPTH_STRIDE] & bit)) n++;
        }
    }
    return n;
}
#endif

// When unit a or unit b (NUNIT: none) is more than half hidden in the current view: the view
// hiding the least of the worse of them; 0xFF: the current one (ties keep it)
static u8 view_pick(u8 a, u8 b)
{
    u8 r, h, g, bh = 0xFF, best = 0xFF;
    for (r = 0; r < 4; r++) {
        u8 q = (st.rot + r) & 3;
        if (!views[q]) continue;                   // a view the map does not ship
        h = view_hides(q, a);
        if (b < NUNIT && b != a && (g = view_hides(q, b)) > h) h = g;
        if (!r && h <= 2 * VIS_H) break;
        if (h < bh) { bh = h; best = q; }
    }
    return best == st.rot ? 0xFF : best;
}

// An AI unit's plan made (the frame not drawn): the view it will act in. When, from the tile it
// acts from, it or its target is more than half hidden: the view hiding the least of the worse
// of them (FFT turns the camera after the move; the player's view back on the player's turn).
// A plan without an action that walks (Camera "dynamic", 3DS report 33ec1740: an AI turn that
// only moved left its chemist hidden): the same rule on the tile it walks to, the unit alone,
// turned here, before the walk ai_next starts next (the resident untouched: its 52 bytes
// moved the RAM check's forced weather set)
static void ai_camera(void)
{
    Unit *a = &st.unit[st.act];
    u8 o=unit_at_cell(st.ai_tgt),home=UNIT_CELL(a),walk=0,q;
    st.ai_view = 0xFF;
    if (st.acted || st.ai_ab == AI_NONE || st.ai_ab == ABIL_DEFEND) {
#ifdef FFT_CHAPTER
        if (st.moved || st.ai_o == home || (st.scenery & SCENERY_CAM_STILL) || (st.dbg & CAM_NO_MOVE)) return;
        walk = 1; o = 0;
#else
        return;
#endif
    }
    unit_place(a,st.ai_o);
    q = view_pick(st.act, o ? (u8)(o - 1) : NUNIT);
    unit_place(a,home);
    if (!walk) st.ai_view = q;
    else if (q != 0xFF) { if (st.prot == 0xFF) st.prot = st.rot; st.want = q; }
}

#ifdef FFT_CHAPTER
// The dynamic camera (Settings, the default; 3DS report LDA_04): the original turns a quarter
// when the acting unit's tile is hidden from the camera, as a turn opens and as an action
// starts (battle_camera_rotate_when_unit_tile_not_visible). Ours asks the TI view itself:
// unit a (a turn opening), or NUNIT for the action under way, its actor and target. The view
// stays turned (user 2026-12-17); the resident waits for st.want's turn. AI turns keep
// ai_camera, and a player's turn opening after them first gets the player's view back; 1: a
// turn asked
static u8 cam_want(u8 a)
{
    u8 q;
    if (a < NUNIT) st.cam_hand = 0;                // a turn opens
    if (st.ai) return 0;
    if (a < NUNIT && st.prot != 0xFF) { st.want = st.prot; st.prot = 0xFF; return 0; }
    if (st.scenery & SCENERY_CAM_STILL) return 0;
    q = a < NUNIT ? view_pick(a, NUNIT) : view_pick(st.atk, st.tgt);
    if (q == 0xFF) return 0;
    st.want = q;
    return 1;
}
#endif


#ifdef FFT_CHAPTER
// THE MOVE CAMERA (Settings' Camera row, "dynamic", the default; 3DS report 6e0c6cf3: "the
// unit fully hidden"): the player's own Move, its reach whole, turns to the view that shows
// the most of its markers. Seen or not is the map descriptor's MOVE_SEEN table (a nibble a
// tile, bit q: view q shows its Move dot), which the extractor has the engine compute with
// the rings' own rule (campaign/water_dump.c: a dot more than half hidden is drawn inverted,
// ring_most_hidden), from each view's own depth (tools/chapter_desc.py, studio/trial.py). The map's
// heights alone were tried and rejected: they miss the props, and at Orbonne's first Move
// picked the tower's view (19 markers seen, 26 where the camera stood, 31 in the best). So
// was each view's depth decoded at run time: 2.5 to 3.1 M cycles a view (ti3ds-pc).
// Another view only when it shows MOVE_GAIN markers more (a quarter turn for one dot would
// only disorient), and never away from the one the player turned to by hand this turn
// (st.cam_hand); ties keep the nearer view, a quarter turn before a half one. The view stays
// turned, as the dynamic camera's. Returns 1 while the reach is still being drawn.
#define MOVE_GAIN 2
#define MOVE_K 20                      // a pass over the tiles (fft.c *_K)
static u8 move_step(void)
{
    const u8 *t = cdesc + CD(MOVE_SEEN), *re = st.reach;   // the table, read in place
    u8 n[4] = { 0, 0, 0, 0 }, now = st.rot, best = now, b = 0, r, q;
    u16 c;
    if (st.mode != M_TARGET || st.ai || st.turn || st.want != 0xFF || (st.scenery & SCENERY_CAM_STILL)
        || (st.dbg & CAM_NO_MOVE) || st.cam_hand || t == cdesc) return 0;   // (t: a map without one)
    if (W->ring_i < MAP_N) return 1;
    W->left -= MOVE_K;
    for (c = 0; c < MAP_N; c++, b >>= 4) {         // (a byte: two tiles, the even one low)
        if (!(c & 1)) b = *t++;
        if (re[c] != 0xFF && !unit_at_cell((u8)c))
            for (q = 0, r = b; q < 4; q++, r >>= 1) n[q] += r & 1;
    }
    for (r = 1; r < 4; r++) {                      // +1, +3, +2: r ^ r >> 1, quarter turns first
        q = (u8)((now + (r ^ r >> 1)) & 3);
        if (views[q] && n[q] > n[best]) best = q;
    }
    // The turn starts here, not through st.want: a half turn is ONE animated pass (st.turn 2,
    // the path of a map without side views), not two quarter turns -- 3 animation frames and
    // one view decoded instead of 6 and two (2026-12-20, the user: a cheaper Move turn that
    // still shows the view turning). turn_t 0xFF: update's ++ makes it 0, the frames an
    // [F1] turn draws (this runs in render, after the frame's turn block).
    if (n[best] >= n[now] + MOVE_GAIN) {
        r = (u8)((best - now) & 3);
        st.turn = r == 3 ? -1 : (s8)r; st.turn_t = 0xFF;
    }
    return 0;
}
#endif
