// The hidden DEBUG page's "Cast action" (debug_battle.inc, config.inc): ANY unit of the
// board, ally or enemy, made to perform one of ITS own actions on demand, so an effect can
// be put on screen without waiting for the AI to pick it. Driven through the real keys,
// because the page exists to be reached by hand: CATALOG, [alpha], the row, then the two
// LEFT/RIGHT lists.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }
static void tick(u32 keys) { rt_prev = rt_keys; rt_keys = keys; game_update(); rt_frame++; }
static void press(u32 k) { tick(k); tick(0); }

int main(void)
{
    u8 count, enemy, i, n;
    u16 want;
    sw_init(26);                                 // Gariland, Ramza's turn, the turn menu
    check("the battle starts on the turn menu", st.mode == M_MENU);

    press(K_CATALOG);                              // Settings...
    check("CATALOG opens the settings", st.config == 1);
    press(K_D);                                    // ...then [alpha]: the hidden page
    check("[alpha] opens DEBUG", st.config == 2 && st.config_row == 0);
    press(K_DOWN); press(K_DOWN);
    check("the third row is Cast action", st.config_row == 2);
    press(K_ENTER);
    check("ENTER opens the cast page", st.config == 4);
    check("...on the unit whose turn it is", st.dbg_act == st.act);

    // The unit list walks every body on the board, so an ENEMY is reachable: that is the
    // half of the feature the turn menu cannot give.
    for (enemy = 0; enemy < NUNIT; enemy++) {
        if (st.unit[enemy].max_hp && st.unit[enemy].team == TEAM_ENEMY) break;
    }
    check("Gariland has an enemy to pick", enemy < NUNIT);
    for (i = 0; i < NUNIT && st.dbg_act != enemy; i++) press(K_RIGHT);
    check("RIGHT reaches it", st.dbg_act == enemy);

    // Its own actions: Attack, its command's, its Secondary's, then every ability the effect
    // index names -- the tail is what lets a Sword Art nobody learned reach the screen.
    debug_action(enemy, 0, &count);
    {
        u16 nfx = 0, i;
        const u8 *e = fx_index(&nfx);
        check("the effect index is there to extend the list", e && nfx);
        check("its list is Attack, its abilities and every indexed effect",
              count == 1 + (u8)known(enemy, 255) + (u8)known2(enemy, 255) + (u8)nfx);
        // Every indexed ability is reachable from this unit, in the index's own order.
        for (i = 0; i < nfx; i++) {
            u8 at = (u8)(1 + (u8)known(enemy, 255) + (u8)known2(enemy, 255) + i);
            u16 want_ab = (u16)((u16)e[FXI_ENTRY * i] << 8 | e[FXI_ENTRY * i + 1]);
            if (debug_action(enemy, at, &n) != want_ab) {
                failures++; printf("FAIL indexed effect %u is not at entry %u\n", i, at);
            }
        }
        checks++;
    }
    press(K_DOWN);
    check("DOWN moves to the action row", st.config_row == 1);
    press(K_RIGHT);
    check("RIGHT picks its first ability", st.dbg_row == 1);
    want = debug_action(enemy, 1, &n);

    press(K_ENTER);
    check("ENTER closes the page", st.config == 0);
    check("...hands the turn to that enemy", st.act == enemy);
    check("...under the player's own control", st.ai == AI_OFF);
    check("...with the ability it named", st.abil == want);
    check("...and its reach open", st.mode == M_AIM || st.mode == M_CAST_RANGE);
    check("...its MP filled, so nothing refuses it", st.unit[enemy].mp == st.unit[enemy].max_mp);
    {
        u8 r, reachable = 0;
        for (r = 0; r < MAP_N; r++) if (st.reach[r] == 1) reachable++;
        check("...over tiles it can actually hit", reachable > 0);
    }

    // Attack, at index 0, is the entry an effect-less film needs, and it must come back
    // as NO_ABIL rather than as ability 0.
    check("entry 0 is the weapon", debug_action(enemy, 0, &n) == NO_ABIL);

    printf("debug-cast failures %u checks %u\n", failures, checks);
    return failures != 0;
}
