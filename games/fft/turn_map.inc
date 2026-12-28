// The turn's low-poly map, drawn live: every tile's top and the walls facing the viewer, solid shades,
// ordered back to front, the ledges' edges over them. One renderer for the battle's rotation (fft.c
// draw_turn) and the scenes' (campaign/scene.c). The includer has the map (MAP_W, MAP_H, MAP_N, TILE_X,
// TILE_Z, map_tiles, node_at), the scratch (ROTW, order, tile_order) and the target D.
// 32 angles per turn: S = round(6 sqrt2 sin a * 256), view r is at 45 + 90 r degrees (index
// 4 + 8 r), where the projection equals the cardinal one exactly (6 * 256)
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define sin32 CONTOUR_REF_sin32
#else
static const s16 sin32[32] = { 0, 424, 831, 1207, 1536, 1806, 2007, 2130, 2172, 2130, 2007,
    1806, 1536, 1207, 831, 424, 0, -424, -831, -1207, -1536, -1806, -2007, -2130, -2172, -2130,
    -2007, -1806, -1536, -1207, -831, -424 };
#endif
#ifdef FFT_TURN_LOWPOLY_NATIVE
#define TURN_W RT_W
#define TURN_H RT_H
#define TURN_PIVOT_SHIFT 0
#define TURN_X_SHIFT 8
#define TURN_Y_SHIFT 9
#define TURN_HEIGHT HU
#define TURN_SORT_BIAS 1024
#define TURN_SORT_SHIFT 3
#else
#define TURN_W TW
#define TURN_H TH
#define TURN_PIVOT_SHIFT 1
#define TURN_X_SHIFT 9
#define TURN_Y_SHIFT 10
#define TURN_HEIGHT (HU / 2)
#define TURN_SORT_BIAS 512
#define TURN_SORT_SHIFT 2
#endif

#ifndef FFT_TURN_NO_EDGES
// Short tile-top segments. Step the byte address/mask; no per-pixel multiply/divide.
// Bounds checks also cover partially off-screen tiles without another clip buffer.
static void turn_edge(s16 x, s16 y, s16 xb, s16 yb, u8 white)
{
    s16 dx, dy, sy, err, off, rowstep;
    u8 mask;
    if (x > xb) { s16 t=x; x=xb; xb=t; t=y; y=yb; yb=t; }
    if (xb < 0 || x >= D.x1 || (y < 0 && yb < 0) || (y >= D.y1 && yb >= D.y1)) return;
    dx=xb-x; dy=yb-y; sy=dy<0 ? -1:1; if (dy<0) dy=-dy;
    err=dx-dy; rowstep=sy*D.stride; off=y*D.stride+(x>>3);
    mask=(u8)(0x80U>>(x&7));
    if (x>=0 && xb<D.x1 && y>=0 && y<D.y1 && yb>=0 && yb<D.y1) {
        // Most lips are wholly inside the LCD: keep plane pointers and skip pixel clipping.
        u8 *l=D.l+off, *d=D.d+off;
        s16 count=(dx>dy ? dx:dy)+1;
#ifdef __m68k__
        {   // the same steps in registers: the mask turns with ror (a carry = the next byte)
            register u8 *a0 asm("%a0") = l;
            register s32 d7 asm("%d7") = d - l;
            register s16 a1 asm("%a1") = rowstep;
            register u8 d0 asm("%d0") = white ? (u8)~mask : mask;
            register s16 d1 asm("%d1") = err, d2 asm("%d2") = dx, d3 asm("%d3") = dy;
            register s16 d4 asm("%d4") = (s16)-dy, d5 asm("%d5") = (s16)(count - 1);
#define TE_ASM(op, wrap) asm volatile(                                                     \
                "1:\t" op ".b\t%0,(%1)\n\t" op ".b\t%0,0(%1,%2.l)\n"                         \
                "\tmove.w\t%3,%%d6\n\tadd.w\t%%d6,%%d6\n"                                     \
                "\tcmp.w\t%6,%%d6\n\tble.s\t3f\n\tsub.w\t%5,%3\n"                            \
                "\tror.b\t#1,%0\n\t" wrap ".s\t3f\n\taddq.l\t#1,%1\n"                          \
                "3:\tcmp.w\t%4,%%d6\n\tbge.s\t4f\n\tadd.w\t%4,%3\n\tadda.w\t%8,%1\n"           \
                "4:\tdbra\t%7,1b\n"                                                      \
                : "+d"(d0), "+a"(a0), "+d"(d7), "+d"(d1), "+d"(d2), "+d"(d3), "+d"(d4), "+d"(d5) \
                : "a"(a1) : "d6", "cc", "memory")
            if (white) TE_ASM("and", "bcs"); else TE_ASM("or", "bcc");
#undef TE_ASM
        }
        return;
#endif
        for (;;) {
            s16 twice;
            if (white) { *l&=(u8)~mask; *d&=(u8)~mask; }
            else { *l|=mask; *d|=mask; }
            if (!--count) return;
            twice=err+err;
            if (twice > -dy) {
                err-=dy; mask>>=1; if (!mask) { mask=0x80; l++; d++; }
            }
            if (twice < dx) { err+=dx; l+=rowstep; d+=rowstep; }
        }
    }
    for (;;) {
        s16 twice;
        if ((u16)x < (u16)D.x1 && (u16)y < (u16)D.y1) {
            if (white) { D.l[off]&=(u8)~mask; D.d[off]&=(u8)~mask; }
            else { D.l[off]|=mask; D.d[off]|=mask; }
        }
        if (x==xb && y==yb) break;
        twice=err+err;
        if (twice > -dy) {
            err-=dy; x++; mask>>=1; if (!mask) { mask=0x80; off++; }
        }
        if (twice < dx) { err+=dx; y+=sy; off+=rowstep; }
    }
}
#endif

