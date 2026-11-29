// What one frame of an original effect really costs on the calculator.
//
// The TI budget in `effects-on-ti.md` was built from per-routine costs looked
// up in the knowledge base and multiplied by quad counts. That is an estimate,
// not a measurement: it ignores the clip tests, the ordering-table sort, the
// dirty-box restore and the particle step. This runs the three drawing
// routines the plan actually calls for, at the counts one frame asks for, under
// ti-cycles on datasheet timings.
//
//   ti-cc -o effect_draw_bench effect_draw_bench.c -DBENCH && ti-cycles effect_draw_bench.89z
#define USE_TI89
#define SAVE_SCREEN
#include <tigcclib.h>
#include "extgraph.h"
#include "../../../tools/m68kbench/bench.h"

#define SPRITES 13   /* grey masked 16x16: Stasis Sword's mean frame */
#define FLATS    4   /* dithered 32x32 */
#define PIXELS  10   /* a spark is one pixel OR */

static unsigned short sprite[16], mask[16];
static unsigned char *lp, *dp;

static void draw_sprites(short n)
{
    short i;
    for (i = 0; i < n; i++)
        GrayClipSprite16_MASK_R(7 + 11 * (i & 7), 5 + 9 * (i & 3), 16,
                                sprite, sprite, mask, mask, lp, dp);
}

static void draw_flats(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 4 + 30 * (i & 3), y = 6 + 20 * (i & 1);
        GrayFastFillRect_R(lp, dp, x, y, x + 31, y + 31, COLOR_LIGHTGRAY);
    }
}

static void draw_pixels(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 20 + 7 * i, y = 30 + 3 * (i & 7);
        GrayFastFillRect_R(lp, dp, x, y, x, y, COLOR_WHITE);
    }
}

/* A spark written by hand: the mask and the row offset the knowledge base
 * gives, both planes, no call. This is what 200 cycles a pixel assumed. */
static void draw_pixels_raw(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 20 + 7 * i, y = 30 + 3 * (i & 7);
        short rowbyte = (short)((y * 30) + (x >> 3));
        unsigned char bit = (unsigned char)(0x80u >> (x & 7));
        lp[rowbyte] |= bit;
        dp[rowbyte] |= bit;
    }
}

/* In two colours an effect's own quads are one plane, not two. The grey routine
 * writes light and dark; this writes one. Whether the effect halves with the
 * screen is the question the two-colour concession really turns on. */
static void draw_sprites_mono(short n)
{
    short i;
    for (i = 0; i < n; i++)
        ClipSprite16_MASK_R(7 + 11 * (i & 7), 5 + 9 * (i & 3), 16, sprite, mask, lp);
}

static void draw_flats_mono(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 4 + 30 * (i & 3), y = 6 + 20 * (i & 1);
        FastFillRect_R(lp, x, y, x + 31, y + 31, 0xFFFFFFFFul);
    }
}

/* A large solid shape in two colours reads as a hole. The fix is a checkerboard,
 * and the question is what it costs: ExtGraph's FastFillRect_R writes the same
 * long on every row, so it gives vertical stripes for free but not a checker.
 * These two measure the alternative -- a hand loop writing 0xAAAA/0x5555 by row. */
static void draw_flats_checker(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = (short)((4 + 30 * (i & 3)) & ~31), y = 6 + 20 * (i & 1), r;
        for (r = 0; r < 32; r++) {
            unsigned long *d = (unsigned long *)(lp + (long)(y + r) * 30 + (x >> 3));
            d[0] = (r & 1) ? 0xAAAAAAAAul : 0x55555555ul;
        }
    }
}

/* ...and the same shape in vertical stripes, which IS one FastFillRect call. */
static void draw_flats_striped(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 4 + 30 * (i & 3), y = 6 + 20 * (i & 1);
        FastFillRect_R(lp, x, y, x + 31, y + 31, 0xAAAAAAAAul);
    }
}

