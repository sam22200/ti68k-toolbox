// A decoded FFT effect, played from the bytes `tools/effect_export.py` baked.
//
// WHY BAKED. The decoder's picture is the thresholded sum of the effect's quads
// -- 68 of them overlapping on Stasis Sword's peak frame -- and stamping each
// quad separately gives a different, much lighter picture. So what reaches the
// calculator is the COMPOSITE, one bitmap a displayed frame, cropped to its own
// bounding box.
//
// WHY READ IN PLACE. Stasis Sword is 16,481 bytes unpacked (6,197 as ZX0), and a
// live Gariland battle has 426 bytes of heap free -- measured in TiEmu. So the
// bank stays unpacked in the archive and is blitted straight out of Flash: the
// trade is 10 KB of archive against 16 KB of RAM that does not exist.
//
// WHY THE X IS SNAPPED TO A BYTE. A box up to 48 px wide shifted to an arbitrary
// column needs a barrel shift per byte per plane; snapped, the blit is a masked
// byte copy. The error is at most 7 pixels on an effect 43 px wide, and the box
// is already byte-aligned on the export side.
//
// THE OUTLINE IS NOT BAKED. It takes the opposite of whatever is under it --
// black over pale scenery, white over dark -- so it is kept as a fourth plane
// and resolved here. Baked black it vanishes on a dimmed map, which is what the
// first build did. Byte-wise, with no per-pixel loop: a rim bit over a dark
// destination goes white, over a light one goes black.
//
// THERE IS NO DARK PLANE. The effect uses two levels only -- white core, light
// grey halo -- and both have the dark bit clear, so a quarter of the bank was
// zeros. The blit clears the destination's dark bit wherever it draws.
//
// AND THE ROWS ARE SPANS, not a rectangle. An effect's bounding box is mostly
// empty -- Night Sword's blade is 73 rows tall and a handful of pixels wide over
// most of them -- and paying for every byte of the box put its frame at 368,888
// cycles, over the budget. Each row carries its own first byte and length.
//
//   FFX4 | frames | ticks in the whole wash | table[frames] | pixels
//   table entry: dx, dy (s16, from the anchor), w, h (u8), offset (u16)
//   pixels, per frame, per row: x0 (u8), n (u8), n light, n mask, n rim
//           (a set mask bit is transparent; n may be 0)

/* fxb_bank / fxb_frames are declared in fx_play.inc, which needs them earlier. */

static void fx_baked_open(const char *name)
{
    u16 n = 0;
    const u8 *p = resource_file(name, &n);
#ifdef FFT_FX_BANKS
    fxb_bank = fxb_file = RT_NULL; fxb_frames = 0; fxb_parts = 0;
#endif
    if (!p || n < 10) return;
    if (p[0] != 'F' || p[1] != 'F') return;
#ifdef FFT_FX_BANKS
    if (p[2] == 'Z' && p[3] == '5') {
        // SPLIT AND PACKED. The archive holds 5 KB where the pictures are 15; the
        // pictures only exist while the effect plays, in blocks borrowed for the
        // wash. The frame count and the length are readable here precisely
        // because the wash's length has to be known before anything is unpacked.
        fxb_parts = p[4];
        if (!fxb_parts || fxb_parts > FXP_MAX) { fxb_parts = 0; return; }
        fxb_frames = RD16(p, 3);
        fxb_ticks = RD16(p, 4);
        if (!fxb_ticks) fxb_ticks = (u16)(2 * fxb_frames);
        if (!fxb_frames) { fxb_parts = 0; return; }
        fxb_file = p;
        return;
    }
    if (p[2] != 'X' || p[3] != '4') return;
    fxb_frames = RD16(p, 2);
    fxb_ticks = RD16(p, 3);
    if (!fxb_ticks) fxb_ticks = (u16)(2 * fxb_frames);
    if (!fxb_frames || (u32)8 + 8UL * fxb_frames > n) { fxb_frames = 0; return; }
    fxb_parts = 1; fxb_part[0] = p; fxb_first[0] = 0;
    fxb_bank = p;                                 /* read in place, nothing to do */
#else
    (void)n;
#endif
}

