// Combat-effect presentation: step 2 of campaign/COMBAT_FX.md -- the schedule, the single
// impact and the reusable primitives. It draws; it decides nothing.
//
// The spec asks for an effect scheduler and a result applied exactly once. The engine
// already has both, so this binds to them instead of adding a second clock:
//
//   spec phase      engine            what happens here
//   anticipation    act_t < ACT_WIND  nothing yet
//   focus           ACT_WIND          dim, the caster stays bright
//   animation       ACT_BLOW          dim, the target stays bright, the primitive plays
//   impact          ACT_HIT           the flash; the combat core applies the result here
//   result/return   ACT_END           dimming off, the picture returns by itself
//
// The single impact needs no work: the result is applied by the combat core at ACT_HIT and
// nothing below reads or writes HP, MP, CT or the RNG. Skipping or speeding the animation
// moves act_t, not the result -- which is what the spec's acceptance test asks for, and
// what check_combat_fx.c proves.
//
// Every primitive is a pure function of act_t and two screen points, so there is no effect
// state at all: nothing in Work, nothing allocated, nothing to reset, and the PC and the
// 68000 compute the same picture. That matters more than it looks: Work cannot grow without
// invalidating every built module image (MOD_SIG, see COMBAT_FX.md).

// RECORDING WHAT THE PRIMITIVE DRAWS, so that it can be replayed as data.
//
// The per-effect logic -- the phases, the ramps, the hashes, the constants --
// is 7,997 bytes of the battle resident for two effects, and the resident is
// the one hard AMS limit. Thirty generator families are waiting behind these
// two, so that number is the wall.
//
// It does not have to be code. Everything the logic decides is a FUNCTION OF
// THE TICK, so it can be decided once, offline, and stored: per tick, the list
// of drawing calls with their arguments resolved. The engine then keeps the
// drawing routines -- which are shared and do not grow -- and replays a list.
//
// And the list is not rewritten by hand in Python, which would be a second
// implementation and a second set of bugs. It is RECORDED FROM THIS ONE: with
// `FFT_FX_RECORD` the primitives draw exactly as they always did and log every
// call, and what comes out replays bit for bit by construction. The checksums
// are the proof: Meteor 296A, Holy 1261.
#ifdef FFT_FX_RECORD
#include <stdio.h>
unsigned fx_rec_tick;
static void fx_rec(const char *op,int a,int b,int c,int d,int e,int f,int g);
static FILE *fx_rec_out;
static void fx_rec(const char *op, int a, int b, int c, int d, int e, int f, int g)
{
    if (!fx_rec_out) {
        const char *p = getenv("FFT_FX_RECORD");
        fx_rec_out = fopen(p ? p : "fx_record.txt", "w");
        if (!fx_rec_out) return;
    }
    fprintf(fx_rec_out, "%u %s %d %d %d %d %d %d %d\n", fx_rec_tick, op, a, b, c, d, e, f, g);
    fflush(fx_rec_out);
}
#define FXR(op, a, b, c, d, e, f, g) \
    fx_rec(op, (int)(a), (int)(b), (int)(c), (int)(d), (int)(e), (int)(f), (int)(g))
#else
#define FXR(op, a, b, c, d, e, f, g) ((void)0)
#endif

#define FX_FLASH 4                      // frames of impact flash from ACT_HIT

// The table's primitives. Named here because both halves read them: the table
// itself is resident and `fx_draw`, which dispatches on it, is in the image.
enum { FXP_NONE, FXP_RING, FXP_SLASH, FXP_BURST, FXP_BEAM, FXP_COLUMN, FXP_MOTES, FXP_SPIKE };

// The few shape measurements the SCHEDULE also reads: how tall an effect has to
// be before the picture gets out of its way, and the ice spike's phases. Their
// reasoning is with the shapes that draw them, further down.
#define FX_TALL 28                      // above this, the picture gets out of the way
#define FX_SPIKE_H 82                   // 136 * 0.6: the original's height, at last
#define FX_ICE_FALL 5                   // ticks: the blocks close on the target
#define FX_ICE_RISE 4                   // the pillar grows out of it
#define FX_ICE_HOLD 8                   // it stands, shards still falling
#define FX_ICE_GONE 6                   // it thins away

#if FX_DRAW_HALF
// THE THREE MASKS, LOOKED UP AND NOT SHIFTED. A variable shift on the 68000 is
// 6 cycles plus 2 a bit, so `0xFF >> (x & 7)` averages about 20, and a routine
// that derives two of them per row pays 300 cycles a row for arithmetic. Eight
// bytes of table each.
static const u8 fx_lmask[8] = { 0xFF, 0x7F, 0x3F, 0x1F, 0x0F, 0x07, 0x03, 0x01 };
static const u8 fx_rmask[8] = { 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE, 0xFF };
static const u8 fx_pix[8]   = { 0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01 };

// One pixel, white or black, clipped. The plane idiom is draw_glints()'s.
static void fx_dot(s16 x, s16 y, u8 white)
{
    FXR("dot", x, y, white, 0, 0, 0, 0);
    u16 o;
    u8 b;
    if ((u16)y >= RT_H || (u16)x >= RT_W) return;
    o = (u16)(y * RT_PBYTES + (x >> 3));
    b = (u8)(0x80 >> (x & 7));
    if (white) { ((u8 *)rt_light)[o] &= (u8)~b; ((u8 *)rt_dark)[o] &= (u8)~b; }
    else       { ((u8 *)rt_light)[o] |= b;      ((u8 *)rt_dark)[o] |= b; }
}

// A horizontal run, in whole bytes wherever it can. A solid shape filled with fx_dot
// would cost a call per pixel and the layer has 8,910 cycles of margin (COMBAT_FX.md);
// per row this touches one byte per eight pixels instead, on both planes.
static void fx_span(s16 x0, s16 x1, s16 y, u8 white, u8 pat)
{
    u8 *lp, *dp, m0, m1;
    s16 b0, b1;
    if ((u16)y >= RT_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 > RT_W - 1) x1 = RT_W - 1;
    if (x1 < x0) return;
    lp = (u8 *)rt_light + (u16)(y * RT_PBYTES);
    dp = (u8 *)rt_dark + (u16)(y * RT_PBYTES);
    b0 = (s16)(x0 >> 3); b1 = (s16)(x1 >> 3);
    m0 = (u8)((0xFFu >> (x0 & 7)) & pat);
    m1 = (u8)((0xFFu << (7 - (x1 & 7))) & pat);
    if (b0 == b1) {
        u8 m = (u8)(m0 & m1);
        if (white) { lp[b0] &= (u8)~m; dp[b0] &= (u8)~m; }
        else       { lp[b0] |= m;      dp[b0] |= m; }
        return;
    }
    if (white) { lp[b0] &= (u8)~m0; dp[b0] &= (u8)~m0; }
    else       { lp[b0] |= m0;      dp[b0] |= m0; }
    for (b0++; b0 < b1; b0++) {
        if (white) { lp[b0] &= (u8)~pat; dp[b0] &= (u8)~pat; }
        else       { lp[b0] |= pat;      dp[b0] |= pat; }
    }
    if (white) { lp[b1] &= (u8)~m1; dp[b1] &= (u8)~m1; }
    else       { lp[b1] |= m1;      dp[b1] |= m1; }
}

// Night Sword's own shape, read off EFFECT/E173.BIN rather than invented: its frame 0 is
// a 40x136 atlas cell whose quad spans y -26..110 about the anchor -- a tall spike, point
// up, base at the target. At the project's 0.6 sprite scale that is 24x82, which is how
// large it is in the original: about three and a half times a unit's height.
//
// This is a SOLID shape, and that is the whole point. A one-pixel halo around a scatter of
// one-pixel dots is four blacks for one white and reads worse, not better (COMBAT_FX.md);
// around a silhouette it is the project's ordinary visibility rule and it works. The edge
// is drawn black, the body white, the body after the edge so the two never fight.
//
// The half-width accumulates in 8.8 instead of dividing once a row: 82 divisions would
// cost more than the fill itself.
// E173's own height is 136, which is 82 rows at the project's 0.6 sprite scale. The
// budget pays 28 of them at about 1,220 cycles a row: H=32 measures 354,778 and H=36
// measures 359,566, which passes with 434 cycles left -- not a margin, a bet that this
// scenario reaches the worst frame. 28 keeps the margin the layer had before the asm.
// E173's own height is 136, which is 82 rows at the project's 0.6 sprite scale, and 82
// is what it now asks for. An effect taller than FX_TALL does not fit the ordinary
// picture -- about 1,220 cycles a row against a 7,264-cycle margin -- so it earns a
// cut-away instead: the map becomes a flat field, nothing is dimmed (a uniform field has
// nothing to dim) and only the two units the action concerns are drawn. Measured, that
// frees 99,020 cycles, which is what pays for the full height.
//
// The criterion is the effect's own height and not the frame budget. W->left was tried
// and it is NEGATIVE all through this scene, so a budget gate fires always or never; the
// height is a property of what is about to be drawn and it is honest.
#define FX_SPIKE_W 12                   // 40 * 0.6 / 2, its half-width at the base
// It comes down, holds, and thins away -- the three the original shows, in its own
// proportions: the wisp reaches the ground about twelve of its frames after it appears,
// flares, and is gone twelve more later. Twelve of its frames is eight of our ticks.
//
// The thinning is in WIDTH, not in height: at wash+54 the original still has a tall
// column, only a narrower and sparkier one. It does not retract towards the sky.
//
// Eight each, so the three are shifts and not divisions. This runs on every frame of a
// wash and a 32-bit divide would cost about 900 cycles of the 1,220 a row already costs.
// Past the third phase it returns at once: the tail of a long hold then draws nothing,
// where before it paid 28 rows a frame to hold a frozen picture.
// Stasis Sword, read frame by frame off the capture rather than off the atlas picture.
// Bright blue pixels tracked through the wash put the effect in x 83..143, y 0..169 of a
// 256x240 frame -- it starts at the very TOP of the screen, not above the target.
//
//   +24  a faceted shard of ice appears at the top of the screen, point down
//   +28  it falls, elongated
//   +32  it reaches the target AND a pillar of light erupts upward from the target
//   +36  the pillar holds: white at the foot, blue going up, sparks running along it
//   +56  more shards keep falling into it; then it thins away
//
// **There are two movements, not one.** Shards coming down, and a pillar going up. The
// two earlier versions of this each drew one cone: first rising, then -- correcting the
// direction -- falling. Both replaced the whole sequence with half of it, and the second
// lost the pillar, which is the part that carries the effect, to gain the shard.
// The original's bright core is about 20 px of a 256-wide frame, which is 12 of our 160
// -- a half-width of 6, roughly one unit across. FX_SPIKE_W is 12, and at that the foot
// read as a white bar rather than a column.
#define FX_PILLAR_W 6
#define FX_SHARD_H 14
#define FX_SHARD_W 3

// Blocks of ice, converging. This is what E163's animation says and what one shard
// could never say: of its 42 records, 16..24 are the SAME 40x48 cell over nine frames
// with its quad corners shearing and closing in -- x -16..9 down to -2..2 -- and 28..38
// are another doing the same. That convergence is the effect. Around it sit three 16x16
// cells and a handful of 8x8 ones: distinct pieces, not one mass.
//
// `effect_rip.py --frames` printed only the first six records until today, which is why
// three versions of this were built from a seventh of what the disc says.
#define FX_BLOCKS 3
#define FX_FALL_SHIFT 2                 // FX_ICE_FALL - 1 == 4: the convergence is a shift
static const s8 fx_blk[FX_BLOCKS][2] = { { -13, -58 }, { 11, -72 }, { -4, -82 } };

// One block: a solid diamond with its outline. Solid, not dithered -- these read as ice
// only if they have an edge and a body, and they are small enough to pay for it.
static void fx_block(s16 cx, s16 cy, s16 size)
{
    s16 r;
    for (r = (s16)-size; r <= size; r++) {
        s16 y = (s16)(cy + r), w = (s16)(size - (r < 0 ? -r : r));
        if ((u16)y >= RT_H) continue;
        fx_dot((s16)(cx - w - 1), y, 0);
        fx_dot((s16)(cx + w + 1), y, 0);
        fx_span((s16)(cx - w), (s16)(cx + w), y, 1, 0xFFu);
    }
}

// They start spread above the target and close on it: k runs FX_ICE_FALL-1 down to 0, so
// at the last tick every block is on the target and the pillar takes over.
static void fx_blocks(s16 cx, s16 base, u8 t)
{
    u8 i;
    s16 k = (s16)(FX_ICE_FALL - 1 - (s16)t);
    for (i = 0; i < FX_BLOCKS; i++)
        fx_block((s16)(cx + ((fx_blk[i][0] * k) >> FX_FALL_SHIFT)),
                 (s16)(base + ((fx_blk[i][1] * k) >> FX_FALL_SHIFT)), (s16)(4 - i));
}

// The pillar: out of the target and upward, widest at the foot and tapering, solid for
// the first rows and a checkerboard above -- the original is white at the base and blue
// as it climbs, and four greys say that with density. Sparks are a hash of the row and
// the frame, never the RNG: the picture must not consume it.
static void fx_pillar(s16 cx, s16 base, s16 h, s16 wmax, u8 t)
{
    s16 r;
    s32 w8 = (s32)wmax << 8, step = ((s32)wmax << 7) / FX_SPIKE_H;   // tapers to half
    for (r = 0; r < h; r++, w8 -= step) {
        s16 y = (s16)(base - r);
        s16 w = (s16)(w8 >> 8);
        if ((u16)y >= RT_H) break;
        if (w < 1) break;
        fx_dot((s16)(cx - w - 1), y, 0);
        fx_dot((s16)(cx + w + 1), y, 0);
        fx_span((s16)(cx - w), (s16)(cx + w), y, 1,
                r < 5 ? 0xFFu : (u8)((y & 1) ? 0xAAu : 0x55u));      // white at the foot
    }
    {   // Three sparks climbing it. The height they are at is masked, not taken modulo
        // h: a modulo is a division, three of them a frame, and this runs on every frame
        // of a wash. Clamped instead of wrapped, so a spark rests at the top rather than
        // jumping back to the foot.
        u8 i;
        for (i = 0; i < 3; i++) {
            u16 hsh = (u16)(i * 2654U + t * 97U);
            s16 up = (s16)((t * 2 + i * 9) & 31);
            if (up >= h) up = (s16)(h - 1);
            fx_dot((s16)(cx + ((hsh >> 4) & 7) - 3), (s16)(base - up), 1);
        }
    }
}

static void fx_spike(s16 cx, s16 base, u8 t)
{
    // From off the top of the screen down to the target, not from the middle of it: the
    // tip starts at -FX_SHARD_H, so the shard enters the picture rather than appearing
    // in it, and lands ON the target instead of 14 rows under its feet.
    if (t < FX_ICE_FALL) { fx_blocks(cx, base, t); return; }
    t = (u8)(t - FX_ICE_FALL);
    if (t < FX_ICE_RISE) {                       // the pillar grows out of the impact
        fx_pillar(cx, base, (s16)(((s16)(t + 1) * FX_SPIKE_H) >> 2), FX_PILLAR_W, t);
        return;
    }
    t = (u8)(t - FX_ICE_RISE);
    if (t < FX_ICE_HOLD) {                       // it stands, and shards keep coming
        fx_pillar(cx, base, FX_SPIKE_H, FX_PILLAR_W, t);
        // The original keeps dropping shards into the pillar all through the hold. Ours
        // does not: a second shard is 14 more rows on every frame of it, and that measured
        // 377,886 against the 360,000 limit. The pillar is what carries the effect, so the
        // shards are the part that goes.
        return;
    }
    t = (u8)(t - FX_ICE_HOLD);
    if (t < FX_ICE_GONE)                         // it thins away
        fx_pillar(cx, base, FX_SPIKE_H, (s16)((FX_PILLAR_W * (FX_ICE_GONE - t)) / FX_ICE_GONE), t);
}

// Effects are NOT depth tested. seen(), the per-pixel test the water glints use, is
// compiled out when the chapter's water bank is in (FFT_WATER_BANK), so a depth-aware
// dot would do nothing in the configuration that actually ships. Sorting effects behind
// the scenery is left undone rather than half done; campaign/COMBAT_FX.md says so.

// A ground ring: the 2:1 isometric diamond the map's own tiles use, so it sits on the
// ground instead of floating. One division for the whole ring, then 8.8 accumulation.
// Haste, Slow, Protect, Shell, Stop, MBarrier and Cure are all this with another radius
// and cadence, which is why it is the first primitive.
static void fx_ring(s16 cx, s16 cy, s16 r, u8 white)
{
    s16 i, h = (s16)(r >> 1);
    s32 dy, step;
    if (r < 2) return;
    step = ((s32)h << 8) / r;
    for (i = 0, dy = 0; i <= r; i += 2, dy += 2 * step) {
        s16 d = (s16)(h - (s16)(dy >> 8));
        fx_dot((s16)(cx + i), (s16)(cy + d), white); fx_dot((s16)(cx + i), (s16)(cy - d), white);
        fx_dot((s16)(cx - i), (s16)(cy + d), white); fx_dot((s16)(cx - i), (s16)(cy - d), white);
    }
}

// A beam: the whole line from the caster to the target, held while it travels.
static void fx_beam(s16 x0, s16 y0, s16 x1, s16 y1, u8 white)
{
    s16 dx = (s16)(x1 - x0), dy = (s16)(y1 - y0), i;
    for (i = 0; i <= 32; i++)
        fx_dot((s16)(x0 + (s16)(muls16(dx, i) >> 5)), (s16)(y0 + (s16)(muls16(dy, i) >> 5)), white);
}

// A column coming down onto the target: Bolt, Holy and Raise.
static void fx_column(s16 cx, s16 cy, u8 t, u8 white)
{
    s16 y, top = (s16)(cy - 44 + 4 * t);
    if (top < cy - 44) top = (s16)(cy - 44);
    for (y = top; y < cy; y += 2) { fx_dot(cx, y, white); fx_dot((s16)(cx + 1), y, white); }
}

