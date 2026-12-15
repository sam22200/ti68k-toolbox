// The Studio's effect preview (user 2026-12-14: "voir l'effet final empilé sur la vraie
// carte du jeu"): the chapter battle on a Studio route's files (studio/fxprev.py puts the
// map's views, tiles and descriptor where Gariland's stand), its surface set the descriptor's
// own (Design "the map's own": the 3DS page's choice written there), turned to a view, the
// menu closed, then one PNG a frame. PC only; the engine's own code draws every pixel.
//     fx_preview KEYS FRAMES FIRST OUT%03d.png [X,Z]   (run in the data folder)
// X,Z: the cursor put on that tile once the menu is closed (the camera follows it): the
// water's middle when the choice holds a water effect.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define game_scenario preview_source_scenario
#include "gariland.c"
#undef game_scenario
void game_scenario(u16 scenario)
{
    preview_source_scenario(scenario);
    if (!W) return;
    st.scenery = (u8)((st.scenery & ~SCENERY_DESIGN) | 1 << SCENERY_DESIGN_SHIFT);
    st.fx_opt = 0;
}
int main(int argc, char **argv)
{
    SwScript script;
    unsigned i, limit, first;
    int cx = -1, cz = -1;
    if (argc != 5 && argc != 6) return 2;
    if (argc == 6 && sscanf(argv[5], "%d,%d", &cx, &cz) != 2) return 2;
    limit = (unsigned)atoi(argv[2]); first = (unsigned)atoi(argv[3]);
    if (sw_load_script(&script, argv[1])) return 3;
    sw_init(61);
    if (!W) return 4;
    for (i = 0; i < limit; i++) {
        if (i == 10 && cx >= 0) { st.cx = (u8)cx; st.cz = (u8)cz; }
        if (!sw_step(sw_script_keys(&script, rt_frame))) break;
        if (i >= first) { char path[512]; sprintf(path, argv[4], i - first); sw_write_png(path, 1); }
    }
    printf("preview rot %u frames %u cam %d %d\n", (unsigned)st.rot, i, st.camx, st.camy);   // (fxprev: the film's place)
    return 0;
}
