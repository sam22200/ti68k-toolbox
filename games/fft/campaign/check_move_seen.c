// The map descriptor's MOVE_SEEN table (water_dump.c computes it at extraction; a dialogue picks its
// view with it, mapcold.inc map_view): on Orbonne (door 101) and Gariland (door 261), every tile's
// bit in every view it ships is the rings' own rule (ring_marker's dot, ring_most_hidden) on that
// view's scene as the game composes it (ensure_scene).
#include <stdio.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }

static void map_sweep(u16 door, const char *map)
{
    const u8 *t;
    u8 q;
    u16 c, bits = 0, wrong = 0;
    sw_init(door);
    check("the battle opens on a turn menu", st.mode == M_MENU);
    check("the map has its table", CD(MOVE_SEEN) != 0);
    t = cdesc + CD(MOVE_SEEN);
    st.mode = M_TARGET; st.reach_contour = REACH_DOTS;   // the Move's dots (water_dump.c)
    for (q = 0; q < 4; q++) {                      // each view's scene as the game composes it
        if (!views[q]) continue;
        st.rot = q; ensure_scene(q);
        if (vbuf_rot != q) { check("the view's depth unpacked", 0); return; }
        for (c = 0; c < MAP_N; c++) {              // the table against the rings' rule
            Marker mk;
            u8 truth = ring_marker(q, (u8)c, &mk) && !ring_most_hidden(&mk);
            u8 bit = (u8)((c & 1 ? t[c >> 1] >> 4 : t[c >> 1]) >> q & 1);
            checks++; bits += truth;
            if (bit != truth) { wrong++; failures++; if (wrong < 6) printf("FAIL %s tile %u view %u: table %u, the depth says %u\n", map, c, q, bit, truth); }
        }
    }
    printf("move-seen %s: table %u tiles x views, %u dots seen, %u wrong\n", map, MAP_N, bits, wrong);
}

int main(void)
{
    map_sweep(101, "orbonne");
    map_sweep(261, "gariland");
    printf("move-seen failures %u checks %u\n", failures, checks);
    return failures != 0;
}
