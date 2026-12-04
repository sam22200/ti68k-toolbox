/* ti3ds: an 8-bit greyscale or RGB PNG with stored (uncompressed) deflate blocks, no zlib. */
#include <stdlib.h>
#include <string.h>
#include "png.h"

static uint32_t crc_table[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
    size_t i;
    if (!crc_table[1])
        for (uint32_t k = 0; k < 256; k++) {
            uint32_t v = k;
            for (int j = 0; j < 8; j++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            crc_table[k] = v;
        }
    for (i = 0; i < n; i++) c = crc_table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c;
}

static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (uint8_t)v; }

static uint8_t *chunk(uint8_t *o, const char *type, const uint8_t *d, uint32_t n)
{
    be32(o, n); memcpy(o + 4, type, 4); if (n) memcpy(o + 8, d, n);
    be32(o + 8 + n, ~crc(~0u, o + 4, n + 4) ^ 0u);
    return o + 12 + n;
}

size_t png_encode(const uint8_t *pix, int w, int h, int channels, uint8_t **out)
{
    size_t row = (size_t)w * channels + 1, raw = row * h, blocks = (raw + 65534) / 65535;
    size_t zlen = 2 + raw + blocks * 5 + 4, total = 8 + 25 + 12 + zlen + 12, i, at = 0;
    uint8_t *z = malloc(zlen), *o = malloc(total), *p, ihdr[13];
    uint32_t a = 1, b = 0;
    z[at++] = 0x78; z[at++] = 0x01;
    for (i = 0; i < raw;) {
        size_t n = raw - i > 65535 ? 65535 : raw - i, k;
        z[at++] = i + n == raw; z[at++] = (uint8_t)n; z[at++] = (uint8_t)(n >> 8);
        z[at++] = (uint8_t)~n; z[at++] = (uint8_t)(~n >> 8);
        for (k = 0; k < n; k++, i++) {
            size_t y = i / row, x = i % row;
            uint8_t v = x ? pix[y * (row - 1) + x - 1] : 0;   /* filter byte 0 per row */
            z[at++] = v;
            a = (a + v) % 65521; b = (b + a) % 65521;
        }
    }
    be32(z + at, b << 16 | a); at += 4;
    memcpy(o, "\x89PNG\r\n\x1a\n", 8);
    be32(ihdr, (uint32_t)w); be32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = channels == 3 ? 2 : 0; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    p = chunk(o + 8, "IHDR", ihdr, 13);
    p = chunk(p, "IDAT", z, (uint32_t)at);
    p = chunk(p, "IEND", NULL, 0);
    free(z);
    *out = o;
    return (size_t)(p - o);
}