/* When a pile of quads overlaps into one blob, draw the blob once. Flare's ball
 * is about 145 quads on its peak frame and comes out as a single shape covering
 * 30 % of the screen; Meteor's rock is 50 %. A span-filled ellipse with a
 * checkerboard is the whole thing in one primitive.
 *
 * It has to be written a BYTE at a time, not a pixel at a time: the first
 * version set each pixel with a shift and a mask and measured 1,395,602 cycles
 * for one 80x78 disc -- worse than the 145 quads it replaces. Filling whole
 * bytes with the row's checker pattern and masking only the two ragged ends is
 * the same picture. */
/* The profile is a TABLE, not a square root in a loop. The first version solved
 * for each row's half-width with 32-bit multiplies and measured 848,238 cycles
 * for one disc -- `__mulsi3` forty times a row, exactly what the project's rules
 * say never to put in a loop. Generated offline, one byte a row. */
static const unsigned char disc_half[79] = {0, 8, 12, 15, 17, 19, 21, 22, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 38, 38, 39, 39, 39, 39, 39, 39, 39, 39, 40, 39, 39, 39, 39, 39, 39, 39, 39, 38, 38, 38, 38, 37, 37, 36, 36, 35, 35, 34, 34, 33, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 22, 21, 19, 17, 15, 12, 8, 0};
static const unsigned char disc_half20[41] = {0, 6, 8, 10, 11, 13, 14, 15, 16, 16, 17, 17, 18, 18, 19, 19, 19, 19, 19, 19, 20, 19, 19, 19, 19, 19, 19, 18, 18, 17, 17, 16, 16, 15, 14, 13, 11, 10, 8, 6, 0};
static const unsigned char disc_half49[99] = {0, 11, 15, 18, 21, 24, 26, 28, 30, 31, 33, 34, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 45, 46, 47, 47, 48, 49, 49, 50, 50, 51, 51, 51, 52, 52, 53, 53, 53, 53, 54, 54, 54, 54, 54, 54, 54, 54, 54, 55, 54, 54, 54, 54, 54, 54, 54, 54, 54, 53, 53, 53, 53, 52, 52, 51, 51, 51, 50, 50, 49, 49, 48, 47, 47, 46, 45, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 34, 33, 31, 30, 28, 26, 24, 21, 18, 15, 11, 0};
static const unsigned char disc_rock[79] = {0, 7, 11, 13, 16, 19, 23, 26, 28, 29, 28, 28, 29, 30, 33, 35, 35, 35, 34, 33, 33, 32, 32, 30, 29, 29, 31, 35, 39, 41, 41, 40, 38, 38, 39, 42, 44, 45, 45, 45, 44, 44, 43, 42, 39, 35, 32, 31, 33, 35, 37, 37, 36, 34, 32, 32, 33, 34, 35, 36, 36, 36, 37, 37, 36, 34, 30, 27, 24, 23, 23, 23, 21, 19, 16, 13, 10, 7, 0};
static const unsigned char *disc_tbl = disc_half;

static void draw_disc(short cx, short cy, short rx, short ry)
{
    short y;
    (void)rx;
    for (y = -ry; y <= ry; y++) {
        short half = disc_tbl[y + ry], py = (short)(cy + y), x0, x1, a, b;
        unsigned char *row, pat;
        if (py < 0 || py >= 100) continue;
        x0 = (short)(cx - half); x1 = (short)(cx + half);
        if (x0 < 0) x0 = 0;
        if (x1 > 159) x1 = 159;
        row = lp + (long)py * 30;
        pat = (py & 1) ? 0x55 : 0xAA;
        a = (short)(x0 >> 3); b = (short)(x1 >> 3);
        if (a == b) {
            unsigned char m = (unsigned char)((0xFF >> (x0 & 7)) & (0xFF << (7 - (x1 & 7))));
            row[a] = (unsigned char)((row[a] & ~m) | (pat & m));
        } else {
            unsigned char ml = (unsigned char)(0xFF >> (x0 & 7));
            unsigned char mr = (unsigned char)(0xFF << (7 - (x1 & 7)));
            short k;
            row[a] = (unsigned char)((row[a] & ~ml) | (pat & ml));
            for (k = (short)(a + 1); k < b; k++) row[k] = pat;
            row[b] = (unsigned char)((row[b] & ~mr) | (pat & mr));
        }
        row[x0 >> 3] |= (unsigned char)(0x80u >> (x0 & 7));      /* le contour */
        row[x1 >> 3] |= (unsigned char)(0x80u >> (x1 & 7));
    }
}