// ------------------------------------------------- FFT's own routine families
//
// A SPINNING STACK OF RINGS. `update_ring_stack_mesh_state` is one routine of
// the thirty FFT's 110 "code" effect files are built from, and on its own it is
// **thirty-one of them** (the decompilation: `sources/fft_decomp/src/effect/`,
// and the census in the fft-assets reference). Holy Explosion, E167, is the
// first one drawn here; Ice 1-4 and four more share the same renderer.
//
// What the original builds, from its own comment and its code: nine lattice
// rows of eight points forty-five degrees apart -- mirrored from two rsin/rcos
// pairs, which is why only two sines are ever taken -- the rows growing in
// radius and in height by per-row steps, 8 x 8 textured quads filled between
// them, the texture scrolling in v, and each row taking its brightness from
// `g_effect_ring_stack_mesh_brightness_table`.
//
// E167's own geometry entry, read off the disc (`tools/effect_mesh.py`):
// radius 16 -> 10 world units, rows 32 units apart collapsing to 0, spin
// 48/4096 of a turn a frame slowing to a stop, anchored on the TARGET, over the
// forty-one frames the timeline gives it. A tall narrow column of light
// standing on the victim with the texture running up it, which the original's
// camera zooms right into.
//
// WHAT SURVIVES AT 160x100, and what does not. Eight quads around a sixteen
// pixel circle are two pixels each: none of the rotation reads, and filling
// sixty-four of them would cost more than the whole layer has. What reads is
// the CYLINDER -- how wide it is, how tall, and the texture travelling up it.
// So the lattice is not computed at all (a cylinder's silhouette is its radius,
// and the radius is the one number the lattice would have given), the quads
// become one span a screen row, and the v scroll becomes the rings themselves:
// dark lines crossing the column and climbing it.
//
// Solid, with a black edge, like `fx_spike` -- the project's visibility rule.
#define RS_W0 8                         /* half-width at the start: radius 16 */
#define RS_W1 5                         /* ...and at the end: radius 10 */
#define RS_RINGS 8                      /* bands between the nine lattice rows */
#define RS_SCROLL 3                     /* rows the texture climbs a tick */
#define RS_TAPER 3                      /* pixels the column narrows going up */

// One row of the column, from plane pointers the caller already walks, masked
// by a pattern. The first version called `fx_span` and `fx_dot` per row and
// measured 140,000 cycles a frame -- a fifth of them were the `y * RT_PBYTES`
// multiplies, three a row. Nothing here multiplies or divides.
// A run of one row at one of the three levels the layer uses, from plane pointers
// the caller already walks, masked by a pattern. Nothing here multiplies: the first
// version called `fx_span` and `fx_dot` per row and a fifth of its 140,000 cycles a
// frame were the `y * RT_PBYTES`, three a row.
//
// Three levels and not two, since the sky is white (fx_focus.inc): a white beam on a
// white sky is a pair of black lines with nothing between them, which is what the
// first one drew. Light grey carries the body and white is kept for its core.
enum { RS_WHITE, RS_LIGHT, RS_BLACK, RS_BEAM, RS_PILLAR, RS_DARK };
// `s0`/`s1` are the SPAN's end bytes and `m0`/`m1` the pattern inside them. The
// first version folded the pattern in from the start, which is right for the
// three levels that only paint where the pattern falls and wrong for RS_BEAM,
// whose body is the whole span: its `w0 = m0 & pat` then came out equal to the
// body itself and the two end bytes were painted WHITE instead of grey. Nobody
// saw it on the ring stack, whose column is two bytes wide and whose error was
// therefore its outermost pixel -- but a five-pixel beam lives entirely in one
// byte, so it was the whole beam, and Holy drew as two black lines with the
// white sky showing between them.
static void fx_rs_row(u8 *lp, u8 *dp, s16 x0, s16 x1, u8 level, u8 pat)
{
    u8 m0, m1, s0, s1;
    s16 b0, b1;
    if (x0 < 0) x0 = 0;
    if (x1 > RT_W - 1) x1 = RT_W - 1;
    if (x1 < x0) return;
    b0 = (s16)(x0 >> 3); b1 = (s16)(x1 >> 3);
    s0 = (u8)(0xFFu >> (x0 & 7));
    s1 = (u8)(0xFFu << (7 - (x1 & 7)));
    if (b0 == b1) { s0 &= s1; s1 = 0; }
    m0 = (u8)(s0 & pat); m1 = (u8)(s1 & pat);
    if (level == RS_WHITE) {
        lp[b0] &= (u8)~m0; dp[b0] &= (u8)~m0;
        while (++b0 < b1) { lp[b0] &= (u8)~pat; dp[b0] &= (u8)~pat; }
        if (m1) { lp[b1] &= (u8)~m1; dp[b1] &= (u8)~m1; }
    } else if (level == RS_BLACK) {
        lp[b0] |= m0; dp[b0] |= m0;
        while (++b0 < b1) { lp[b0] |= pat; dp[b0] |= pat; }
        if (m1) { lp[b1] |= m1; dp[b1] |= m1; }
    } else if (level == RS_LIGHT) {           /* light grey: light set, dark clear */
        lp[b0] |= m0; dp[b0] &= (u8)~m0;
        while (++b0 < b1) { lp[b0] |= pat; dp[b0] &= (u8)~pat; }
        if (m1) { lp[b1] |= m1; dp[b1] &= (u8)~m1; }
    } else if (level == RS_PILLAR) {
        // RS_PILLAR: the body WHITE and BLACK where the pattern falls -- a lit
        // column seen as the original draws it, white with dark seams running
        // down it. One pass: clear the span, then set the pattern inside it.
        lp[b0] = (u8)((lp[b0] & ~s0) | m0); dp[b0] = (u8)((dp[b0] & ~s0) | m0);
        while (++b0 < b1) { lp[b0] = pat; dp[b0] = pat; }
        if (s1) { lp[b1] = (u8)((lp[b1] & ~s1) | m1); dp[b1] = (u8)((dp[b1] & ~s1) | m1); }
    } else {
        // RS_BEAM: the body light grey and WHITE where the pattern falls, in one
        // pass. Two passes -- a grey span then a white one -- measured 43,522
        // cycles a frame more than one, which is 450 a row for a second call on
        // a column ninety rows tall. Four byte operations beat a second call.
        lp[b0] = (u8)((lp[b0] | s0) & ~m0); dp[b0] &= (u8)~s0;
        while (++b0 < b1) { lp[b0] = (u8)((lp[b0] | 0xFFu) & ~pat); dp[b0] = 0; }
        if (s1) { lp[b1] = (u8)((lp[b1] | s1) & ~m1); dp[b1] &= (u8)~s1; }
    }
}

// IT COMES DOWN, it does not grow up. Measured frame by frame off E167's own
// render, in pixels about the victim's feet at TI_SCALE:
//
//   frame 29   top -121   bottom -39      the beam hangs in the sky
//   frame 34   top -121   bottom   0      its foot reaches her
//   frame 41   top -121   bottom  -3      it holds
//   frame 57   top -120   bottom -27      it lifts away
//   width      16 -> 14 -> 12 -> 10       it narrows throughout
//
// The TOP never moves. The first version grew a column out of the ground, which
// is the effect played backwards.
#define RS_TOP 121                      /* where it hangs: above the camera's own reach */
#define RS_FOOT0 39                     /* how far above her feet it starts */
#define RS_LIFT 45                      /* ...and how far it has risen by the end */
#define RS_FALL 6                       /* per cent of the window it enters over */
#define RS_REACH 18                     /* ...then comes down */
#define RS_HOLD 36                      /* ...and stays */
#define RS_THIN 80                      /* past this it narrows away to nothing */

// ...and the flare where it lands, the brightest thing the original shows.
static void fx_flare_run(s16 cx, s16 cy, s16 r)
{
    s16 i;
    if (r <= 0) return;
    FXR("flare", cx, cy, r, 0, 0, 0, 0);
    for (i = (s16)(-(r >> 1)); i <= (r >> 1); i++) {
        s16 hw2 = (s16)(r - (i < 0 ? -i : i) * 2);
        if (hw2 > 0) fx_span((s16)(cx - hw2), (s16)(cx + hw2), (s16)(cy + i), 1, 0xFF);
    }
}

// The ring stack's beam, as a routine so a recorded program can ask for it in
// ONE op instead of a hundred rows a tick. Same reasoning as Holy's pillar:
// what the effect is made of is a shape, not a list of rows.
static void fx_beam_run(s16 cx, s16 y0, s16 y1, s16 w, u8 pat)
{
    u8 *lp, *dp;
    s16 y;
    if (y0 < 0) y0 = 0;
    if (y1 >= RT_H) y1 = RT_H - 1;
    if (y1 < y0 || w < 1) return;
    FXR("beam", cx, y0, y1, w, pat, 0, 0);
    lp = (u8 *)rt_light + (u16)(y0 * RT_PBYTES);
    dp = (u8 *)rt_dark + (u16)(y0 * RT_PBYTES);
    for (y = y0; y <= y1; y++, lp += RT_PBYTES, dp += RT_PBYTES) {
        s16 xl = (s16)(cx - w - 1), xr = (s16)(cx + w + 1);
        fx_rs_row(lp, dp, (s16)(cx - w), (s16)(cx + w), RS_BEAM, pat);
        if ((u16)xl < RT_W) { u8 b = (u8)(0x80u >> (xl & 7));
                              lp[xl >> 3] |= b; dp[xl >> 3] |= b; }
        if ((u16)xr < RT_W) { u8 b = (u8)(0x80u >> (xr & 7));
                              lp[xr >> 3] |= b; dp[xr >> 3] |= b; }
    }
}

// THE PRIMITIVES ARE THE RECORDER, NOT THE GAME.
//
// All three are now recorded programs in `ffex` (A1D3, 1261, 296A, bit for
// bit), so the shipped build has no use for them: what draws is `fx_program`
// walking a list, and the drawing routines it calls are shared. They stay in
// the source because they are what a recording is MADE from -- change the look
// of an effect, build with `-DFFT_FX_PRIMITIVES -DFFT_FX_RECORD`, re-record,
// repack -- and out of the build because the resident is the one hard AMS
// limit and this is the whole reason the transformation was done.
#ifdef FFT_FX_PRIMITIVES
static void fx_ringstack(s16 cx, s16 cy, u8 t, u8 n, u8 head)
{
    u8 *lp, *dp, pat;
    s16 y, y0, y1, w;
    s32 w8, dw8;
    u16 q;
    (void)head;                         /* the index's head frames the CAMERA, not this */
    if (!t || t > n || !n) return;
    q = (u16)((u16)(t * 100U) / n);
    // IT ENTERS FROM THE TOP, it does not blink into place. The source's own first
    // frame already spans -121..-39, which on a screen that shows 96 of those rows
    // is most of the picture arriving in one frame -- and over a scene that dims on
    // the same frame it read as a flash and a double. Six per cent of the window,
    // two ticks, is enough to see it fall.
    y0 = (s16)(cy - RS_TOP);
    y1 = (s16)(cy - (q < RS_FALL
                     ? (s16)(RS_TOP - (s16)((u16)((RS_TOP - RS_FOOT0) * q) / RS_FALL))
                     : q < RS_REACH
                     ? (s16)(RS_FOOT0 - (s16)((u16)(RS_FOOT0 * (u16)(q - RS_FALL))
                                              / (RS_REACH - RS_FALL)))
                     : q < RS_HOLD ? 0
                     : (s16)((u16)(RS_LIFT * (u16)(q - RS_HOLD)) / (100 - RS_HOLD))));
    if (y1 <= y0) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= RT_H) y1 = RT_H - 1;
    if (y1 < y0) return;
    // Eight quads around a sixteen-pixel circle are two pixels each, so what a
    // spin shows is not rotation but the SEAMS between the segments travelling
    // sideways. A pattern byte rotated a step a tick is exactly that, and it
    // costs nothing: `fx_rs_row` masks with it. Horizontal rings were the first
    // reading and they drew a ladder.
    pat = (u8)(0xBDu);                  /* 10111101: the white, two grey seams in eight */
    {
        u8 k = (u8)(t & 7);
        pat = (u8)((pat << k) | (pat >> (8 - k)));
    }
    // It narrows from eight to five, the original's 16 -> 10 across, and over the
    // last fifth it thins away to nothing so the beam LEAVES instead of being cut.
    dw8 = ((s32)3 << 8) / (n ? n : 1);
    w8 = ((s32)8 << 8) - dw8 * t;
    w = (s16)(w8 >> 8);
    if (w < 2) w = 2;
    if (q >= RS_THIN) {
        w = (s16)(((s32)w * (s16)(100 - q)) / (100 - RS_THIN));
        if (w < 1) return;
    }
    fx_beam_run(cx, y0, y1, w, pat);
    // The flare where it lands, which is the brightest thing the original shows.
    if (q >= RS_REACH && q < RS_HOLD + 20) fx_flare_run(cx, cy, (s16)(w + 4));
}
#endif  /* FFT_FX_PRIMITIVES */

// ------------------------------------------------- Holy, and Meteor: DRAWN
//
// Neither can be a bank, and §0b of `effect-to-ti.md` says why with numbers:
//
//     Holy    boite 125x143   128 px au-dessus des pieds   16 images sur 77
//     Meteor  boite  34x115   167 px                       echelle 0.080
//
// Holy is 128 px above the feet where the camera reaches 82, and sixteen
// images of its seventy-seven survive the pool; Meteor's own file asks for the
// view to be halved and pans 593 px into the sky to follow the rock down.
//
// WHAT THEY LOOK LIKE IS NOT A GUESS. It was composed, looked at and accepted
// before either was coded (`x/fx-review/holy-procedural.gif` and
// `meteor-procedural.gif`): the decoded effect in four greys over the real
// board, with its one big blob replaced by a drawn shape. These two draw that
// shape, and nothing else is invented.
//
//   Holy    a WIDE column -- about 23 px across, white with dark seams running
//           down it -- that comes down out of the sky onto the target, and
//           then a clean white dome that opens over the map.
//   Meteor  a lit rock falls across the picture, and the impact opens the same
//           dome with its edge DENTED: a cloud, not a lens.
//
// The first version drew neither: it washed the whole screen white through a
// dither ladder. A flat wash has no edge and no centre, and it read as the
// screen blanking.
//
// And the original, filmed in a real battle at Gariland (`effect_film_ps1.py
// 0x0a 15` and `0x0c 12`): Holy drops the scene to 27.7 of 52.6 before its
// column arrives, Meteor to 4.8 of 52.9 -- the map is simply gone -- and both
// end with the frame far brighter than it started.

// One solid row at one of three levels, in longs where it can be, for the
// shapes that are small enough to afford a call: `fx_span` walks the middle a
// byte at a time because it also carries a pattern. The rows are 30 bytes
// apart so every other one starts two bytes off a long boundary: legal on the
// 68000, where only an ODD address faults.
static void fx_wide_row(u8 *lp, u8 *dp, s16 x0, s16 x1, u8 level)
{
    s16 b0, b1, b;
    u8 m0, m1, lb, db;
    u32 lv, dv;
    if (x0 < 0) x0 = 0;
    if (x1 > RT_W - 1) x1 = RT_W - 1;
    if (x1 < x0) return;
    b0 = (s16)(x0 >> 3); b1 = (s16)(x1 >> 3);
    m0 = fx_lmask[x0 & 7]; m1 = fx_rmask[x1 & 7];
    if (b0 == b1) {
        u8 m = (u8)(m0 & m1);
        if (level == RS_WHITE)      { lp[b0] &= (u8)~m; dp[b0] &= (u8)~m; }
        else if (level == RS_LIGHT) { lp[b0] |= m;      dp[b0] &= (u8)~m; }
        else if (level == RS_DARK)  { lp[b0] &= (u8)~m; dp[b0] |= m;      }
        else                        { lp[b0] |= m;      dp[b0] |= m; }
        return;
    }
    if (level == RS_WHITE) {
        lp[b0] &= (u8)~m0; dp[b0] &= (u8)~m0; lp[b1] &= (u8)~m1; dp[b1] &= (u8)~m1;
    } else if (level == RS_LIGHT) {
        lp[b0] |= m0; dp[b0] &= (u8)~m0; lp[b1] |= m1; dp[b1] &= (u8)~m1;
    } else if (level == RS_DARK) {
        lp[b0] &= (u8)~m0; dp[b0] |= m0; lp[b1] &= (u8)~m1; dp[b1] |= m1;
    } else {
        lp[b0] |= m0; dp[b0] |= m0; lp[b1] |= m1; dp[b1] |= m1;
    }
    lv = (level == RS_WHITE || level == RS_DARK) ? 0UL : 0xFFFFFFFFUL;
    dv = (level == RS_BLACK || level == RS_DARK) ? 0xFFFFFFFFUL : 0UL;
    lb = (u8)lv; db = (u8)dv;
    // Aligned to an EVEN byte and no further: walking up to a multiple of four
    // cost three byte writes a plane for nothing, and a long inside a 30-byte
    // row is never reliably long-aligned anyway.
    b = (s16)(b0 + 1);
    if (b < b1 && (b & 1)) { lp[b] = lb; dp[b] = db; b++; }
    while (b + 4 <= b1) {
        *(u32 *)(void *)(lp + b) = lv; *(u32 *)(void *)(dp + b) = dv;
        b = (s16)(b + 4);
    }
    while (b < b1) { lp[b] = lb; dp[b] = db; b++; }
}

// A filled circle, ROW BY ROW: the midpoint walk written along the rows
// instead of around the rim, so `x*x` and `dy*dy` are carried and stepped by
// their own odd numbers and there is neither a square root nor a multiply.
// Small shapes only -- the rock, its embers -- which is why it may call
// `fx_wide_row` per row where the blast cannot.
#define FX_DISC_MAX 127                 /* so r*r*2 stays inside a signed 16-bit word */
static void fx_disc(s16 cx, s16 cy, s16 r, u8 level, u8 edge)
{
    FXR("disc", cx, cy, r, level, edge, 0, 0);
    u8 *lt, *dt, *lb, *db;
    s16 r2, x2, dy2, x, dy, yt, yb;
    if (r <= 0) return;
    if (r > FX_DISC_MAX) r = FX_DISC_MAX;
    if (cy - r >= RT_H || cy + r < 0 || cx - r >= RT_W || cx + r < 0) return;
    // ONE multiply, for the first row; the two walks then step by RT_PBYTES.
    // SIGNED, and a long: Meteor's rock enters thirty rows above the screen, so
    // `cy` is negative here and `(u16)(cy * RT_PBYTES)` wrapped to an enormous
    // offset -- the walk then stepped down into the plane from a base pointing
    // nowhere. SIGSEGV on the PC, and worse on the calculator.
    yt = yb = cy;
    lt = lb = (u8 *)rt_light + (s32)cy * RT_PBYTES;
    dt = db = (u8 *)rt_dark + (s32)cy * RT_PBYTES;
    r2 = (s16)(r * r); x = r; x2 = r2; dy2 = 0;
    for (dy = 0; dy <= r; dy++) {
        while (x > 0 && (s16)(x2 + dy2) > r2) { x2 = (s16)(x2 - (2 * x - 1)); x--; }
        if ((u16)yt < RT_H) {
            fx_wide_row(lt, dt, (s16)(cx - x), (s16)(cx + x), level);
            if (edge) {
                s16 a = (s16)(cx - x - 1), z = (s16)(cx + x + 1);
                if ((u16)a < RT_W) { u8 e = fx_pix[a & 7]; lt[a >> 3] |= e; dt[a >> 3] |= e; }
                if ((u16)z < RT_W) { u8 e = fx_pix[z & 7]; lt[z >> 3] |= e; dt[z >> 3] |= e; }
            }
        }
        if (dy && (u16)yb < RT_H) {
            fx_wide_row(lb, db, (s16)(cx - x), (s16)(cx + x), level);
            if (edge) {
                s16 a = (s16)(cx - x - 1), z = (s16)(cx + x + 1);
                if ((u16)a < RT_W) { u8 e = fx_pix[a & 7]; lb[a >> 3] |= e; db[a >> 3] |= e; }
                if ((u16)z < RT_W) { u8 e = fx_pix[z & 7]; lb[z >> 3] |= e; db[z >> 3] |= e; }
            }
        }
        dy2 = (s16)(dy2 + 2 * dy + 1);
        if (dy2 > r2) break;            /* past the rim: nothing left to fill */
        yt--; lt -= RT_PBYTES; dt -= RT_PBYTES;
        yb++; lb += RT_PBYTES; db += RT_PBYTES;
        if (yt < 0 && yb >= RT_H) break;
    }
}

