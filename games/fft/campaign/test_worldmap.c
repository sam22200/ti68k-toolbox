// The world map (worldmap.c) on the save a Gariland victory wrote (x/check/ffsave_won.sav,
// campaign check.py), headless: shown locations, the cheapest route, travel, the save, and the
// town's services -- the shop's stock and prices, selling back, the Soldier Office's recruit.
#include "worldmap.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include "fixture_save.h"
#include <unistd.h>
static u8 unveil;                        // 0: what the story opened was already seen on the map
static void use_save(const Save *s)
{
    Save t = *s;
    if (!unveil) memset(t.flags + MAP_SEEN / 8, 255, 4);
    remove("ffsave.sav"); assert(rt_save(SAVE_NAME, &t, sizeof t));
}
// Walking into a service's room or out of it fades through black (fade.inc), read from the
// state: the screen left is the one drawn while the counter darkens (1..8), the new one while
// it clears (9..16), then the fade is over.
static void fade_from(u8 left)
{
    u8 f;
    assert(fade == 1 && fade_screen == left);
    for (f = 2; f <= 16; f++) assert(sw_step(0) && fade == f && fade_screen == left);
    assert(sw_step(0) && !fade);
}
static void point_at(u8 to)
{
    u16 n=0;
    while(abs(wm.handx-loc_x(to))>1||abs(wm.handy-loc_y(to))>1) {
        u32 keys=0;
        if(abs(wm.handx-loc_x(to))>1)keys|=wm.handx<loc_x(to)?K_RIGHT:K_LEFT;
        if(abs(wm.handy-loc_y(to))>1)keys|=wm.handy<loc_y(to)?K_DOWN:K_UP;
        assert(++n<500&&sw_step(keys));
    }
    assert(sw_step(0));assert(wm.sel==to);
}
// The party walks to a place where a battle of the story waits: the map is drawn in, without its way back, then the door.
static void drawn_in(u16 door)
{
    u8 f, last = 0;
    while (wm.moving) assert(sw_step(0));
    for (f = 0; f < 120 && enc_door; f++) {
        assert(wm.screen == SC_STORY && enc_door == door && (enc_step_n <= ENC_IN || enc_step_n >= ENC_SHOWN));
        last = enc_step_n;
        if (!sw_step(0)) break;
    }
    assert(last == ENC_END && !enc_door && !enc_pic && wm.result == door && f < 50);
}
int main(void)
{
    Save won, fresh;
    u16 f;
    if (access("ffwm.bin", R_OK)) assert(!chdir("data"));
    {
        FILE *fp = fopen("../x/check/ffsave_won.sav", "rb"); assert(fp);
        assert(read_save_fixture(fp,&won)); fclose(fp);
    }
    assert(won.loc == 7 && (won.flags[0] & 2));             // Gariland's battle wrote its place
    use_save(&won);
    sw_init(0); assert(sw_step(0));
    assert(wm.at == 6 && shown(6) && shown(24) && shown(2) && !shown(26) && !shown(18));
    wm.handx=loc_x(6)+18;wm.handy=loc_y(6);assert(magnet()==6);
    wm.handx=loc_x(6);wm.handy=loc_y(6);
    wm.handx=wm.handy=0;wm.sel=255;
    assert(sw_step(K_ENTER)&&!wm.moving&&wm.at==6&&wm.handx==wm.x&&wm.handy==wm.y);
    assert(sw_step(0));wm.handx=wm.handy=0;wm.sel=255;
    assert(sw_step(K_A)&&!wm.moving&&wm.at==6&&wm.sel==6);assert(sw_step(0));
    assert(find_path(24) && wm.legs == 1);                   // one route: Gariland - Mandalia
    point_at(24);assert(!wm.moving&&wm.at==6); // hover must never travel
    point_at(6);point_at(24);
    // Ramza's father (event 00D) waits at Gariland: leaving it, wherever to, plays the scene
    // instead of the journey (wldcore_location_process_entry); staying keeps the town open
    assert(!sw_step(K_ENTER) && !wm.moving && wm.at == 6 && wm.result == FP_SCENE_DOOR + 16);
    sw_init(0); assert(sw_step(0) && sw_step(K_ENTER) && wm.screen == SC_TOWN);
    won.flags[0] |= 8; use_save(&won);                       // seen: the map is back at Gariland
    sw_init(0); assert(sw_step(0) && wm.at == 6 && !story_door());
    {   // Mandalia waits: its point runs through the four greys and back; Gariland's is still
        u8 tones = 0, still = 0;
        for (f = 0; f < 60; f++) {
            s16 cx = (s16)(wm.handx - 80), cy = (s16)(wm.handy - 50);
            assert(sw_step(0)); rt_clamp_cam(&map, &cx, &cy);
            tones |= (u8)(1 << sw_level((s16)(loc_x(24) - cx), (s16)(loc_y(24) - cy + 1)));
            still |= (u8)(1 << sw_level((s16)(loc_x(6) - cx + 1), (s16)(loc_y(6) - cy + 1)));
        }
        assert(tones == 15); assert(!(still & (still - 1)) || wm.at == 6);
    }
    point_at(24);
    assert(sw_step(K_ENTER)); assert(wm.moving);
    // the story waits there: the party's arrival starts it (chapter-01.json, from_map), as on
    // the original's map; coming back to it starts it too, until its flag is set
    drawn_in(1000);
    assert(!wm.moving && wm.at == 24 && save.loc == 25 && wm.x == loc_x(24) && wm.y == loc_y(24));
    assert(wm.result == 1000);
    sw_init(0); assert(sw_step(0) && wm.at == 24); assert(sw_step(K_ENTER)); drawn_in(1000);
    assert(rt_load(SAVE_NAME, &fresh, sizeof fresh) && fresh.loc == 25);
    fresh.flags[0] |= 4; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24);
    fresh.flags[0] |= 16; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24 && shown(2));   // won, its scene over: Igros
    // Igros: its castle's scene waits (event 01A, fftscn(18)), the party's arrival starts it
    point_at(2); assert(sw_step(K_ENTER)); assert(wm.moving);
    for (f = 0; f < 900 && sw_step(0); f++) assert(wm.moving);
    assert(!wm.moving && wm.at == 2 && save.loc == 3 && wm.result == 25518);
    fresh.flags[0] |= 32; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24);
    // Mandalia's battles are met on the road, one arrival in three (the source's own roll), never by
    // [ENTER] there: from Gariland door 1103, from Igros 1101, once the encounter's effect is over.
    assert(sw_step(0)); assert(sw_step(K_ENTER) && sw_step(0) && !wm.moving && !enc_door);
    {
        u16 went = 0, met = 0, i;
        for (i = 0; i < 400; i++) {
            u8 from = i & 1 ? 2 : 6, seen = 0;
            u16 frames = 0;
            fresh.flags[0] |= 32; fresh.loc = (u8)(from + 1); memset(fresh.world_rng, i * 7 + 1, 4); fresh.world_rng[1] = (u8)(i >> 3);
            use_save(&fresh); sw_init(0); assert(sw_step(0) && wm.at == from);
            point_at(24); assert(sw_step(K_ENTER) && wm.moving);
            while (wm.moving) assert(sw_step(0));
            assert(wm.at == 24); went++;
            if (!enc_door) { assert(sw_step(0) && !wm.result); continue; }
            met++; assert(enc_door == (from == 6 ? 1103 : 1101));
            { Save kept; assert(rt_load(SAVE_NAME, &kept, sizeof kept) && kept.loc == 25); }   // saved before the effect
            if (met > 8) continue;
            while (sw_step(frames & 1 ? K_ENTER : K_ESC)) { seen = enc_step_n; assert(++frames < 100); }
            assert(seen == ENC_END && wm.result == (from == 6 ? 1103 : 1101) && !enc_pic);
        }
        assert(met > went * 25 / 100 && met < went * 38 / 100);
        printf("Mandalia: %u battles met in %u arrivals\n", met, went);
    }
    // From the shops' fourth stock level (Lenalia won: flags 7, 14, 22) a road's second formation, its door
    // + 10, is one battle in three; Mandalia's road 2 has none, and none before that level.
    {
        static const u8 flag[3] = {7, 14, 22};
        Save kept = save;
        u16 n, first[4] = {0}, second[4] = {0}; u8 late, r, at = wm.at;
        wm.at = 24;
        for (late = 0; late < 2; late++) {
            for (n = 0; n < 3; n++) save.flags[(flag[n] - 1) >> 3] |= (u8)(1U << ((flag[n] - 1) & 7));
            if (!late) save.flags[21 >> 3] &= (u8)~(1U << (21 & 7));
            assert(shop_stock_level(shop + FSH_TIERFLAG, save.flags) == 3 + late);
            for (r = 1; r < 4; r++) for (n = 0; n < 3000; n++) {
                u16 d = road_encounter(r);
                assert(!d || d == 1100 + r || (late && r != 2 && d == 1110 + r));
                if (late && d) { if (d > 1110) second[r]++; else first[r]++; }
            }
        }
        for (r = 1; r < 4; r++) assert(first[r] + second[r] > 800 && first[r] + second[r] < 1060);
        for (r = 1; r < 4; r += 2) assert(second[r] * 3 > (first[r] + second[r]) * 8 / 10 && second[r] * 3 < (first[r] + second[r]) * 12 / 10);
        wm.at = at; save = kept;
    }
    {   // What each step of the story unveils the first time the map is seen: the disc's roads, in
        // its order, one after the other (WLDCORE's location scripts); a closed road is not taken
        static const u8 step[5][3] = { {1, 6, 2}, {6, 2, 2}, {9, 9, 1}, {14, 2, 1}, {19, 2, 3} };  // flag, where, how many
        static const u8 way[9][2] = { {3, 24}, {1, 2}, {12, 26}, {11, 9}, {10, 28}, {2, 17}, {4, 29}, {5, 25}, {6, 15} };
        u8 i, k = 0, j, before;
        u16 f;
        unveil = 1;
        for (i = 0; i < 5; i++) {
            Save t = won;
            memset(t.flags, 0, sizeof t.flags); t.loc = (u8)(step[i][1] + 1);
            for (j = 1; j <= step[i][0]; j++) if (j < 10 || j > 12) t.flags[j >> 3] |= (u8)(1U << (j & 7));   // (10 to 12: Fovoham's, set after Lenalia)
            use_save(&t); sw_init(0);
            for (j = 0; j < step[i][2]; j++, k++) {
                assert(!shown(way[k][1]) && !find_path(way[k][1]));
                for (f = 0; wm.road != 1; f++) assert(f < 200 && sw_step(0) && !shown(way[k][1]));
                assert((road_rows()[1 + 3 * road_now] & 127) == way[k][0]);
                for (f = 0; wm.road != 2; f++) assert(f < 400 && sw_step(0));
                printf("  road %u to %u: %u frames\n", way[k][0], way[k][1], f);
                assert(f > 15 && shown(way[k][1]));
            }
            for (f = 0; wm.road; f++) assert(f < 200 && sw_step(0));
            assert(road_now == ROAD_NONE && wm.handx == wm.x && wm.handy == wm.y && wm.changed && flag((u8)(MAP_SEEN + step[i][0])));
            before = save.flags[(MAP_SEEN + step[i][0]) >> 3];
            use_save(&save); sw_init(0);                     // seen: the map opens as it is
            assert(before && road_now == ROAD_NONE);
            use_save(&t); sw_init(0); assert(sw_step(0) && road_now != ROAD_NONE && sw_step(K_ENTER) && road_now == ROAD_NONE);   // a key shows it all
            for (j = 0; j < k; j++) assert(shown(way[j][1]));
            for (j = (u8)(k - step[i][2]); j < k; j++) assert(place_kind(way[j][1]) == PLACE_STORY);   // all of them red at once, as the original's
        }
        wm.at = 2; assert(find_path(15) && wm.legs == 5);               // Igros - Zeakden has a road of its own, closed until chapter II
        unveil = 0;
    }
    // Sweegy Woods, then Dorter: shown once the citadel of Igros is over, its battle on arriving there
    fresh.flags[0] |= 64; fresh.loc = 7; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 6 && shown(26));
    point_at(26); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(1200);
    assert(!wm.moving && wm.at == 26 && save.loc == 27 && wm.result == 1200 && !enc_door);
    // Dorter: the same once Sweegy Woods is won
    fresh.flags[0] |= 128; fresh.loc = 27; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 26 && shown(9));
    point_at(9); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(1400);
    assert(!wm.moving && wm.at == 9 && save.loc == 10 && wm.result == 1400 && !enc_door);
    // Zeklaus Desert, by Dorter: shown after Dorter's hut, the cellar's battle on arriving
    assert(!shown(28)); fresh.flags[1] = 3; fresh.loc = 10; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 9 && shown(28));
    point_at(28); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(1700);
    assert(!wm.moving && wm.at == 28 && save.loc == 29 && wm.result == 1700 && !enc_door);
    // Igros again, after the cellar and the scene that follows: Larg's scene on arriving, Fovoham Plains not yet
    fresh.flags[1] = 51; fresh.loc = 25; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24 && shown(2) && !shown(25));
    point_at(2); assert(sw_step(K_ENTER) && wm.moving);
    for (f = 0; f < 900 && sw_step(0); f++) assert(wm.moving);
    assert(!wm.moving && wm.at == 2 && save.loc == 3 && wm.result == 25526 && !enc_door);
    // the Thieves' Fort, by Mandalia: shown after Igros's scene, its battle on arriving, Fovoham Plains not yet
    assert(!shown(17)); fresh.flags[1] = 115; fresh.loc = 25; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24 && shown(17) && !shown(25));
    point_at(17); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(1800);
    assert(!wm.moving && wm.at == 17 && save.loc == 18 && wm.result == 1800 && !enc_door);
    // Igros once more, after the fort and the residence: Dycedarg's room on arriving, Fovoham Plains not yet
    fresh.flags[1] = 243; fresh.flags[2] = 3; fresh.loc = 25; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24 && shown(2) && shown(17) && !shown(25));
    point_at(2); assert(sw_step(K_ENTER) && wm.moving);
    for (f = 0; f < 900 && sw_step(0); f++) assert(wm.moving);
    assert(!wm.moving && wm.at == 2 && save.loc == 3 && wm.result == 25529 && !enc_door);
    // Mandalia Plains again, after that scene and the residence's (event 03A): the reed flute on arriving, Fovoham Plains not yet
    fresh.flags[2] = 15; fresh.loc = 3; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 2 && shown(24) && shown(25) && shown(15));
    point_at(24); assert(sw_step(K_ENTER) && wm.moving);
    for (f = 0; f < 900 && sw_step(0); f++) assert(wm.moving);
    assert(!wm.moving && wm.at == 24 && save.loc == 25 && wm.result == 25531 && !enc_door);
    // Lenalia Plateau, by Gariland: its battle on arriving once that scene (event 03C) is over, Fovoham Plains not yet
    fresh.flags[2] = 31; fresh.loc = 25; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24 && shown(29) && shown(25) && shown(15));
    point_at(29); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(2000);
    assert(!wm.moving && wm.at == 29 && save.loc == 30 && wm.result == 2000 && !enc_door);
    // Fovoham Plains, by Gariland and Lenalia Plateau: its scene on arriving
    fresh.flags[2] = 63; fresh.loc = 7; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 6 && shown(25) && shown(29));
    point_at(25); assert(sw_step(K_ENTER) && wm.moving);
    for (f = 0; f < 900 && wm.moving && sw_step(0); f++);
    if (wm.at == 29) {                           // a random battle on the way, at Lenalia: then on to Fovoham
        assert(enc_door == 2401 || enc_door == 2411 || enc_door == 2402 || enc_door == 2412);
        fresh.loc = 30; use_save(&fresh); sw_init(0); assert(sw_step(0) && wm.at == 29);
        point_at(25); assert(sw_step(K_ENTER) && wm.moving);
        for (f = 0; f < 900 && wm.moving && sw_step(0); f++);
    }
    assert(!wm.moving && wm.at == 25 && save.loc == 26 && wm.result == 25523 && !enc_door);
    // Fort Zeakden, by Fovoham Plains: its own scene on arriving once the Windmill's room (event 04C) is over
    fresh.flags[1] = 255; fresh.loc = 26; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 25 && shown(15));
    point_at(15); assert(sw_step(K_ENTER) && wm.moving);
    drawn_in(25532);
    assert(!wm.moving && wm.at == 15 && save.loc == 16 && wm.result == 25532 && !enc_door);
    fresh.flags[0] = (u8)(fresh.flags[0] & ~192); fresh.flags[1] = 0; fresh.flags[2] = 0;
    fresh.loc = 25; use_save(&fresh);
    sw_init(0); assert(sw_step(0) && wm.at == 24);
    assert(sw_step(0)); assert(sw_step(K_D));assert(wm.menu);
    assert(sw_step(0));assert(sw_step(K_DOWN));assert(sw_step(0));
    assert(!sw_step(K_ENTER));assert(wm.result==1);                            // Formation
    { Save back; assert(rt_load(SAVE_NAME, &back, sizeof back) && back.loc == 25); }
    sw_init(0);assert(sw_step(K_D)&&sw_step(0));
    // Data: Save (ffttitle(3)) or Load (ffttitle(4)); [SHIFT] back to the menu.
    wm.row=4;assert(sw_step(K_A)&&wm.ask==1&&!wm.no&&sw_step(0));
    if(getenv("SHOT_DATA"))sw_write_png(getenv("SHOT_DATA"),6);
    assert(sw_step(K_B)&&!wm.ask&&wm.menu&&wm.row==4&&sw_step(0));
    assert(sw_step(K_A)&&sw_step(0)&&sw_step(K_B)&&!wm.ask&&sw_step(0)&&sw_step(K_ESC)&&!wm.menu&&sw_step(0));
    // [ESC] on the map asks: No first and selected, Yes under it.
    assert(sw_step(K_ESC)&&wm.ask==2&&wm.no==1&&sw_step(0));
    if(getenv("SHOT_QUIT"))sw_write_png(getenv("SHOT_QUIT"),6);
    assert(sw_step(K_ENTER)&&!wm.ask&&!wm.result&&sw_step(0));
    assert(sw_step(K_ESC)&&sw_step(0)&&sw_step(K_ESC)&&!wm.ask&&sw_step(0));
    sw_init(0);assert(sw_step(K_C)&&sw_step(0));wm.row=4;
    assert(sw_step(K_A)&&sw_step(0)&&sw_step(K_DOWN)&&wm.no==1&&sw_step(0)&&!sw_step(K_A)&&wm.result==6);
    sw_init(0);assert(sw_step(K_ESC)&&sw_step(0)&&sw_step(K_DOWN)&&wm.no==2&&sw_step(0)&&!sw_step(K_A)&&!wm.result);
    sw_init(0);assert(sw_step(K_C)&&sw_step(0));wm.row=4;
    assert(sw_step(K_A)&&sw_step(0)&&!sw_step(K_A)&&wm.result==2);
    // before Gariland's victory its battle is entered: fftmap returns its door
    fresh = won; fresh.flags[0] = 0;
    use_save(&fresh);
    sw_init(0); assert(sw_step(0)); assert(!shown(24));
    assert(sw_step(K_ENTER)); drawn_in(200);
    // ------------------------------------------------ the town's services (ffsh)
    use_save(&won);
    sw_init(0); assert(sw_step(0));
    assert(shop && shop_type() == 1 && sh_place[24] == 2);   // Gariland a town, Mandalia a field
    // The source's own table (WORLD.BIN g_world_shop_item_availability, tools/shop_assets.py):
    // every town's stock at every value of variable 0x6f, by the source's rule read straight
    // off the bank, and the counts the disc gives (shop_assets.py, 2026-12-06).
    {
        static const u8 count[5][15] = {
            { 0 },
            { 9, 10, 10, 10, 10, 10, 10, 8, 8, 9, 8, 5, 9, 8, 9 },
            { 17, 18, 18, 18, 18, 18, 17, 14, 14, 15, 14, 9, 15, 14, 15 },
            { 25, 26, 26, 26, 26, 26, 27, 23, 23, 25, 23, 11, 25, 23, 25 },
            { 31, 33, 33, 33, 33, 33, 30, 25, 25, 28, 25, 12, 28, 25, 28 } };
        static const char *const gariland[10] = { "Dagger", "Broad Sword", "Rod", "Oak Staff",
            "Leather Hat", "Clothes", "Potion", "Antidote", "Eye Drop", "Phoenix Down" };
        u8 level, town, at = wm.at, keep = sh_level, i;
        u16 id;
        assert(sh_level == 1);                               // 0x6f is 1 once Gariland is won
        for (town = 0; town < 15; town++) assert(sh_shop[town]);
        for (town = 15; town < LOC_N; town++) assert(!sh_shop[town]);
        for (level = 0; level <= 16; level++)
            for (town = 0; town < 15; town++) {
                u8 n = 0;
                sh_level = level; wm.at = town;
                for (id = 1; id < 256; id++) {
                    u16 mask = b16(sh_avail + 2 * id);
                    u8 rule = (u8)(id < 0xFE && (mask & (0x8000U >> town)) && sh_tier[id] <= level);
                    assert(on_sale((u8)id) == rule);
                    if (rule) n++;
                    if (sh_tier[id] >= 20) assert(!on_sale((u8)id));   // the rare items
                }
                if (level <= 4) assert(n == count[level][town]);
            }
        // The Shop Guide sold a Healing Staff at tier 4; the disc sells it nowhere.
        sh_level = 4;
        for (id = 1; id < 256; id++) if (!strcmp(item_name((u8)id), "Healing Staff"))
            for (town = 0; town < 15; town++) { wm.at = town; assert(!on_sale((u8)id)); }
        sh_level = keep; wm.at = at;
        for (i = 0; i < 10; i++) {
            for (id = 1; id < 256 && strcmp(item_name((u8)id), gariland[i]); id++) ;
            assert(id < 256 && on_sale((u8)id));
        }
        // Event 0x00C writes 0x6f = 1 before the map ever opens, so tier 1 needs no flag; event
        // 0x01D, Igros's citadel (flag 7), opens tier 2; 0x02B, the room under the cellar (flag 14), tier 3;
        // 0x043, the end of Lenalia Plateau's battle (flag 22), tier 4; 0x05A, the
        // chapter's last scene (flag 25), tier 5; the later ones wait for scenes this build does not have.
        assert(!sh_tierflag[1] && sh_tierflag[2] == 7 && sh_tierflag[3] == 14 && sh_tierflag[4] == 22 && sh_tierflag[5] == 25);
        for (i = 6; i < 16; i++) assert(sh_tierflag[i] == 255);
        {   u8 flags[32] = { 63 };
            assert(shop_stock_level(sh_tierflag, flags) == 1);
            flags[0] = 127; assert(shop_stock_level(sh_tierflag, flags) == 2);
            flags[1] = 32; assert(shop_stock_level(sh_tierflag, flags) == 3);
            flags[2] = 32; assert(shop_stock_level(sh_tierflag, flags) == 4);
            flags[3] = 1; assert(shop_stock_level(sh_tierflag, flags) == 5);
        }
    }
    assert(sw_step(K_ENTER) && wm.screen == SC_TOWN);        // its services, not its won battle
    assert(sw_step(0) && sw_step(K_ENTER) && wm.screen == SC_STORE);     // Shop
    fade_from(SC_TOWN);
    assert(sw_step(0) && sw_step(K_ENTER) && wm.screen == SC_SHOP && wm.buy);   // Buy
    {
        u8 dagger = shop_nth(0), i, n = shop_n, total = 0;
        assert(!wm.cat && n == 4 && item_price(dagger) == 100);   // the weapon tab: four of them
        for (i = 0; i < SHOP_TABS; i++) { wm.cat = i; shop_refresh(); total = (u8)(total + shop_n); }
        assert(total == 10);                                 // the guide's whole Gariland stock
        wm.cat = 0; shop_refresh();
        assert(sw_step(0) && sw_step(K_F5) && wm.cat == 1);  // the source's L1/R1
        assert(sw_step(0) && sw_step(K_F1) && wm.cat == 0);
        assert(sw_step(0) && sw_step(K_F1) && wm.cat == SHOP_TABS - 1);   // wrapping
        assert(sw_step(0) && sw_step(K_F5) && !wm.cat && shop_n == 4);
        assert(sw_step(0) && sw_step(K_MODE) && wm.detail);  // the shared item detail
        assert(sw_step(0) && sw_step(K_MODE) && !wm.detail);
        {   // [diamond] on a Buy row: who can wear it, the others dimmed (KCK_08's note), read only
            u8 k, fits = 0, dims = 0, gil0 = (u8)gil(), inv0 = save.inv[dagger], eq0 = save.unit[0].eq[3];
            assert(sw_step(0) && sw_step(K_C) && wm.who && !wm.wrow && wm.screen == SC_SHOP);
            for (k = 0; k < save.n; k++) { if (who_dims(&save.unit[k], dagger)) dims++; else fits++; }
            assert(fits && fits + dims == save.n);
            save.unit[0].eq[3] = dagger; assert(who_dims(&save.unit[0], dagger)); save.unit[0].eq[3] = eq0;
            if (save.n > 1) assert(sw_step(0) && sw_step(K_DOWN) && wm.wrow == 1 && wm.trow == 0);
            assert(sw_step(0) && sw_step(K_ENTER) && wm.who && !wm.ask);         // buys nothing
            assert(sw_step(0) && sw_step(K_MODE) && wm.who && !wm.detail);       // a unit list: no help
            assert(sw_step(0) && sw_step(K_B) && !wm.who && wm.screen == SC_SHOP);   // back to the list
            assert(sw_step(0) && sw_step(K_C) && wm.who && sw_step(0) && sw_step(K_ESC) && !wm.who && wm.screen == SC_SHOP);
            assert(sw_step(0) && sw_step(K_C) && wm.who && sw_step(0) && sw_step(K_C) && !wm.who);
            assert((u8)gil() == gil0 && save.inv[dagger] == inv0 && save.unit[0].eq[3] == eq0);
            if (getenv("SHOT_WHO")) { wm.who = 1; wm.wrow = wm.wtop = 0; sw_step(0); sw_write_png(getenv("SHOT_WHO"), 3); wm.who = 0; sw_step(0); }
        }
        {   // Eqp./All: worn, then owned (KCK_07); a consumable is never worn
            u8 inv = save.inv[dagger], eq = save.unit[0].eq[3], potion = save.inv[0xF0], worn;   // eq[3]: the right hand
            save.unit[0].eq[3] = dagger; save.inv[dagger] = 2; worn = item_worn(dagger);
            assert(worn >= 1 && item_owned(dagger) == worn + 2);
            save.unit[0].eq[3] = eq; save.inv[dagger] = inv;
            save.inv[0xF0] = 7; assert(!item_worn(0xF0) && item_owned(0xF0) == 7); save.inv[0xF0] = potion;   // Potion
        }
        n = shop_n;
        for (i = 0; i < n; i++) assert(on_sale(shop_nth(i)) && item_price(shop_nth(i)));
        memset(save.inv, 0, sizeof save.inv); gil_set(100);
        // The source's purchase: the item, then how many, then Yes / No over the total.
        assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 1 && wm.qty == 1 && gil() == 100);
        assert(buy_limit(dagger) == 1 && qty_digits(1) == 1);
        assert(sw_step(0) && sw_step(K_UP) && wm.qty == 1);           // one is all 100 buys
        assert(sw_step(0) && sw_step(K_LEFT) && !wm.digit);           // one digit to set
        assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 2 && !wm.no);
        assert(sw_step(0) && sw_step(K_ENTER) && !wm.ask);
        assert(gil() == 0 && save.inv[dagger] == 1 && !wm.note);
        assert(sw_step(0) && sw_step(K_ENTER) && wm.note == NOTE_NOGIL && !wm.ask);
        assert(sw_step(K_B) && !wm.note);
        // max = min(gil / price, 99 - held), held counting what the party wears.
        {
            u8 worn = 0, i, k;
            for (i = 0; i < save.n; i++) for (k = 0; k < 5; k++) if (save.unit[i].eq[k] == dagger) worn++;
            gil_set(1234);
            assert(held(dagger) == (u8)(1 + worn) && buy_limit(dagger) == 12);
            save.inv[dagger] = (u8)(95 - worn);
            assert(held(dagger) == 95 && buy_limit(dagger) == 4);
            save.inv[dagger] = (u8)(99 - worn);
            assert(sw_step(0) && sw_step(K_ENTER) && wm.note == NOTE_STOCK && !wm.ask);
            assert(sw_step(K_B) && !wm.note);
            save.inv[dagger] = 0; gil_set(1234);
            assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 1 && wm.qty == 1);   // 1 kept: fits
            assert(qty_digits(buy_limit(dagger)) == 2);
            assert(sw_step(0) && sw_step(K_UP) && wm.qty == 2);
            assert(sw_step(0) && sw_step(K_LEFT) && wm.digit == 1);   // the tens
            assert(sw_step(0) && sw_step(K_LEFT) && wm.digit == 1);   // no third digit
            assert(sw_step(0) && sw_step(K_UP) && wm.qty == 12);      // clamped to the limit
            assert(sw_step(0) && sw_step(K_DOWN) && wm.qty == 2);
            assert(sw_step(0) && sw_step(K_DOWN) && wm.qty == 1);     // never below one
            assert(sw_step(0) && sw_step(K_RIGHT) && !wm.digit);
            assert(sw_step(0) && sw_step(K_DOWN) && wm.qty == 1);
            for (i = 0; i < 4; i++) assert(sw_step(0) && sw_step(K_UP));
            assert(wm.qty == 5 && shop_nth(wm.trow) == dagger);
            assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 2);
            assert(sw_step(0) && sw_step(K_ESC) && wm.ask == 1 && wm.qty == 5);   // one step back
            assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 2);
            assert(sw_step(0) && sw_step(K_DOWN) && wm.no == 1);
            assert(sw_step(0) && sw_step(K_ENTER) && !wm.ask && gil() == 1234 && !save.inv[dagger]);
            assert(sw_step(0) && sw_step(K_ENTER) && wm.ask == 1 && wm.qty == 5);   // remembered
            assert(sw_step(0) && sw_step(K_ESC) && !wm.ask && wm.screen == SC_SHOP);
            assert(sw_step(0) && sw_step(K_ENTER) && sw_step(0) && sw_step(K_ENTER) && wm.ask == 2);
            assert(sw_step(0) && sw_step(K_ENTER) && !wm.ask);
            assert(gil() == 734 && save.inv[dagger] == 5 && wm.changed);
            save.inv[dagger] = 0; gil_set(0);
        }
        save.inv[dagger] = 1;
        // left and right are F1 and F5: the tab; Sell is the store menu's (the user, 2027-01-01)
        assert(sw_step(0) && sw_step(K_RIGHT) && wm.buy && wm.cat == 1 && sw_step(0) && sw_step(K_LEFT) && !wm.cat);
        assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_STORE && sw_step(0) && sw_step(K_DOWN));
        assert(sw_step(0) && sw_step(K_ENTER) && !wm.buy && shop_n == 1);
        assert(sw_step(0) && sw_step(K_ENTER));
        assert(gil() == 50 && !save.inv[dagger] && !shop_n && !wm.trow);
    }
    assert(sw_step(K_ESC) && wm.screen == SC_STORE);
    // [MODE] on a menu entry describes it (CHOICE_MENU.md rule 10, 3DS KCK_09); up and down
    // move under it, [shift] closes it and does nothing else.
    assert(sw_step(0) && sw_step(K_MODE) && wm.help && wm.screen == SC_STORE && !wm.trow &&
           !strcmp(menu_help_text(), "Buy weapons, armor and items."));
    if (getenv("SHOT_HELP")) sw_write_png(getenv("SHOT_HELP"), 3);
    assert(sw_step(0) && sw_step(K_DOWN) && wm.help && wm.trow == 1);
    assert(sw_step(0) && sw_step(K_B) && !wm.help && wm.screen == SC_STORE);
    assert(sw_step(0) && sw_step(K_UP) && !wm.trow);
    // The fitting bench: the store's Fitting room, on the party.
    assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0) && sw_step(K_DOWN) && sw_step(0));
    assert(sw_step(K_ENTER) && wm.screen == SC_FIT && wm.trow == 0);
    {
        SaveUnit worn, was;
        u8 piece[FIT_PIECES], who = 255, n = 0, i, k;
        u32 cost = 0, before = gil();
        gil_set(50000);
        for (i = 0; i < list_n() && who == 255; i++) if ((n = fit_set(list_unit(i), &worn, piece, &cost))) who = i;
        assert(who != 255 && !(n & FIT_DEAR));                // the store helps someone
        was = *list_unit(who);
        for (k = 0; k < n; k++) {
            u8 id = piece[k], slot = fit_slot(id);
            assert(on_sale(id) && slot < 5 && worn.eq[slot] == id && fit_allowed(&worn, slot, id));
            // it beats what the unit wears there, and nothing on sale that it can wear beats it
            assert(fit_rank(slot, id) > (was.eq[slot] ? fit_rank(slot, was.eq[slot]) : 0));
            for (i = 255; i; i--) assert(!on_sale(i) || fit_slot(i) != slot || !fit_allowed(&worn, slot, i) ||
                                         fit_rank(slot, i) <= fit_rank(slot, id));
        }
        while (wm.trow != who) { assert(sw_step(0) && sw_step(K_DOWN)); }
        gil_set(0);                                           // not a gil: nothing to ask
        assert(sw_step(0) && sw_step(K_ENTER) && wm.note == NOTE_NOGIL && !wm.ask && sw_step(0) && sw_step(K_B));
        gil_set(cost);
        assert(sw_step(0) && sw_step(K_ENTER) && !wm.note && wm.ask && gil() == cost);   // asked, nothing paid
        assert(sw_step(0) && sw_step(K_DOWN) && wm.no && sw_step(0) && sw_step(K_ENTER) && !wm.ask);
        assert(gil() == cost && !memcmp(&was, list_unit(who), sizeof was));              // No: nothing
        assert(sw_step(0) && sw_step(K_ENTER) && wm.ask && !wm.no && sw_step(0) && sw_step(K_B) && !wm.ask && gil() == cost);
        assert(sw_step(0) && sw_step(K_ENTER) && sw_step(0) && sw_step(K_ENTER) && !wm.ask && !gil());
        assert(!memcmp(&worn, list_unit(who), sizeof worn));
        gil_set(50000);
        assert(!fit_set(list_unit(who), &worn, piece, &cost) && !cost);
        gil_set(before);
        while (wm.trow) { assert(sw_step(0) && sw_step(K_UP)); }
    }
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_STORE);
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_TOWN);
    fade_from(SC_STORE);
    assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0));
    assert(sw_step(K_ENTER) && wm.screen == SC_OFFICE && wm.trow == 0);
    {
        u8 before = save.n;
        const SaveUnit *u = &save.unit[before];
        assert(office_job(0) == 0x4A && office_job(1) == 0x4A);   // the source hires a Squire
        assert(office_price(0) == 1500 && office_price(1) == 1400);
        // The source generates the fighter, shows him, and only then asks: Hire / Quit.
        gil_set(1499);
        assert(sw_step(0) && sw_step(K_ENTER) && wm.screen == SC_HIRE && save.n == before);
        assert(sw_step(0) && sw_step(K_ENTER) && wm.note == NOTE_NOGIL && save.n == before);
        assert(sw_step(K_B) && !wm.note);
        gil_set(2000);
        assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0) && sw_step(K_DOWN) && sw_step(0));
        assert(sw_step(K_ENTER) && wm.card);                      // Check status
        assert(sw_step(K_B) && !wm.card);
        assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0));      // Ask name again
        // Ask name again draws another generic name, and no one else's.
        {
            u8 before = save.unit[save.n].name, tries = 0;
            while (save.unit[save.n].name == before && ++tries < 40)
                { assert(sw_step(0) && sw_step(K_ENTER)); }
            assert(tries < 40 && save.unit[save.n].name != before);
        }
        assert(sw_step(0) && sw_step(K_UP) && sw_step(0) && sw_step(K_UP) && sw_step(0));
        assert(sw_step(K_UP) && sw_step(0));
        assert(sw_step(K_ENTER) && wm.screen == SC_OFFICE && !wm.note);   // Hire
        assert(save.n == before + 1 && gil() == 500);
        assert(u->job == 0x4A && u->type == 0 && u->level == 1 && u->gfx == 255);
        assert(u->brave >= 40 && u->brave <= 71 && u->faith >= 40 && u->faith <= 71);
        assert(u->zodiac < 12 && !save_egg(&save, before) && !save_raw_current(&save, before));
        {
            u8 c;                                                 // start_jp.h: every job but the Dancer's
            for (c = 0; c < CAREER_N; c++) {
                assert(!memcmp(u->jp[c], u->tjp[c], 2) && !u->jp[c][0]);
                assert(c == 18 ? !u->jp[c][1] : u->jp[c][1] >= 100 && u->jp[c][1] < 200);
            }
        }
        assert(u->eq[0] && u->eq[1] && !u->eq[2] && u->eq[3] && !u->eq[4]);  // hat, clothes, sword
        assert(u->eq[3] == shop_nth(1 - 1) || item_price(u->eq[3]) == 200);  // a Broad Sword
    }
    // Change name: the monsters alone (world_formation_rebuild_unit_list), eggs left out.
    assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0) && sw_step(K_DOWN) && sw_step(0));
    assert(sw_step(K_ENTER) && wm.screen == SC_RENAME && !list_n() && sw_step(0) && sw_step(K_ENTER));
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_OFFICE);
    {
        SaveUnit *u = &save.unit[save.n]; u8 before, tries = 0, k;
        memset(u, 0, sizeof *u); u->type = 3; u->job = 94; u->level = 1; u->name = 7; save.n++;
        while (wm.trow != 2) { assert(sw_step(0) && sw_step(K_DOWN)); }
        assert(sw_step(0) && sw_step(K_ENTER) && wm.screen == SC_RENAME && list_n() == 1 && list_unit(0) == u && sw_step(0));
        if (getenv("SHOT_RENAME")) sw_write_png(getenv("SHOT_RENAME"), 3);
        assert(unit_label(u)[0] && strcmp(unit_label(u), job_name(u->job)));
        for (before = u->name; u->name == before && ++tries < 40;) { assert(sw_step(K_ENTER) && sw_step(0)); }
        assert(tries < 40 && wm.changed);
        wm.screen = SC_FIT; for (k = 0; k < list_n(); k++) assert(list_unit(k)->type != 3); wm.screen = SC_RENAME;
        memset(u, 0, sizeof *u); save.n--;
    }
    assert(sw_step(K_ESC) && wm.screen == SC_OFFICE);
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_TOWN);
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_MAP && !wm.moving);
    // The Fur Shop: its town row waits on the source's Chapter III, and its own door shows it.
    assert(!fur_open() && scene && scene[4] == ROOM_N);
    game_scenario(2); assert(wm.screen == SC_FUR && wm.trow == 0);
    assert(sw_step(0) && sw_step(K_DOWN) && sw_step(0) && sw_step(K_DOWN) && sw_step(0));
    assert(sw_step(K_ENTER) && wm.screen == SC_TOWN);         // Buy / Sell / Leave store
    assert(sw_step(0) && sw_step(K_ESC) && wm.screen == SC_MAP);
    game_scenario(0);
    // The five fields have the disc's battles, none by their place; the others' formations by their door.
    { static const u8 fields[5] = {24, 25, 26, 28, 29}; u8 i; for (i = 0; i < 5; i++) { wm.at = fields[i]; assert(place_rolls(wm.at) && !encounter()); } }
    assert(!place_rolls(27));
    {   // The chapter's end (chapter_end.inc): its title, then the next chapter to install, two black screens
        // instead of the map; the map fades in after them, [F1] opens the second one again, alone.
        u8 k, pages;
        sw_init(FP_MAP_HANDOFF + FP_MAP_CHAPTER * 2); assert(wm.chapter == 2 && wm.handoff == 1);
        for (pages = 1; pages <= 2; pages++) {
            for (k = 0; k < 90; k++) assert(sw_step(0) && wm.handoff == pages && sw_level(0, 99) == 3 && sw_level(159, 0) == 3);
            for (k = 0; sw_level(pages == 1 ? 80 : 52, pages == 1 ? 30 : 60) != 0 && k < 5; k++) assert(sw_step(0));
            assert(k < 5 && sw_step(K_ENTER) && wm.handoff == pages);                 // it fades out first
            for (k = 0; k < 20 && wm.handoff == pages; k++) assert(sw_step(0));
            assert(k < 12);
        }
        assert(!wm.handoff && ce_leave); for (k = 0; k < 12; k++) assert(sw_step(0));
        assert(!ce_leave && !wm.moving && !wm.screen);
        assert(sw_step(K_F1) && wm.handoff == 2 && sw_step(0) && sw_step(K_ESC));
        for (k = 0; k < 20; k++) assert(sw_step(0));
        assert(!wm.handoff);
        sw_init(FP_MAP_HANDOFF); assert(!wm.chapter && wm.handoff && sw_step(0) && sw_step(K_ENTER) && !wm.handoff);   // another pack's place
    }
    remove("ffsave.sav");
    puts("World map: shown locations, routes, travel to Mandalia, its field battle, the save, menus, a battle door,\n           every town's stock from the disc, Gariland's shop (10 items, buying\n           by quantity, selling back) and its Soldier Office");
    return 0;
}
