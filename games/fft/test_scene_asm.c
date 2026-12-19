// scene_asm.inc's 68000 routines against their C versions, on the TI binary under ti-cycles:
// fcopy against memcpy (every size up to 600, every alignment, the bytes around untouched) and
// bg_rows against bg_rows_c (random shifts, rows, widths, strides), cv_rows against cv_rows_c
// (every shift, both scene widths, both row pitches), glint_rows against glint_rows_c (random glints and cameras,
// on and off the screen), fzero against memset (every size up to 300, the bytes around
// untouched), panel_rows against panel_rows_c (random panels and rows), ui_text against
// ui_text_c (random strings, fonts, colours, positions and limits), outline_rows against
// outline_rows_c (random ink, packed panel rows), cover_row, depth_xor, shade_longs, mask_words and
// blit_rows against their C (random spans, depths, words, rows). `make scene-asm-test`
// builds it and fails unless it prints 0 diffs.
//   value 1: trials, value 2: bytes that differ (must be 0); zones: memcpy/fcopy, C/asm rows
#define USE_TI89
#define USE_TI92PLUS
#define USE_V200
#include <tigcclib.h>
#include "../../tools/m68kbench/bench.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef long s32;
#define RT_W 160
#define RT_PBYTES 30
#define RT_H 100
#define RD16(p, i) (((const u16 *)(p))[i])
#define WR32(p, i, v) (*(u32 *)((u8 *)(p) + 2 * (i)) = (v))
#define RD32(p, i) (*(const u32 *)((const u8 *)(p) + 2 * (i)))
#define WR16(p, i, v) (((u16 *)(p))[i] = (v))
#define SCENE_TEST
#include "scene_asm.inc"
static void *rt_light, *rt_dark;
static u8 ui_ADV[96], ui_FONT[95 * 5];
#define UI_SHARED(s) ui_##s
#include "text.inc"

static u8 src[1400], da[1400], db[1400];
static u8 scene[2 * 48 * 60 + 64], ba[2 * 2000 + 64], bb[2 * 2000 + 64];
static u8 ga[2 * 3000 + 64], gb[2 * 3000 + 64];    // glints: two 100-row planes
static u16 seed = 4321;
static u16 rnd(void) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return seed; }
static void fill(u8 *p, u16 n) { while (n--) *p++ = (u8)rnd(); }

