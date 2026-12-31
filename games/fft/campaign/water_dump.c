// Gariland's water glints exactly as the engine computes them (fft.c make_glints, per view),
// for its descriptor (tools/chapter_desc.py): run in campaign/data, writes water.bin in the
// layout the chapters read (u16 offset per view, then per phase u16 count, x/2 and y bytes).
// And the map's MOVE_SEEN table (the Move camera, ai_camera.inc move_step): seen.bin, a nibble
// a tile (even tiles low), bit q set when view q shows the tile's Move dot by the rings' own
// rule (ring_most_hidden: a dot more than half hidden is drawn inverted). Its argument: the
// door to open (default 61, Gariland; 101: Orbonne, run in opening/data).
#define FFT_WATER_DUMP
#include "gariland.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    static u8 out[8 + 4 * 4 * (2 + 2 * GLINTS)], seen[(MAP_NMAX + 1) / 2];
    u16 at = 8, c; u8 rot, ph, i; FILE *f;
    sw_init(argc > 1 ? (u16)atoi(argv[1]) : 61);
    if (!W || !cdesc) return 1;
    st.mode = M_TARGET; st.reach_contour = REACH_DOTS;   // the Move's dots (ring_marker)
    for (rot = 0; rot < 4; rot++) {
        out[2 * rot] = (u8)(at >> 8); out[2 * rot + 1] = (u8)at;
        if (!views[rot]) { for (ph = 0; ph < 4; ph++) { out[at++] = 0; out[at++] = 0; } continue; }
        unpack_view(rot); make_glints(rot);
        for (c = 0; c < MAP_N; c++) {
            Marker mk;
            if (ring_marker(rot, (u8)c, &mk) && !ring_most_hidden(&mk))
                seen[c >> 1] |= (u8)(1 << (rot + (c & 1 ? 4 : 0)));
        }
        for (ph = 0; ph < 4; ph++) {
            out[at++] = 0; out[at++] = W->glints[ph];
            for (i = 0; i < W->glints[ph]; i++) {
                out[at++] = (u8)(W->glint[ph][i].x >> 1); out[at++] = (u8)W->glint[ph][i].y;
            }
        }
    }
    remove("water.bin"); remove("seen.bin");   // a map's trial runs in a directory of links to Gariland's own files
    f = fopen("water.bin", "wb");
    if (!f || fwrite(out, 1, at, f) != at) return 2;
    fclose(f);
    printf("water.bin: %u bytes\n", at);
    c = (u16)((MAP_N + 1) / 2);
    f = fopen("seen.bin", "wb");
    if (!f || fwrite(seen, 1, c, f) != c) return 3;
    fclose(f);
    return 0;
}