/* The same disc in FOUR greys: a grey halo and a white core, two spans a row
 * instead of one. The question the disc raises is whether four greys become
 * affordable again once the blob is one primitive, and this is the number that
 * answers it. The core's half-width is taken from the same table, shortened. */
static void draw_disc_grey(short cx, short cy, short ry)
{
    short y;
    for (y = -ry; y <= ry; y++) {
        short half = disc_tbl[y + ry], py = (short)(cy + y), inner = (short)(half - 6);
        unsigned char *rl, *rd;
        short x0, x1, a, b, k;
        if (py < 0 || py >= 100) continue;
        rl = lp + (long)py * 30; rd = dp + (long)py * 30;
        x0 = (short)(cx - half); x1 = (short)(cx + half);
        if (x0 < 0) x0 = 0;
        if (x1 > 159) x1 = 159;
        a = (short)(x0 >> 3); b = (short)(x1 >> 3);
        for (k = a; k <= b; k++) { rl[k] = 0xFF; rd[k] = 0x00; }   /* le halo, gris */
        if (inner > 0) {                                            /* le coeur, blanc */
            x0 = (short)(cx - inner); x1 = (short)(cx + inner);
            if (x0 < 0) x0 = 0;
            if (x1 > 159) x1 = 159;
            a = (short)(x0 >> 3); b = (short)(x1 >> 3);
            for (k = a; k <= b; k++) { rl[k] = 0x00; rd[k] = 0x00; }
        }
    }
}

static void draw_sprites8_mono(short n)
{
    short i;
    for (i = 0; i < n; i++)
        ClipSprite8_MASK_R(7 + 11 * (i & 7), 5 + 9 * (i & 3), 8,
                           (unsigned char *)sprite, (unsigned char *)mask, lp);
}

/* A second size for the mono flat, so the setup and the per-pixel cost can be
 * separated instead of extrapolated from one point. */
static void draw_flats16_mono(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 4 + 30 * (i & 3), y = 6 + 20 * (i & 1);
        FastFillRect_R(lp, x, y, x + 15, y + 15, 0xFFFFFFFFul);
    }
}

static void draw_sprites8(short n)
{
    short i;
    for (i = 0; i < n; i++)
        GrayClipSprite8_MASK_R(7 + 11 * (i & 7), 5 + 9 * (i & 3), 8,
                               (unsigned char *)sprite, (unsigned char *)sprite,
                               (unsigned char *)mask, (unsigned char *)mask, lp, dp);
}

/* The restore the plan forgot: a frame has to put the scene back where the
 * previous frame's particles were before it draws the new ones. */
static void restore_boxes(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = 7 + 11 * (i & 7), y = 5 + 9 * (i & 3);
        GrayFastFillRect_R(lp, dp, x, y, x + 15, y + 15, COLOR_BLACK);
    }
}

/* The restore a port would actually write: the scene's own bytes copied back
 * over the box, long by long, both planes. A fill paints a colour; this puts
 * the picture back, which is what a restore has to do anyway, and the engine
 * already keeps that copy (`W->bg`). Boxes are snapped to the long so the copy
 * is aligned, which is what makes it a `move.l` run. */
static unsigned char *srcl, *srcd;
static void restore_boxes_copy(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = (short)((7 + 11 * (i & 7)) & ~31), y = 5 + 9 * (i & 3);
        short longs = 1, r;                   /* 16 px wide: one long a row */
        for (r = 0; r < 16; r++) {
            unsigned long *dl = (unsigned long *)(lp + (long)(y + r) * 30 + (x >> 3));
            unsigned long *dd = (unsigned long *)(dp + (long)(y + r) * 30 + (x >> 3));
            const unsigned long *sl = (const unsigned long *)(srcl + (long)(y + r) * 30 + (x >> 3));
            const unsigned long *sd = (const unsigned long *)(srcd + (long)(y + r) * 30 + (x >> 3));
            short k;
            for (k = 0; k < longs; k++) { dl[k] = sl[k]; dd[k] = sd[k]; }
        }
    }
}