// THE BLAST, ROW BY ROW, AND EVERY ROW INLINE. This is the one place in the
// layer where a function call a row cannot be afforded: the shape covers a
// hundred rows, and the same four thousand bytes that a flat screen wash
// writes for 14,000 cycles cost 100,000 through `fx_wide_row` -- 86,000 of
// pure per-row overhead, arguments, re-derived masks and four calls. Written
// out here, with the plane pointers walked and the masks looked up, it comes
// back down to the traffic.
//
// The half-width is the circle walk of radius `ry` scaled by `rx / ry` in
// 128ths: one `mulu` a row, no divide and no square root. Everything stays
// inside sixteen bits -- 127 by 204 is 25,908 -- so none of it calls
// `__mulsi3`. `lumpy` dents the half-width from a short table so the shape is
// a cloud and not a lens, which is the one visible difference between Meteor's
// blast and Holy's dome, and it is free.
//
// Three levels, as the accepted films have them: a WHITE body, a grey shoulder
// at each end -- the end bytes of the run, which were going to be written
// anyway -- and one black pixel just outside, which is the project's own
// visibility rule.
#define FX_RIM 3                        /* the grey band inside the outline */

// A short run of light grey, clipped, through row pointers the caller walks.
// Short on purpose -- the blast's shoulders are three pixels -- so it never
// needs the long path and is a handful of masked bytes.
static void fx_grey_run(u8 *lp, u8 *dp, s16 x0, s16 x1)
{
    s16 b0, b1;
    u8 m0, m1;
    if (x0 < 0) x0 = 0;
    if (x1 > RT_W - 1) x1 = RT_W - 1;
    if (x1 < x0) return;
    b0 = (s16)(x0 >> 3); b1 = (s16)(x1 >> 3);
    m0 = fx_lmask[x0 & 7]; m1 = fx_rmask[x1 & 7];
    if (b0 == b1) { u8 m = (u8)(m0 & m1); lp[b0] |= m; dp[b0] &= (u8)~m; return; }
    lp[b0] |= m0; dp[b0] &= (u8)~m0;
    while (++b0 < b1) { lp[b0] = 0xFF; dp[b0] = 0; }
    lp[b1] |= m1; dp[b1] &= (u8)~m1;
}

static void fx_blob(s16 cx, s16 cy, s16 rx, s16 ry, u8 lumpy)
{
    FXR("blob", cx, cy, rx, ry, lumpy, 0, 0);
    static const u8 wob[8] = { 128, 141, 118, 134, 112, 137, 123, 130 };
    u8 *lt, *dt, *lb, *db;
    s16 r2, x2, dy2, x, dy, yt, yb, kx;
    if (rx <= 0 || ry <= 0) return;
    if (ry > FX_DISC_MAX) ry = FX_DISC_MAX;
    if (cy - ry >= RT_H || cy + ry < 0) return;
    kx = (s16)(((u16)rx << 7) / (u16)ry);
    yt = yb = cy;
    lt = lb = (u8 *)rt_light + (s32)cy * RT_PBYTES;
    dt = db = (u8 *)rt_dark + (s32)cy * RT_PBYTES;
    r2 = (s16)(ry * ry); x = ry; x2 = r2; dy2 = 0;
    for (dy = 0; dy <= ry; dy++) {
        s16 h, x0, x1, pass;
        u8 cap;
        while (x > 0 && (s16)(x2 + dy2) > r2) { x2 = (s16)(x2 - (2 * x - 1)); x--; }
        h = (s16)(((u16)x * (u16)kx) >> 7);
        if (lumpy) h = (s16)(((u16)h * wob[(u8)((u16)dy + lumpy) & 15]) >> 7);
        x0 = (s16)(cx - h); x1 = (s16)(cx + h);
        cap = (u8)(dy > (s16)(ry - FX_RIM));            /* the top and bottom band */
        for (pass = 0; pass < 2; pass++) {
            u8 *lp, *dp;
            s16 y, a, z, b0, b1, b;
            u8 m0, m1;
            if (pass && !dy) break;                     /* the centre row, once */
            y = pass ? yb : yt;
            if ((u16)y >= RT_H) continue;
            lp = pass ? lb : lt; dp = pass ? db : dt;
            a = (s16)(x0 - 1); z = (s16)(x1 + 1);
            if ((u16)a < RT_W) { u8 e = fx_pix[a & 7]; lp[a >> 3] |= e; dp[a >> 3] |= e; }
            if ((u16)z < RT_W) { u8 e = fx_pix[z & 7]; lp[z >> 3] |= e; dp[z >> 3] |= e; }
            a = x0 < 0 ? 0 : x0;
            z = x1 > RT_W - 1 ? RT_W - 1 : x1;
            if (z < a) continue;
            // A BAND OF GREY ALL THE WAY ROUND, not whatever byte the run
            // happened to end on. The accepted film's dome has an even
            // shoulder three pixels wide; the end-byte trick gave one to eight
            // depending on alignment and that read as a ragged edge. The top
            // and bottom rows are grey all through. On a row wider than the
            // screen both ends are off it, so this costs nothing where the
            // shape is at its biggest.
            if (cap || z - a < 2 * FX_RIM) { fx_grey_run(lp, dp, a, z); continue; }
            // The shoulder is written PIXEL BY PIXEL, beside the outline that
            // was just written the same way. Two short `fx_grey_run` calls a
            // row did the same thing and cost 90,000 cycles a frame: at three
            // pixels a side the masks and the call are the whole bill, and the
            // writes are four bytes a plane.
            // The shoulder as TWO MASKS a side, not three pixels: three pixels
            // is six bounds tests and twelve byte accesses a row, and at
            // ninety rows that measured 42,000 cycles a frame. A run of three
            // spans one byte or two, so it is at most two masked writes.
            {
                s16 ga = (s16)(a + FX_RIM - 1), gz = (s16)(z - FX_RIM + 1);
                u8 m;
                if ((a >> 3) == (ga >> 3)) {
                    m = (u8)(fx_lmask[a & 7] & fx_rmask[ga & 7]);
                    lp[a >> 3] |= m; dp[a >> 3] &= (u8)~m;
                } else {
                    m = fx_lmask[a & 7];  lp[a >> 3] |= m;  dp[a >> 3] &= (u8)~m;
                    m = fx_rmask[ga & 7]; lp[ga >> 3] |= m; dp[ga >> 3] &= (u8)~m;
                }
                if ((gz >> 3) == (z >> 3)) {
                    m = (u8)(fx_lmask[gz & 7] & fx_rmask[z & 7]);
                    lp[z >> 3] |= m; dp[z >> 3] &= (u8)~m;
                } else {
                    m = fx_lmask[gz & 7]; lp[gz >> 3] |= m; dp[gz >> 3] &= (u8)~m;
                    m = fx_rmask[z & 7];  lp[z >> 3] |= m;  dp[z >> 3] &= (u8)~m;
                }
                a = (s16)(ga + 1); z = (s16)(gz - 1);
                if (z < a) continue;
            }
            b0 = (s16)(a >> 3); b1 = (s16)(z >> 3);
            m0 = fx_lmask[a & 7]; m1 = fx_rmask[z & 7];
            if (b0 == b1) {
                u8 m = (u8)(m0 & m1);
                lp[b0] &= (u8)~m; dp[b0] &= (u8)~m;
                continue;
            }
            lp[b0] &= (u8)~m0; dp[b0] &= (u8)~m0;       /* the white core */
            lp[b1] &= (u8)~m1; dp[b1] &= (u8)~m1;
            b = (s16)(b0 + 1);
            if (b < b1 && (b & 1)) { lp[b] = 0; dp[b] = 0; b++; }
            while (b + 4 <= b1) {
                *(u32 *)(void *)(lp + b) = 0; *(u32 *)(void *)(dp + b) = 0;
                b = (s16)(b + 4);
            }
            while (b < b1) { lp[b] = 0; dp[b] = 0; b++; }
        }
        dy2 = (s16)(dy2 + 2 * dy + 1);
        if (dy2 > r2) break;
        yt--; lt -= RT_PBYTES; dt -= RT_PBYTES;
        yb++; lb += RT_PBYTES; db += RT_PBYTES;
        if (yt < 0 && yb >= RT_H) break;
    }
}

// HOLY. The column's TOP never moves: it is off the screen the whole time, 128
// px above feet the camera only reaches 82 above, so what travels is its FOOT.
#define HY_FALL 16                      /* per cent of the window the foot takes to land */
#define HY_BLAST 58                     /* ...and past this the dome opens */
#define HY_GONE 94                      /* ...and is gone, in time for the number */
#define HY_W 7                          /* half the column: 15 px, as the film has it */
// THE SHAPE COMES FROM THE DECODER, NOT FROM MY EYE.
//
// Everything above this line that draws a big blob used to be curves fitted by
// eye to a GIF -- `rx` 14 -> 154, `ry` 6 -> 40, a camera rising 46 rows. Each
// of those was a guess, each guess cost a round trip, and the loop could not
// converge because there was no source of truth in it.
//
// The accepted four-grey mock-up was already using one. `ship.py` does not
// draw: it DECODES the original, thresholds it into four greys and replaces
// only the largest blob with the ellipse the port would draw; its camera is
// the effect file's own track. So the mock-up is the original, quantised, and
// the primitive's job is to replay it.
//
// Five bytes a frame, written by `tools/effect_shape.py`: the camera offset in
// rows, and the largest blob's centre and radii in the decoder's frame (the
// victim's feet at 80,56 on a 160x100 screen). 77 frames for Holy, 64 for
// Meteor -- 705 bytes for both. The texture is still procedural: the sheaf of
// bars inside Holy's column, Meteor's embers, the outline. Those cost nothing
// and were never what was wrong.


// THE TABLE IS DATA, AND IT LIVES IN THE ARCHIVE.
//
// It was two `static const` arrays compiled into the battle program -- 385
// bytes for Holy and 320 for Meteor -- which is exactly the cost `fx_bank.h`
// promises this design does NOT have: "adding an effect is a data change: no
// compiled table, no rebuilt core". It rides in `ffex` now, after the index
// records, and is read IN PLACE: on the calculator the archive is addressable
// Flash, so a row costs what a row in RAM costs.
//
// What that buys is the next effect. Thirty generator families cover the 110
// "code" effect files and one of them covers thirty-one, so most of what is
// left to add is a line in the index and a table -- and both of those are now
// zero bytes of the resident.
#endif  /* FX_DRAW_HALF: the entry's table is read by both halves */
typedef struct { u8 dy; u8 cx; s8 cy; u8 rx; u8 ry; } FxKey;

#include "fx_args.h"            // FxArgs: what the image is handed
#include "fx_baked.h"           // ...and the resolved entry both halves read


// The index's renderer ids. They name a kind of effect, not a function, so
// they stay whether or not this build carries the recorders.
enum { FXN_NONE, FXN_RINGSTACK, FXN_HOLY, FXN_METEOR, FXN_SHAPE };

// The entry kind that is not a renderer at all: its payload is a recorded
// PROGRAM, replayed by `fx_program`. An effect added this way is a line in the
// index and some archive, and nothing in the battle resident.
#define FXN_PROGRAM FXI_PRIM_PROGRAM
#define FXN_PROGRAM_Z FXI_PRIM_PROGRAM_Z
// WHAT BOTH HALVES READ. The schedule needs the rows for the camera and the
// sky test; the shapes need them to draw. Four accessors and seven pointers,
// about forty instructions: cheap enough to carry in both, and a boundary is
// not worth drawing through a `divu`.
// They are fields of `FXB` now (fx_baked.h), because the image read its own
// empty copies of these two and drew every generator's rows from nothing.

// One row, unpacked. `cy` is stored biased by 128 because the archive has no
// signed bytes and the decoder's centre goes above the feet.
static void fx_key(u16 i, FxKey *k)
{
    const u8 *r;
    k->dy = k->cx = k->rx = k->ry = 0; k->cy = 0;
    if (!fxb_table || i >= fxb_rows) return;
    r = fxb_table + (u16)(i * 5);
    k->dy = r[0]; k->cx = r[1]; k->cy = (s8)((s16)r[2] - 128);
    k->rx = r[3]; k->ry = r[4];
}

static u8 fx_key_rx(u16 i)              /* the one field most tests want */
{
    return (!fxb_table || i >= fxb_rows) ? 0 : fxb_table[(u16)(i * 5) + 3];
}

static u8 fx_key_dy(u16 i)
{
    return (!fxb_table || i >= fxb_rows) ? 0 : fxb_table[(u16)(i * 5)];
}

#define FX_KEY_FEET_X 80
#define FX_KEY_FEET_Y 56
#define FX_KEY_BIG    10        /* rx below this is Holy's column, not its bell */

// The row of the table this frame plays, `t` of `n` ticks over `len` rows.
static u8 fx_key_at(u8 t, u8 n, u8 len)
{
    u16 q;
    if (!n || !len) return 0;
    q = (u16)((u16)(t - 1) * len) / n;
    return (u8)(q >= len ? len - 1 : q);
}
#if FX_DRAW_HALF

// WHEN IT DOES NOT FIT, THE BLOOM IS WHAT GIVES. §2 of the recipe picks the
// emitters by "keep the object, drop the light", and the same rule settles the
// frame budget: Meteor's chosen trim is `0,2` -- *le rocher* -- and Holy's is
// `mesh,0,1,2`, *le pilier et le faisceau*. The enormous white sheet is the
// light. Replaying the decoder's own radii put Holy at 427,944 and Meteor at
// 429,630 against 360,000, almost all of it in one blob 160 px wide and 94
// tall; the rock it is named after is four pixels across.
//
// So the table's radii are clamped. The shape, the placement, the timing and
// the camera stay exactly what the decoder says -- only the bloom's SIZE is
// a budget decision, and it is one measured against the gate rather than
// guessed. Everything the effect IS survives it.
#define FX_BLOOM_RX   50
#define FX_BLOOM_RY   20

// A BLOB THAT FILLS THE SCREEN IS NOT A SHAPE, IT IS A WHITE-OUT.
//
// Stacking the original's frames over mine showed it at once: at Holy's peak
// the original is a PURE WHITE SCREEN, and the decoder's "largest blob" there
// is simply every lit pixel, so its box comes back 160x94 and the port drew a
// wide flat ellipse where the original has no shape at all. Drawing the flash
// as a flash is both truer and nearly free -- two memsets against the ~150,000
// cycles of a blob that size -- and it is where most of the overrun lived.
//
// White, both planes clear: the sky IS white (§11e) and so is the flash.
#define FX_FLASH_RX   72
#define FX_FLASH_RY   42

// The shapes a program can ask for. They are defined further down, beside the
// recorders that first called them; the player comes earlier because it is
// what the shipped build runs.
static void fx_column_run(s16 x0, s16 x1, s16 y1, u8 pat);
static void fx_beam_run(s16 cx, s16 y0, s16 y1, s16 w, u8 pat);
static void fx_flare_run(s16 cx, s16 cy, s16 r);
static void fx_half(s16 cx, s16 cy, s16 rx, s16 ry, u8 level, u8 lumpy, s8 dir);
static void fx_cone(s16 cx, s16 cy, s16 rx, s16 len, u8 level, u8 lumpy);

// REPLAYING A RECORDED EFFECT. The engine keeps the drawing routines -- which
// are shared and do not grow with the number of effects -- and walks a list of
// calls with their arguments already resolved (`tools/effect_program.py`).
//
// EVERY FIELD IS READ BYTE BY BYTE. The stream is variable length, so a `s16`
// lands on an odd address about half the time, and a word read at an odd
// address on a 68000 is an ADDRESS ERROR, not a slow read. There is no
// alignment to lean on here and none is wanted: padding the stream to keep it
// would cost more than the two shifts.
static s16 fx_pg_s16(const u8 *p) { return (s16)((u16)((u16)p[0] << 8) | p[1]); }

static void fx_program(const u8 *prog, u16 size, u16 t, s16 ax, s16 ay)
{
    u16 ticks, off;
    const u8 *p;
    u8 n;
    if (!prog || size < 2 || !t) return;
    ticks = (u16)((u16)prog[0] << 8 | prog[1]);
    // THE OFFSET TABLE IS INDEXED BY THE TICK ITSELF, not by t-1: the packer
    // writes one slot per tick from zero, and tick zero is the one the wash
    // never draws on. Reading t-1 played every tick's list one tick early.
    if (t >= ticks) return;
    off = (u16)((u16)prog[2 + 2 * t] << 8 | prog[3 + 2 * t]);
    if (off == 0xFFFFu) return;
    p = prog + 2 + 3 * (u16)ticks + off;   /* offsets, then one camera byte a tick */
    if (p < prog || (u16)(p - prog) >= size) return;
    n = *p++;
    while (n--) {
        u8 code = *p++;
        switch (code) {
        case 0:                                 /* fill: the two memsets */
            memset(rt_light, p[0], RT_DRAW_BYTES);
            memset(rt_dark, p[1], RT_DRAW_BYTES);
            p += 2; break;
        case 1:                                 /* disc */
            fx_disc((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)),
                    (s16)p[4], p[5], p[6]);
            p += 7; break;
        case 2:                                 /* dot */
            fx_dot((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)), p[4]);
            p += 5; break;
        case 3:                                 /* half */
            fx_half((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)),
                    (s16)p[4], (s16)p[5], p[6], p[7], (s8)p[8]);
            p += 9; break;
        case 4:                                 /* cone */
            fx_cone((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)),
                    (s16)p[4], (s16)p[5], p[6], p[7]);
            p += 8; break;
        case 5:                                 /* blob */
            fx_blob((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)),
                    (s16)p[4], (s16)p[5], p[6]);
            p += 7; break;
        case 6:                                 /* column */
            fx_column_run((s16)(ax + fx_pg_s16(p)), (s16)(ax + fx_pg_s16(p + 2)),
                          (s16)(ay + fx_pg_s16(p + 4)), p[6]);
            p += 7; break;
        case 7:                                 /* beam */
            fx_beam_run((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)),
                        (s16)(ay + fx_pg_s16(p + 4)), (s16)p[6], p[7]);
            p += 8; break;
        case 8:                                 /* flare */
            fx_flare_run((s16)(ax + fx_pg_s16(p)), (s16)(ay + fx_pg_s16(p + 2)), (s16)p[4]);
            p += 5; break;
        case 9: {                               /* dots: a scatter, delta coded */
            u8 k = *p++, first = 1;
            s16 x = 0, y = 0;
            while (k--) {
                if (first) { x = fx_pg_s16(p); y = fx_pg_s16(p + 2); p += 4; first = 0; }
                else { x = (s16)(x + (s8)p[0]); y = (s16)(y + (s8)p[1]); p += 2; }
                fx_dot((s16)(ax + x), (s16)(ay + y), *p++);
            }
            break;
        }
        default:
            return;                             /* an op this build does not know */
        }
    }
}

