#ifndef FFT_ROUTE_PART_H
#define FFT_ROUTE_PART_H
#include "resource_file.h"
// A route's part k (0..3 its views, 4 a, 5 d, 6 i). Packages hold a route in one or two
// FRP1 containers ff?r0, ff?r1 (tools/chapter_resources.py route_containers): every
// archived variable costs the battle ~20 bytes of RAM in the VAT, and a route was seven.
// ff?r0 starts with the directory: 'FRP1', 0, n, then n entries (part, route letter,
// container '0'..'9', 0, offset, size), a part possibly in another route's container (a
// byte-identical bank). Without ff?r0 (the PC, old fixtures): the part's own variable.
static const u8 *route_part(char letter, u8 k, u16 *size)
{
    char name[6];
    u16 n, i, off, len;
    const u8 *p, *e;
    if (size) *size = 0;
    name[0] = name[1] = 'f'; name[2] = letter; name[3] = 'r'; name[4] = '0'; name[5] = 0;
    p = rt_file(name, &n);
    if (!p) {
        if (k < 4) { name[3] = 'v'; name[4] = (char)('0' + k); }
        else { name[3] = k == 4 ? 'a' : k == 5 ? 'd' : 'i'; name[4] = 0; }
        return resource_file(name, size);
    }
    n = resource_size(p, n);
    if (n < 6 || p[0] != 'F' || p[1] != 'R' || p[2] != 'P' || p[3] != '1') return RT_NULL;
    for (i = 0; i < p[5]; i++) {
        e = p + 6 + 8 * i;
        if (14 + 8 * i > n) return RT_NULL;
        if (e[0] != k) continue;
        off = (u16)((u16)e[4] << 8 | e[5]); len = (u16)((u16)e[6] << 8 | e[7]);
        name[2] = (char)e[1]; name[4] = (char)e[2];
        p = rt_file(name, &n); n = resource_size(p, n);
        if (!p || (off & 1) || off > n || len > n - off) return RT_NULL;
        if (size) *size = len;
        return p + off;
    }
    return RT_NULL;
}
#endif
