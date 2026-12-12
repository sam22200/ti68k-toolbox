// THE SURFACE EFFECTS DRAW, ON THE MASKS THE DEPTH GIVES (campaign/SURFACE_FX.md).
//
// Gariland, from its door to the board; then each catalogue effect forced (the DEBUG page's
// way) for FRAMES frames with the camera still, then panned. Read from the state: the water
// tiles kept, the window's water pixels, the zone's, the frames each effect drew; every
// effect but the baked ones must change the screen against the plain frame.
//   surface                 all effects, a line each
//   surface ID DIR          effect ID only ("24d"), its masks and screens written to DIR (PBM / PGM);
//                           SURF_ROT=n turns the view n times first, SURF_ZONE=z forces zone z
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
static unsigned surf_drawn;
#define FFT_SURFACE
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "battle.c"

#define FRAMES 48u

static unsigned bits(const u8 *p)
{
    unsigned n = 0, i;
    if (!p) return 0;
    for (i = 0; i < SURF_PLANE; i++) { u8 v = p[i]; while (v) { n += v & 1; v >>= 1; } }
    return n;
}
static void pbm(const char *dir, const char *name, const u8 *p)
{
    char path[256]; FILE *f;
    if (!p) return;
    snprintf(path, sizeof path, "%s/%s.pbm", dir, name);
    f = fopen(path, "wb");
    fprintf(f, "P4\n%d %d\n", RT_W, RT_H); fwrite(p, 1, SURF_PLANE, f); fclose(f);
}
static void pgm(const char *dir, const char *name)
{
    char path[256]; FILE *f; unsigned y, x;
    snprintf(path, sizeof path, "%s/%s.pgm", dir, name);
    f = fopen(path, "wb");
    fprintf(f, "P5\n%d %d\n255\n", RT_W, RT_H);
    for (y = 0; y < RT_H; y++) for (x = 0; x < RT_W; x++) {
        unsigned o = y * RT_PBYTES + x / 8, b = 0x80 >> (x & 7);
        unsigned v = ((sw_planes[0][o] & b) ? 1 : 0) + ((sw_planes[1][o] & b) ? 2 : 0);
        fputc(255 - v * 85, f);
    }
    fclose(f);
}
static u32 screen_sum(void)
{
    u32 h = 2166136261UL; unsigned i;
    for (i = 0; i < RT_DRAW_BYTES; i++) { h = (h ^ sw_planes[0][i]) * 16777619UL; h = (h ^ sw_planes[1][i]) * 16777619UL; }
    return h;
}

static u8 board(void)
{
    unsigned f, battle = 0;
    sw_init(261);
    for (f = 0; f < 6000; f++) {
        u32 keys = 0;
        if (!battle && st.open_stage == 0 && W && st.mode == M_MENU && !st.ai) battle = f + 1;
        if (!battle) keys = f % 8 == 0 ? K_ENTER : 0;
        else if (st.mode == M_MENU) keys = (f - battle) % 4 == 0 ? K_B : 0;
        else if (st.mode == M_BROWSE && f - battle > 40) return 1;
        if (!sw_step(keys)) return 0;
    }
    return 0;
}

// SURF_ROT=n (a dump): the view turned n times with [F5] first, both passes, the camera left to settle
static void turn_view(void)
{
    const char *e = getenv("SURF_ROT");
    unsigned n = e ? (unsigned)atoi(e) : 0, f;
    for (; n; n--) { sw_step(K_F5); for (f = 0; f < 90; f++) sw_step(0); }
}