static u8 fx_flash(const FxKey *k)
{
    if (k->rx < FX_FLASH_RX || k->ry < FX_FLASH_RY) return 0;
    FXR("fill", 0, 0, 0, 0, 0, 0, 0);
    memset(rt_light, 0x00, RT_DRAW_BYTES);
    memset(rt_dark, 0x00, RT_DRAW_BYTES);
    return 1;
}

// Holy's pillar, as a routine so a recorded program can ask for it too. The
// byte masks are derived ONCE and the loop is four byte writes a plane:
// calling a row helper per row, each re-deriving the same masks, measured
// 123,000 cycles for a shaft twenty-five pixels wide.
static void fx_column_run(s16 x0, s16 x1, s16 y1, u8 pat)
{
    u8 *lp, *dp;
    s16 y, b, b0, b1;
    u8 e0, e1, el, er;
    if (x0 < 0) x0 = 0;
    if (x1 > RT_W - 1) x1 = RT_W - 1;
    if (x1 < x0) return;
    if (y1 >= RT_H) y1 = RT_H - 1;
    if (y1 < 0) return;
    FXR("column", x0, x1, y1, pat, 0, 0, 0);
    b0 = (s16)(x0 >> 3); b1 = (s16)(x1 >> 3);
    e0 = fx_lmask[x0 & 7]; e1 = fx_rmask[x1 & 7];
    el = fx_pix[x0 & 7]; er = fx_pix[x1 & 7];
    if (b0 == b1) { e0 &= e1; e1 = 0; }
    lp = (u8 *)rt_light; dp = (u8 *)rt_dark;
    for (y = 0; y <= y1; y++, lp += RT_PBYTES, dp += RT_PBYTES) {
        u8 v = (u8)((pat & e0) | el);
        lp[b0] = (u8)((lp[b0] & ~e0) | v);
        dp[b0] = (u8)((dp[b0] & ~e0) | v);
        for (b = (s16)(b0 + 1); b < b1; b++) { lp[b] = pat; dp[b] = pat; }
        if (e1) {
            u8 w = (u8)((pat & e1) | er);
            lp[b1] = (u8)((lp[b1] & ~e1) | w);
            dp[b1] = (u8)((dp[b1] & ~e1) | w);
        }
    }
}

#ifdef FFT_FX_PRIMITIVES
static void fx_holy(s16 cx, s16 cy, u8 t, u8 n, u8 head)
{
    u8 *lp, *dp, pat, i;
    s16 y, y1;
    u16 q;
    (void)head;                         /* the index's head frames the CAMERA, not this */
    if (!t || !n || t > n) return;
    q = (u16)((u16)(t * 100U) / n);
    y1 = (s16)(q < HY_FALL ? (s16)((u16)((u16)cy * q) / HY_FALL) : cy);
    if (y1 >= RT_H) y1 = RT_H - 1;
    // White body, black seams, black edges. Not the ring stack's light-grey
    // beam: that one is a narrow shaft of light and this is a wide pillar, and
    // on a white sky (§11e) a wide white pillar needs its seams to be seen.
    //
    // THE COLUMN'S X RANGE IS THE SAME ON EVERY ROW, so its byte masks are
    // computed once and the loop is four byte writes a plane. Calling
    // `fx_rs_row` and an edge routine per row -- each re-deriving the same
    // masks -- measured 123,000 cycles for a shaft 25 pixels wide.
    pat = 0x92;                         /* 10010010: a sheaf of bars, not one block */
    { u8 k = (u8)(t & 7); pat = (u8)((pat << k) | (pat >> (8 - k))); }
    // The column stays while the dome opens -- in the accepted film the two are
    // on screen together -- and goes only once the dome is wide enough to have
    // swallowed its foot. Cutting it the instant the dome started read as the
    // beam being switched off.
    if (fx_key_rx(fx_key_at(t, n, (u8)fxb_rows)) < FX_KEY_BIG) {
        s16 x0 = (s16)(cx - HY_W - 1), x1 = (s16)(cx + HY_W + 1);
        if (x0 < 0) x0 = 0;
        if (x1 > RT_W - 1) x1 = RT_W - 1;
        if (x1 >= x0) fx_column_run(x0, x1, y1, pat);
    }
    // The sparks around it. The original's box is 125 wide against a column a
    // fifth of that: most of that width is this scatter, and without it the
    // effect is a stripe. Hashed by index and frame, never from the RNG -- the
    // picture must not consume a draw the battle depends on.
    for (i = 0; i < 12; i++) {
        u16 h = (u16)(i * 2654U + (u16)(t >> 1) * 97U);
        s16 sx = (s16)(cx + (s16)(((h >> 3) & 63) - 32));
        s16 sy = (s16)(cy - (s16)((u16)((h >> 9) + (u16)(t * 2U)) % 96U));
        fx_dot(sx, sy, 1);
        fx_dot(sx, (s16)(sy + 1), 0);   /* one black pixel under it, or it is lost */
    }
    {
        u8 at = fx_key_at(t, n, (u8)fxb_rows);
        FxKey kv; const FxKey *k = &kv;
        fx_key(at, &kv);
        if (k->rx >= FX_KEY_BIG && !fx_flash(k))
            fx_blob((s16)(cx + (s16)k->cx - FX_KEY_FEET_X),
                    (s16)(cy + (s16)k->cy - FX_KEY_FEET_Y),
                    (s16)(k->rx > FX_BLOOM_RX ? FX_BLOOM_RX : k->rx),
                    (s16)(k->ry > FX_BLOOM_RY ? FX_BLOOM_RY : k->ry), 0);
        // AND THE BALLS THAT COME OUT OF THE GROUND. A third of Holy's running
        // time, after the bloom, is a column of white spheres rising out of
        // the ground where the victim stands -- it is the last thing the
        // original shows and the primitive had nothing there at all.
        //
        // Drawn and not tabled, on purpose: the decoder's own window ends four
        // frames into it (the table holds c(74,69) -> (74,63) -> (74,58) and
        // stops), and this is texture -- the rule above is that the table
        // carries the big shape and the texture stays procedural.
        //
        // White with a black rim, because the sky behind them is white (§11e)
        // and a white ball on it is nothing without its outline.
        if (at >= fxb_peak) {
            u8 g = (u8)(at - fxb_peak), j;
            for (j = 0; j < 6; j++) {
                u16 h = (u16)(j * 2654U);
                s16 up = (s16)((s16)(g * 2) - (s16)(j * 7));
                s16 bx, by, br;
                if (up <= 0 || up > 70) continue;
                bx = (s16)(cx + (s16)((h >> 4) & 15) - 8);
                by = (s16)(cy - up);
                br = (s16)(3 - (up > 48 ? 1 : 0));
                fx_disc(bx, by, (s16)(br + 1), RS_BLACK, 0);
                fx_disc(bx, by, br, RS_WHITE, 0);
            }
        }
    }
}
#endif  /* FFT_FX_PRIMITIVES */

// METEOR. The original pans 593 px up into the sky and halves the view to
// follow the rock; there is one fixed camera here, so the rock ENTERS the
// picture out of the top corner instead of the picture going up to meet it.
#define MT_FALL 46                      /* per cent: the rock comes down */
#define MT_PEAK 70                      /* ...the cloud is at its widest */
#define MT_GONE 92                      /* ...and has thinned away */
#define MT_HIGH 30                      /* rows above the screen it starts */
#define MT_RISE 46                      /* rows the camera climbs, at most */
#define MT_CLIMB 15                     /* per cent: it goes up over this much */
#define MT_HOLD 26                      /* ...holds until here, then comes down */

static void fx_rock(s16 cx, s16 cy, u16 f, s16 *x, s16 *y)
{
    // Everything unsigned and 16-bit on purpose: 159 * 34 is 5,406, so this is
    // a `mulu` and a `divu` where an `(s32)a * b` would call `__mulsi3`.
    *x = (s16)(RT_W - 1 - (s16)((u16)((u16)(RT_W - 1 - cx) * f) / MT_FALL));
    *y = (s16)((s16)((u16)((u16)(cy + MT_HIGH) * f) / MT_FALL) - MT_HIGH);
}

// An ellipse filled at a LEVEL, which `fx_blob` is not: `fx_blob` always paints
// a white core with a grey shoulder, and that is the right shape for Holy's
// bell on a dimmed map. It is the wrong shape for a mass in the SKY, because
// the sky is white (§11e) and a white mass on it is an outline and nothing
// else -- which is what "il ne se passe rien a l'ecran" was.
// HALF an ellipse, so a shape can be longer one way than the other. A meteor
// is not a ball: it has a head and it has a tail streaming back up the line it
// came down, and a symmetric blob reads as a cloud. `dir` is -1 for the half
// above the centre row and +1 for the half below it; the centre row belongs to
// the downward half so it is not painted twice.
static void fx_half(s16 cx, s16 cy, s16 rx, s16 ry, u8 level, u8 lumpy, s8 dir)
{
    FXR("half", cx, cy, rx, ry, level, lumpy, dir);
    // DENTED, and more than the bell is. `fx_blob`'s wobble is +-11 % because
    // Holy's dome is a dome; a meteor is a rock on fire and reads as one only
    // when its edge is broken. +-27 %, and a new value EVERY ROW: held for two
    // rows it drew horizontal stripes, which reads as a scanline artefact and
    // not as a dent. Sixteen values rather than eight, so the pattern does not
    // repeat inside one shape.
    static const u8 wob[16] = { 128, 162, 104, 148,  94, 156, 112, 140,
                                134,  98, 158, 118, 150, 102, 144, 126 };
    u8 *lp, *dp;
    s16 r2, x2, dy2, x, dy, y, kx, h;
    if (rx <= 0 || ry <= 0) return;
    if (ry > FX_DISC_MAX) ry = FX_DISC_MAX;
    kx = (s16)(((u16)rx << 7) / (u16)ry);
    y = cy;
    lp = (u8 *)rt_light + (s32)cy * RT_PBYTES;
    dp = (u8 *)rt_dark + (s32)cy * RT_PBYTES;
    r2 = (s16)(ry * ry); x = ry; x2 = r2; dy2 = 0;
    for (dy = 0; dy <= ry; dy++) {
        while (x > 0 && (s16)(x2 + dy2) > r2) { x2 = (s16)(x2 - (2 * x - 1)); x--; }
        h = (s16)(((u16)x * (u16)kx) >> 7);
        if (lumpy) h = (s16)(((u16)h * wob[(u8)((u16)dy + lumpy) & 15]) >> 7);
        if ((dir > 0 || dy) && (u16)y < RT_H)
            fx_wide_row(lp, dp, (s16)(cx - h), (s16)(cx + h), level);
        dy2 = (s16)(dy2 + 2 * dy + 1);
        if (dy2 > r2) break;
        y = (s16)(y + dir);
        lp += dir * RT_PBYTES; dp += dir * RT_PBYTES;
        if (dir < 0 ? y < 0 : y >= RT_H) break;
    }
}

static void fx_ellipse(s16 cx, s16 cy, s16 rx, s16 ry, u8 level, u8 lumpy)
{
    if (cy - ry >= RT_H || cy + ry < 0) return;
    fx_half(cx, cy, rx, ry, level, lumpy, -1);
    fx_half(cx, cy, rx, ry, level, lumpy, 1);
}

// THE TAIL IS A CONE, NOT HALF AN ELLIPSE. A half-ellipse keeps nearly its
// full width for most of its length and only drops at the very tip, so a mass
// with one stretched upward reads as an ARCH -- which is what it looked like.
// A tail tapers from the head to nothing all the way along, and that is a
// straight line, not a curve. It is also cheaper: half the rows are half as
// wide.
static void fx_cone(s16 cx, s16 cy, s16 rx, s16 len, u8 level, u8 lumpy)
{
    FXR("cone", cx, cy, rx, len, level, lumpy, 0);
    static const u8 wob[16] = { 128, 162, 104, 148,  94, 156, 112, 140,
                                134,  98, 158, 118, 150, 102, 144, 126 };
    u8 *lp, *dp;
    s16 dy, y, h;
    if (rx <= 0 || len <= 0) return;
    y = cy;
    lp = (u8 *)rt_light + (s32)cy * RT_PBYTES;
    dp = (u8 *)rt_dark + (s32)cy * RT_PBYTES;
    // THE SLOPE IS CARRIED, NOT DIVIDED. `rx * (len - dy) / len` is one `divs`
    // (158 cycles on a 68000) plus one `muls` on EVERY row, and a cone is the
    // tallest shape the player draws: the textured sword arts stack three of
    // them a tick. The same quotient comes out of one division at the top and
    // then adds, because the numerator falls by exactly `rx` a row. The `while`
    // runs `rx` times over the whole cone, not per row.
    {
        u16 num = (u16)((u16)rx * (u16)(len - 1));
        s16 q = (s16)(num / (u16)len), r = (s16)(num % (u16)len);
        for (dy = 1; dy <= len; dy++) {
            y--; lp -= RT_PBYTES; dp -= RT_PBYTES;
            if (y < 0) break;
            h = q;
            if (lumpy) h = (s16)(((u16)h * wob[(u8)((u16)dy + lumpy) & 15]) >> 7);
            if (h > 0 && (u16)y < RT_H) fx_wide_row(lp, dp, (s16)(cx - h), (s16)(cx + h), level);
            r = (s16)(r - rx);
            while (r < 0) { r = (s16)(r + len); q--; }
        }
    }
}

// The mass itself. THE BODY IS GREY AND THE CORE IS SMALL, and both of those
// were learned by looking at it: a black rim round a big white centre is not a
// fireball, it is a RING -- the centre is the same white as the sky behind it,
// so the only thing the eye finds is the rim. The original's mass is bright at
// the heart and mid-toned over most of its area, which in four greys is a grey
// body, a black edge against the white sky, and a white heart about two fifths
// across.
// WHICH WAY ROUND THE MASS IS READ. The original is a bright mass on a sky it
// has blackened; ours is on a sky that cannot be blackened, so one of the two
// middle greys carries the body and the white heart sits in it. Dark grey is
// the stronger step against the white sky; light grey is closer to what the
// original's mass actually IS. Both are filmed and the person picks.
#ifndef FX_FIRE_BODY
#define FX_FIRE_BODY RS_DARK
#endif
#define FX_FIRE_FILL_L (FX_FIRE_BODY == RS_DARK ? 0x00 : 0xFF)
#define FX_FIRE_FILL_D (FX_FIRE_BODY == RS_DARK ? 0xFF : 0x00)
#define FX_FIRE_CORE    46      /* once the mass is a fill, this is its heart */
#define FX_FIRE_CORE_Y  30

// THE MASS IS A DARK BODY WITH A WHITE HEART, and that is two fills, not four.
//
// The original's mass is white-hot at the heart, orange over its body and dark
// red at the rim. The first version drew all four greys, and it was right about
// the LOOK -- a black rim round a big white centre is a RING, because the
// centre is the same white as the sky behind it and the only thing the eye
// finds is the outline. It was wrong about the price: four nested ellipses at
// this size measured 281,386 cycles in `fx_play` against the ~148,000 a frame
// has left once the board is drawn.
//
// Drawing the four levels as concentric BANDS instead -- every byte written
// once -- was measured too, and it is WORSE: 404,690. The cost is the CALL to
// `fx_wide_row`, not the bytes it writes, and bands are seven calls a row
// against four. That is the measurement that decides the shape of this
// function, and it is why it is written down.
//
// So: a dark grey body, a white heart, and nothing between them. Two calls a
// row. The body is dark against a white sky and the heart is white against the
// body, so both edges are a full step of contrast and the thing reads.
//
// And past seven tenths of the screen the body is a `memset`: 2,500 cycles
// against the 127,000 one near-full-screen ellipse costs for the same pixels.
// §2 once more -- the mass is the object, the ladder over its whole area is
// the light, and what is kept is the heart, which is where the eye goes.
// A METEOR, NOT A BALL AND NOT AN ARCH: a round burning head and a tail that
// TAPERS back up the line it came down, drawn as a cone, because a stretched
// half-ellipse stays wide and reads as an arch.
//
// AND ONCE THE MASS HAS TAKEN THE SCREEN, THE METEOR IS THE WHITE ONE. The
// field it has set alight is two `memset`s, and the rock burning in it is
// drawn white and WHOLE -- head and tail -- instead of a small heart inside a
// grey body. That is three things at once: the meteor is big, it keeps its
// shape instead of becoming a blob with a dot in it, and the map stays hidden
// for as long as the mass is on the screen rather than coming back the moment
// the shape stops filling it.
//
// `force` is what the IMPACT asks for. By size alone the fill ends when the
// mass starts shrinking, and the board came back two seconds too early -- the
// original keeps the map behind fire for the whole of its impact, and ours
// cannot draw fire over a map in four greys.
static void fx_fire(s16 cx, s16 cy, s16 rx, s16 ry, u8 lumpy, u8 force)
{
    s16 hr;
    u8 fill = (u8)(force || (rx * 2 >= RT_W - 48 && ry * 2 >= RT_H - 30));
    if (rx <= 0 || ry <= 0) return;
    if (fill) {
        FXR("fill", FX_FIRE_FILL_L, FX_FIRE_FILL_D, 0, 0, 0, 0, 0);
        memset(rt_light, FX_FIRE_FILL_L, RT_DRAW_BYTES);
        memset(rt_dark, FX_FIRE_FILL_D, RT_DRAW_BYTES);
        if (rx > FX_FIRE_CORE) rx = FX_FIRE_CORE;
        if (ry > FX_FIRE_CORE_Y) ry = FX_FIRE_CORE_Y;
        hr = (s16)((ry * 7) / 10);
        fx_ellipse(cx, cy, rx, hr, RS_WHITE, lumpy);
        fx_cone(cx, (s16)(cy - hr / 2), rx, ry, RS_WHITE, lumpy);
        return;
    }
    hr = (s16)((ry * 7) / 10);
    if (cy - ry * 2 >= RT_H || cy + hr < 0) return;
    fx_ellipse(cx, cy, rx, hr, FX_FIRE_BODY, lumpy);
    fx_cone(cx, (s16)(cy - hr / 2), rx, ry, FX_FIRE_BODY, lumpy);
    // ...and the heart in the head, half the width and not a third: a dot in a
    // grey mass is a dot, and the fire is meant to be the subject.
    fx_ellipse(cx, cy, (s16)(rx / 2), (s16)((hr * 2) / 3), RS_WHITE, (u8)(lumpy + 5));
}

