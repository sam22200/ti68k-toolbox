// Two HUD rules from the 3DS (2026-12-19), at the shipping flags (probe-ship), from x/qa/fxdata:
// - 9e8fdc34: past the sixth row of the Turn window every [down] scrolled a page that was
//   remade a part a frame, 6 to 21 frames late; the page must be whole the frame after.
// - f92ca831: looking around the map on the player's own turn, the acting unit's plate goes and
//   the unit under the cursor gets the plate, the acting unit itself included.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s\n", what); } } while (0)
static void step(u32 k) { rt_prev = rt_keys; rt_keys = k; game_update(); game_render(); rt_frame++; }
static void idle(int n) { while (n--) step(0); }

int main(void)
{
    u8 p, n;
    sw_init(101); idle(30);
    CHECK(st.mode == M_MENU && !st.ai, "Orbonne opens on the player's menu");
    step(K_APPS); step(0); idle(30);
    n = (u8)(W->win_k[1] >> 8);
    CHECK(st.mode == M_ORDER && n > ORDER_N + 4, "the Turn window lists more than a page");
    for (p = 0; p < ORDER_N + 4; p++) {
        step(K_DOWN);
        CHECK(W->win_k[0] == M_ORDER && W->win_n >= W->win_m, "the page whole the frame of [down]");
        step(0); idle(12);
    }
    step(K_ESC); step(0); idle(30);
    CHECK(st.mode == M_MENU, "the Turn window closes");
    step(K_ESC); step(0); idle(30);                     // the map, the cursor on Ramza
    CHECK(st.mode == M_BROWSE && !st.ai && unit_at_cell(CURSOR_CELL) == st.act + 1,
          "[ESC] to the map, the cursor on the acting unit");
    CHECK(W->pan_ok[1] && W->pan_fk[1][0] == st.act + 1, "browsing: the cursor's plate is the acting unit's");
    printf("order-browse: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