static const s8 turn_fdx[4] = { 1, -1, 0, 0 }, turn_fdz[4] = { 0, 0, 1, -1 };
// face f's two top corners, and the neighbour's corners facing them
static const u8 turn_fa[4] = { 1, 3, 2, 0 }, turn_fb[4] = { 2, 0, 3, 1 };
static const u8 turn_mir[4][4] = { { 1, 0, 3, 2 }, { 1, 0, 3, 2 }, { 3, 2, 1, 0 }, { 3, 2, 1, 0 } };
#ifdef FFT_ROT_IN_BG
// The walls a turn draws depend on the heights, not on the angle: each tile's four
// neighbours are found once, on the turn's first frame (they took ~560 tile_at a frame,
// ~600k cycles on Orbonne), never kept across turns (W->bg is the screen's copy between).
static void turn_neighbours(void)
{
    u16 i;
    u8 f;
#ifdef FFT_CHAPTER
    // node_at() inlined for layer 0 (it cost ~350k a turn's first frame on Orbonne)
    const CoreGrid *g = W->grid;
    const u8 *row = g ? g->row : W->grid_row, *look = g ? g->lookup : 0, *pres = g ? g->present : 0;
    u8 w = g ? g->width : MAP_W, h = g ? g->height : MAP_H;
    for (i = 0; i < MAP_N; i++) {
        u8 x = TILE_X[i], z = TILE_Z[i];
        for (f = 0; f < 4; f++) {
            u8 nx = (u8)(x + turn_fdx[f]), nz = (u8)(z + turn_fdz[f]), q = (u8)i;
            if (nx < w && nz < h) {
                u8 at = (u8)(row[nz] + nx);
                if (!look) q = at;
                else if (pres[at >> 3] & (1 << (at & 7))) q = look[at];
                if (q >= MAP_N) q = (u8)i;
            }
            nbr[i][f] = q;
        }
    }
#else
    for (i = 0; i < MAP_N; i++)
        for (f = 0; f < 4; f++) {
            u16 id = node_at((s16)(TILE_X[i] + turn_fdx[f]), (s16)(TILE_Z[i] + turn_fdz[f]), 0);
            nbr[i][f] = id < MAP_N ? (u8)id : (u8)i;
        }
#endif
    for (i = 0; i < MAP_N; i++) {              // a face has a wall when it stands above its neighbour
        const Tile *t = &map_tiles[i];
        u8 m = 0;
        for (f = 0; f < 4; f++) {
            u8 q = nbr[i][f], ha = t->c[turn_fa[f]], hb = t->c[turn_fb[f]], na = 0, nb = 0;
            if (q != i) { na = map_tiles[q].c[turn_mir[f][turn_fa[f]]]; nb = map_tiles[q].c[turn_mir[f][turn_fb[f]]]; }
            if (na < ha || nb < hb) m |= (u8)(1 << f);
        }
        wall[i] = m;
    }
}
#endif
// The map at angle a of 32, its tile (px0, pz0)'s centre at height 0 on the screen's (pvx, pvy); first:
// the turn's first picture (the walls are found once).
static void turn_map(s16 a, s16 px0, s16 pz0, s16 pvx, s16 pvy, u8 first)
{
    s16 S = sin32[a], C = sin32[(a + 8) & 31], i, x, z;
    u16 n = 0;
#ifdef FFT_TURN_LOWPOLY_NATIVE
    memset(rt_light,0,RT_H*RT_PBYTES); memset(rt_dark,0,RT_H*RT_PBYTES);
    D.l=rt_light; D.d=rt_dark; D.stride=RT_PBYTES;
#else
    memset(half, 0, sizeof half);
    D.l = half[0]; D.d = half[1]; D.stride = TW / 8;
#endif
    D.ox = D.oy = 0;
    D.x0 = 0; D.x1 = TURN_W; D.y0 = 0; D.y1 = TURN_H;
    for (z = 0; z <= MAP_H; z++)                                   // grid corners at height 0
        for (x = 0; x <= MAP_W; x++) {
            s16 x2 = 2 * (x - px0) - 1, z2 = 2 * (z - pz0) - 1;
            gx[x][z] = (pvx >> TURN_PIVOT_SHIFT)
#ifdef FFT_SOURCE_CAMERA
                -
#else
                +
#endif
                (s16)((muls16(x2, C) - muls16(z2, S)) >> TURN_X_SHIFT);
            gy[x][z] = (pvy >> TURN_PIVOT_SHIFT) + (s16)((muls16(x2, S) + muls16(z2, C)) >> TURN_Y_SHIFT);
        }
    for (i = 0; i < MAP_N; i++) {
        s16 k; x=TILE_X[i];z=TILE_Z[i];
        k=(gy[x][z]+gy[x+1][z+1]+TURN_SORT_BIAS)>>TURN_SORT_SHIFT;
        key[i]=k<0?0:k>255?255:k;
    }
    tile_order();n=MAP_N;
#ifdef FFT_ROT_IN_BG
    if (first) turn_neighbours();
#endif
#if defined(FFT_ROT_IN_BG) && !defined(FFT_TURN_NO_EDGES)
    u8 fmask = (u8)((S > 0) | (S < 0) << 1 | (C > 0) << 2 | (C < 0) << 3);  // faces seen
    u8 lk[4] = { C >= 0, C <= 0, S <= 0, S >= 0 };   // lit: the normal's screen x < 0
#endif
    for (i = 0; i < n; i++) {
        u8 o = order[i], f;
#ifndef FFT_TURN_NO_EDGES
        u8 ledges=0;
#endif
        const Tile *t = &map_tiles[o];
        s16 tx=TILE_X[o],tz=TILE_Z[o],cx[4],cy[4],px[4],py[4];
#ifdef FFT_ROT_IN_BG
        {
            const s16 *g = &gx[tx][tz], *h = &gy[tx][tz];
            cx[0] = g[0]; cx[1] = g[MAP_HMAX + 1]; cx[2] = g[MAP_HMAX + 2]; cx[3] = g[1];
            cy[0] = h[0]; cy[1] = h[MAP_HMAX + 1]; cy[2] = h[MAP_HMAX + 2]; cy[3] = h[1];
        }
#else
        cx[0] = gx[tx][tz]; cx[1] = gx[tx + 1][tz]; cx[2] = gx[tx + 1][tz + 1]; cx[3] = gx[tx][tz + 1];
        cy[0] = gy[tx][tz]; cy[1] = gy[tx + 1][tz]; cy[2] = gy[tx + 1][tz + 1]; cy[3] = gy[tx][tz + 1];
#endif
        {                                       // off screen: box of the column down to h 0
            s16 xa = cx[0], xb = cx[0], ya = cy[0], yb = cy[0];
            u8 c;
            for (c = 1; c < 4; c++) {
                if (cx[c] < xa) xa = cx[c];
                if (cx[c] > xb) xb = cx[c];
                if (cy[c] < ya) ya = cy[c];
                if (cy[c] > yb) yb = cy[c];
            }
            if (xb < 0 || xa >= TURN_W || yb < 0) continue;
        }
        cy[0] -= t->c[0] * TURN_HEIGHT; cy[1] -= t->c[1] * TURN_HEIGHT;
        cy[2] -= t->c[2] * TURN_HEIGHT; cy[3] -= t->c[3] * TURN_HEIGHT;
        {                   // below the screen: its highest corner, not MAXH (Orbonne's reach 31)
            s16 top = cy[0];
            if (cy[1] < top) top = cy[1];
            if (cy[2] < top) top = cy[2];
            if (cy[3] < top) top = cy[3];
            if (top >= TURN_H) continue;
        }
        // faces towards the viewer: +x (corners 1, 2) if S > 0, -x (3, 0) if S < 0,
        // +z (2, 3) if C > 0, -z (0, 1) if C < 0; lit when facing left
#if defined(FFT_ROT_IN_BG) && !defined(FFT_TURN_NO_EDGES)
        ledges = wall[o];                       // the walls were found once a turn
        {
            u8 dm = ledges & fmask;
            for (f = 0; dm; f++, dm >>= 1) {
                u8 q, a, b, ha, hb, na = 0, nb = 0, k;
                if (!(dm & 1)) continue;
                q = nbr[o][f]; a = turn_fa[f]; b = turn_fb[f];
                ha = t->c[a]; hb = t->c[b];
                if (q != o) { na = map_tiles[q].c[turn_mir[f][a]]; nb = map_tiles[q].c[turn_mir[f][b]]; }
                px[0] = px[3] = cx[a]; py[0] = cy[a];
                px[1] = px[2] = cx[b]; py[1] = cy[b];
                py[2] = cy[b] + (hb > nb ? (hb - nb) * TURN_HEIGHT : 0);
                py[3] = cy[a] + (ha > na ? (ha - na) * TURN_HEIGHT : 0);
                k = t->look[1 + f] + lk[f];                            // the views' grey, one
                if (k >= SHADES) k = SHADES - 1;                       // darker facing right
                fill_poly(px, py, 4, turn_pat[k][0], turn_pat[k][1]);
            }
        }
#else
        for (f = 0; f < 4; f++) {
            static const u8 fa[4] = { 1, 3, 2, 0 }, fb[4] = { 2, 0, 3, 1 };
            static const u8 mir[4][4] = { { 1, 0, 3, 2 }, { 1, 0, 3, 2 }, { 3, 2, 1, 0 }, { 3, 2, 1, 0 } };
            s16 facing = f == 0 ? S : f == 1 ? -S : f == 2 ? C : -C, lit;
            const Tile *nt;
            u8 ha, hb, na = 0, nb = 0, k;
#ifdef FFT_TURN_NO_EDGES
            if (facing <= 0) continue;
#endif
#ifdef FFT_ROT_IN_BG
            { u8 q = nbr[o][f]; nt = q == o ? RT_NULL : &map_tiles[q]; }
#else
            nt = tile_at(tx + turn_fdx[f], tz + turn_fdz[f]);
#endif
            ha = t->c[fa[f]]; hb = t->c[fb[f]];
            if (nt) { na = nt->c[mir[f][fa[f]]]; nb = nt->c[mir[f][fb[f]]]; }
            if (na >= ha && nb >= hb) continue;
#ifndef FFT_TURN_NO_EDGES
            ledges|=(u8)(1<<f);
            if (facing <= 0) continue;
#endif
            px[0] = cx[fa[f]]; py[0] = cy[fa[f]];
            px[1] = cx[fb[f]]; py[1] = cy[fb[f]];
            px[2] = cx[fb[f]]; py[2] = cy[fb[f]] + (hb > nb ? (hb - nb) * TURN_HEIGHT : 0);
            px[3] = cx[fa[f]]; py[3] = cy[fa[f]] + (ha > na ? (ha - na) * TURN_HEIGHT : 0);
            lit = f == 0 ? C : f == 1 ? -C : f == 2 ? -S : S;      // normal's screen x < 0
            k = t->look[1 + f] + (lit >= 0);                       // the views' grey, one
            if (k >= SHADES) k = SHADES - 1;                       // darker facing right
            fill_poly(px, py, 4, turn_pat[k][0], turn_pat[k][1]);
        }
#endif
        fill_poly(cx, cy, 4, turn_pat[t->look[0]][0], turn_pat[t->look[0]][1]);
#ifndef FFT_TURN_NO_EDGES
        // Top lips only; painter order lets nearer terrain cover earlier strokes.
        if (ledges&1) turn_edge(cx[1],cy[1],cx[2],cy[2],t->look[0]>=2);
        if (ledges&2) turn_edge(cx[3],cy[3],cx[0],cy[0],t->look[0]>=2);
        if (ledges&4) turn_edge(cx[2],cy[2],cx[3],cy[3],t->look[0]>=2);
        if (ledges&8) turn_edge(cx[0],cy[0],cx[1],cy[1],t->look[0]>=2);
#endif
    }
#ifndef FFT_TURN_LOWPOLY_NATIVE
    turn_expand();
#endif
}