// WHAT METEOR ACTUALLY DOES, MEASURED ON THE ORIGINAL PLAYING IT.
//
// 680 frames of a real Gariland battle at 59.5 fps (`x/fx-review/ps1-e047`,
// `effect_film_ps1.py 0x0c 12`), read for mean brightness and for the share of
// the screen that is on fire. Not a memory of the GIF and not a curve fitted
// by eye -- the four phases and their boundaries are these numbers:
//
//   130-230   the screen DARKENS, mean 53 -> 7, a few sparks          (1.7 s)
//   240-350   THE METEOR: a mass of fire, 33 % -> 82 % of the screen  (1.8 s)
//   350-460   the impact: the map back and lit, 30-50 % still burning (1.5 s)
//   460-645   WHITE. The whole screen, and it HOLDS                   (3.1 s)
//
// Mapped onto the table's 64 rows that is 0-12, 12-27, 28-40, 41-63, and the
// table agrees with it row for row: row 15 is a blob 46x50 -- half the screen
// -- rows 16-27 come back EMPTY because at the peak there is no largest blob
// to find, every pixel is lit, and rows 47-63 are a blob growing to 66 wide,
// which is the white-out seen through a blob detector.
//
// Reading those empty rows as "the fall continues" is what drew a five-pixel
// pebble over the loudest second of the effect, and then drew nothing at all
// for twelve frames because the row before the gap was too big to be a rock.
// Nineteen per cent of the effect was a blank screen.
#define FX_METEOR_BLAST 12      /* the mass is on screen from here */
#define FX_METEOR_LAND  28      /* ...the table resolves it again from here */
#define FX_METEOR_WHITE 47      /* ...and the screen is white from here */
#define FX_METEOR_RX    84      /* the mass at its peak, which the original */
#define FX_METEOR_RY    54      /* takes to over 90 % of the frame */
#define FX_METEOR_CY0   40      /* it comes in high... */
#define FX_METEOR_CY1   58      /* ...and lands on the middle of the map */

#ifdef FFT_FX_PRIMITIVES
static void fx_meteor(s16 cx, s16 cy, u8 t, u8 n, u8 head)
{
    const FxKey *k;
    FxKey kv, k0, k1, kp;
    u8 at, i;
    s16 bx, by;
    (void)head; (void)cx; (void)cy;   /* global: anchored to the screen (below) */
    if (!t || !n || t > n) return;
    at = fx_key_at(t, n, (u8)fxb_rows);

    // The white-out, held. Two memsets, and nothing else is on the screen --
    // which is both what the original shows for three seconds and the cheapest
    // frame in the whole effect.
    if (at >= FX_METEOR_WHITE) {
        FXR("fill", 0, 0, 0, 0, 0, 0, 0);
        memset(rt_light, 0x00, RT_DRAW_BYTES);
        memset(rt_dark, 0x00, RT_DRAW_BYTES);
        return;
    }

    // THE METEOR. It comes down the line the rock was on, growing to cover the
    // screen the way the original's does, and it is drawn whether or not the
    // decoder found a blob that frame -- the frames it found nothing on are
    // precisely the frames the mass is biggest.
    if (at >= FX_METEOR_BLAST && at < FX_METEOR_LAND) {
        s16 g = (s16)(at - FX_METEOR_BLAST), span = FX_METEOR_LAND - FX_METEOR_BLAST;
        s16 up = (s16)(span - (span >> 2));             /* grown by three quarters of the way */
        s16 f = g < up ? (s16)((g * 64) / up) : 64;     /* 0..64 */
        s16 rx = (s16)(26 + ((FX_METEOR_RX - 26) * f) / 64);
        s16 ry = (s16)(16 + ((FX_METEOR_RY - 16) * f) / 64);
        // From where the table last had it in the sky (row 15, 64,49) to where
        // it lands (row 28, 67,81): the mass descends as it grows.
        //
        // IN SCREEN COORDINATES, and this is the whole reason the mass was
        // invisible. The decoder's frame IS a 160x100 screen with the effect
        // file's own camera already applied -- `FX_KEY_FEET_X/Y` only converts
        // it to feet-relative for an effect that stands on a victim. Meteor's
        // camera climbs ninety-five rows, so the victim's feet are a hundred
        // and fifty rows down and anchoring to them puts the fireball well off
        // the bottom of the screen, where `fx_ellipse` discards it. The pan is
        // counted once, by the engine, and the table is read as what it is.
        // ...and CENTRED, because rows 12-27 are the blank ones: there is no
        // blob centre in them to read, only the two that bracket them, and row
        // 28 is already the mass SPREAD ON THE GROUND at cy 81. Interpolating
        // to that put the fireball half off the bottom of the screen while the
        // original has it filling the frame. The measurement that does apply
        // here is the coverage -- 82 % of the screen -- and a mass that covers
        // 82 % of the screen is centred on it.
        bx = RT_W / 2;
        by = (s16)(FX_METEOR_CY0 + ((FX_METEOR_CY1 - FX_METEOR_CY0) * g) / span);
        fx_fire(bx, by, rx, ry, (u8)(1 + (at & 3)), 0);
        return;
    }

    fx_key(at, &kv); k = &kv;
    if (!k->rx) {
        // A blank row in the FALL, before the mass: the rock carries on down
        // the line it was on, by the step it was falling at.
        u8 j = at;
        const FxKey *a0, *a1;
        while (j && !fx_key_rx(j)) j--;
        if (!fx_key_rx(j) || fx_key_rx(j) >= FX_KEY_BIG) return;
        fx_key(j, &k1); fx_key(j > 1 ? (u16)(j - 2) : 0, &k0);
        a1 = &k1; a0 = &k0;
        bx = (s16)((s16)a1->cx + (s16)(((s16)a1->cx - (s16)a0->cx) * (s16)(at - j) / 2));
        by = (s16)((s16)a1->cy + (s16)(((s16)a1->cy - (s16)a0->cy) * (s16)(at - j) / 2));
        fx_disc(bx, by, 8, RS_BLACK, 0);
        fx_disc(bx, by, 5, RS_WHITE, 0);
        return;
    }
    bx = (s16)k->cx;                    /* the decoder's frame IS the screen */
    by = (s16)k->cy;

    if (at < FX_METEOR_BLAST) {
        // The fall. The trail back up the line the rock came down -- read off
        // the table rather than recomputed, so it follows the original's path
        // exactly. Dots, not discs: five little discs cost 40,000 cycles here
        // against two thousand for this.
        for (i = 1; i <= 4; i++) {
            const FxKey *p;
            s16 tx, ty;
            if (i * 2 > at) break;
            fx_key((u16)(at - i * 2), &kp); p = &kp;
            if (!p->rx || p->rx >= FX_KEY_BIG) break;
            tx = (s16)p->cx;
            ty = (s16)p->cy;
            fx_dot(tx, ty, 1); fx_dot((s16)(tx + 1), ty, 1);
            fx_dot(tx, (s16)(ty + 1), 0); fx_dot((s16)(tx + 1), (s16)(ty + 1), 0);
        }
        // THE ROCK HAS TO READ ON A WHITE SKY. Black body, white core: the
        // subject of the effect, drawn as the subject.
        {
            s16 rr = (s16)(k->ry > k->rx ? k->ry : k->rx);
            fx_disc(bx, by, (s16)(rr + 1), RS_BLACK, 0);
            fx_disc(bx, by, (s16)(rr - 2), RS_WHITE, 0);
        }
        return;
    }

    // THE IMPACT IS WIDE AND FLAT BEFORE IT IS ANYTHING ELSE. The wiki calls
    // Meteor "an enormous meteor falling on the battlefield" over twenty-five
    // tiles, and the table says the same thing in numbers: row 28 is 57 wide
    // and 18 tall, and it only becomes a column (42x50) as the fire climbs
    // back up. Clamping the height to 26 cut that climb off and left a disc.
    // The radii are the table's, capped where the budget says.
    fx_fire(bx, by, (s16)(k->rx > FX_BLOOM_RX ? FX_BLOOM_RX : k->rx),
            (s16)(k->ry > FX_BLOOM_RY ? FX_BLOOM_RY : k->ry), (u8)(1 + (at & 3)), 1);
    // THE EMBERS ARE THE LIGHT, AND THE LIGHT IS WHAT GIVES (§2). Twelve discs
    // a frame over the frames where the mass is already at its biggest, for
    // specks the eye does not go to. Three of them, on the dark body where
    // they read, and only while it is shrinking.
    for (i = 0; i < 3; i++) {
        u16 hh = (u16)(i * 2654U + (u16)(t >> 1) * 1103U);
        s16 ex = (s16)(hh % (u16)RT_W), ey = (s16)((u16)(hh >> 5) % (u16)RT_H);
        fx_disc(ex, ey, 1, RS_WHITE, 0);
    }
}
#endif  /* FFT_FX_PRIMITIVES */





// One native renderer, named by the index entry. Adding the next family is a
// case here and a line in `ffex`; neither is a change to the engine's shape.
#ifdef FFT_FX_PRIMITIVES
// THE RENDERER THAT HAS NO EFFECT OF ITS OWN: it draws whatever its entry's
// table says, frame by frame, and nothing else.
//
// `effect_shape.py` reads the original's largest blob per TI frame -- centre
// and radii, five bytes -- so an effect whose identity IS that one mass needs
// no code at all: a line in `ffex` and its table, both in the archive, both
// read in place. The nine abilities that were ripped as decoded BANKS come
// back this way: a bank is 3 to 7 KB of archive, the ZX0 unpacker and the
// blitter in the battle resident (1,387 bytes, measured) and four pool blocks
// -- one of which is the zone MOD_FX runs from. A table is 68 to 193 bytes and
// none of the rest.
//
// What it cannot carry is texture, and that is the trade: Stasis Sword becomes
// its blade's mass and not its blade. `fx_holy` shows the other half of the
// rule -- the table holds the big shape, the sheaf of bars and the sparks stay
// procedural -- so a family that needs more than a mass gets its own case
// below, keyed off the same table.
static void fx_shape(s16 cx, s16 cy, u8 t, u8 n, u8 head)
{
    u8 at, w;
    s16 bx, by, base, len;
    FxKey k;
    (void)head;                         /* the index's head frames the CAMERA */
    if (!t || !n || t > n) return;
    at = fx_key_at(t, n, (u8)fxb_rows);
    fx_key(at, &k);
    if (!k.rx || !k.ry) return;
    if (fx_flash(&k)) return;           /* the decoder's own white-out frames */
    bx = (s16)(cx + (s16)k.cx - FX_KEY_FEET_X);
    by = (s16)(cy + (s16)k.cy - FX_KEY_FEET_Y);
    // A CONE, POINT UP, AND NOT AN ELLIPSE. The table gives a box twice as tall
    // as it is wide for every one of the nine, because what fills that box is a
    // blade or a flame -- wide at the ground, tapering to a point. Drawn as a
    // blob it came back as a grey egg standing on the tile: the right size, the
    // right place, and nothing of the shape. `fx_cone` is the same two numbers
    // read the way the original draws them.
    //
    // THREE CONES AND A SCATTER, which is what makes it an effect rather than
    // a silhouette. A single grey cone is the egg's mistake again at another
    // shape: the right outline with nothing inside it, and on a dimmed board a
    // flat mass of one grey reads as a hole cut in the picture.
    //
    //   white  the outer edge, so it detaches from a dark street AND from the
    //          white sky at the top of its reach;
    //   light  the body, one grey in, `lumpy` walking with the TICK and not
    //          with the table's row -- the row changes every other tick, so
    //          keying the wobble to it froze the edge for two frames at a time;
    //   white  the core, a third as wide: the bright seam every one of these
    //          nine has down its middle, and the one thing a single cone
    //          cannot show.
    //
    // The scatter above the point is texture and stays procedural, hashed by
    // index and tick -- never from the RNG, which the battle depends on. It
    // costs three bytes a dot in the recording (`dots`, delta coded).
    base = (s16)(by + (s16)k.ry);
    len = (s16)(2 * (s16)k.ry);
    w = (u8)(1 + (t & 7));
    fx_cone(bx, base, (s16)k.rx, len, RS_WHITE, w);
    fx_cone(bx, base, (s16)(k.rx > 2 ? k.rx - 2 : 1), (s16)(len - 3), RS_LIGHT, (u8)(w + 5));
    if (k.rx >= 6)
        fx_cone(bx, base, (s16)(k.rx / 3), (s16)(len - 6), RS_WHITE, (u8)(w + 11));
    {
        u8 i;
        for (i = 0; i < 5; i++) {
            u16 h = (u16)(i * 2654U + (u16)(t >> 1) * 97U);
            s16 sx = (s16)(bx + (s16)(((h >> 3) & 15) - 8));
            s16 sy = (s16)(base - len - (s16)((u16)((h >> 9) + (u16)(t * 2U)) % 20U));
            fx_dot(sx, sy, 1);
            fx_dot(sx, (s16)(sy + 1), 0);   /* one black pixel under it, or it is lost */
        }
    }
}

static void fx_native(u8 prim, s16 cx, s16 cy, u8 t, u8 n, u8 head)
{
    switch (prim) {
    case FXN_RINGSTACK: fx_ringstack(cx, cy, t, n, head); break;
    case FXN_HOLY:      fx_holy(cx, cy, t, n, head); break;
    case FXN_METEOR:    fx_meteor(cx, cy, t, n, head); break;
    case FXN_SHAPE:     fx_shape(cx, cy, t, n, head); break;
    default: break;
    }
}
#endif  /* FFT_FX_PRIMITIVES */

// Motes rising around a unit: Cure, Raise, and the drain back to the caster. Scattered by
// a hash of the index and the frame, never by the RNG: the picture must not consume it.
static void fx_motes(s16 cx, s16 cy, u8 t, u8 n, u8 white)
{
    u8 i;
    for (i = 0; i < n; i++) {
        u16 h = (u16)(i * 2654U + t * 97U);
        s16 dx = (s16)(((h >> 3) & 15) - 8);
        s16 up = (s16)((t + i * 3) & 15);
        fx_dot((s16)(cx + dx), (s16)(cy - up), white);
    }
}

// A burst: eight spokes leaving a point, in the same 2:1 ratio. Explosions and the
// convergence-then-blast family.
static void fx_burst(s16 cx, s16 cy, s16 r, u8 white)
{
    static const s8 dir[8][2] = { {2,0}, {-2,0}, {0,1}, {0,-1}, {2,1}, {2,-1}, {-2,1}, {-2,-1} };
    s16 k, i;
    for (k = 0; k < 8; k++)
        for (i = r >> 1; i <= r; i++)
            fx_dot((s16)(cx + dir[k][0] * i), (s16)(cy + dir[k][1] * i), white);
}

// A slash: a straight sweep from the attacker towards the target, its leading part only,
// so it reads as motion rather than as a drawn line. The physical attack and the Holy
// Sword family are this with another length and tilt.
static void fx_slash(s16 x0, s16 y0, s16 x1, s16 y1, u8 phase, u8 white)
{
    s16 dx = (s16)(x1 - x0), dy = (s16)(y1 - y0), i;
    for (i = 0; i < 6; i++) {
        s16 t = (s16)(phase * 4 + i * 2);           // 0..64 along the sweep
        if (t > 64) break;
        fx_dot((s16)(x0 + (s16)(muls16(dx, t) >> 6)), (s16)(y0 + (s16)(muls16(dy, t) >> 6)), white);
        fx_dot((s16)(x0 + (s16)(muls16(dx, t) >> 6)), (s16)(y0 + (s16)(muls16(dy, t) >> 6) - 1), white);
    }
}

#endif  /* FX_DRAW_HALF: the shapes end here */
#if MOD_CORE

// Whether the original stages an ability -- dims and washes the picture for it --
// is **a fact per ability**, not something derivable. Two candidate keys were
// tried and each fell to a counter-example from the measurements:
//
//   st.effect_kind     a Holy Sword and a plain Attack both deal damage, and
//                      the original stages one and not the other
//   abilities[].flags  Dash and Wish both carry 0x00, and Wish dims 3.03 s
//                      while Dash plays in full light. Night Sword dims with
//                      no AF_CAST; nothing observed carries AF_CHARGE
//
// So it is stored the way the original stores it: against the ability. In FFT an
// ability points at an EFFECT file and the file carries its own staging, which is
// why no rule was ever going to fall out of the ability's own fields.
//
// One bit an ability in fx_staged. fx_known says which of those bits is MEASURED
// (tools/effect_stage.py and tools/effect_watch.py) rather than defaulted, so a
// reader can tell a fact from a blank -- the previous table could not, and its
// six "measured" rows were right only by accident of what had been watched.
//
//   staged, measured   Wish 3.03 s, Stasis Sword 1.10 s, Night Sword 1.07..5.47 s,
//                      Potion 1.63 s, Antidote 1.63 s, Eye Drop 1.97 s,
//                      Echo Grass 1.40 s, Phoenix Down 1.47 s
//   plain, measured    Dash, Throw Stone, Heal, and the plain Attack
//
// Everything unmeasured defaults to **not staged**: the dimming costs 55
// kilocycles a frame (campaign/COMBAT_FX.md), and spending that on a guess is
// worse than leaving an effect plain until somebody watches it.
//
// THE REST OF THE SWORD ARTS WERE WATCHED, and they all dim. `effect_watch.py`
// could not reach them -- it only drives the abilities Gariland's own units own
// -- so the cast was staged the way `capture_ability.py` stages one (the skill
// set poked onto Ramza, all of it learned, the menu driven to the entry) and the
// same criterion read off it: the mean screen brightness against its own first
// frames, 53.5 bright. Measured minima: Split Punch 1.0, Crush Punch 6.9,
// Lightning Stab 10.2, Dark Sword 1.0 -- against a plain action, which never
// leaves the fifties.
//
// It is not a cosmetic bit. A baked effect over an UNSTAGED ability is the whole
// picture redrawn at full brightness behind it: measured on `battle-fx` with 13
// actors, Lightning Stab went 262,165 mean / 425,094 peak unstaged against
// 194,939 / 351,560 staged, because the dimmed picture is what the keep bakes
// once and serves. Four of the six over budget for want of one bit.
#define FX_ABILITIES 512
static const u8 fx_staged[FX_ABILITIES / 8] = {
    [0x01] = 0x80,                      /* 0x00f Holy (measured 27.7 of 52.6,
                                           tools/effect_stage_set.py 0x0a 15) */
    [0x02] = 0x02,                      /* 0x011 Fire 2 (measured 7.2 of 52.9, 4.55 s
                                           and still dimming when the capture ended --
                                           tools/effect_stage_set.py 0x0b 1) */
    [0x03] = 0x80,                      /* 0x01f Flare (measured 16.2 of 52.7, 2.70 s) */
    [0x04] = 0x01,                      /* 0x020 Haste (measured 23.3 of 52.7, 4.48 s) */
    [0x05] = 0x10,                      /* 0x02c Meteor (measured 4.8 of 52.9, 1.52 s:
                                           it dims further than anything else here) */
    [0x13] = 0xF9,                      /* 0x098 Wish, 0x09b Stasis Sword,
                                           0x09c Split Punch, 0x09d Crush Punch,
                                           0x09e Lightning Stab, 0x09f Holy
                                           Explosion (measured 11.5 of 53.7) */
    [0x14] = 0x30,                      /* 0x0a4 Dark Sword, 0x0a5 Night Sword */
    [0x2E] = 0xC1,                      /* 0x170 Potion, 0x176 Antidote, 0x177 Eye Drop */
    [0x2F] = 0x21,                      /* 0x178 Echo Grass, 0x17d Phoenix Down */
};
static const u8 fx_known[FX_ABILITIES / 8] = {
    [0x02] = 0x02,                      /* 0x011 Fire 2 */
    [0x01] = 0x80, [0x05] = 0x10,       /* 0x00f Holy, 0x02c Meteor */
    [0x03] = 0x80, [0x04] = 0x01,       /* 0x01f Flare, 0x020 Haste */
    [0x12] = 0x38,                      /* 0x093 Dash, 0x094 Throw Stone, 0x095 Heal */
    [0x13] = 0xF9, [0x14] = 0x30, [0x2E] = 0xC1, [0x2F] = 0x21,
};
#define FX_STAGES(a) ((u16)(a) < FX_ABILITIES && (fx_staged[(a) >> 3] >> ((a) & 7) & 1))