/* What the port could put back instead of the whole two-plane picture, which the
 * engine measures at 39,892 a frame in situ:
 *   - only the rows an effect touches (40 of 100 here);
 *   - only ONE plane, the screen read as two colours for the length of the wash,
 *     which also makes the 42,010-cycle dimming pointless -- black and white have
 *     nothing to dim.
 * The loop is the engine's own (screen_scene): five long words a row, both planes
 * or one. */
static void put_back(short y0, short rows, short planes)
{
    short y;
    for (y = y0; y < y0 + rows; y++) {
        long o = (long)y * 30;
        unsigned long *a = (unsigned long *)(lp + o);
        const unsigned long *p = (const unsigned long *)(srcl + o);
        a[0] = p[0]; a[1] = p[1]; a[2] = p[2]; a[3] = p[3]; a[4] = p[4];
        if (planes == 2) {
            unsigned long *b = (unsigned long *)(dp + o);
            const unsigned long *q = (const unsigned long *)(srcd + o);
            b[0] = q[0]; b[1] = q[1]; b[2] = q[2]; b[3] = q[3]; b[4] = q[4];
        }
    }
}

/* ...and the restore that goes with a one-plane screen. */
static void restore_boxes_mono(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = (short)((7 + 11 * (i & 7)) & ~31), y = 5 + 9 * (i & 3), r;
        for (r = 0; r < 16; r++) {
            long o = (long)(y + r) * 30 + (x >> 3);
            *(unsigned long *)(lp + o) = *(const unsigned long *)(srcl + o);
        }
    }
}

/* The same two, through `memcpy`: GCC4TI's is a `movem` run, and a port would
 * call it rather than write the loop above. The pair is the point -- a hand C
 * loop and the library routine are not the same number. */
static void restore_boxes_memcpy(short n)
{
    short i;
    for (i = 0; i < n; i++) {
        short x = (short)((7 + 11 * (i & 7)) & ~31), y = 5 + 9 * (i & 3);
        long o = (long)y * 30 + (x >> 3);
        short r;
        for (r = 0; r < 16; r++, o += 30) {
            memcpy(lp + o, srcl + o, 4);
            memcpy(dp + o, srcd + o, 4);
        }
    }
}

static void restore_screen_memcpy(void)
{
    memcpy(lp, srcl, 100 * 30);
    memcpy(dp, srcd, 100 * 30);
}

/* And the whole screen put back, which is what the engine books as BG_K = 25k:
 * the same copy over 160x100, to check that constant against the datasheet. */
static void restore_screen(void)
{
    unsigned long *dl = (unsigned long *)lp, *dd = (unsigned long *)dp;
    const unsigned long *sl = (const unsigned long *)srcl, *sd = (const unsigned long *)srcd;
    short k;
    for (k = 0; k < 100 * 30 / 4; k++) { dl[k] = sl[k]; dd[k] = sd[k]; }
}