// THE SCRATCH POOL: the blocks that lie idle for exactly as long as a wash.
//
//   comp_block  4,132   monster bodies, cold save reads -- FIRST, see below
//   navbuf      3,000   pathfinding -- no AI and no movement during an action
//   acache tail 4,992   24 of the 42 decoded poses: thirteen actors hold one each
//   mod_zone    9,510   zero module installs during a wash (measured)
//
// `comp_block` goes first and therefore holds the EARLY images, because it is the
// one that can be taken back mid-wash: the combat core may call `special()` at
// the impact and `comp_bind` reinstalls the companion straight over it.
//
// The actor cache is lent by its TAIL, with `ac_live` cut down so the eviction
// scan cannot reach it. Eighteen entries are left and thirteen actors hold one
// pose each, so nothing on screen was in the part lent out and there is no
// reload when it comes back -- the cache refills lazily at the one decode a
// frame it was already bounded to.
//
// `vbuf` is NOT here. It looks idle -- covers cached, camera still, nothing
// moving -- but under FFT_VIEW_SPLIT it holds the depth rows that the scene
// composition reads line by line, and borrowing it takes the floor out from
// under the map. The PC never shows it; the 68000 film does, on the first frame.
static void fx_pool_block(u8 i, u8 **blk, u16 *cap)
{
#ifndef FFT_FX_BANKS
    (void)i; *blk = RT_NULL; *cap = 0;
    if (i) return;
#else
    if (i == 2) {                       /* the tail of the pose cache, always */
        *blk = acache ? (u8 *)acache[FXP_AC_KEEP] : RT_NULL;
        *cap = (u16)((AC_N - FXP_AC_KEEP) * UNIT_FB);
        return;
    }
#endif
#if defined(FFT_MODULES)
    switch (i) {
    case 0:  *blk = (u8 *)comp_block;   *cap = FFT_CORE_COMPANION_MAX; return;
#ifdef FFT_FX_BANKS
    case 1:  *blk = navbuf;             *cap = nav_capacity; return;
    // BLOCK 3 IS THE EXECUTION ZONE, and since the shapes moved into MOD_FX it
    // is where they RUN for the whole of a wash. A bank unpacked over them is a
    // jump into its own data on the next frame, which is why five of the nine
    // banks -- the four-part ones -- could never have coexisted with the image.
    case 3:  *blk = (u8 *)mod_zone;     *cap = MOD_ZONE; return;
#endif
    default: *blk = RT_NULL;            *cap = 0; return;
    }
#else
    // The PC has neither zone nor companion. Blocks of the same sizes, so both
    // builds unpack the same parts and draw the same pixels.
    //
    // Block 0 is the COMPANION'S WHOLE BLOCK and not the 4,132 bytes `FX_POOL`
    // quotes the exporter: that figure is an export budget for a bank's part,
    // and a recorded program is not a part -- it takes the block alone and may
    // be up to the 9,510 a program may unpack to. Sized at the export budget,
    // Meteor's 9,510-byte program did not fit, the PC drew nothing and the two
    // builds parted company at 77C9 against 296A.
    {
        static u8 pc0[FFT_CORE_COMPANION_MAX];
#ifdef FFT_FX_BANKS
        static u8 pc1[3000], pc3[9510];
#endif
        switch (i) {
        case 0:  *blk = pc0; *cap = (u16)sizeof pc0; return;
#ifdef FFT_FX_BANKS
        case 1:  *blk = pc1; *cap = (u16)sizeof pc1; return;
        case 3:  *blk = pc3; *cap = (u16)sizeof pc3; return;
#endif
        default: *blk = RT_NULL; *cap = 0; return;
        }
    }
#endif
}

#ifdef FFT_FX_BANKS
static void fx_pool_pack_poses(void);
#endif