// How long it holds, per ability: the measured second itself, at 30 ticks a second.
//
// It used to be a proportion. The action window was 39 ticks = 1.30 s and six of the
// eight measured abilities outlast that, so literal seconds saturated and the duration
// stopped telling them apart. The window is no longer fixed: a staged ability runs its
// action for as long as its wash lasts (fx_act_end), which is what the original does, so
// the scale hack is gone and these are the seconds off tools/effect_capture.py.
//
// Night Sword is the one to distrust: 1.07, 1.80, 1.83, 2.52 and 5.47 s across two runs.
// 1.83 s is the middle of that spread, not a settled value.
// The last four are the sword arts whose effect is BAKED, and their hold is the
// bank's own length -- two ticks a displayed image of the original's animation,
// what `effect_export.py` prints as "N ticks au total". A build that has the bank
// never reads these: `fx_wash_len` returns `fxb_ticks` and this is only the
// fallback when CATALOG has the effect layer switched off. Taking the number from
// the animation rather than from a second measured on a screen keeps the two in
// step -- the frames and the hold are then the same length by construction.
#define FX_HOLDS 18
static const u16 fx_hold_abil[FX_HOLDS] = { 0x0a5, 0x09b, 0x178, 0x17d, 0x170, 0x176, 0x177, 0x098,
                                            0x09c, 0x09d, 0x09e, 0x0a4, 0x09f, 0x011, 0x01f, 0x020,
                                            0x00f, 0x02c };
static const u8  fx_hold_tick[FX_HOLDS] = {    55,    33,    42,    44,    49,    49,    59,    91,
                                               64,    42,    26,    44,    41,    42,    72,    56,
                                               56,    96 };
//   Night Sword 1.83 s, Stasis Sword 1.10 s, Echo Grass 1.40 s, Phoenix Down 1.47 s,
//   Potion 1.63 s, Antidote 1.63 s, Eye Drop 1.97 s, Wish 3.03 s
//   Split Punch 32 images, Crush Punch 21, Lightning Stab 13, Dark Sword 22
//   Holy Explosion: the 41 frames its own timeline gives the ring stack
//   Fire 2: 42, the bank's own length at --speed 1.8 (its timeline gives 76,
//   which is 2.53 s against the sword arts' 26 to 44 -- see effect-to-ti §11h)
//   Holy 56 and Meteor 96: a DRAWN effect has no bank to take its length from,
//   so these are chosen and not measured. The original runs both far longer --
//   229 frames of file, 7.6 s, most of it camera -- and the pacing the rest of
//   the suite checks is the sword arts' 26 to 44. These are the two biggest
//   spells in the game and they are given the two longest holds, 1.9 s and
//   2.1 s, which is as far past the sword arts as the engine's own action can
//   stretch without the blow reading as a pause.

// Twelve entries, scanned when an action is staged. Not cached: Work is full, and growing
// it changes MOD_SIG and makes the core refuse every built module image (fx_focus.inc).
// Twelve u16 compares against a 55-kilocycle dimming is not a cost worth a byte of RAM.
#ifdef FFT_FX_BAKED
// Declared here because `fx_wash_len` needs them and the bank itself is included
// further down, after the primitive table it keys off.
// THE DECODED BANKS ARE OFF (`FFT_FX_BANKS`), and that is the scalable half of
// this file winning (campaign/COMBAT_FX.md).
//
// A bank is one effect's frames, decoded from the original and packed: 3.3 KB of
// archive apiece, four pool blocks to unpack into, and one of those blocks is
// the execution zone the shapes now run from. A recorded PROGRAM is the same
// effect as a list of shape calls: 1.2 KB of archive, one block, nothing in the
// resident, and nothing in the zone's way. Seventy-five effects is 90 KB of
// archive the one way and 250 KB plus a pool conflict the other.
//
// So the nine banked abilities leave the index until they come back as
// programs, and the whole bank path leaves the resident with them: 1,278 bytes,
// which is what the layer needed and could not find anywhere else. The code
// stays, behind the flag, because the recordings it made are what the programs
// were taken from.
//
// THEY CAME BACK, 2026-12-02, and the measurement is worth keeping because the
// obvious move is the wrong one. Switching `FFT_FX_BANKS` back on and putting
// the nine lines back in the index builds, passes the parade, and then puts
// the battle resident at 66,128 bytes -- 614 over the AMS limit -- because the
// unpacker and `fx_baked_draw` are 1,387 bytes of it (measured by stubbing the
// blitter: 65,636). It is also unplayable even if it fit: five of the nine are
// four-part banks and part 3 goes into the execution zone, and `AC_N` has been
// 13 since, so block 2 is 416 bytes against the 6,448 they were exported for.
//
// What came back instead is their SHAPE: `effect_shape.py` reads the largest
// blob per TI frame out of the same original, `FXN_SHAPE` draws it, and the
// recorder turns that into a program like any other. 164 to 400 bytes apiece,
// no resident, no pool conflict -- against 3 to 7 KB and all of the above.
#ifdef FFT_FX_BANKS
// TWO BLOCKS, AND THE POOL STOPS FIGHTING THE IMAGE  (measured 2026-12-02)
//
// This was 4, and the two blocks it added were the two that could not be had:
// block 2 is the tail of the pose cache, which `AC_N` 42 -> 13 took from 6,448
// bytes down to 416, and block 3 IS the execution zone MOD_FX runs from -- a
// bank unpacked there is a jump into its own data on the next frame.
//
// Those two blocks were never worth what they cost. Re-exported against the
// pool that actually exists (`--pool 12816,3000,416`), the companion's block
// alone carries the nine: six of them keep 100 % of their images, none asks for
// more than two parts, and the archive goes DOWN (Stasis Sword 5,527 -> 5,223).
// So the whole of block 2's machinery -- `fx_pool_pack_poses`, the lent-entry
// bookkeeping, the zone invalidation -- is dead code, and it is what put the
// resident 614 bytes over the AMS limit with the banks in.
#define FXP_AC_KEEP 11                  /* pose cache entries kept live during a wash */
#endif
/* `FXP_MAX` and every `fxb_` field moved to fx_baked.h, with the preparation
   that writes them: the image reaches the one instance through `ModCtx`. */
// WHICH OF THE TWO STAGINGS AN AREA CAST GETS, read off the index.
//
// It is a property of the EFFECT FILE, not of the ability, and the original
// settles it with the cast records' own origin: an effect anchored to the TARGET
// replays whole on each victim, one anchored to the MAP CENTRE plays once over
// the area and the victims are then walked for their numbers. Measured across
// the seventy-five of the ripping plan, 53 are per victim and 12 are not --
// Meteor, Quake, Ultima, Ice 4, Earth Slash, the two Draw Out, Shell, Float,
// Yell, Dark Holy, Galaxy Stop. `tools/effect_anim.py --ti-plan` prints it as
// "played", and `effect_index.py` writes it into the top bit of `prim`.
// WHETHER THE ABILITY HAS AN ENTRY AT ALL, which outlives the bank.
//
// `fx_bank_return()` drops `fxb_bank` the moment the wash's last image has
// played, and `fx_washing()` stays true until the action's clock leaves the
// window -- so for every tick in between, both `fx_tall()` and `fx_play()` saw
// an ability with no bank and fell back to the PROCEDURAL effect. Lightning
// Stab is 26 ticks of a longer action, so it ended its wash and then stood
// there as the old 82-row spike on an empty grey field for the rest of the
// blow. This byte is set from the index and cleared only when the ability
// changes, so the fallback cannot come back mid-action.
static void fx_bank_borrow(void);
static void fx_bank_return(void);
static void fx_baked_for(u16 abil);
static u8 fx_baked_has(u16 abil);       /* fx_washes() needs it before the table */
#else
/* No bank in this build: the wash plays the procedural primitive and there is
   nothing to borrow. */
#define fx_bank_borrow() ((void)0)
#define fx_bank_return() ((void)0)
#endif


// A staged action runs until its wash is done. The original holds Stasis Sword 1.10 s and
// Wish 3.03 s, while this engine's whole action is 1.30 s -- shorter than one of them --
// which is why the effects read as hurried whatever the hold table says. An ability that
// is not staged keeps exactly the length it always had, and the plain Attack is not
// staged, so the pacing the rest of the suite checks is untouched.
// Does the running action want more rows than the ordinary picture can pay for, AND is
// this one of the frames it actually draws on?
//
// Both halves matter. The ability's height alone kept the cut-away up for the whole wash,
// and since the effect plays 23 ticks of a 55-tick hold that left 25 frames of empty grey
// field with nothing happening on it. The picture goes away for the effect, not for the
// ability.
#define FX_ICE_LEN (FX_ICE_FALL + FX_ICE_RISE + FX_ICE_HOLD + FX_ICE_GONE)

// THE WASH HAPPENS BETWEEN THE BLOW AND THE IMPACT, AND THE ACTION'S CLOCK WAITS.
//
// The engine's action is a fixed timeline -- ACT_WIND, ACT_BLOW, ACT_HIT, ACT_END
// -- and everything the impact owns hangs off ACT_HIT: the commit, the damage
// number, the victim's recoil, its fall. An effect read off the disc needs fifty
// more frames of picture than the three the timeline leaves between the blow and
// the impact.
//
// The first version of this bought them by MOVING ACT_HIT. That reaches too far:
// `numbers.inc` is compiled into MOD_AREA_UI and measures its own rise from
// ACT_HIT, so with the impact pushed back the number computed itself as thirty
// frames old and never appeared at all. A module cannot be told the new tick
// without changing the shared ABI and rebuilding every image.
//
// So the action's clock is HELD instead, one tick short of the impact, for as
// long as the wash lasts, and the wash runs on a clock of its own. Nothing
// downstream moves: the commit, the number, the poses and the fall all run their
// ordinary course from the moment the clock is released -- and they run it over
// the last frames of the effect, because the hold ends inside the wash rather
// than after it.
//
// It costs nothing in the modules, and it pays: below ACT_HIT the core never
// calls draw_number(), and a baked effect's camera is resident, so the whole
// wash passes WITHOUT A SINGLE MODULE INSTALL -- 48,612 cycles each, measured,
// two of them on every frame of the old second half (campaign/COMBAT_FX.md).
//
// `fx_wash_t` is a file static and not a `Work` member on purpose: sizeof(Work)
// feeds MOD_SIG, and growing it makes the core refuse every built module image.
static u16 fx_wash_t;

// Does this ability hold the picture at all? Staged (measured on the original),
// or carrying a bank -- which is a staging by the fact of having been decoded.
static u8 fx_washes(void)
{
    return (u8)(FX_STAGES(st.abil)
#ifdef FFT_FX_BAKED
                || fx_baked_has(st.abil)
#endif
                );
}

// How many ticks the wash lasts. A bank's own length, two ticks an image; else
// the second measured on the original.
static u16 fx_wash_len(void)
{
    u8 i;
#ifdef FFT_FX_BAKED
    fx_baked_for(st.abil);
    if (fxb_bank || fxb_prim) return fxb_ticks;
#endif
    for (i = 0; i < FX_HOLDS; i++)
        if (fx_hold_abil[i] == st.abil) return fx_hold_tick[i];
    return 0;
}

// The clock is released FX_RESULT_LEAD ticks before the effect's last frame, so
// the number and the fall land ON the end of the effect rather than after it --
// "juste a la fin de l'effet, mais encore dans les frames de l'effet". The wash's
// own clock keeps running through those ticks; only the action's waited.
#define FX_RESULT_LEAD 0

// Called once a tick by attack_step, just before it advances. Returns 1 while the
// action's clock must wait. The reset is here and not at the start of an action
// because action_pose_start lives in MOD_ACTION on the calculator.
static u8 fx_pain_t(void);              /* defined below: the wash's own clock */
static u8 fx_pain_harm(void);
static u8 fx_wash_hold(void)
{
    u16 n, p;
    if (st.act_t < ACT_HIT - 1) {
        fx_wash_t = 0; fx_pain_on = 0;
        // Ten ticks of lead: the unpack lands on the wind-up, not on the frame the
        // effect first draws.
        if (st.act_t == ACT_WIND && fx_washes()) fx_bank_borrow();
        return 0;
    }
    if (!fx_washes()) { fx_pain_on = 0; return 0; }
    n = fx_wash_len();
    if (fx_wash_t < n) fx_wash_t++;                 /* the wash's own clock, always */
    p = fx_pain_t(); fx_pain_on = (u8)(p && fx_pain_harm() ? p : 0);
    if (fx_wash_t >= n) fx_bank_return();           /* the last image has played */
    return (u8)(fx_wash_t + FX_RESULT_LEAD < n);    /* the action's, until the tail */
}

// Is the wash on screen this frame?
static u8 fx_washing(void)
{
    return (u8)(st.mode == M_ACT && st.act_t >= ACT_HIT - 1 && fx_washes()
                && fx_wash_t && fx_wash_t <= fx_wash_len());
}

// The tail: the action's clock has been released and the result is on screen,
// while the effect's last frames still play. The picture is NOT dimmed there --
// the original lifts the darkening as the effect resolves, and it buys back the
// 42,010 cycles of fx_dark on exactly the frames that have to pay for the first
// AREA_UI install the number asks for (48,612, measured).
static u8 fx_wash_tail(void)
{
    return (u8)(fx_washing() && st.act_t >= ACT_HIT);
}

// THE VICTIM'S PAIN, ON THE WASH'S CLOCK.
//
// An ordinary blow hits at ACT_HIT: the target flashes for FLASH_FRAMES and holds
// its hit pose for HIT_FRAMES, and that is the whole reaction. Under a wash the
// action's clock is HELD at ACT_HIT - 1, so that reaction could only begin once
// the hold was released -- `FX_RESULT_LEAD` ticks before the effect's last image
// -- and the victim stood there untouched while the blade went through it.
//
// It starts at the MIDDLE of the wash instead. Measured on the original (`atk/`,
// a plain Attack at Gariland): the reaction is a white flash and the damaged
// pose, and the sprite does NOT translate -- its bounding box is still to the
// pixel from the hit to the end. So this is the same two things, moved onto the
// wash's clock and left running into the ordinary window, which is what makes it
// outlast a plain blow: Stasis Sword's 48 ticks give 24 + 12 + 24 frames of pain
// against a blow's 24.
// NOT `fx_washing()`: this is read twice a frame by the drawing code, and
// `fx_washing` goes through `fx_washes` -> `fx_baked_has`, which scans the
// archived index every call. `fx_wash_t` is only ever non-zero because
// `fx_wash_hold` already asked that question, so testing it first answers the
// common case -- no wash -- without touching the index at all.
static u8 fx_pain_t(void)
{
    u16 n;
    if (!fx_wash_t || st.mode != M_ACT || st.act_t < ACT_HIT - 1) return 0;
    n = fx_wash_len();                          /* the bank is open: a compare */
    if (fx_wash_t > n || fx_wash_t * 2 < n) return 0;   /* the first half is the approach */
    return (u8)(fx_wash_t - (n >> 1) + 1);      /* 1 on the frame it lands */
}

// What counts as pain. `effect_damage` is the engine's own test and covers the
// drains; a sword art that lands a STATUS on an enemy is no gentler, so that
// counts too -- restricted to a target on the other side, or a Haste cast on
// one's own unit would make it recoil. Called once a tick, from fx_wash_hold.
static u8 fx_pain_harm(void)
{
    if (!st.hit || st.abil == ABIL_DEFEND || st.tgt >= NUNIT || st.atk >= NUNIT) return 0;
    if (effect_damage(act_kind())) return 1;
    return (u8)((st.effect_kind & EFFECT_STATUS)
                && !blue(&st.unit[st.tgt]) != !blue(&st.unit[st.atk]));
}

// THE PARADE: ONE ACTION CLOCK, SEVERAL VICTIMS.
//
// An area cast hits up to thirteen units and the engine had ONE impact tick for
// all of them: `batch_commit` applied the whole batch at ACT_HIT, `numbers.inc`
// drew every victim's number at the same `act_t - ACT_HIT`, and the effect --
// which is anchored on `st.tgt` -- played once. The original does neither.
//
// It stages an area cast two ways, and which one is a property of the EFFECT
// FILE: `fxb_global`. Clear, the whole animation replays on each victim in turn;
// set, it plays once over the area and the victims are then walked for their
// numbers alone. Either way the numbers come ONE AT A TIME, and the camera
// follows because `cam_target` already frames `st.tgt`.
//
// NOTHING HERE RECOMPUTES DAMAGE. The batch was committed once, at the first
// impact, exactly as before -- `W->cast.victim[]` already holds every amount and
// every hit. What repeats is the PRESENTATION, and the scalar state the
// presentation reads (`st.tgt`, `st.dmg`, `st.hit`, `st.effect_kind`) is re-armed
// from the batch for each victim. So the rules, the RNG and the commit are
// untouched and the checks that cover them still hold.
//
// Three file statics, not `Work` members: `sizeof(Work)` feeds MOD_SIG and
// growing it makes the core refuse every built module image (fx_focus.inc).
/* The cursor numbers.inc follows is `W->area_impact.parade`, in the shared
   state, because that file is also a module. These two are the walk's own
   bookkeeping and stay here. */