void _main(void)
{
    short i;
    void *plane = malloc(LCD_SIZE * 4);
    if (!plane) return;
    lp = plane;
    dp = (unsigned char *)plane + LCD_SIZE;
    srcl = (unsigned char *)plane + 2 * LCD_SIZE;   /* the kept picture */
    srcd = (unsigned char *)plane + 3 * LCD_SIZE;
    for (i = 0; i < 16; i++) { sprite[i] = 0x3C3C; mask[i] = 0xC3C3; }

    BENCH_NAME(1, "13 grey masked 16x16");
    BENCH_NAME(2, "4 dithered flats 32x32");
    BENCH_NAME(3, "10 single pixels");
    BENCH_NAME(4, "13 dirty-box restores");
    BENCH_NAME(5, "the whole frame");
    BENCH_NAME(6, "10 pixels written by hand");
    BENCH_NAME(7, "13 grey masked 8x8");
    BENCH_NAME(8, "13 box restores by copy 16x16");
    BENCH_NAME(9, "the whole screen put back");
    BENCH_NAME(10, "13 box restores by memcpy 16x16");
    BENCH_NAME(11, "the whole screen by memcpy");
    BENCH_NAME(12, "put back 100 rows, 2 planes");
    BENCH_NAME(13, "put back 100 rows, 1 plane");
    BENCH_NAME(14, "put back 40 rows, 2 planes");
    BENCH_NAME(15, "put back 40 rows, 1 plane");
    BENCH_NAME(16, "13 mono masked 16x16");
    BENCH_NAME(17, "4 mono flats 32x32");
    BENCH_NAME(18, "13 mono masked 8x8");
    BENCH_NAME(19, "4 mono flats 16x16");
    BENCH_NAME(20, "13 box restores, 1 plane");
    BENCH_NAME(21, "4 checkerboard flats 32x32");
    BENCH_NAME(22, "4 striped flats 32x32");
    BENCH_NAME(23, "one checkered disc 80x78");
    BENCH_NAME(24, "one checkered disc 40x40");
    BENCH_NAME(25, "one checkered disc 110x98");
    BENCH_NAME(26, "one lumpy disc 80x78");
    BENCH_NAME(27, "one grey disc 80x78, 2 planes");
    BENCH_NAME(28, "one grey disc 110x98, 2 planes");

    BENCH_BEGIN(5);
    BENCH_BEGIN(4); restore_boxes(SPRITES); BENCH_END(4);
    BENCH_BEGIN(1); draw_sprites(SPRITES);  BENCH_END(1);
    BENCH_BEGIN(2); draw_flats(FLATS);      BENCH_END(2);
    BENCH_BEGIN(3); draw_pixels(PIXELS);    BENCH_END(3);
    BENCH_END(5);
    BENCH_BEGIN(6); draw_pixels_raw(PIXELS); BENCH_END(6);
    BENCH_BEGIN(7); draw_sprites8(SPRITES);  BENCH_END(7);
    BENCH_BEGIN(8); restore_boxes_copy(SPRITES); BENCH_END(8);
    BENCH_BEGIN(9); restore_screen();            BENCH_END(9);
    BENCH_BEGIN(10); restore_boxes_memcpy(SPRITES); BENCH_END(10);
    BENCH_BEGIN(11); restore_screen_memcpy();       BENCH_END(11);
    BENCH_BEGIN(12); put_back(0, 100, 2);           BENCH_END(12);
    BENCH_BEGIN(13); put_back(0, 100, 1);           BENCH_END(13);
    BENCH_BEGIN(14); put_back(30, 40, 2);           BENCH_END(14);
    BENCH_BEGIN(15); put_back(30, 40, 1);           BENCH_END(15);
    BENCH_BEGIN(16); draw_sprites_mono(SPRITES);    BENCH_END(16);
    BENCH_BEGIN(17); draw_flats_mono(FLATS);        BENCH_END(17);
    BENCH_BEGIN(18); draw_sprites8_mono(SPRITES);   BENCH_END(18);
    BENCH_BEGIN(19); draw_flats16_mono(FLATS);      BENCH_END(19);
    BENCH_BEGIN(20); restore_boxes_mono(SPRITES);   BENCH_END(20);
    BENCH_BEGIN(21); draw_flats_checker(FLATS);     BENCH_END(21);
    BENCH_BEGIN(22); draw_flats_striped(FLATS);     BENCH_END(22);
    BENCH_BEGIN(23); disc_tbl = disc_half;
                     draw_disc(80, 50, 40, 39);     BENCH_END(23);
    BENCH_BEGIN(24); disc_tbl = disc_half20;
                     draw_disc(80, 50, 20, 20);     BENCH_END(24);
    BENCH_BEGIN(25); disc_tbl = disc_half49;
                     draw_disc(80, 50, 55, 49);     BENCH_END(25);
    BENCH_BEGIN(26); disc_tbl = disc_rock;
                     draw_disc(80, 50, 40, 39);     BENCH_END(26);
    BENCH_BEGIN(27); disc_tbl = disc_half;
                     draw_disc_grey(80, 50, 39);    BENCH_END(27);
    BENCH_BEGIN(28); disc_tbl = disc_half49;
                     draw_disc_grey(80, 50, 49);    BENCH_END(28);

    BENCH_SHOT(lp);
    BENCH_STOP();
    free(plane);
}
