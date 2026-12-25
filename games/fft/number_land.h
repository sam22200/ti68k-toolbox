// FFT's amounts land digit by digit (the decompilation's battle_gfx_animate_post_action_text,
// its curves at 0x80067bac in BATTLE.BIN): the units first, the tens three frames later, the
// hundreds three after. Each digit grows from half its size to full in three game frames, dips
// once to 7/8 and stays. The original scales about a point 48 pixels over the feet for a loss,
// so a digit comes DOWN, and about one 16 pixels over them for a gain, so it comes UP.
// Four-pixel digits cannot be scaled: only the travel of their centre is kept, 24 * (1 - zoom)
// source pixels at the port's 4:7. One game frame here is one of the original's.
#define NUM_STEP 3                      // frames between two digits
#define NUM_LANDS 5                     // a digit's own frames, still on the last
#define NUM_LANDED (2 * NUM_STEP + NUM_LANDS - 1)   // every digit at rest: the plain glyph
#define NUM_ROWS 7                      // a glyph's rows, its first and last blank for the rim
#define NUM_FAR 7                       // the longest travel, either way
#define NUM_TALL (NUM_ROWS + 2 * NUM_FAR)
static const s8 num_travel[2][NUM_LANDS] = {
    {NUM_FAR, 2, 0, 2, 0},              // zoom 1/2, 0.87, 1, 7/8, 1
    {5, -3, -3, 1, 0}};                 // a critical overshoots: 0.6, 1.2, 1.2, 0.95, 1

// The cells of a glyph `width` pixels wide, `tail` of them a suffix: its text starts on column
// 1 and its signs and digits all advance four pixels.
#define NUM_CELLS(width, tail) ((u8)((u8)((width) - (tail) + 2) >> 2))
// Whether an amount's glyph starts with a '+': its first cell has ink on the second inked row
// but, unlike a digit's, none on the first ('-' has none on either).
#define NUM_GAIN(g) (!((g)[1] & 0x78000000UL) && ((g)[2] & 0x78000000UL))

// The rim of `h` glyph rows, whose last is blank: mask[] opens the glyph grown by one pixel,
// halo[] is that growth alone.
static void number_rim(const u32 *g, u32 *mask, u32 *halo, u8 h)
{
#ifdef __m68k__
    register u32 prev asm("d0") = 0;
    register u16 n asm("d1") = h - 2;
    register const u32 *a asm("a0") = g;
    register u32 *b asm("a1") = mask;
    asm volatile(
        "0: move.l (%2)+,%%d2; or.l %%d2,%0; or.l (%2),%0;"
        "move.l %0,%%d3; add.l %%d3,%%d3; or.l %0,%%d3; lsr.l #1,%0; or.l %0,%%d3;"
        "move.l %%d2,%0; eor.l %%d3,%%d2; move.l %%d2,(%4)+;"
        "not.l %%d3; move.l %%d3,(%3)+; dbra %1,0b;"
        "move.l %0,%%d3; add.l %%d3,%%d3; or.l %0,%%d3; lsr.l #1,%0; or.l %0,%%d3;"
        "move.l %%d3,(%4); not.l %%d3; move.l %%d3,(%3)"
        : "+d"(prev), "+d"(n), "+a"(a), "+a"(b), "+a"(halo) : : "d2", "d3", "cc", "memory");
#else
    u8 r;
    for (r = 0; r < h; r++) {
        u32 m = g[r] | (r ? g[r - 1] : 0) | (r < h - 1 ? g[r + 1] : 0);
        m |= m << 1 | m >> 1;
        mask[r] = ~m; halo[r] = m ^ g[r];
    }
#endif
}

// Glyph `g` as it stands `t` frames after the impact (t < NUM_LANDED), composed into
// out[NUM_TALL]: returns its rows, the first of them *top pixels from the glyph's place and at
// out + NUM_FAR + *top. The third cell takes the rest of the text along (a sign before three
// digits); a suffix comes with the units.
static u8 number_land(u32 *out, const u32 *g, u8 cells, u8 t, u8 crit, s16 *top)
{
    const s8 *travel = num_travel[crit != 0];
    u32 *o = out + NUM_TALL, from = 0xffffffffUL >> (u16)(4 * cells - 3);
    s16 gain = NUM_GAIN(g) ? 0 : -1, low = NUM_FAR, high = -NUM_FAR;
    do *--o = 0; while (o != out);
    out += NUM_FAR;
    if (cells > 3) cells = 3;
#ifdef __m68k__
    {
        register u32 d0 asm("d0") = from;
        register u16 d1 asm("d1") = t;
        register u16 d2 asm("d2") = cells;
        register u32 *a0 asm("a0") = out;
        register const u32 *a1 asm("a1") = g;
        register const s8 *a2 asm("a2") = travel;
        asm volatile(
            "movem.l %%d3-%%d7/%%a3-%%a6,-(%%sp);"
            "move.w %3,%%d7; move.w %4,%%a5; move.w %5,%%a6; clr.l -(%%sp);"  // low, high; (sp): seen
            "0: subq.w #1,%%d2; bne.s 1f; moveq #-1,%%d0;"      // the last cell: all the rest
            "1: moveq #0,%%d3; cmp.w #5,%%d1; bcc.s 2f; move.b (%%a2,%%d1.w),%%d3; ext.w %%d3;"
            "2: eor.w %%d7,%%d3; sub.w %%d7,%%d3;"              // from above unless gained
            "cmp.w %%a5,%%d3; bge.s 3f; move.w %%d3,%%a5;"
            "3: cmp.w %%a6,%%d3; ble.s 4f; move.w %%d3,%%a6;"
            "4: move.l (%%sp),%%d4; eor.l %%d0,%%d4; move.l %%d0,(%%sp);"
            "add.w %%d3,%%d3; add.w %%d3,%%d3; lea 4(%%a0,%%d3.w),%%a4; lea 4(%%a1),%%a3; moveq #4,%%d5;"
            "5: move.l (%%a3)+,%%d6; and.l %%d4,%%d6; or.l %%d6,(%%a4)+; dbra %%d5,5b;"
            "move.l %%d0,%%d4; lsl.l #4,%%d4; or.l %%d4,%%d0;"
            "tst.w %%d2; beq.s 6f; subq.w #3,%%d1; bcc.s 0b;"
            "6: addq.l #4,%%sp; move.w %%a5,%%d0; move.w %%a6,%%d1;"
            "movem.l (%%sp)+,%%d3-%%d7/%%a3-%%a6"
            : "+d"(d0), "+d"(d1), "+d"(d2) : "ad"(gain), "i"(NUM_FAR), "i"(-NUM_FAR), "a"(a0), "a"(a1), "a"(a2)
            : "cc", "memory");
        low = (s16)d0; high = (s16)d1;
    }
#else
    {
        u32 seen = 0;
        for (;;) {                                  // the cells already there, the units first
            s16 d = t < NUM_LANDS ? travel[t] : 0;
            u8 r;
            if (!--cells) from = 0xffffffffUL;
            d = (s16)((d ^ gain) - gain);           // from above unless gained
            if (d < low) low = d;
            if (d > high) high = d;
            for (r = 1; r < NUM_ROWS - 1; r++) out[d + r] |= g[r] & (from ^ seen);
            seen = from; from |= from << 4;
            if (!cells || t < NUM_STEP) break;
            t -= NUM_STEP;
        }
    }
#endif
    *top = low;
    return (u8)(high - low + NUM_ROWS);
}