#if defined(FFT_CHAPTER) && defined(FFT_FX_BAKED)
static u8 fx_parade_i;                  /* the last victim presented, 255 before the first */
static u8 fx_parade_home;               /* the one the ordinary action already showed */

// Armed at the impact, where the batch commits: from here the presentation
// belongs to one victim at a time. A sole victim parades nothing and keeps the
// timeline it always had.
static void fx_parade_arm(void)
{
    if (st.mode != M_ACT || !area_impact_root()) return;
    // ONCE A CAST. A per-victim effect rewinds to ACT_WIND, so the clock comes
    // back through ACT_HIT for every victim; re-armed there, the parade restarted
    // with the victim on screen as its new "home" and presented the other one
    // again, forever -- the action never ended and the battle stood still
    // (QA.md B14). `batch_prepare` zeroes `parade` for each new cast.
    if (W->area_impact.parade) return;
    W->area_impact.parade = 0;
    if (!(W->cast.mask & (u16)(W->cast.mask - 1))) return;   /* one bit set: a sole victim */
    fx_baked_for(st.abil);
    if (!fxb_entry) return;             /* no decoded effect: the old staging stands */
    fx_parade_i = 255; fx_parade_home = st.tgt;
    W->area_impact.parade = (u8)(st.tgt + 1);
}

// Called where the action would END. Returns one when there is another victim to
// present: the clock is rewound and the state re-armed. A per-victim effect
// rewinds to ACT_WIND so the whole wash plays again; a global one rewinds to
// ACT_HIT, which leaves `fx_wash_t` at the end of its own clock so `fx_wash_hold`
// neither replays nor holds and only the number window runs.
static u8 fx_parade_next(void)
{
    u8 i;
    const CastVictim *v;
    if (!W->area_impact.parade) return 0;
    if (st.mode != M_ACT || !area_impact_root() || W->cast.phase != CAST_BATCH_APPLIED) {
        W->area_impact.parade = 0; return 0;
    }
    for (i = (u8)(fx_parade_i + 1); i < NUNIT; i++) {
        if (!((W->cast.mask & ~W->area_impact.dead) & ((u16)1 << i)) || i == fx_parade_home) continue;
        break;
    }
    if (i >= NUNIT) { W->area_impact.parade = 0; return 0; }
    fx_parade_i = i;
    W->area_impact.parade = (u8)(i + 1);
    v = &W->cast.victim[i];
    st.tgt = i;
    st.dmg = v->amount;
    st.hit = v->hit;
    st.effect_kind = v->effect;
    W->num_ok &= 6;                     /* the number re-rasterises for this victim */
    st.act_t = (u8)(fxb_global ? ACT_HIT : ACT_WIND);
    return 1;
}
#endif

// One tick of the action's clock without the combat core, for the measurement
// carriers: filming a frame or pricing it must see the clock a battle sees,
// hold included. `loop` restarts the action instead of resting on its last tick,
// which is what the cycle gate wants and what a film must never do.
static void fx_walk_step(u8 loop)
{
    if (fx_wash_hold()) return;
    if (++st.act_t >= fx_act_end()) st.act_t = (u8)(loop ? ACT_WIND : fx_act_end() - 1);
}

// The action's own end is untouched: the hold carries the extra frames, so a
// staged ability no longer stretches the timeline it runs on.
static u8 fx_act_end(void)
{
    return (u8)ACT_REWARD_END;
}

// What plays at each phase, per outcome category. This half is NOT measured: the
// primitives were chosen, and only the staging above comes from the original.
#define FX_KINDS 32                     // EFFECT_KIND_MASK + 1
static const u8 fx_table[FX_KINDS][4] = {   // gather, travel, impact, settle
    // The spike does NOT play at the impact: on the original the picture darkens with the
    // blow and the effect erupts about 0.6 s later (tools/effect_capture.py). Phase 2 is
    // the four flash frames, so the spike belongs to phase 3, which starts at ACT_HIT+4.
    [AB_DAMAGE]          = { FXP_RING,   FXP_SLASH,  FXP_NONE,   FXP_SPIKE },   // the sword arts: E173's spike
    // AB_CURE is the STATUS cure, not a heal: Heal (0x095) and Antidote (0x176) both
    // resolve to it with amount 0 -- the Squire's Heal restores no HP at all, it lifts
    // Poison, Darkness and Silence. HP restoration is AB_HEAL (Potion, amount 30). The
    // sparkle is right for it and a solid shape would not be: a cure is not a blow.
    [AB_CURE]            = { FXP_MOTES,  FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_HEAL]            = { FXP_MOTES,  FXP_NONE,   FXP_MOTES,  FXP_RING  },
    [AB_CLEANSE]         = { FXP_MOTES,  FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_REVIVE]          = { FXP_MOTES,  FXP_COLUMN, FXP_COLUMN, FXP_RING  },
    [AB_WISH]            = { FXP_MOTES,  FXP_BEAM,   FXP_MOTES,  FXP_NONE  },
    [AB_HP_DAMAGE_MP_HEAL] = { FXP_RING, FXP_BEAM,   FXP_BURST,  FXP_MOTES },
    [AB_MP_DAMAGE]       = { FXP_RING,   FXP_BEAM,   FXP_BURST,  FXP_NONE  },
    [AB_HP_MP_HEAL]      = { FXP_MOTES,  FXP_NONE,   FXP_MOTES,  FXP_RING  },
    [AB_MP_HEAL]         = { FXP_MOTES,  FXP_NONE,   FXP_MOTES,  FXP_NONE  },
    [AB_RAISE]           = { FXP_MOTES,  FXP_COLUMN, FXP_COLUMN, FXP_RING  },
    [AB_STATUS]          = { FXP_RING,   FXP_BEAM,   FXP_RING,   FXP_RING  },
    [AB_DEFEND]          = { FXP_RING,   FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_GOLEM]           = { FXP_RING,   FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_REFLECT]         = { FXP_RING,   FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_BRAVE]           = { FXP_MOTES,  FXP_NONE,   FXP_MOTES,  FXP_NONE  },
    [AB_FAITH]           = { FXP_MOTES,  FXP_NONE,   FXP_MOTES,  FXP_NONE  },
    [AB_SPEED]           = { FXP_RING,   FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_QUICK]           = { FXP_RING,   FXP_NONE,   FXP_RING,   FXP_RING  },
    [AB_DEATH]           = { FXP_COLUMN, FXP_BEAM,   FXP_BURST,  FXP_NONE  },
    [AB_BREAK]           = { FXP_RING,   FXP_SLASH,  FXP_BURST,  FXP_NONE  },
    [AB_EQUIP_BREAK]     = { FXP_RING,   FXP_SLASH,  FXP_BURST,  FXP_NONE  },
    [AB_STEAL_EQUIP]     = { FXP_NONE,   FXP_SLASH,  FXP_MOTES,  FXP_NONE  },
    [AB_STEAL_GIL]       = { FXP_NONE,   FXP_SLASH,  FXP_MOTES,  FXP_NONE  },
    [AB_STEAL_EXP]       = { FXP_NONE,   FXP_SLASH,  FXP_MOTES,  FXP_NONE  },
    [AB_CATCH]           = { FXP_NONE,   FXP_NONE,   FXP_RING,   FXP_NONE  },
};

#ifdef FFT_FX_BAKED
// Which ability has a bank is `ffex`, the ARCHIVED INDEX (fx_bank.h), never a
// table here: fifty effects cannot each be a code change and a rebuilt core.
// Holy will not be in it either way -- baking it takes about 118 KB because its
// flash covers 90 % of the screen, and `ti_fill_rule` says the same from the
// other end. An effect that big wants the disc primitive, not stored pictures.
#include "fx_bank.h"

// Whether the ability is in the index at all. This one STAYS RESIDENT: the
// schedule asks it every frame, and a zone call a frame would evict whatever
// image the battle is actually using. It is 98 bytes (measured by stubbing).
static u8 fx_baked_has(u16 abil)
{
    // ...and asked ~8 times a frame while an action plays: each a VAT search for the index
    // (resource_file, SymCmp), ~55k a frame (ti3ds-pc, 2026-12-14). The index does not change
    // during a battle and W is cleared for each one: the last answer is kept.
    u8 r;
    if (W && W->fh_k == (u16)(abil + 1)) return W->fh_r;
    r = (u8)(fx_index_find(abil) != RT_NULL);
    if (W) { W->fh_k = (u16)(abil + 1); W->fh_r = r; }
    return r;
}

#if FX_DRAW_HALF
#include "fx_prep.inc"          /* ...and here the preparation is the program's own */
#define FX_LOST 0               /* ...in blocks nobody else uses */
#else
// THE PREPARATION LIVES IN MOD_FX (fx_prep.inc, fx_baked.h). What is left here
// is the early-out and three calls: `fx_baked_for` reaches the image only when
// the ability has actually changed, which is once per action, on a wind-up
// frame the bench already counts as a stall.
//
// Each op answers whether it gave the pool back, because block 0 is the
// COMPANION'S block: once an effect has unpacked over it, the companion image
// loaded there is gone and `comp_id` has to say so.
static void fx_baked_for(u16 abil)
{
    if (fxb_resolved && abil == fxb_for) return;
    if (FX_PREP(251)) fx_pool_dropped();
}
// The companion is gone from the moment the pictures land, not when they are given back: with
// `comp_id` left standing, a wide monster drawn on the wind-up jumped into them (a Potion thrown
// next to a Red Panther, 3DS e7cb4772: Illegal Instruction).
static void fx_bank_borrow(void)
{
    FX_PREP(252); fx_pool_dropped();
}
// ...and a wide monster drawn since brings the companion back over them (the focused one, every
// frame): asked just before a picture of block 0 is drawn, which is then unpacked again.
#define FX_LOST comp_id
static void fx_bank_return(void)
{
    if (!fxb_borrowed && !fxb_packed) return;
    if (FX_PREP(253)) fx_pool_dropped();
}
#endif
#endif

// Whether what is about to be drawn is taller than the ordinary picture affords.
//
// It used to read `FX_SPIKE_H > FX_TALL`, which is two compile-time constants and
// has been true since the spike reached its full 82 rows -- so the cut-away fired
// for EVERY staged ability during the ice window, not only for the one that draws
// a spike. Wish (0x098) emptied the map for twenty frames and drew motes on it.
// The test is now what the ability's own phase-3 primitive is.
// METEOR'S CAMERA GOES UP TO MEET THE ROCK AND COMES DOWN WITH IT.
//
// The original pans 593 px into the sky to catch the meteor on its way down,
// then follows it to the ground, and that travel is half of what the effect
// IS. `cam_target` frames the victim at `head + FXB_CAM_PAD` above her feet,
// so raising the head while the rock falls raises the camera: it climbs over
// the first third of the fall and comes back down as the rock lands. The
// camera already eases toward its target, so this is a pan and not a jump, and
// `cam_clamp` keeps it on the map.
//
// It returns 0 for every other ability and every other primitive, so no other
// framing moves. `fxb_for` is tested rather than calling `fx_baked_for`: the
// camera runs before the effect on a frame and must not be the thing that
// resolves the index.
#ifdef FFT_FX_BAKED
// A BANK THAT FALLS FROM THE SKY (Choco Meteor): one number, the tick it lands on, gives
// both its height and the camera. The map goes down while the camera climbs to look for
// it, it comes in by the top, and the camera comes down with it; `ease` rounds both ends.
#define SKY_RISE 90                     // rows climbed: nothing but the sky is left
#define SKY_LEAD 28                     // `ease` runs some 28 rows behind a fall of 8 a tick
static s16 fx_sky_high(void)            // rows left to fall, 0 once landed or for any other effect
{
    u8 land = (u8)(fxb_tail & (FXI_SKY - FXI_SLOW - 1)), k = fxb_tail & FXI_SLOW ? 3 : 16;   // half rows a tick
    if (!(fxb_tail & FXI_SKY) || fxb_prim || !fx_wash_t || fx_wash_t >= land) return 0;
    return (s16)((u16)((u8)(land - (u8)fx_wash_t) * k) >> 1);
}
static s16 fx_sky_rise(void)
{
    s16 up = (s16)(fx_sky_high() - SKY_LEAD), t = (s16)(fx_wash_t << 2);
    if (up > t) up = t;
    return up < 0 ? 0 : up > SKY_RISE ? SKY_RISE : up;
}
#endif
static s16 fx_cam_rise(void)
{
#ifdef FFT_FX_BAKED
    if (fxb_for != st.abil || !fxb_ticks || !fx_wash_t) return 0;
    // THE PAN IS THE EFFECT FILE'S OWN CAMERA TRACK, read off the same table
    // as the shape. What was here was MT_RISE 46 over MT_CLIMB, held to
    // MT_HOLD, then back -- four numbers I invented. The original climbs 551
    // rows at its peak: the screen is pure sky and stays pure sky while the
    // rock falls through nothing, then comes down with it. The table saturates
    // at 110 because past the screen height it says the same thing.
    // INTERPOLATED, because the wash is now longer than the table. Sixty-four
    // rows over a hundred and fifty ticks means each row lasts two and a bit,
    // and a camera that jumps three rows and then waits reads as a stutter
    // where the whole point is a long, even fall. The shape may step; the
    // framing may not.
    // A PROGRAM CARRIES ITS OWN FRAMING. The pan is not a drawing call -- it is
    // a value the frame is composed against -- so it travels beside the ops,
    // one byte a tick. Without it a program-backed effect simply did not
    // panoramique at all, and the checksum said so before anything else did.
    if (fxb_prim == FXN_PROGRAM) {
        u16 ticks;
        if (!fxb_prog || fxb_prog_size < 2) return 0;
        ticks = (u16)((u16)fxb_prog[0] << 8 | fxb_prog[1]);
        if (!fx_wash_t || fx_wash_t >= ticks) return 0;
        return (s16)fxb_prog[2 + 2 * ticks + fx_wash_t];
    }
    if (fxb_prim == FXN_METEOR) {
        u16 q = (u16)((u16)(fx_wash_t ? fx_wash_t - 1 : 0) * fxb_rows);
        u16 a = (u16)(q / fxb_ticks), f = (u16)(q - a * fxb_ticks);
        s16 d0, d1;
        if (!fxb_rows) return 0;
        if (a >= fxb_rows) a = (u16)(fxb_rows - 1);
        d0 = (s16)fx_key_dy(a);
        d1 = (s16)fx_key_dy((u16)(a + 1 < fxb_rows ? a + 1 : a));
        {
            s16 pan = (s16)(d0 + (s16)(((s16)(d1 - d0) * (s16)f) / (s16)fxb_ticks));
#ifdef FFT_FX_RECORD
            fx_rec_tick = fx_wash_t;        /* the camera is asked before the drawing */
            FXR("cam", pan, 0, 0, 0, 0, 0, 0);
#endif
            return pan;
        }
    }
    // HOLY DOES NOT PAN. Its track reads 24 throughout with a few 20/21/22/23
    // in it -- decoder noise, four rows of it -- and feeding that to the camera
    // cost 90,000 cycles a frame: every wobble invalidates the kept picture.
    // A track whose whole range is under a tenth of the screen is a track that
    // stands still.
    return 0;
#else
    return 0;                           /* no index, no primitive, no pan */
#endif
}

// WILL THIS ACTION EVER TAKE A CUT-AWAY? Asked of the ABILITY, so the answer is
// the same on every frame of it.
//
// `fx_keep_serve` used to ask `fx_tall()`, which is a per-FRAME question: it is
// false while the wash winds up and true once the effect is tall, so an action
// whose cut-away starts late -- Meteor's, which begins when the camera starts
// climbing -- composed the kept picture first and threw it away afterwards. The
// comment in `fx_keep.inc` names that churn as where a PC/68000 divergence
// lived, and it was still there: a Meteor cut-away came back FBF8 against EEF0.
//
// Decided up front there is no churn: the keep is never taken over at all, and
// the two machines agree because neither of them has anything to agree about.
// THE CAMERA ABOVE THE MAP: there is no map to draw.
//
// Meteor's own camera track climbs 551 rows at its peak -- the original's
// screen is pure sky while the rock falls through nothing -- and the table
// saturates it at 110, past the hundred-row screen. On those frames there is
// nothing of the battlefield in frame at all, so the picture is a white field
// and two memsets, and the units standing on the ground are off-screen.
//
// This is NOT the cut-away that was removed. That one replaced a map that was
// in frame with a flat grey field, which is why it read as a hole; this draws
// what is actually there, and it is what the accepted mock-up shows too (its
// `shifted()` returns all-sky once the pan passes the screen height).
// MEASURED, AND IT DOES NOT PAY: flipping `fx_tall()` on and off through a
// wash is the churn this file's header warns about. The sky frames broke the
// kept picture on both sides of themselves -- 48 frames served fell to 33 and
// the peak went UP, 429,730 to 440,774 -- which is the same shape of mistake
// as the cut-away it replaced. Kept as a reading of the table, used by nothing.
static u8 fx_sky_only(void)
{
#ifdef FFT_FX_BAKED
    if (!fx_washing() || fxb_for != st.abil || !fxb_ticks) return 0;
    if (fxb_prim != FXN_METEOR) return 0;
    return (u8)(fx_key_dy(fx_key_at((u8)fx_wash_t, (u8)fxb_ticks,
                                    (u8)fxb_rows)) >= RT_H);
#else
    return 0;
#endif
}

static u8 fx_cutaway_action(void)
{
    u8 kind;
#ifdef FFT_FX_CUTAWAY_ALWAYS
    return 1;
#else
    // `fx_washes()` FIRST, and not only as a guard: it is what resolves the
    // index, and without it `fxb_entry` can still be clear on the action's
    // first frames. The test below then fell through to the procedural rule
    // and banned the kept picture for every BAKED effect too -- measured, Night
    // Sword went from 62 frames served to 0 and from 358,150 cycles to 425,142.
    if (!fx_washes()) return 0;
#ifdef FFT_FX_BAKED
    // `fx_baked_has` and not `fxb_entry`: the entry flag is only set once the
    // BANK has been resolved, and on the action's first frames the pool has not
    // been borrowed yet -- the test then fell through to the procedural rule
    // and banned the kept picture for every baked effect. The index lookup is
    // not repeated per frame (that cost 40,000 cycles a frame to the whole
    // catalogue); `fx_baked_for` is a no-op once the ability is resolved.
    fx_baked_for(st.abil);
    // NO BAKED EFFECT TAKES A CUT-AWAY ANY MORE, Meteor included. Looked at
    // frame by frame on the review sheet, the flat field was not a concession
    // but a hole: of twelve images pulled out of Meteor's panel, four were the
    // board, two the blast, and the rest an empty grey rectangle with one
    // silhouette standing in it. The map is what the effect plays OVER, and
    // the accepted four-grey mock-up keeps it.
    if (fx_baked_has(st.abil)) return 0;
#endif
    kind = (u8)(st.effect_kind & EFFECT_KIND_MASK);
    return (u8)(kind < FX_KINDS && fx_table[kind][3] == FXP_SPIKE
                && FX_SPIKE_H > FX_TALL);
#endif
}

