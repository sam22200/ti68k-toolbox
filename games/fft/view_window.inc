// A window of a shipped battle view (RC: tools/band_views.py) as a scene's picture: six planes of
// `stride` bytes a row, light, dark, then the two depths and their masks (tools/scene_picture.py).
// A story scene on a map that is also fought on reads the battle's own bank (user 2026-12-27: no
// second copy in the archive). Once a scene, in the dark: C, no asm. Needs lib/unpack68k.h.
// row: may be negative, the rows over the view left blank (a painted sky's).
// all: the view's rows (core_view_banded_rows). Returns 0 for a wide view, a window outside it, or no RAM.
static u8 view_window(const u8 *v, u16 all, u16 row, u16 col, u8 *out, u16 stride, u16 rows)
{
    const u8 *index, *t, *runs, *planes;
    u16 plane = (u16)(stride * rows), bands, y, b, c, vplane = 0;
    u8 *raw, k;
    s16 top = (s16)row;
    if (!all || v[1] != 'C' || top + (s16)rows > (s16)all || (s16)rows <= -top || col + stride > 40) return 0;
    raw = malloc((u32)all * 80);                       // the depth's streams (pack_depth's own bound), then the bands
    if (!raw) return 0;
    memset(out, 0, (u32)plane * 6);
    t = v + 12 + RD16(v, 4);                          // (may be odd)
    lzsa1_asm(t, raw);
    for (y = 0; y < all; y++) vplane += raw[all + y];
    runs = raw + 2 * all; planes = runs + 2 + RD16(runs, 0);
    for (k = 0; k < 2; k++) {
        const u8 *q = runs + 2, *a = planes;
        if (k) lzsa1_asm(t + (u16)((u16)t[-2] << 8 | t[-1]), (u8 *)planes);
        for (c = 0; c < 40; c += 2) {
            u8 m = *q++;
            for (; m; m--, q += 2) {
                u8 x[4] = { 0, 0, 0, 0 };
                u16 n = q[1];
                for (y = (u16)(q[0] - row); n; n--, y++, a += 2) {
                    x[0] ^= a[0]; x[1] ^= a[1]; x[2] ^= a[vplane]; x[3] ^= a[vplane + 1];
                    if (y < rows) for (b = 0; b < 2; b++) {
                        u16 i = (u16)(c + b - col);
                        if (i < stride) {
                            u8 *o = out + (u16)(plane * (2 + k)) + (u16)(y * stride) + i;
                            *o = x[b]; o[2 * (u32)plane] = x[2 + b];
                        }
                    }
                }
            }
        }
    }
    index = v + 12; bands = (u16)((all + 31) >> 5);
    for (b = top < 0 ? 0 : (u16)(row >> 5); (s16)(b << 5) < top + (s16)rows; b++) {
        u16 n = (u16)(all - (b << 5)), y0 = (s16)(b << 5) < top ? (u16)(top - (s16)(b << 5)) : 0, y1;
        if (n > 32) n = 32;
        y1 = (s16)((b << 5) + n) > top + (s16)rows ? (u16)(top + (s16)rows - (s16)(b << 5)) : n;
        lzsa1_asm(index + 2 * (bands + 1) + RD16(index, b), raw);
        for (c = 0; c < stride; c++) {
            const u8 *s = raw + (u16)((col + c) * 2 * n) + y0;
            u8 *o = out + (u16)((u16)((b << 5) + y0 - row) * stride) + c;
            for (y = y0; y < y1; y++, s++, o += stride) { *o = *s; o[plane] = s[n]; }
        }
    }
    free(raw);
    return 1;
}