int main(int argc, char **argv)
{
    const char *only = argc > 2 ? argv[1] : RT_NULL;
    const char *dir = argc > 2 ? argv[2] : RT_NULL;
    unsigned id, failures = 0;
    static const char labels[] = SURF_LABELS;
    const char *lab = labels;
    for (id = 0; id < SURF_COUNT; id++, lab += strlen(lab) + 1) {
        unsigned f, changed = 0, drawn = 0, wet = 0, edge = 0, nearp = 0, zone = 0;
        static u32 plain[FRAMES];
        u8 baked = id == SURF_2 || id == SURF_4 || id == SURF_8 || id == SURF_30;
        if (only && strcmp(only, lab)) continue;
        if (!board()) { printf("FAIL: Gariland's board not reached\n"); return 1; }
        surf_force = 0; surf_free(); turn_view();
        for (f = 0; f < FRAMES; f++) { sw_step(0); plain[f] = screen_sum(); }
        if (dir) pgm(dir, "plain");
        board();
        surf_force = (u8)(id + 1); surf_force_zone = id >= SURF_WATER_COUNT ? (getenv("SURF_ZONE") ? (u8)atoi(getenv("SURF_ZONE")) : 1) : 0;
        surf_free(); turn_view();
        for (f = 0; f < FRAMES; f++) {
            u16 t0 = surf ? surf->t : 0;
            sw_step(0);
            if (surf && surf->t != t0) drawn++;
            changed += screen_sum() != plain[f];
            if (dir && f % 8 == 7) { char n[16]; snprintf(n, sizeof n, "f%02u", f); pgm(dir, n); }
        }
        if (surf) {
            wet = bits(surf->wet); edge = bits(surf->edge); nearp = bits(surf->near);
            zone = bits(surf->zp[0]) + bits(surf->zp[1]) + bits(surf->zp[2]);
            if (dir) {
                pbm(dir, "wet", surf->wet); pbm(dir, "edge", surf->edge); pbm(dir, "near", surf->near);
                pbm(dir, "zone0", surf->zp[0]); pbm(dir, "zone1", surf->zp[1]); pbm(dir, "zone2", surf->zp[2]);
            }
        }
        printf("%-4s cam %d,%d rot %u  tiles %u anchors %u/%u  wet %u edge %u near %u zone %u  "
               "block %u  frames drawn %u changed %u\n",
               lab, st.camx, st.camy, st.rot, surf ? surf->nwt : 0, surf ? surf->npts : 0,
               surf ? surf->nzpts[0] + surf->nzpts[1] + surf->nzpts[2] : 0, wet, edge, nearp, zone,
               surf ? surf->bytes : 0, drawn, changed);
        if (!surf || drawn < FRAMES / 2 || (!baked && changed < 4) || (baked && changed)) {
            printf("FAIL %s: %s\n", lab, !surf ? "no block" : drawn < FRAMES / 2 ? "not drawn" : baked ? "a baked effect drew" : "the screen does not change");
            failures++;
        }
    }
    if (!only) {                         // the DEBUG page's Surface row, by its real keys
        static const u32 open[] = { K_CATALOG, K_D, K_DOWN, K_DOWN, K_DOWN, K_DOWN };
        unsigned k, f;
        board(); surf_force = 0; surf_force_zone = 0;
        for (k = 0; k < 6; k++) { sw_step(open[k]); sw_step(0); }
        for (k = 0; k <= SURF_5; k++) { sw_step(K_RIGHT); sw_step(0); }
        sw_step(K_ENTER); sw_step(0);         // (nothing on this row: not the Skip question)
        k = st.config == 2 && st.config_row == 4 && st.dbg_surf == SURF_5 + 1;
        sw_step(K_ESC); sw_step(0);
        for (f = 0; f < 8; f++) sw_step(0);
        if (!k || !surf || surf->n != 1 || surf->fx[0] != SURF_5) { printf("FAIL the DEBUG page's Surface row does not force effect 5\n"); failures++; }
        for (k = 0; k < 6; k++) { sw_step(open[k]); sw_step(0); }
        for (k = 0; k <= SURF_5; k++) { sw_step(K_LEFT); sw_step(0); }
        sw_step(K_ESC); sw_step(0);
        for (f = 0; f < 8; f++) sw_step(0);
        if (st.dbg_surf || surf) { printf("FAIL the Surface row back on \"map\" keeps a block (%u)\n", st.dbg_surf); failures++; }
        else printf("DEBUG page: Surface forces an effect and gives it back\n");
    }
    surf_force = 0;
    return failures != 0;
}