static u8 fx_tall(void)
{
#ifdef FFT_FX_CUTAWAY_ALWAYS
    // A preview switch only: holds the cut-away for the whole wash so the "strict
    // minimum of map" can be looked at. The shipped rule is the one below.
    return (u8)(st.mode == M_ACT && st.act_t >= ACT_WIND && st.act_t < fx_act_end());
#else
    u8 kind;
    // The picture goes away for the EFFECT, not for the ability: the cut-away used
    // to stand for the whole wash and left twenty-five frames of empty grey field
    // with nothing happening on it.
    if (!fx_washing()) return 0;
#ifdef FFT_FX_BAKED
    // ...AND THE TICK GATE BELOW IS THE ICE PILLAR'S, not everyone's. It ends
    // the cut-away at 46 ticks, which is right for a spike that is over by then
    // and wrong for a 64-tick wash: Meteor's map came back for the last quarter
    // of its own blast with the kept picture banned, and that frame measured
    // 379,414.
    //
    // Through `fx_baked_for`, which is a no-op once the ability is resolved.
    // The first version read `fx_index_find` here instead -- the archived index,
    // looked up again on every frame of every ability -- and that cost about
    // 40,000 cycles a frame to EVERY effect in the catalogue.
    fx_baked_for(st.abil);
    if (fxb_entry || fxb_prim) return 0;        /* a baked effect keeps its map */
#endif
    if (fx_wash_t >= FX_ICE_LEN * 2) return 0;
    kind = (u8)(st.effect_kind & EFFECT_KIND_MASK);
#ifdef FFT_FX_BAKED
    // A baked effect needs no cut-away: its box is 43x62 where the procedural
    // spike is 82 rows of the whole picture, so the map stays.
    // METEOR TAKES THE CUT-AWAY FOR ITS WHOLE WASH, and here it is not a
    // concession but the picture: the original takes the map to 4.8 of 52.9 --
    // it is simply gone -- for the 1.52 s the effect lasts, and the rock falls
    // through nothing.
    //
    // It is also the only thing that pays for the camera pan. A moving camera
    // makes the kept picture useless (139,000 cycles a frame, measured), and an
    // action that takes a cut-away cannot keep its picture at all without the
    // PC and the 68000 disagreeing -- so for Meteor the keep is off either way,
    // and a wash with no kept picture and no cut-away is the worst of both:
    // 416,960 against a 360,000 budget. The cut-away draws a flat field and two
    // units, and that is what makes the pan affordable.
    if (fxb_entry) return 0;            /* a baked effect needs none, bank returned or not */
#endif
    return (u8)(kind < FX_KINDS && fx_table[kind][3] == FXP_SPIKE
                && FX_SPIKE_H > FX_TALL);
#endif
}

// The schedule: what the running action asks for this frame. Called before the dimming,
// because the dimming needs to know who stays bright. It reads the action the engine is
// already running and nothing else.
static void fx_schedule(const Feet *f, const u8 *vis)
{
    u8 t;
    (void)f; (void)vis;
    if (st.mode != M_ACT) { if (W->fx_sel) fx_focus(FX_NO_UNIT, 0); return; }
    t = st.act_t;
    // The wash starts with the BLOW, not with the wind-up. Captured on the original
    // (tools/effect_capture.py, Stasis Sword): the caster draws and raises the blade over
    // some twenty frames in full light, the picture darkens on the frame the swing goes
    // out, and the effect itself erupts about 0.6 s after that. Starting at ACT_WIND dimmed
    // the whole preparation, which the original shows lit -- and it charged FX_DARK_K for
    // eight frames that should not have been paying it.
    if (t < ACT_BLOW || t >= fx_act_end()) { if (W->fx_sel) fx_focus(FX_NO_UNIT, 0); return; }
    // The ability decides, not its outcome: the original's staging is a fact per
    // ability and the table above holds it, measured where it is known.
    if (!fx_washes()) { if (W->fx_sel) fx_focus(FX_NO_UNIT, 0); return; }
    // ...and the wash lasts exactly its own clock, which the action's waits out.
    // Once that has run out the picture comes back under the result.
    if (t >= ACT_HIT - 1 && !fx_washing())
        { if (W->fx_sel) fx_focus(FX_NO_UNIT, 0); return; }
    // The caster stays lit through the swing and the target takes over the moment
    // the effect erupts: on the original the lit figure is Agrias while the blade
    // travels, and the effect only appears on the target afterwards.
#ifdef FFT_CHAPTER
    // A monster's gesture holds the action past the blow: the map dims when it is over, once.
    if (!fx_wash_t && W->body_t < W->body_need) { if (W->fx_sel) fx_focus(FX_NO_UNIT, 0); return; }
#endif
    fx_focus(fx_wash_t ? fx_victim() : st.atk, 1);
}

#endif  /* MOD_CORE: the schedule pauses for the image's last two functions */
#if FX_DRAW_HALF
#if defined(FFT_FX_BAKED) && !MOD_CORE
// THE IMAGE CARRIES THE PREPARATION (fx_prep.inc). The schedule above compiled
// three callers instead; this is the code they reach. `fx_bank.h` comes with
// it because `fx_index_find` is where the entry is resolved, and the image
// cannot borrow the resident's copy any more than it can borrow its statics.
#include "fx_bank.h"
#include "fx_prep.inc"
#endif

// One primitive, placed for this phase. Separated from the schedule so the table says
// what plays and this says where, and neither has to know the other's business.
static void fx_draw(u8 which, u8 t, s16 ax, s16 ay, s16 bx, s16 by)
{
    switch (which) {
    case FXP_RING:   fx_ring(bx, (s16)(by + UNIT_FOOT), (s16)(4 + 2 * (t & 15)), 1); break;
    case FXP_SLASH:  fx_slash(ax, (s16)(ay + UNIT_FOOT / 2), bx, (s16)(by + UNIT_FOOT / 2), t, 1); break;
    case FXP_BURST:  fx_burst(bx, (s16)(by + UNIT_FOOT / 2), (s16)(3 + 4 * (t & 7)), 1); break;
    case FXP_BEAM:   fx_beam(ax, (s16)(ay + UNIT_FOOT / 2), bx, (s16)(by + UNIT_FOOT / 2), 1); break;
    case FXP_COLUMN: fx_column(bx, (s16)(by + UNIT_FOOT), t, 1); break;
    case FXP_MOTES:  fx_motes(bx, (s16)(by + UNIT_FOOT), t, 10, 1); break;
    case FXP_SPIKE:  fx_spike(bx, (s16)(by + UNIT_FOOT), t); break;
    default: break;
    }
}

#ifdef FFT_FX_BANKS
// One frame of a bank over whatever is on screen, its feet at (fx, fy). The
// schedule picked the part and the index inside it (fx_baked.inc); this is the
// pixel work, and it is the whole reason the banks could not stay resident.
static u8 fx_bank_blit(const u8 *base, u16 frame, s16 fx, s16 fy)
{
    const u8 *t, *src;
    s16 x, y, r;
    u16 w, h, off;
    if (!base || frame >= RD16(base, 2)) return 0;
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
#endif  /* FFT_FX_BANKS: fx_bank_blit */

// The drawing half. Everything below `fx_table` is reached from here and from
// nowhere else, which is what makes the cut possible at all.
#define FX_SOUL 64                      // the flight byte's bit: a ball that rises, then flies
#define FX_SOUL_FLY 24                  // its flight, the last ticks of (byte & 63)
#define FX_SOUL_UP 22                   // the rows from the chest to above the head
// FX_SOUL's bit with FX_JET or less under it: A JET ALONG A LINE (Black Ink, a line of two
// tiles). The original spawns it at the caster's mouth and throws it ahead with a drag, whoever
// stands there: half a tile out at first, two tiles at the end, over 4 * (byte & 63) ticks.
// From FX_JET + 1 to FX_SOUL_FLY: FROM THE VICTIM TO THE CASTER (Drain Touch: the blood leaves the
// one, arches over and falls on the other, which glows). On the victim at first, it flies for
// FX_DRAIN ticks and lands at tick 8 * (that - FX_JET), where it stays.
#define FX_JET 16
#define FX_DRAIN 16                     // a power of two: the way done in 32nds is a product
#define FX_DRAIN_UP 14                  // the top of its arch, in rows
static void fx_image(const FxArgs *A)
{
#ifdef FFT_FX_BANKS
    if (A->bank) {
        s16 x = A->bx, y = A->by;
        u16 u = (u16)(A->wash_t - 1);
        // IT LEAVES THE CASTER: the original spawns these particles on the attacker and a
        // cosine over their life draws them onto the target, head = flight + w(t) * (target -
        // flight). The same pictures slid by (1 - w) of the way between the two are that very
        // formula; w is its 3u2 - 2u3 in 32nds (Choco Ball: a flight of 25 ticks).
        // FX_SOUL: the Souls' ball. It rises from the caster's chest to above the head, then flies:
        // at rest when it leaves, pulled by a force that grows by the same 68/4096 a tick (emitters
        // 342:4, 343:5, 344:10, homing 0x80; battle_effect_integrate_particle_motion), so the way
        // done is the cube of the time: 21 ticks for one tile, 26 for three, FX_SOUL_FLY here.
        u8 d = A->dt;
        s16 k = 0, up = 0;                              // its way back to the caster (256ths), its height
        if ((u8)(d - FX_SOUL - 1) < FX_JET) {
            s16 dx = (s16)(x - A->ax), dy = (s16)(y - A->ay);
            s16 n = (u16)(dx + HW * 3 / 2) > HW * 3 ? 64 : 32, w;              // the victim on the second tile, or the first
            w = (s16)(8 * u / (u16)(d - FX_SOUL));
            w = w < 32 ? (s16)(32 - w) : 0;
            w = (s16)(64 - ((u16)(3 * w * w) >> 6));                            // 32nds of a tile
            x = (s16)(A->ax + (s16)(dx * w) / n);
            y = (s16)(A->ay + (s16)(dy * w) / n);
        } else if ((u8)(d - FX_SOUL - 1) < FX_SOUL_FLY) {
            s16 v = (s16)(8 * (d - FX_SOUL - FX_JET) - (s16)u);                   // the ticks before it lands
            if (v < FX_DRAIN) {
                u = v > 0 ? (u16)(v * (32 / FX_DRAIN)) : 0;                       // the same flight, backwards
                up = (s16)(FX_DRAIN_UP * u * (32 - u) >> 8);
                goto cosine;
            }
        } else if (u < (d & (FX_SOUL - 1))) {
            if (d & FX_SOUL) {
                u16 h = (u16)((d & (FX_SOUL - 1)) - FX_SOUL_FLY), v;
                if (u < h) { v = (u16)(32 * (h - u) / h); k = 256; up = (s16)(FX_SOUL_UP - (FX_SOUL_UP * (v * v) >> 10)); }
                else {
                    v = (u16)(64 * (u - h) / FX_SOUL_FLY);
                    k = (s16)(256 - ((u16)(v * v >> 4) * v >> 6)); up = (s16)(FX_SOUL_UP * k >> 8);
                }
            } else {
                u = (u16)(32 * u / d);
            cosine:
                k = (s16)((u16)(32768U - (u16)(u * u) * (u16)(96 - 2 * u)) >> 7);
            }
        }
        x = (s16)(x + (muls16((s16)(A->ax - x), k) >> 8));
        y = (s16)(y + (muls16((s16)(A->ay - y), k) >> 8) - up);
        fx_bank_blit(A->bank, A->bframe, x, y);
        return;
    }
#endif
    if (A->prog) {
        // A GLOBAL effect is anchored to the SCREEN, and the packer stored its
        // coordinates as drawn; anything else is anchored to its victim and
        // stored relative to it. Adding the anchor to an absolute coordinate
        // moved the whole effect by the victim's position -- the tape of the
        // replay said so on its first line, 135 against 215.
        fx_program(A->prog, A->prog_size, A->wash_t,
                   (s16)(A->global ? 0 : A->bx), (s16)(A->global ? 0 : A->by));
        return;
    }
    fx_draw(A->which, A->dt, A->ax, A->ay, A->bx, A->by);
}

#endif  /* FX_DRAW_HALF */
#if MOD_CORE

// On the PC, and in any build without modules, the image is the program: the
// two halves are the same code and the checksums compare like for like.
#ifndef FX_IMAGE
#define FX_IMAGE(a) fx_image(a)
#endif

// The animation, after the dimming and the focused unit, so it reads over both.
static void fx_play(const Feet *f, const u8 *vis)
{
    FxArgs A;
    u8 t = st.act_t, atk = st.atk, tgt = fx_victim(), phase, kind;
    s16 ax, ay, bx, by;
    if (st.mode != M_ACT || t < ACT_WIND || t >= fx_act_end()) return;
    if (atk >= NUNIT || tgt >= NUNIT) return;
    A.bank = RT_NULL;                   /* only the baked path sets it */
    // THE CAMERA LEAVES THE UNITS BEHIND, and that is the point of it. Meteor's
    // climbs ninety-five rows into the sky to meet the rock, so for the whole of
    // its loudest phase neither the caster nor the victim is on screen -- and
    // this line then returned without drawing anything at all. Nineteen frames
    // of nothing, which is exactly what "il ne se passe rien a l'ecran" was.
    //
    // An effect whose index entry carries `*` is GLOBAL: it plays once over the
    // area, it is anchored to the screen and not to a victim, and whether a
    // particular soldier is in frame has nothing to do with whether it draws.
    if (!vis[atk] || !vis[tgt]) {
#ifdef FFT_FX_BAKED
        fx_baked_for(st.abil);
        if (!(fxb_tail & FXI_SKY) && (!fxb_prim || !fxb_global)) return;
#else
        return;
#endif
    }
    ax = (s16)(f[atk].x - st.camx); ay = (s16)(f[atk].y - st.camy);
    bx = (s16)(f[tgt].x - st.camx); by = (s16)(f[tgt].y - st.camy);
    // While the wash runs the action's clock is held, so the phase comes from the
    // wash's own clock: the settle primitive, for as long as the hold lasts.
    phase = fx_wash_t ? 3 : t < ACT_BLOW ? 0 : t < ACT_HIT ? 1 : t < ACT_HIT + FX_FLASH ? 2 : 3;
    kind  = (u8)(st.effect_kind & EFFECT_KIND_MASK);
    if (kind >= FX_KINDS) return;
#ifdef FFT_FX_BAKED
    // The decoder's own picture instead of the primitive the table would draw:
    // same place, same window, one baked frame every two ticks.
    fx_baked_for(st.abil);
    if (fxb_prim) {
        // STRICTLY INSIDE the wash. `fx_wash_t` saturates at `fxb_ticks` and stays
        // there until the action's clock leaves its window, so drawing on `>= ticks`
        // left the last frame of the beam standing on screen for the rest of the
        // blow -- two black lines down a picture that had already lit up again.
        if (fx_wash_t && fx_wash_t < fxb_ticks) {
#ifdef FFT_FX_RECORD
            // The anchor travels with the recording: a victim-relative effect
            // has to be replayed against the same point it was drawn from.
            fx_rec_tick = fx_wash_t;
            FXR("tick", bx, by, fxb_ticks, fxb_head, fxb_global, 0, 0);
#endif
#if defined(FFT_FX_PRIMITIVES) && defined(FFT_FX_RECORD)
            // THE RECORDING IS TAKEN FROM THE PRIMITIVE ITSELF, so this is the
            // one build where the native renderer draws: the program that
            // ships is the log of these calls, which is what makes the replay
            // bit-identical by construction. Everywhere else the entry is
            // already a program and the image replays it.
            fx_native(fxb_prim, bx, by, (u8)fx_wash_t, (u8)fxb_ticks, fxb_head);
#else
            if (FX_LOST && fxb_packed) fx_bank_borrow();
            A.prog = fxb_prog; A.prog_size = fxb_prog_size;
            A.wash_t = fx_wash_t; A.bx = bx; A.by = by; A.global = fxb_global;
            FX_IMAGE(&A);
#endif
        }
        return;
    }
#ifdef FFT_FX_BANKS
    if (fxb_bank) {
        // `by` IS the victim's feet row: draw_unit_covered takes the same y and
        // subtracts UNIT_FOOT before blitting its 26 rows. The procedural
        // primitives are handed `by + UNIT_FOOT` and so sit 21 px lower, which
        // put the ice pillar in the river below the target instead of on its
        // tile. And nothing is drawn before the window: a baked effect replaces
        // the whole action, not just its last phase, so the gather and travel
        // primitives would otherwise still flash their bars over it.
        // The wash's own clock, not the action's: the action's is held at
        // ACT_HIT - 1 for exactly as long as this runs.
        // (t-1) * frames / ticks: the images spread evenly over the wash, whatever
        // fraction of them the bank kept. Both factors are small -- 64 ticks by 32
        // images -- so the product stays in 16 bits and this is one `divu`.
        if (fx_wash_t) {
            u16 frame = (u16)((u16)((fx_wash_t - 1) * fxb_frames) / fxb_ticks);
            if (frame < fxb_frames && fxb_parts) {
                u8 pt = 0;
                while (pt + 1 < fxb_parts && frame >= fxb_first[pt + 1]) pt++;
                if (!pt && FX_LOST) fx_bank_borrow();
                A.prog = RT_NULL;
                A.bank = fxb_part[pt];
                A.bframe = (u16)(frame - fxb_first[pt]);
                A.ax = ax; A.ay = ay; A.bx = bx; A.by = (s16)(by - fx_sky_high());
                A.wash_t = fx_wash_t; A.dt = (u8)(fxb_tail & FXI_SKY ? 0 : fxb_tail);
                FX_IMAGE(&A);
            }
        }
        return;
    }
#endif
    // An ability the index names draws ITS effect and nothing else, for the
    // whole action -- including the ticks after `fx_bank_return()` has given
    // the pool back, where the procedural primitive used to reappear.
    //
    // AFTER THE BANK, NOT BEFORE IT. This guard was written when every index
    // entry was a program or a primitive, so `fxb_entry` meant "handled above".
    // A BAKED entry sets `fxb_entry` too and sets no `fxb_prim`, so standing
    // here it returned before the blit and the ability drew NOTHING AT ALL --
    // a clean board, the right cycles, and the only tell was a frame peak that
    // never moved off its no-effect value (322,480 at every instant).
    if (fxb_entry) return;
#endif
    A.prog = RT_NULL;
    A.which = fx_table[kind][phase];
    A.dt = (u8)(fx_wash_t ? fx_wash_t - 1
                : phase == 0 ? ACT_BLOW - t : phase == 1 ? t - ACT_BLOW
                : phase == 2 ? t - ACT_HIT : t - ACT_HIT - FX_FLASH);
    A.ax = ax; A.ay = ay; A.bx = bx; A.by = by;
    FX_IMAGE(&A);
}
#endif  /* MOD_CORE */
