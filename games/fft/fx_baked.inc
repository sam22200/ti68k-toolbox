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
    if (!p && name[0]) {
        // The campaign ships the banks by the hundred, `ffeb3` for every ffe3NN
        // (tools/effect_group.py): a variable costs ~47 bytes of the battle's RAM.
        char g[6];
        u16 k = (u16)((u8)(name[4] - '0') * 10 + (u8)(name[5] - '0')), i, at = 0;
        g[0] = g[1] = 'f'; g[2] = 'e'; g[3] = 'b'; g[4] = name[3]; g[5] = 0;
        p = resource_file(g, &n);
        if (!p || n < 6) return;
        for (i = 0; i < RD16(p, 2); i++) if (RD16(p + 6, 2 * i) == k) at = RD16(p + 8, 2 * i);
        if (!at || at >= n) return;
        p += at; n = (u16)(n - at);
    }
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
    // NO RAW FFX4 READER. `effect_export.py` packs every bank, one part or
    // several (2026-12-02), so a raw image can no longer reach the calculator
    // and reading one in place was costing resident bytes the layer has none of.
#else
    (void)n;
#endif
}

// THE SCRATCH POOL: the blocks that lie idle for exactly as long as a wash.
//
//   comp_block  9,512   monster bodies, cold save reads -- FIRST, see below
//   navbuf      3,000   pathfinding -- no AI and no movement during an action
//
// TWO BLOCKS, AND THE EXPORTER MUST BE TOLD THE SAME TWO. The pose cache's tail
// and the module zone were lent until 2026-12-02; they are not any more
// (FXP_MAX 2), and campaign/Makefile's `FX_POOL` has to quote exactly these
// sizes. It quoted the old four for a while, so the exporter split every bank
// into three or four parts and `fx_baked_open` refused all nine at `fxb_parts >
// FXP_MAX`: the effects shipped and drew nothing.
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
#endif
    /* Blocks 2 and 3 are not lent any more (fx_play.inc: FXP_MAX 2). */
#if defined(FFT_MODULES) || defined(FFT_MODULE)
    // FFT_MODULE too: the image this code now lives in is not the core, and
    // without it the switch below handed back the PC's static arrays.
    switch (i) {
    case 0:  *blk = FXP_COMP;           *cap = FFT_CORE_COMPANION_MAX; return;
#ifdef FFT_FX_BANKS
    case 1:  *blk = FXP_NAVBUF;         *cap = FXP_NAVCAP; return;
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
    //
    // Block 1 IS the live `navbuf` here too, not a static of its own: a static
    // hid both of the bugs that buffer has caused -- a map too small for the
    // part (QA.md B10) and the terrain graph it holds left for dead after the
    // wash (QA.md B11). `check_fx_navbuf.c` builds the PC with banks for that.
    {
        static u8 pc0[FFT_CORE_COMPANION_MAX];
        switch (i) {
        case 0:  *blk = pc0; *cap = (u16)sizeof pc0; return;
#ifdef FFT_FX_BANKS
        case 1:  *blk = FXP_NAVBUF; *cap = FXP_NAVCAP; return;
#endif
        default: *blk = RT_NULL; *cap = 0; return;
        }
    }
#endif
}

#ifdef FFT_FX_BANKS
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
    // budget. Block 0 is the big one and a program has no other part to place.
    if (fxb_packed) {
        u8 *blk = RT_NULL;
        u16 cap = 0, raw = (u16)((u16)fxb_packed[0] << 8 | fxb_packed[1]);
        // BLOCK 0 AND NOT BLOCK 3. Block 3 is the execution zone, and since the
        // shapes moved out of the resident the zone is where they RUN for the
        // whole of a wash (fft.c: fx_zone_image). Unpacking a program over them
        // would be jumping into its own data on the next frame. Block 0 is the
        // companion's, 9,512 bytes against a program's 9,510 ceiling, and a
        // program borrows nothing else.
        fx_pool_block(0, &blk, &cap);
        if (blk && raw && raw <= cap) {
            FXP_UNPACK(fxb_packed + 2, blk);
            fxb_prog = blk;
            fxb_prog_size = raw;
        }
        return;                         /* a program has no bank to borrow for */
    }
