// 3DS reports 9482dc53 (a Stopped unit kept walking in place) and 60fd6457 (a Defending
// unit kept breathing): FFT shows Stop and Petrify as the still STAND animation and
// Defending as DEFEND (battle_unit_set_animation_based_on_status), so such a unit's frame
// must not change while the battle's clock runs; an unaffected unit keeps its idle.
// Built at the shipping flags (probe-ship), run from x/qa/fxdata.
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

// how many different frames unit u shows over 64 ticks (the idle cycle is 32)
static unsigned frames_seen(u8 u)
{
    const u8 *seen[64];
    unsigned n = 0, k, j;
    for (k = 0; k < 64; k++) {
        const u8 *f;
        st.tick++;
        render_poses = 0;                    // no cached pose: unit_frame decides
        f = unit_frame(st.rot, u);
        for (j = 0; j < n && seen[j] != f; j++) {}
        if (j == n) seen[n++] = f;
    }
    return n;
}

int main(void)
{
    u8 u, still = 255, free_u = 255;
    sw_init(101);
    st.mode = M_BROWSE;
    for (u = 0; u < NUNIT; u++) {
        const Unit *x = &st.unit[u];
        if (!x->hp || DC_OBJ(x->dc) || unit_monster(x) || u == st.act) continue;
        if (still == 255) still = u; else if (free_u == 255) free_u = u;
    }
    CHECK(still != 255 && free_u != 255, "two standing units");
    if (still == 255 || free_u == 255) return 1;
    CHECK(frames_seen(free_u) > 1, "an unaffected unit breathes");
    st.unit[still].statuses.inflicted[3] |= 2;               // Stop
    CHECK(frames_seen(still) == 1, "Stop holds one frame");
    st.unit[still].statuses.inflicted[3] &= (u8)~2;
    st.unit[still].statuses.inflicted[1] |= 0x80;            // Petrify
    CHECK(frames_seen(still) == 1, "Petrify holds one frame");
    st.unit[still].statuses.inflicted[1] &= (u8)~0x80;
    unit_status_action(&st.unit[still], 2);                  // Defend, as the command sets it
    CHECK(st.unit[still].status & ST_DEFEND, "Defend sets ST_DEFEND");
    CHECK(frames_seen(still) == 1, "Defending holds one frame");
    unit_status_action(&st.unit[still], 0);
    CHECK(frames_seen(still) > 1, "the idle resumes once cleared");
    printf("still-pose: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
