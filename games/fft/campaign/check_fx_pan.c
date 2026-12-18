// EVERY SURFACE EFFECT SHOWN STAYS SHOWN WHILE THE CAMERA PANS, with the shipping flags.
//
// A pan redraws the whole scene, so an effect the layer skips on a moving frame vanishes
// until the camera stands, then comes back (user 2026-12-18, Gariland's crows beside the
// reeds: "dépop, repop quand on panne ... tous les effets qui dépopent pendant un pan,
// vire-les"). On Gariland's board the cursor walks the camera left and right; each effect
// alone (the DEBUG page's way), then every set the battle-start draw gives (Design 2-7 under
// the Settings the surface check uses), must draw on every frame whose camera moved. Read
// from the state (surf->shown counts the draws), no pixel is read.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
static unsigned char surf_mark[8];   // the draws of each slot of the set (surface.inc)
#define SURF_DRAW_HOOK(i) (surf_mark[(i) & 7]++)
#define FFT_SURFACE
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"

#define PANS 120u

static u8 bare_board;
static u16 own_surf = 0xFFFF;
static u8 board(void)
{
    unsigned f, battle = 0;
    sw_init(261);
    for (f = 0; f < 6000; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && st.mode == M_MENU && !st.ai) battle = f + 1;
        if (!battle) keys = f % 8 == 0 ? K_ENTER : 0;
        else if (st.mode == M_MENU) keys = (f - battle) % 4 == 0 ? K_B : 0;
        else if (st.mode == M_BROWSE && f - battle > 40) {
            u8 *d = (u8 *)cdesc;         // the bare board hides Gariland's own SURF_FX block
            if (own_surf == 0xFFFF) own_surf = CD(SURF_FX);
            d[2 * CD_SURF_FX] = bare_board ? 0 : (u8)(own_surf >> 8);
            d[2 * CD_SURF_FX + 1] = bare_board ? 0 : (u8)own_surf;
            return 1;
        }
        if (!sw_step(keys)) return 0;
    }
    return 0;
}

static u8 baked(u8 fx) { return fx == SURF_2 || fx == SURF_4 || fx == SURF_8 || fx == SURF_30; }

// The cursor walked left then right; the frames whose camera moved and, per slot of the
// set, those it was not drawn on. 0: the set never drew with the camera still (nothing to
// lose on a pan: an effect this board cannot show, such as the falls)
static unsigned pan(unsigned *missed, unsigned *pans)
{
    unsigned f, phase = 0, still_draws = 0, i;
    s16 lx, ly;
    for (f = 0; f < 60; f++) { u16 s0 = surf ? surf->shown : 0; sw_step(0); if (surf && surf->shown != s0) still_draws++; }
    memset(missed, 0, sizeof(unsigned) * 8); *pans = 0;
    lx = st.camx; ly = st.camy;
    for (f = 0; f < 3000 && *pans < PANS; f++) {
        u8 before[8] = { 0 };
        if (surf) for (i = 0; i < surf->n && i < 8; i++) before[i] = surf_mark[i];
        sw_step(phase++ % 160 < 80 ? K_LEFT : K_RIGHT);
        if (st.mode != M_BROWSE) return 0;
        if (st.camx != lx || st.camy != ly) {
            (*pans)++;
            if (surf) for (i = 0; i < surf->n && i < 8; i++)
                if (!baked(surf->fx[i]) && surf_mark[i] == before[i]) missed[i]++;
        }
        lx = st.camx; ly = st.camy;
    }
    return still_draws;
}

int main(void)
{
    static const char labels[] = SURF_LABELS;
    const char *name[SURF_COUNT], *lab = labels;
    unsigned id, i, failures = 0, missed[8], pans, sets = 0;
    for (id = 0; id < SURF_COUNT; id++, lab += strlen(lab) + 1) name[id] = lab;
    bare_board = 1;
    for (id = 0; id < SURF_COUNT; id++) {
        if (baked((u8)id)) continue;
        if (!board()) { printf("FAIL: Gariland's board not reached\n"); return 1; }
        surf_force = (u8)(id + 1); surf_force_zone = id >= SURF_WATER_COUNT ? 1 : 0; surf_free();
        if (!pan(missed, &pans)) { printf("%-4s never drawn on this board (n/a)\n", name[id]); continue; }
        printf("%-4s alone: %u panning frames, %u without it\n", name[id], pans, missed[0]);
        if (pans < PANS / 2 || missed[0]) { printf("FAIL %s: hidden while the camera pans\n", name[id]); failures++; }
    }
    surf_force = 0; surf_force_zone = 0; bare_board = 0;
    {
        static const u8 opts[][3] = { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 }, { 4, 0, 0 }, { 8, 0, 0 },
                                      { 0, 0, 1 }, { 0, 0, 2 }, { 2, 0, 0 }, { 2, 0, 2 }, { 6, 0, 0 } };
        unsigned o, d;
        for (o = 0; o < sizeof opts / sizeof *opts; o++)
            for (d = 2; d < 8; d++) {
                char set[64]; unsigned n = 0, bad = 0;
                if (!board()) { printf("FAIL: Gariland's board not reached\n"); return 1; }
                st.fx_opt = (u8)(opts[o][0] | opts[o][1] << 4 | opts[o][2] << 6);
                st.scenery = (u8)((st.scenery & ~SCENERY_DESIGN) | d << SCENERY_DESIGN_SHIFT);
                surf_free();
                if (!pan(missed, &pans) || !surf || surf->n < 2) continue;
                set[0] = 0;
                for (i = 0; i < surf->n && i < 8; i++) {
                    n += (unsigned)snprintf(set + n, sizeof set - n, "%s%s", i ? "+" : "", name[surf->fx[i]]);
                    bad += missed[i];
                }
                sets++;
                printf("set %-16s (options %u/%u/%u, design %u): %u panning frames", set, opts[o][0], opts[o][1], opts[o][2], d, pans);
                for (i = 0; i < surf->n && i < 8; i++) if (missed[i]) printf(", %s missing on %u", name[surf->fx[i]], missed[i]);
                printf("\n");
                if (pans < PANS / 2 || bad) { printf("FAIL set %s: an effect hidden while the camera pans\n", set); failures++; }
            }
    }
    printf("fx-pan: %u sets of two or more panned, %u failures\n", sets, failures);
    return failures != 0;
}