#ifndef FFT_FX_BANKS
    return;                             /* the nine decoded banks are gone: see below */
#else
    if (fxb_bank) {                     /* block 0 was lost to the companion (FX_LOST): again */
        FXP_UNPACK(fxb_file + 10 + 6 * fxb_parts, fxb_part[0]);
        return;
    }
    if (!fxb_file || !fxb_parts) return;
    meta = fxb_file + 10;
    stream = meta + 6 * fxb_parts;
    for (i = 0; i < fxb_parts; i++) {
        u16 raw = RD16(meta, 3 * i + 1), pk = RD16(meta, 3 * i + 2), cap = 0;
        u8 *blk = RT_NULL;
        fx_pool_block(i, &blk, &cap);
        if (!blk || raw > cap) {
            fxb_frames = 0; fxb_parts = 0; return; }

        // The zone is NOT lent any more, so the image it runs stays installed
        // for the whole wash and `mod_id` keeps its meaning.
        FXP_UNPACK(stream, blk);
        // Block 1 is `navbuf`, and `navbuf` holds the terrain graph (`W->eg`,
        // `W->via`). Unpacked over, it left `edge_sig` and `ej` naming a graph
        // that was no longer there, and every reach after the wash spread over
        // garbage: Ramza down to two tiles, a roof tile every unit could reach,
        // the AI stalled (QA.md B11). Forget it the moment it is gone; nothing
        // moves during a wash, then the AI rebuilds it in slices
        // (`movement_poll`) and the player's Move at its opening.
        if (i) { W->ej = 255; W->edge_sig = 0; W->edge_phase = 0; }
        fxb_part[i] = blk;
        fxb_first[i] = RD16(meta, 3 * i);
        stream += pk;
    }
    fxb_bank = fxb_part[0];
    fxb_borrowed = 1;
#if defined(FFT_MEASURE) && defined(RT_CYCLES)
    frame_stall = 1;                    /* a known stall, like the camera rotation */
#endif
#endif
}

// The pose cache is no longer lent (fx_play.inc: FXP_MAX 2), so there is
// nothing to pack down before a wash and nothing to hand back after one.

static void fx_bank_return(void)
{
    if (fxb_packed) { fxb_prog = RT_NULL; fxb_prog_size = 0; }
    if (!fxb_borrowed) return;
    fxb_borrowed = 0;
#ifdef FFT_FX_BANKS
    fxb_bank = RT_NULL;
    // `fxb_parts` is NOT cleared: it describes the FILE, which stays resolved
    // (`fxb_resolved`, `fxb_for`) and is not opened again while the same ability
    // comes back. Cleared here, the next cast of that ability found no part to
    // borrow and drew nothing -- Gafgarion's second Night Sword (QA.md B13).
    // `fxb_bank` is what says the pictures are there, and it is gone.
#endif
#if defined(FFT_MODULES)
    // `mod_id` is NOT cleared any more: the zone is not lent (FXP_MAX 2), so
    // the image that ran the wash is still the image the zone holds, and
    // clearing it bought a 48,612-cycle reinstall and nothing else. The
    // companion's block IS overwritten -- it is pool block 0 -- so `comp_id`
    // still has to say so. The shipped build does the same through
    // `fx_pool_dropped()`, which is why both say it in one place each.
    comp_id = 0; comp_ctx = RT_NULL;
#endif
}

// THE BLIT LIVES IN THE DRAWING HALF (fx_play.inc, `fx_bank_blit`).
//
// It is 492 bytes of pure pixel work reached from one place, which is the
// definition of what belongs in MOD_FX, and leaving it resident is what kept
// the banks out: 65,842 with it, 328 over the AMS limit. The schedule still
// picks the part and the image index -- a compare and a subtract -- and hands
// the part's base over in `FxArgs`.