// One ZX0 stream per block, at the wind-up. If any block is too small the whole
// bank stands down -- `fxb_frames` goes to zero and the ability falls back to the
// procedural primitive -- rather than drawing half an effect or writing past a
// buffer.
static void fx_bank_borrow(void)
{
    const u8 *meta, *stream;
    u8 i;
    fx_baked_for(st.abil);              /* opens the file: without it, nothing to take */
    // A PACKED PROGRAM TAKES ONE BLOCK AND NOTHING ELSE. It is runs of op
    // codes, so it packs to about a fifth -- Holy 9,337 -> 1,627 -- and seventy
    // five effects is then 150 KB of archive instead of 600, which is the whole
    // budget. Block 3 is the big one and a program has no other part to place.
    if (fxb_packed && !fxb_prog) {
        u8 *blk = RT_NULL;
        u16 cap = 0, raw = (u16)((u16)fxb_packed[0] << 8 | fxb_packed[1]);
        // BLOCK 0 AND NOT BLOCK 3. Block 3 is the execution zone, and since the
        // shapes moved out of the resident the zone is where they RUN for the
        // whole of a wash (fft.c: fx_zone_image). Unpacking a program over them
        // would be jumping into its own data on the next frame. Block 0 is the
        // companion's, 13,312 bytes against a program's 9,510 ceiling, and a
        // program borrows nothing else.
        fx_pool_block(0, &blk, &cap);
        if (blk && raw && raw <= cap) {
            zx0_unpack(fxb_packed + 2, blk);
            fxb_prog = blk;
            fxb_prog_size = raw;
        }
        return;                         /* a program has no bank to borrow for */
    }
#ifndef FFT_FX_BANKS
    return;                             /* the nine decoded banks are gone: see below */
#else
    if (fxb_bank || !fxb_file || !fxb_parts) return;
    meta = fxb_file + 10;
    stream = meta + 6 * fxb_parts;
    for (i = 0; i < fxb_parts; i++) {
        u16 raw = RD16(meta, 3 * i + 1), pk = RD16(meta, 3 * i + 2), cap = 0;
        u8 *blk = RT_NULL;
        fx_pool_block(i, &blk, &cap);
        if (!blk || raw > cap) { fxb_frames = 0; fxb_parts = 0; return; }
        if (i == 2) fx_pool_pack_poses();   /* before the cache's tail is written */
#if defined(FFT_MODULES)
        // Block 3 IS the execution zone. Whatever image was in it is gone the
        // moment this writes, so the resident's record of it has to go too --
        // otherwise the next `mod_call`, or `fx_zone_image`, calls into bank
        // bytes. `fx_bank_return` does the same on the way out.
        if (i == 3) mod_id = 0;
#endif
        zx0_unpack(stream, blk);
        fxb_part[i] = blk;
        fxb_first[i] = RD16(meta, 3 * i);
        stream += pk;
    }
    fxb_bank = fxb_part[0];
    fxb_borrowed = 1;
    ac_live = FXP_AC_KEEP;              /* the lent entries leave the eviction scan */
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
    frame_stall = 1;                    /* a known stall, like the camera rotation */
#endif
#endif
}

#ifdef FFT_FX_BANKS
// MOVE THE LIVE POSES DOWN BEFORE LENDING THE TAIL.
//
// Thirteen actors hold one decoded pose each, scattered over the forty-two
// entries, so lending [18..41] blindly throws about seven of them away -- and the
// frame after the wash then decodes all seven at once, 19,083 cycles each,
// 133,000 on a frame that already costs 250,000. That is the visible break.
//
// A pose is 208 bytes. Copying it down to a spare low entry costs about 500
// cycles against 19,083 to decode it again, and it happens on the frame that is
// already a known stall. So nothing is lost and nothing has to come back.
static void fx_pool_pack_poses(void)
{
    u8 slot, lo = 0, e;
    if (!acache || !W) return;
    for (slot = 0; slot < ACTOR_SLOTS; slot++) {
        e = W->actor_ent[slot];
        if (e < FXP_AC_KEEP || e >= AC_N) continue;
        while (lo < FXP_AC_KEEP && ac_key[lo] != 0xFFFF) lo++;
        if (lo >= FXP_AC_KEEP) break;          /* no room: that one takes the miss */
        memcpy(acache[lo], acache[e], UNIT_FB);
        ac_key[lo] = ac_key[e]; ac_age[lo] = ac_age[e];
        ac_key[e] = 0xFFFF;
        W->actor_ent[slot] = lo;
    }
}

