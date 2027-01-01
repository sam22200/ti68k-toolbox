// The random battles of the fields (../tools/story_encounter.py field()): one door drawn many times, who
// stands where printed for check_road_battle.py, which compares with the disc. PC, run in data/.
#include "gariland.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
int main(int argc, char **argv)                    // the door, the draws, the calendar's month and day, the weather before
{
    static Save s;
    u16 door = (u16)atoi(argv[1]), draws = (u16)atoi(argv[2]), i;
    u8 t;
    assert(rt_load(SAVE_NAME, &s, sizeof s));
    s.deploy_battle[0] = (u8)(door >> 8); s.deploy_battle[1] = (u8)door;
    s.world.month = (u8)atoi(argv[3]); s.world.day = (u8)atoi(argv[4]);
    s.guest_raw = (u8)((s.guest_raw & ~SAVE_RAW_WEATHER) | atoi(argv[5]) << 4);
    s.unit[2].level = 24;                               // the highest: from 21 to 24
    assert(rt_save(SAVE_NAME, &s, sizeof s));
    for (i = 0; i < draws; i++) {
        u16 levels = 0;
        sw_init(200); rt_frame = 37u * i + 1; game_scenario(200);
        assert(STAGED && ROAD_BATTLE && QS_DOOR(stage_row()) == door);
        assert(W && NUNIT == U_RAMZA + 5 && st.unit[U_RAMZA].hp);
        printf("W %u %u\n", st.weather, SKY_WEATHER());
        for (t = 0; t < U_RAMZA; t++) {
            const Unit *u = &st.unit[t];
            if (u->dc == DC_GONE) { assert(!u->hp); continue; }
            assert(u->hp == u->max_hp && u->hp);
            if (u->team == TEAM_ENEMY) levels += u->level;
            printf("U %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u\n", t, u->x, u->z, u->job, u->team, u->level, u->female,
                   u->eq[0], u->eq[1], u->eq[2], u->eq[3], u->eq[4], u->gfx, u->set2, st.reaction[t], st.support[t]);
        }
        prepare_rewards();                              // a tile left empty pays nothing
        assert(st.reward_ready && st.reward_base == levels * 100UL);
    }
    return 0;
}
