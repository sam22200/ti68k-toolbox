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

void _main(void)
{
    short i;
    void *plane = malloc(LCD_SIZE * 2);
    if (!plane) return;
    lp = plane;
    dp = (unsigned char *)plane + LCD_SIZE;
    for (i = 0; i < 16; i++) { sprite[i] = 0x3C3C; mask[i] = 0xC3C3; }

    BENCH_NAME(1, "13 grey masked 16x16");
    BENCH_NAME(2, "4 dithered flats 32x32");
    BENCH_NAME(3, "10 single pixels");
    BENCH_NAME(4, "13 dirty-box restores");
    BENCH_NAME(5, "the whole frame");
    BENCH_NAME(6, "10 pixels written by hand");
    BENCH_NAME(7, "13 grey masked 8x8");

    BENCH_BEGIN(5);
    BENCH_BEGIN(4); restore_boxes(SPRITES); BENCH_END(4);
    BENCH_BEGIN(1); draw_sprites(SPRITES);  BENCH_END(1);
    BENCH_BEGIN(2); draw_flats(FLATS);      BENCH_END(2);
    BENCH_BEGIN(3); draw_pixels(PIXELS);    BENCH_END(3);
    BENCH_END(5);
    BENCH_BEGIN(6); draw_pixels_raw(PIXELS); BENCH_END(6);
    BENCH_BEGIN(7); draw_sprites8(SPRITES);  BENCH_END(7);

    BENCH_SHOT(lp);
    BENCH_STOP();
    free(plane);
}
