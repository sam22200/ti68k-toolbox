// HUD rules from the 3DS (2026-12-19, 2027-01-01), at the shipping flags (probe-ship), from x/qa/fxdata:
// - 9e8fdc34: past the sixth row of the Turn window every [down] scrolled a page that was
//   remade a part a frame, 6 to 21 frames late; the page must be whole the frame after.
// - f92ca831: looking around the map on the player's own turn, the acting unit's plate goes and
//   the unit under the cursor gets the plate, the acting unit itself included.
// - [down] held scrolls the Turn window on its own (list_repeat.h).
// - a walk shows no tile cursor on the way, only where it ends.
// - [alpha] held over the Move's dots: the living enemies whole, the others but the one who moves
//   white, the KO bodies gone (the one who moves whole too); released, everything back. SHOT_LOT6=<dir> writes its PNGs.
#include <stdio.h>
#include <stdlib.h>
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
static void shot(const char *name)
{
    char p[512];
    if (!getenv("SHOT_LOT6")) return;
    snprintf(p, sizeof p, "%s/%s.png", getenv("SHOT_LOT6"), name);
    sw_write_png(p, 3);
}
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
    p = st.status_row;
    for (n = 0; n < 8; n++) step(K_UP);
    CHECK(st.status_row == p - 1, "[up] held: one step on the press");
    for (n = 0; n < 7; n++) step(K_UP);
    CHECK(st.status_row == p - 4, "...then one after 8 frames and one every 3");
    step(0);
    step(K_ESC); step(0); idle(30);
    CHECK(st.mode == M_MENU, "the Turn window closes");
    step(K_ESC); step(0); idle(30);                     // the map, the cursor on Ramza
    CHECK(st.mode == M_BROWSE && !st.ai && unit_at_cell(CURSOR_CELL) == st.act + 1,
          "[ESC] to the map, the cursor on the acting unit");
    CHECK(W->pan_ok[1] && W->pan_fk[1][0] == st.act + 1, "browsing: the cursor's plate is the acting unit's");
    {
        u8 c, far = 255, drawn = 0, frames = 0;
        compute_reach(st.act);
        for (c = 0; c < MAP_N; c++) if (st.reach[c] != 0xFF && make_path_cell(st.act, c) >= 4) far = c;
        CHECK(far != 255 && make_path_cell(st.act, far) >= 4, "a walk of three tiles or more");
        st.sel = st.act; st.mode = M_WALK; st.path_i = st.walk_t = 0;
        while (st.mode == M_WALK && frames++ < 200) {
            W->cur_k = 0;                               // what drawing the cursor fills (cursor_mask)
            step(0);
            if (st.mode == M_WALK && W->cur_k) drawn++;
        }
        CHECK(frames > 24 && !drawn, "no tile cursor on the way");
        W->cur_k = 0; idle(16);
        CHECK(W->cur_k && CURSOR_CELL == far, "...it is back where the walk ends");
    }
    {   // the cursor stays on the cells someone can enter: on the others nothing draws it and it
        // has left the map (Mandalia's east edge, 3DS 44138f26); each one is still reached
        static const u32 K[4] = { K_UP, K_DOWN, K_LEFT, K_RIGHT };
        static u8 seen[1024]; static u16 q[1024];
        u16 head = 0, tail = 0, c; u8 k, out = 0, lost = 0;
        sw_init(101); idle(30); step(K_ESC); step(0); idle(20);
        CHECK(st.mode == M_BROWSE && !st.ai, "the free cursor, for a walk over the map");
        memset(seen, 0, sizeof seen);
        q[tail++] = CURSOR_CELL; seen[CURSOR_CELL] = 1;
        while (head < tail) {
            c = q[head++];
            for (k = 0; k < 4; k++) {
                cursor_place((u8)c); step(0); step(K[k]); step(0);
                if (!map_tiles[CURSOR_CELL].walk) out++;
                else if (!seen[CURSOR_CELL]) { seen[CURSOR_CELL] = 1; q[tail++] = CURSOR_CELL; }
            }
        }
        for (c = 0; c < MAP_N; c++) if (map_tiles[c].walk && node_layer(c) == 0 && !seen[c]) lost++;
        printf("cursor: %u tiles walked, %u off the map, %u never reached\n", tail, out, lost);
        CHECK(!out, "the cursor never leaves the tiles one can enter");
        CHECK(!lost, "...and reaches each of them");
    }
    {
        u8 i, ok = 1, back = 1, dead = 255;
        sw_init(101); idle(30);
        for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY) dead = i;
        step(K_ENTER); step(0); idle(30);
        CHECK(st.mode == M_TARGET, "Move: the dots");
        {   // one enemy where the scenery hides most of it, the KO one in the open, both on screen
            u8 c, r, hid = 255, k, cell[2] = { 255, 255 };
            int most = 0;
            for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_ENEMY && i != dead) hid = i;
            for (c = 0; c < MAP_N; c++) {
                u16 cm[COVER_H];
                Feet f; int n1 = 0;
                if (unit_at_cell(c) || st.reach[c] == 0xFF) continue;
                st.unit[dead].cell = c; st.unit[dead].x = c % MAP_W; st.unit[dead].z = c / MAP_W;
                f = unit_feet(st.rot, dead);
                if (f.x - st.camx < 84 || f.x - st.camx > 150 || f.y - st.camy < 30 || f.y - st.camy > 92) continue;
                cover(cm, f.x, f.y, f.depth);
                for (r = 0; r < UNIT_FOOT; r++) n1 += __builtin_popcount(cm[r]);
                if (n1 > most) { most = n1; cell[0] = c; } else if (!n1) cell[1] = c;
            }
            CHECK(most > 12 && cell[1] != 255, "a tile behind the scenery, one in the open");
            for (k = 0; k < 2; k++) {
                Unit *u = &st.unit[k ? dead : hid];
                u->cell = cell[k]; u->x = cell[k] % MAP_W; u->z = cell[k] / MAP_W;
            }
            st.unit[dead].hp = 0;
            idle(20);
        }
        {
        u8 m;
        // over the Move's dots, on the action menu, with the free cursor, over an attack's tiles
        static const u8 modes[4] = { M_TARGET, M_MENU, M_BROWSE, M_AIM };
        char name[] = "clear-0";
        for (m = 0; m < 4; m++) {
        if (m == 3) { st.mode = M_AIM; st.abil = NO_ABIL; attack_range(st.act); idle(20); }
        else if (m) { step(K_ESC); step(0); idle(20); }
        CHECK(st.mode == modes[m] && !st.ai, "the mode the clear view opens from");
        ok = back = 1;
        name[6] = (char)('0' + 2 * m);
        shot(name);
        dbg_unit_drawn = 0; step(K_D); dbg_unit_drawn = 0;
        for (n = 0; n < 6; n++) step(K_D);
        CHECK(!(dbg_unit_drawn & 1UL << dead), "[alpha] held: the KO body is not drawn");
        for (i = 0; i < NUNIT; i++) if (i != dead && dbg_unit_drawn & 1UL << i)
            ok &= W->cover[i].depth == (unit_feet(st.rot, i).depth | (st.unit[i].team == TEAM_ENEMY || i == st.act ? CLEAR_FOE : CLEAR_ALLY));
        CHECK(ok && dbg_unit_drawn, "...enemies whole, the others white but the mover");
        name[6]++;
        shot(name);
        CHECK(st.mode == modes[m], "...the mode stays");
        step(0); dbg_unit_drawn = 0;
        for (n = 0; n < 6; n++) step(0);
        for (i = 0; i < NUNIT; i++) if (dbg_unit_drawn & 1UL << i) back &= W->cover[i].depth == unit_feet(st.rot, i).depth;
        CHECK(back && dbg_unit_drawn & 1UL << dead, "released: everyone as before");
        }
        }
    }
    printf("order-browse: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
