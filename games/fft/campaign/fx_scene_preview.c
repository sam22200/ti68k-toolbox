// A real battle frame, on the real map, with the real units, for judging an effect.
//
// `--ti-plan` and the solo renders say what a decoded effect costs and what it looks
// like on black. Neither shows the thing that matters: whether it reads over Gariland's
// roofs, and whether one can tell WHICH soldier it lands on. This boots the Gariland
// battle, puts the camera on an enemy soldier, and writes one PNG per frame of the
// action together with that soldier's screen position, so the decoded effect can be
// composed on top at exactly the right pixel.
//
// It draws nothing of its own and decides nothing: it is check_combat_fx.c's harness
// with a camera and a PNG writer.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#include "gariland.c"

static void frame(void) { W->frz = W->hold = 0; W->actor_budget = 255; game_render(); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    u16 abil = argc > 2 ? (u16)strtol(argv[2], 0, 0) : 0x18b;   // Stasis Sword
    u8 atk = 0xff, tgt = 0xff, i, t;
    char path[512];

    sw_init(201);
    st.ai = 0; st.banner = 0; st.tick = 0;

    /* An ally to cast, and the first enemy soldier to take it. */
    for (i = 0; i < NUNIT; i++) {
        if (atk == 0xff && st.unit[i].team == TEAM_PLAYER && st.unit[i].hp) atk = i;
        if (tgt == 0xff && st.unit[i].team == TEAM_ENEMY && st.unit[i].hp) tgt = i;
    }
    if (atk == 0xff || tgt == 0xff) { printf("no pair\n"); return 1; }

    /* Between the two: `fx_play` draws nothing unless BOTH are on screen, so a
     * camera framing only the victim silently kills the whole effect layer. */
    st.cx = (u8)((st.unit[tgt].x + st.unit[atk].x) / 2);
    st.cz = (u8)((st.unit[tgt].z + st.unit[atk].z) / 2);
    st.mode = M_MENU; cam_target(&st.camx, &st.camy);

    printf("attacker %u (team %u) target %u (team %u) at tile %u,%u\n",
           atk, st.unit[atk].team, tgt, st.unit[tgt].team,
           st.unit[tgt].x, st.unit[tgt].z);

    /* A camera sweep: the same frozen picture from every vertical offset the
     * effect's own camera track asks for. An effect that travels (Meteor pans
     * 553 TI pixels) cannot be composed over one still frame -- the port scrolls
     * the battle camera, so the preview has to scroll it too. `cam_clamp` is left
     * in: where the sweep stops is where the real camera would stop. */
    if (argc > 3 && !strcmp(argv[3], "sweep")) {
        s16 base_y = st.camy;
        short dy;
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt; st.act_t = ACT_BLOW; st.abil = abil;
        for (dy = (short)(argc > 4 ? atoi(argv[4]) : -200); dy <= 80; dy += 4) {
            s16 want = (s16)(base_y + dy);
            Feet f;
            /* The clamp is deliberately NOT applied: an effect that flies above
             * the battlefield asks for a camera the map's bounds forbid, and what
             * is above a map is sky. Whether the renderer draws sky or rubbish up
             * there is the thing this sweep is for. */
            st.camy = want;
            frame();
            f = unit_feet(st.rot, tgt);
            snprintf(path, sizeof path, "%s/c%04d.png", dir, dy + 1000);
            sw_write_png(path, 1);
            printf("dy %4d  camy %d (asked %d)  victim %d,%d\n",
                   dy, st.camy, want, f.x - st.camx, f.y - st.camy);
        }
        return 0;
    }

    for (t = 0; t < ACT_GAIN_END; t++) {
        Feet f;
        st.mode = M_ACT; st.atk = atk; st.tgt = tgt; st.act_t = t; st.abil = abil;
        // The combat core sets this from the ability; nothing does here, and left
        // at 0 it reads as AB_DAMAGE, whose phase-3 primitive is the spike -- so
        // every frame came back as a cut-away. AB_HEAL stages without one.
        st.effect_kind = (u8)(abil == 0x09b ? AB_DAMAGE : AB_HEAL);
        frame();
        f = unit_feet(st.rot, tgt);
        snprintf(path, sizeof path, "%s/a%03u.png", dir, t);
        sw_write_png(path, 1);
        /* `W->left` is what the engine's own booking has NOT spent this frame,
         * in kilocycles of the 332 it books. It is the honest answer to "how much
         * is there for an effect", frame by frame, on the real battlefield. */
        printf("t %3u  victim feet %d,%d  focus %u  left %dk\n",
               t, f.x - st.camx, f.y - st.camy, W->fx_sel, W->left);
    }
#ifdef FFT_FX_KEEP
    {
        extern unsigned long fx_keep_served, fx_keep_baked;
        printf("kept picture: %lu frames served, %lu compositions\n",
               fx_keep_served, fx_keep_baked);
    }
#endif
    return 0;
}
