// The random battles of a field (route e, ../tools/story_encounter.py field()): for each road, who
// stands on the source's tiles over many draws, how often, at which level and whose side; the
// party deployed for that road; the rewards the disc gives each monster. PC, run in data/.
#include "gariland.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
typedef struct { u8 x, y, first, odds1, second, odds2; } Stand;      // odds in quarters
// ENTD 157, 161, 165: 97 Goblin, 103 Red Panther, 94 Chocobo; always 4, one time in two 2
static const Stand tile[3][6] = {
    { { 0, 8, 103, 2, 97, 2 }, { 0, 4, 97, 2, 103, 2 }, { 1, 10, 103, 2, 94, 1 }, { 1, 2, 94, 2, 97, 1 }, { 2, 11, 97, 2, 103, 1 } },
    { { 9, 5, 94, 2, 97, 2 }, { 9, 3, 94, 2, 103, 1 }, { 9, 7, 94, 2, 103, 1 }, { 10, 4, 97, 2, 94, 1 }, { 10, 6, 97, 2, 103, 1 }, { 11, 9, 94, 2 } },
    { { 10, 11, 97, 4 }, { 1, 10, 94, 2 }, { 1, 1, 103, 2 }, { 9, 12, 94, 2, 103, 1 }, { 2, 11, 97, 2, 103, 1 }, { 0, 2, 94, 2, 97, 1 } } };
enum { DRAWS = 400 };
static u16 seen[6][2];
int main(int argc, char **argv)                    // its argument: the road, 0..2
{
    u8 road, t, least = 99, most = 0;
    u16 i, checks = 0;
    setvbuf(stdout, 0, _IONBF, 0);
    road = (u8)atoi(argv[1]);
    {
        static Save s;
        memset(seen, 0, sizeof seen);
        assert(rt_load(SAVE_NAME, &s, sizeof s));
        s.deploy_battle[0] = (u8)((1101 + road) >> 8); s.deploy_battle[1] = (u8)(1101 + road);
        s.unit[2].level = 24;                               // the highest: from 21 to 24
        assert(rt_save(SAVE_NAME, &s, sizeof s));
        for (i = 0; i < DRAWS; i++) {
            u8 n = 0; u16 levels = 0;
            sw_init(200); rt_frame = 37u * i + 1; game_scenario(200);
            assert(STAGED && ROAD_BATTLE && QS_DOOR(stage_row()) == 1101 + road);
            assert(W && NUNIT == 11 && U_RAMZA == 6 && st.unit[6].hp);
            for (t = 0; t < 6; t++) {
                const Unit *u = &st.unit[t];
                const Stand *w = &tile[road][t];
                if (u->dc == DC_GONE) { assert(!u->hp); continue; }
                if (u->team == TEAM_ENEMY) levels += u->level;
                assert(u->team == (road == 1 && t == 5 ? TEAM_GUEST : TEAM_ENEMY));
                printf(i < 1 ? "road %u draw %u: (%u,%u) job %u level %u hp %u\n" : "",
                       road + 1, i, u->x, u->z, u->job, u->level, u->hp);
                assert(u->x == w->x && u->z == w->y && u->hp == u->max_hp && u->hp);
                if (u->level < least) least = u->level;
                if (u->level > most) most = u->level;
                assert(u->job == w->first || u->job == w->second); seen[t][u->job != w->first]++; n++; checks++;
            }
            assert(n);
            prepare_rewards();                              // a tile left empty pays nothing
            assert(st.reward_ready && st.reward_base == levels * 100UL);
        }
        for (t = 0; t < 6; t++) {
            const Stand *w = &tile[road][t];
            printf("road %u tile %u: %u and %u of %u\n", road + 1, t, seen[t][0], seen[t][1], DRAWS);
            assert(abs(seen[t][0] - DRAWS * w->odds1 / 4) <= DRAWS / 10 && abs(seen[t][1] - DRAWS * w->odds2 / 4) <= DRAWS / 10);
        }
    }
    assert(least == 21 && most == 24);
    printf("levels %u..%u, %u units\n", least, most, checks);
    return 0;
}
