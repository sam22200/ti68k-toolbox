// 3DS reports 9482dc53 (a Stopped unit kept walking in place) and 60fd6457 (a Defending
// unit kept breathing): FFT holds Stop, Petrify and Defending still
// (battle_unit_set_animation_based_on_status), so such a unit's frame must not change while
// the battle's clock runs; an unaffected unit keeps its idle. Stop and Petrify hold the idle
// frame idle_seq[0], standing straight (the user, 2026-12-20: no pose of their own, the
// source's STAND is not ripped). Defending holds the source's own DEFEND = SHP 25 (facing the
// camera) / 26 (away) (TYPE1/2/3.SEQ animation 0x17: units.STILL), from the body's block after
// its armed poses, never an idle frame. At Gariland that block is fftw's (ffga,
// common_actors.py): the frame drawn must be fftw's record, byte for byte, that weapons.py
// converts from that SHP frame (sprite-studio-test ties those records to the SHP frames).
// Built at the shipping flags (probe-ship), run from x/qa/fxdata.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s: %s\n", where, what); } } while (0)
static const char *where;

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

// unit u's idle frame p (0-4) as it faces now, as a logical frame
static u16 idle(u8 u, u8 p)
{
    u8 dir = unit_direction(st.rot, u);
    return (u16)(st.unit[u].gfx * (2 * UNIT_FRAMES) + p + (dir & 1 ? 5 : 0) + (dir & 2 ? UNIT_FRAMES : 0));
}

// unit u's still frame s (STILL_*) as it faces now, in its body block (fftw's layout)
static u16 still_at(u8 u, u8 s)
{
    u8 dir = unit_direction(st.rot, u);
    return (u16)(st.unit[u].gfx * UNIT_BODY_N + (dir >> 1) * (UNIT_BODY_N / 2) + (dir & 1) * (UNIT_BODY_N / 4) + s - 1);
}

// unit u's frame now, copied (the actor cache may evict it)
static void shown(u8 u, u8 *out)
{
    render_poses = 0;
    memcpy(out, unit_frame(st.rot, u), UNIT_FB);
}

// the held frame is still frame s's record, and no idle frame of the unit
static void held_is(u8 u, u8 s, const u8 *fftw, long fftw_n, const char *what)
{
    u8 held[UNIT_FB], other[UNIT_FB];
    u8 k;
    char msg[96];
    shown(u, held);
    memcpy(other, actor_frame((u16)(ACTOR_ARMED + still_at(u, s)), u), UNIT_FB);
    sprintf(msg, "%s draws its still frame (body frame %u)", what, still_at(u, s));
    CHECK(!memcmp(held, other, UNIT_FB), msg);
    for (k = 0; k < 5; k++) {
        memcpy(other, actor_frame(idle(u, k), u), UNIT_FB);
        sprintf(msg, "%s is not idle frame %u", what, k);
        CHECK(memcmp(held, other, UNIT_FB) != 0, msg);
    }
    if (fftw) {
        long at = (long)still_at(u, s) * UNIT_FB;
        sprintf(msg, "%s = fftw's record of the SHP frame", what);
        CHECK(at + UNIT_FB <= fftw_n && !memcmp(held, fftw + at, UNIT_FB), msg);
    }
}

static void run(u16 scenario, const char *name, const u8 *fftw, long fftw_n)
{
    u8 u, still = 255, free_u = 255, stand[UNIT_FB], defend[UNIT_FB], idle0[UNIT_FB];
    where = name;
    sw_init(scenario);
    st.mode = M_BROWSE;
    for (u = 0; u < NUNIT; u++) {
        const Unit *x = &st.unit[u];
        if (!x->hp || DC_OBJ(x->dc) || unit_monster(x) || unit_pose(u) || u == st.act) continue;
        if (still == 255) still = u; else if (free_u == 255) free_u = u;
    }
    CHECK(still != 255 && free_u != 255, "two standing units");
    if (still == 255 || free_u == 255) return;
    CHECK(frames_seen(free_u) > 1, "an unaffected unit breathes");
    memcpy(idle0, actor_frame(idle(still, idle_seq[0]), still), UNIT_FB);
    st.unit[still].statuses.inflicted[3] |= 2;               // Stop
    CHECK(unit_still(&st.unit[still]) == STILL_HOLD, "Stop is held");
    CHECK(frames_seen(still) == 1, "Stop holds one frame");
    shown(still, stand);
    CHECK(!memcmp(stand, idle0, UNIT_FB), "Stop holds the idle frame, standing straight");
    st.unit[still].statuses.inflicted[3] &= (u8)~2;
    st.unit[still].statuses.inflicted[1] |= 0x80;            // Petrify
    CHECK(unit_still(&st.unit[still]) == STILL_HOLD, "Petrify is held");
    CHECK(frames_seen(still) == 1, "Petrify holds one frame");
    shown(still, stand);
    CHECK(!memcmp(stand, idle0, UNIT_FB), "Petrify holds the idle frame, standing straight");
    st.unit[still].statuses.inflicted[1] &= (u8)~0x80;
    unit_status_action(&st.unit[still], 2);                  // Defend, as the command sets it
    CHECK(st.unit[still].status & ST_DEFEND, "Defend sets ST_DEFEND");
    CHECK(unit_still(&st.unit[still]) == STILL_DEFEND, "Defending holds DEFEND");
    CHECK(frames_seen(still) == 1, "Defending holds one frame");
    held_is(still, STILL_DEFEND, fftw, fftw_n, "Defending");
    shown(still, defend);
    CHECK(memcmp(stand, defend, UNIT_FB) != 0, "the held idle frame and DEFEND differ");
    st.unit[still].statuses.inflicted[3] |= 2;               // Stop outranks Defending
    CHECK(unit_still(&st.unit[still]) == STILL_HOLD, "Stop and Defending: held straight");
    shown(still, stand);
    CHECK(!memcmp(stand, idle0, UNIT_FB), "Stop and Defending draw the idle frame");
    st.unit[still].statuses.inflicted[3] &= (u8)~2;
    unit_status_action(&st.unit[still], 0);
    CHECK(!unit_still(&st.unit[still]), "cleared");
    CHECK(frames_seen(still) > 1, "the idle resumes once cleared");
}

int main(void)
{
    static u8 fftw[1 << 16];
    long n = 0;
    FILE *f = fopen("../../../../fftw.bin", "rb");     // games/fft/fftw.bin (weapons.py)
    if (f) { n = (long)fread(fftw, 1, sizeof fftw, f); fclose(f); }
    if (!n) { printf("FAIL: games/fft/fftw.bin missing (make weapons.h)\n"); return 1; }
    run(101, "orbonne", RT_NULL, 0);
    run(261, "gariland", fftw, n);
    printf("still-pose: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