// Giving the pool back costs nothing but two invalidations: the next `mod_call`
// and the next `comp_bind` reinstall what they need, and `navbuf` is scratch the
// pathfinder rebuilds anyway.
#endif  /* FFT_FX_BANKS: fx_pool_pack_poses */

static void fx_bank_return(void)
{
    if (fxb_packed) { fxb_prog = RT_NULL; fxb_prog_size = 0; }
    if (!fxb_borrowed) return;
    fxb_borrowed = 0;
#ifdef FFT_FX_BANKS
    fxb_bank = RT_NULL;
    fxb_parts = 0;
#endif
#ifdef FFT_FX_BANKS
    {   // the lent entries come back FREE: they hold effect bytes, not poses
        u8 e;
        for (e = FXP_AC_KEEP; e < AC_N; e++) ac_key[e] = 0xFFFF;
        ac_live = AC_N;
    }
#endif
#if defined(FFT_MODULES)
    mod_id = 0;
    comp_id = 0; comp_ctx = RT_NULL;
#endif
}

#ifdef FFT_FX_BANKS
// One frame over whatever is on screen, its feet at (fx, fy). Returns 0 when the
// bank has nothing for this frame, so the caller can fall back.
static u8 fx_baked_draw(u16 frame, s16 fx, s16 fy)
{
    const u8 *t, *src, *base;
    s16 x, y, r;
    u16 w, h, off;
    if (!fxb_bank || frame >= fxb_frames || !fxb_parts) return 0;
    {   // which part holds this frame, and its index inside it
        u8 p = 0;
        while (p + 1 < fxb_parts && frame >= fxb_first[p + 1]) p++;
        base = fxb_part[p];
        frame = (u16)(frame - fxb_first[p]);
        if (frame >= RD16(base, 2)) return 0;
    }
    t = base + 8 + 8 * frame;
    w = t[4]; h = t[5];
    if (!w || !h) return 1;                       /* une image vide, mais jouee */
    x = (s16)(((s16)((u16)t[0] << 8 | t[1])) + fx);
    y = (s16)(((s16)((u16)t[2] << 8 | t[3])) + fy);
    off = (u16)((u16)t[6] << 8 | t[7]);
    src = base + 8 + 8 * RD16(base, 2) + off;
    /* L'octet le PLUS PROCHE, pas celui du dessous : un simple `&= ~7` arrondit
       toujours vers la gauche et decale l'effet de 3,5 px en moyenne, ce qui se
       voit tout de suite sur une cible large de 16 px. */
    x = (s16)((x + 4) & ~7);
    for (r = 0; r < (s16)h; r++) {
        s16 py = (s16)(y + r);
        u16 c, first = src[0], n = src[1];
        const u8 *sl = src + 2, *sm = sl + n, *sr = sm + n;
        src += 2 + 3 * n;
        if (py < 0 || py >= RT_DRAW_ROWS || !n) continue;
        {
            u8 *dl = (u8 *)rt_light + (u16)py * RT_PBYTES + (x >> 3) + first;
            u8 *dd = (u8 *)rt_dark + (u16)py * RT_PBYTES + (x >> 3) + first;
            for (c = 0; c < n; c++) {
                s16 px = (s16)(x + 8 * (s16)(first + c));
                u8 m, rim, white, black, l, d;
                if (px < 0 || px >= RT_W) continue;
                m = sm[c];
                l = (u8)((dl[c] & m) | (sl[c] & (u8)~m));
                d = (u8)(dd[c] & m);       /* le plan dark est nul la ou on dessine */
                rim = sr[c];
                if (rim) {                 /* le contour, oppose a ce qu'il couvre */
                    white = (u8)(rim & d);
                    black = (u8)(rim & ~d);
                    l = (u8)((l & (u8)~white) | black);
                    d = (u8)((d & (u8)~white) | black);
                }
                dl[c] = l; dd[c] = d;
            }
        }
    }
    return 1;
}
#endif  /* FFT_FX_BANKS: fx_baked_draw */
