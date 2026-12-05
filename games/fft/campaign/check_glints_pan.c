// THE WATER GLINTS KEEP SHINING WHILE THE CURSOR PANS THE CAMERA, with the shipping flags.
//
// 3DS bug 6651b142: the glints were skipped on every frame the camera moved, so the water
// froze as soon as the player moved the cursor. On Gariland's canals, the cursor is walked
// left and right across the board; every frame whose camera moved must have drawn the
// glints (read from the state: draw_glints' hook counts its calls, no pixel is read).
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
static unsigned glint_calls;
#define GLINTS_HOOK glint_calls++
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"

#define LIMIT 6000u

int main(void)
{
    unsigned f, battle = 0, pans = 0, missed = 0, phase = 0, before;
    s16 lastx = 0, lasty = 0;
    sw_init(261);
    for (f = 0; f < LIMIT; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && st.mode == M_MENU && !st.ai) battle = f + 1;
        if (!battle) keys = f % 8 == 0 ? K_ENTER : 0;              // the opening's beats
        else if (st.mode == M_MENU) keys = (f - battle) % 4 == 0 ? K_B : 0;   // to the board
        else if (st.mode == M_BROWSE) keys = phase++ % 160 < 80 ? K_LEFT : K_RIGHT;
        before = glint_calls;
        if (!sw_step(keys)) break;
        if (battle && st.mode == M_BROWSE && (st.camx != lastx || st.camy != lasty)) {
            pans++; missed += glint_calls == before;
        }
        lastx = st.camx; lasty = st.camy;
        if (pans >= 120) break;
    }
    printf("glints-pan: %u panning frames, %u without the glints (Gariland has %u this phase)\n",
           pans, missed, W ? W->glints[(st.tick >> 3) & 3] : 0);
    if (pans < 60 || missed || !W || !W->glints[(st.tick >> 3) & 3]) {
        printf("FAIL: the water glints do not shine while the camera pans\n");
        return 1;
    }
    return 0;
}