void _main(void)
{
    u32 trials = 0, diffs = 0;
    u16 i, n, k;
    BENCH_NAME(1, "memcpy"); BENCH_NAME(2, "fcopy");
    BENCH_NAME(3, "rows C"); BENCH_NAME(4, "rows asm");
    BENCH_NAME(5, "view C"); BENCH_NAME(6, "view asm");
    BENCH_NAME(7, "glints C"); BENCH_NAME(8, "glints asm");
    BENCH_NAME(9, "memset"); BENCH_NAME(10, "fzero");
    BENCH_NAME(11, "panel C"); BENCH_NAME(12, "panel asm");
    BENCH_NAME(13, "text C"); BENCH_NAME(14, "text asm");
    BENCH_NAME(15, "outline C"); BENCH_NAME(16, "outline asm");
    BENCH_NAME(17, "cover C"); BENCH_NAME(18, "cover asm");
    BENCH_NAME(19, "depth xor C"); BENCH_NAME(20, "depth xor asm");
    BENCH_NAME(21, "shade C"); BENCH_NAME(22, "shade asm");
    BENCH_NAME(23, "mask C"); BENCH_NAME(24, "mask asm");
    BENCH_NAME(25, "unit rows C"); BENCH_NAME(26, "unit rows asm");
    fill(src, sizeof src);
    for (n = 0; n <= 600; n++)
        for (k = 0; k < 4; k++) {               // source and destination alignments
            u16 so = k & 1, doff = (k >> 1) & 1;
            fill(da, sizeof da);
            for (i = 0; i < sizeof da; i++) db[i] = da[i];
            BENCH_BEGIN(1); memcpy(da + 8 + doff, src + 8 + so, n); BENCH_END(1);
            BENCH_BEGIN(2); fcopy(db + 8 + doff, src + 8 + so, n); BENCH_END(2);
            for (i = 0; i < sizeof da; i++) diffs += da[i] != db[i];
            trials++;
        }
    for (n = 0; n < 2000; n++) {
        u16 sb = 2 * (20 + rnd() % 5), sh = rnd() & 15, words = 1 + rnd() % 10, rows = rnd() % 60;
        u16 splane = sb * 60, j0 = rnd() % (sb / 2 - words);
        if (n % 20 == 0) fill(scene, sizeof scene);
        fill(ba, sizeof ba);
        for (i = 0; i < sizeof ba; i++) bb[i] = ba[i];
        {
            u16 r0 = rows ? rnd() % (61 - rows) : 0, x0 = rnd() % (11 - words);
            const u8 *sl = scene + r0 * sb + 2 * j0;
            BENCH_BEGIN(3); bg_rows_c(sl, ba + 2 * x0, (s16)(rows > 100 - r0 ? 0 : rows), (s16)words, sh, sb, splane, 2000); BENCH_END(3);
            BENCH_BEGIN(4); bg_rows(sl, bb + 2 * x0, (s16)(rows > 100 - r0 ? 0 : rows), (s16)words, sh, sb, splane, 2000); BENCH_END(4);
        }
        for (i = 0; i < sizeof ba; i++) diffs += ba[i] != bb[i];
        trials++;
    }
    for (n = 0; n < 400; n++) {                // copy_view's rows: every shift, both strides
        u16 sb = (n & 1) ? 44 : 40, sh = n % 16, rows = 1 + rnd() % 40, w0 = rnd() % (sb / 2 - 10 - (sh != 0));
        fill(scene, sizeof scene); fill(ba, sizeof ba);
        for (i = 0; i < sizeof ba; i++) bb[i] = ba[i];
        BENCH_BEGIN(5); cv_rows_c(scene + 2 * w0, ba + 2, (s16)rows, sh, sb, n & 2 ? 20 : 30); BENCH_END(5);
        BENCH_BEGIN(6); cv_rows(scene + 2 * w0, bb + 2, (s16)rows, sh, sb, n & 2 ? 20 : 30); BENCH_END(6);
        for (i = 0; i < sizeof ba; i++) diffs += ba[i] != bb[i];
        trials++;
    }
    for (n = 0; n < 120; n++) {                // draw_glints: 0..255 glints, cameras around the map
        u16 cnt = n < 5 ? n : rnd() % 256;
        s16 cx = (s16)(rnd() % 400) - 60, cy = (s16)(rnd() % 300) - 60;
        fill(src, 2 * cnt); fill(ga, sizeof ga);
        for (i = 0; i < sizeof ga; i++) gb[i] = ga[i];
        BENCH_BEGIN(7); glint_rows_c(src, cnt, cx, cy, ga, ga + 3000 + 32); BENCH_END(7);
        BENCH_BEGIN(8); glint_rows(src, cnt, cx, cy, gb, gb + 3000 + 32); BENCH_END(8);
        for (i = 0; i < sizeof ga; i++) diffs += ga[i] != gb[i];
        trials++;
    }
    for (n = 0; n <= 300; n++) {               // fzero: every size, the bytes around untouched
        fill(da, sizeof da);
        for (i = 0; i < sizeof da; i++) db[i] = da[i];
        BENCH_BEGIN(9); memset(da + 8, 0, n); BENCH_END(9);
        BENCH_BEGIN(10); fzero(db + 8, n); BENCH_END(10);
        for (i = 0; i < sizeof da; i++) diffs += da[i] != db[i];
        trials++;
    }
    for (n = 0; n < 60; n++) {                 // draw_panel: 29 packed rows over random screens
        u16 rows = n < 3 ? n : 1 + rnd() % 29, side = (n & 1) ? 10 : 0;
        fill(src, 30 * 29); fill(ga, sizeof ga);
        for (i = 0; i < sizeof ga; i++) gb[i] = ga[i];
        BENCH_BEGIN(11); panel_rows_c(src, ga + 71 * 30 + side, ga + 3000 + 32 + 71 * 30 + side, rows); BENCH_END(11);
        BENCH_BEGIN(12); panel_rows(src, gb + 71 * 30 + side, gb + 3000 + 32 + 71 * 30 + side, rows); BENCH_END(12);
        for (i = 0; i < sizeof ga; i++) diffs += ga[i] != gb[i];
        trials++;
    }
    for (n = 0; n < 400; n++) {                // ui_text: strings of every byte, any colour
        char str[24];
        u16 len = rnd() % 23;
        s16 x = (s16)(rnd() % 160), y = (s16)(rnd() % 95), lim = (s16)(rnd() % 200);
        u8 color = (u8)(rnd() & 3);
        if (n % 40 == 0) { fill(ui_FONT, sizeof ui_FONT); for (i = 0; i < 96; i++) ui_ADV[i] = (u8)(1 + rnd() % 8); }
        for (i = 0; i < len; i++) { str[i] = (char)(rnd() & 7 ? 32 + rnd() % 95 : rnd()); if (!str[i]) str[i] = 'A'; }
        str[len] = 0;
        fill(ga, sizeof ga);
        for (i = 0; i < sizeof ga; i++) gb[i] = ga[i];
        rt_light = ga; rt_dark = ga + 3000 + 32;
        BENCH_BEGIN(13); ui_text_c(x, y, str, color, lim); BENCH_END(13);
        rt_light = gb; rt_dark = gb + 3000 + 32;
        BENCH_BEGIN(14); ui_text(x, y, str, color, lim); BENCH_END(14);
        for (i = 0; i < sizeof ga; i++) diffs += ga[i] != gb[i];
        trials++;
    }
    for (n = 0; n < 200; n++) {                // outlined_text: ink rows 1..5, a packed panel
        u16 po = 30 * (1 + rnd() % 20);
        fill(src, 7 * 30);
        for (i = 0; i < 30; i++) { src[i] = 0; src[6 * 30 + i] = 0; }
        if (n & 1) for (i = 0; i < 7 * 30; i++) src[i] &= (u8)rnd();
        fill(ga, sizeof ga);
        for (i = 0; i < sizeof ga; i++) gb[i] = ga[i];
        BENCH_BEGIN(15); outline_rows_c(src, ga + po, ga + po + 10, ga + po + 20); BENCH_END(15);
        BENCH_BEGIN(16); outline_rows(src, gb + po, gb + po + 10, gb + po + 20); BENCH_END(16);
        for (i = 0; i < sizeof ga; i++) diffs += ga[i] != gb[i];
        trials++;
    }
    for (n = 0; n < 3000; n++) {               // cover_row: any span, column, depth, 1..4 bytes
        u16 w = rnd() % 45, nb = 1 + rnd() % 4, j = (u16)(rnd() % 60) - 8;
        s32 v1 = 300 + rnd() % 200;
        u8 depth = (u8)rnd();
        u32 a, b;
        if (n % 50 == 0) fill(scene, 1700);
        if (n & 1) { scene[100] = depth; scene[101] = (u8)(depth + 1); }
        BENCH_BEGIN(17); a = cover_row_c(scene + 100, j, w, depth, nb, v1, 2 * v1, 3 * v1); BENCH_END(17);
        BENCH_BEGIN(18); b = cover_row(scene + 100, j, w, depth, nb, v1, 2 * v1, 3 * v1); BENCH_END(18);
        diffs += a != b;
        trials++;
    }
    for (n = 0; n < 400; n++) {                // depth_xor: 0..22 words, both masks
        u16 nw = n < 4 ? n : rnd() % 23, v = 2 * (60 + rnd() % 400);
        fill(ba, 1000); fill(src, 1000);
        for (i = 0; i < 1000; i++) bb[i] = ba[i];
        BENCH_BEGIN(19); depth_xor_c(ba + 8, src + 8, nw, v); BENCH_END(19);
        BENCH_BEGIN(20); depth_xor(bb + 8, src + 8, nw, v); BENCH_END(20);
        for (i = 0; i < 1000; i++) diffs += ba[i] != bb[i];
        trials++;
    }
    for (n = 0; n < 200; n++) {                // shade_longs: 0..5 longs, word-aligned rows
        u16 nl = n < 6 ? n : rnd() % 6, o = 2 * (rnd() % 10);
        fill(da, 80);
        for (i = 0; i < 80; i++) db[i] = da[i];
        BENCH_BEGIN(21); shade_longs_c(da + o, da + 40 + o, nl); BENCH_END(21);
        BENCH_BEGIN(22); shade_longs(db + o, db + 40 + o, nl); BENCH_END(22);
        for (i = 0; i < 80; i++) diffs += da[i] != db[i];
        trials++;
    }
    for (n = 0; n < 200; n++) {                // mask_words: 0..10 words, zero mask words too
        u16 nw = n < 11 ? n : rnd() % 11, o = 2 * (rnd() % 5);
        fill(src, 66); fill(da, 80);
        if (n & 1) for (i = 44; i < 66; i += 4) { src[i] = 0; src[i + 1] = 0; }
        for (i = 0; i < 80; i++) db[i] = da[i];
        BENCH_BEGIN(23); mask_words_c(src, src + 22, src + 44, da + o, da + 40 + o, nw); BENCH_END(23);
        BENCH_BEGIN(24); mask_words(src, src + 22, src + 44, db + o, db + 40 + o, nw); BENCH_END(24);
        for (i = 0; i < 80; i++) diffs += da[i] != db[i];
        trials++;
    }
    for (n = 0; n < 200; n++) {                // blit_rows: 1..26 rows, every shift 1..16
        u16 nr = 1 + rnd() % 26, sh = 1 + n % 16, o = 2 * (rnd() % 13);
        fill(src, 260); fill(da, 820);
        for (i = 0; i < 820; i++) db[i] = da[i];
        BENCH_BEGIN(25); blit_rows_c(src, da + o, da + 410 + o, nr, sh); BENCH_END(25);
        BENCH_BEGIN(26); blit_rows(src, db + o, db + 410 + o, nr, sh); BENCH_END(26);
        for (i = 0; i < 820; i++) diffs += da[i] != db[i];
        trials++;
    }
    BENCH_VALUE(trials);
    BENCH_VALUE(diffs);
}
