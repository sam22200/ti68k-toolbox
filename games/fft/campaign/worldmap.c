// The world map (fftmap, campaign/ENGINE.md core milestone): the reviewed source texture
// and original lettering, with native markers and roads, the locations the
// story has shown, Ramza travelling FFT's routes between them. fftmap() returns what the
// campaign does next (fftstory runs it, then the map again): 0 quit, 1 the management menus,
// 100+ a battle program's door (fftbat). The bank ffwm (tools/world_assets.py) holds the map's
// compressed colour planes cached in eight-row strips, the43 locations,48 routes and story
// list (a location shown by a story flag, entered as its battle until that battle is won);
// ffmg gives the font; ffwm also holds Ramza's eight idle_sprites poses. The save gives the flags and
// the location, written back when the map closes.
// Keys: arrows move a free cursor, with nearby locations snapped on release. ENTER travels
// shown routes: FFT's costs) or enters the one Ramza stands on, ALPHA / DIAMOND the menus, ESC
// quits.
// A town (ffsh, tools/shop_assets.py) opens its services instead: the Shop buys and sells
// FFT's items at FFT's prices, by the stock tier a story flag has opened, and the Soldier
// Office hires a Squire or a Chemist from the source's own out-of-battle generator. A field
// location rolls one of its random formations and enters it like any other battle door.
#include "../../../runtime/core/rt.h"
#include "../art.h"
#include "save.h"
#include <stdlib.h>
#include <string.h>
#include "../base.inc"
#include "breeding.h"
#include "services.h"
#include "start_jp.h"
#include "../common.h"
#include "../identity_pool.h"
#include "../equipment_rules.h"
#include "pack_format.h"          // the chapter handover codes fftstory passes in
#include "shop_stock.h"
#ifndef __m68k__
#include "story_choice_file.h"
#endif

enum { LOC_N = 43, ROUTE_N = 48, NOTE_NONE = 0, NOTE_NOROAD, NOTE_LATER, NOTE_UNAVAILABLE, NOTE_SAVED,
       NOTE_NOGIL, NOTE_STOCK, NOTE_PARTY, NOTE_HUNT };
enum { SC_MAP = 0, SC_TOWN, SC_STORE, SC_SHOP, SC_FIT, SC_OFFICE, SC_HIRE, SC_RENAME, SC_FUR,
       SC_BAR, SC_RUMORS, SC_RUMOR,
       SC_MET, SC_STORY };                // a battle's effect (encounter_fx.inc) and its sound (ti3ds): met by chance, the story's
enum { FIT_ROWS = 4 };               // the party rows the fitting bench shows at once
enum { RUMOR_ROWS = 3 };             // accepted list height; keep its border above War Funds
enum { ROOM_STORE = 0, ROOM_OFFICE, ROOM_FUR, ROOM_N };
// Source Chapter III access comes from the chapter's explicit ffsv binding.
enum { SHOP_ROWS = 6, OFFICE_ROWS = 4, ENC_MAX = 3, OFFICE_REC = 17 };
// The source's six shop tabs, by the item's category byte: [first, last] of each.
enum { SHOP_TABS = 6 };
static const u8 tab_first[SHOP_TABS] = { 1, 19, 20, 23, 26, 32 };
static const u8 tab_last[SHOP_TABS]  = { 18, 19, 22, 25, 31, 34 };
typedef struct {
    u8 at, sel;                          // Ramza's location, the chosen one
    u8 moving, leg, legs, step;          // travelling: leg of path[], its point
    u8 path[16];                         // route ids, bit 7: run end to start
    s16 x, y;                            // Ramza on the map (texture pixels)
    s16 handx, handy;                    // free hand hotspot; never commits a journey
    u8 menu, row;
    u8 screen, trow, ttop, buy;          // a town's services: its row, the list's first row
    u8 fur;
    u8 cat, detail;                      // the shop tab (F1/F5) and whether [MODE] is showing
    u8 ask, qty, digit, no;              // Buy: 1 how many, 2 Yes/No; the count, its digit, No
                                         // on the map: 1 Save / Load (no: Load), 2 Quit? (no: 1 No, 2 Yes)
    u8 card, cand;                       // SC_HIRE: the status panel, and which row made him
    u8 rumor, rpage, rlast, rrow, rtop;   // archive record, page bounds and remembered list cursor
    u8 note, changed, tick;
    u8 chapter;                          // 0 the chapter is unfinished, else the next one (FP_MAP_LAST: none)
    u8 handoff;                          // the handover panel is open
    u8 help;                             // [MODE]'s help on a menu entry (CHOICE_MENU.md rule 10)
    u16 result;                          // what fftmap returns
    u8 who, wrow, wtop;                  // Buy's [diamond]: the party who could wear the item
    u8 road;                             // the story unveils: 1 a road is being drawn, 2 its place appears (ti3ds: their sounds)
} Wm;
Wm wm;
Save save;
static const u8 *monster_bank;     // ffma: the monsters' names
static const u8 *bank, *mgb,*breed_rules;
static const u8 *shop,*sh_price,*sh_tier,*sh_kind,*sh_avail,*sh_shop,*sh_tierflag;
static u8 sh_level;                      // story variable 0x6f, read when the bank is bound
static const u8 *sh_place,*sh_office,*sh_jobs,*sh_enc;
static const u8 *scene;                  // ffsk: the source's rooms and the speaker's portrait
static const u8 *identity;               // ffcp: the generic names a recruit is given
static const u8 *help;                   // ffid: FFT's own item descriptions, read in place
static const u8 *service_gates,*service_common;
static const u8 *bar_art,*bar_text;      // core artwork / chapter-owned passive rumor records
#define PAGE_PLANE (100 * RT_PBYTES)
static u8 *page;
static u8 p_screen = 255, p_cat, p_buy, p_trow, p_ttop, p_n,p_rpage;
static u16 p_ask;
static u8 p_who, p_wrow, p_wtop;
static u32 p_gil;
// Walking into a service's room or back out to the map fades through black as a battle starts
// (fade.inc): the state changes at once, so keys keep their meaning; only the picture shows
// the screen that was left (fade_screen, its row) for 8 frames, then the new one for 8 more.
static u8 fade, fade_screen, fade_trow;
#define IN_ROOM(s) ((s) >= SC_STORE)

static RtTilemap map;
static u8 *wmcache,*idle_sprites;
static u8 strip_tag[16];
static u16 stride,strip_bytes;
static u8 strip_decor,decor_ready,decor_at,visible[LOC_N];

#ifdef __m68k__
static void __attribute__((__stkparm__)) release_map(void)
#else
static void release_map(void)
#endif
{
    if(wmcache)free(wmcache);
    wmcache=idle_sprites=RT_NULL;
}
void rt_clamp_cam(const RtTilemap *m, s16 *cx, s16 *cy);   // (rt_core.c: draw_tilemap's camera)

static u16 b16(const u8 *p) { return (u16)((u16)p[0] << 8 | p[1]); }
#include "bar_bank.h"
#include "../monster_formation.h"
static s16 s16v(const u8 *p) { return (s16)b16(p); }
static const u8 *part(u8 k) { return bank + b16(bank + 4 + 2 * k); }
static const u8 *loc(u8 i) { return part(2) + 8 * i; }
static s16 loc_x(u8 i) { return s16v(loc(i)); }
static s16 loc_y(u8 i) { return s16v(loc(i) + 2); }
static const char *loc_name(u8 i) { return (const char *)bank + b16(loc(i) + 6); }
static const u8 *route(u8 r) { return part(3) + 6 * r; }
static const u8 *menu_font(void) { return mgb + b16(mgb + 4 + 2 * 7); }
#include "mgtext.inc"

static u8 map_menu_width(const char *s)
{
    const u8 *advance=menu_font()+103;u8 width=0;
    while(*s)width+=advance[(u8)*s++-32];
    return width;
}
#define CHOICE_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define CHOICE_WIDTH(s) map_menu_width(s)
#include "../choice_menu.inc"
#include "../scene_skip.h"

#define DLG_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define DLG_WIDTH(s) map_menu_width(s)
#include "../dialogue_box.inc"
#define WF_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define WF_WIDTH(s) map_menu_width(s)
#include "../war_funds.inc"
#include "../fade.inc"
#include "chapter_end.inc"

static u8 flag(u8 k) { return (u8)(save.flags[k >> 3] >> (k & 7) & 1); }

static const u8 *scene_part(u8 k) { return scene + b16(scene + 6 + 2 * k); }
static const u8 *scene_face(u8 room) { return scene_part(room); }
static const u8 *scene_room(u8 room) { return scene_part((u8)(ROOM_N + room)); }
// Which room a screen shows, and who speaks in it.
static u8 town_room(void)
{ return (u8)(wm.screen == SC_OFFICE || wm.screen == SC_HIRE || wm.screen == SC_RENAME ?
               ROOM_OFFICE : (wm.screen == SC_FUR || (wm.screen==SC_SHOP&&wm.fur)) ? ROOM_FUR : ROOM_STORE); }
static const char *town_speaker(void)
{
    return wm.screen == SC_OFFICE || wm.screen == SC_HIRE || wm.screen == SC_RENAME ?
           "Guildmaster" : (wm.screen == SC_FUR || (wm.screen==SC_SHOP&&wm.fur)) ? "Fur Merchant" : "Shopkeeper";
}
static u8 fur_open(void)
{ return service_open(&save,service_gates,1)&&(wm.at==9||wm.at==12||wm.at==14); }
static u8 fur_support(void)
{
    u8 i;if(!service_common)return 0;
    for(i=0;i<WB_SLOTS;i++) {
        const SaveUnit *u;
        if(i<PARTY_MAX){if(i>=save.n||save_egg(&save,i))continue;u=&save.unit[i];}
        else {if(!save_guest_id(&save,(u8)(i-PARTY_MAX)))continue;u=&save.guest[i-PARTY_MAX];}
        if(cj_support(service_common,u->job,prop_word(u->support),471))return 1;
    }
    return 0;
}

static const u8 *rumor_record(u8 i) { return bar_text+8+(u16)i*14; }
static const char *rumor_string(u8 i,u8 field)
{ return (const char *)bar_text+b16(rumor_record(i)+field); }
static u8 rumor_available(u8 i)
{
    const u8 *r=rumor_record(i);
    return (u8)(wm.at<15 && (b16(r+4)&(0x4000U>>wm.at)) &&
                (r[1]==255||flag(r[1])) && (r[2]==255||!flag(r[2])));
}
static u8 rumor_count(void)
{ u8 i,n=0;if(bar_text)for(i=0;i<bar_text[6];i++)if(rumor_available(i))n++;return n; }
static u8 rumor_nth(u8 row)
{ u8 i;if(bar_text)for(i=0;i<bar_text[6];i++)if(rumor_available(i)&&!row--)return i;return 255; }
static void rumor_open(void);

// What the story has unveiled, in the disc's order (world_assets.py reveals()): a road, the place
// at its end, the flag + 1. A step's rows are drawn on the map one after the other the first time
// it is seen (wldcore_menu_dispatch_pending_script_requests); MAP_SEEN + that flag remembers it.
enum { MAP_SEEN = 128, ROAD_NONE = 255 };
static u8 road_now = ROAD_NONE, road_wait;   // the row being unveiled; frames before it goes on
static u16 road_tip;                         // how many pixels of its road are drawn
static const u8 *road_rows(void) { const u8 *s = part(4); return s + 1 + 6 * s[0]; }   // count, then the rows
static u8 road_drawn(u8 k) { return (u8)(k < road_now && flag((u8)(road_rows()[3 + 3 * k] - 1))); }
static u8 road_reaches(u8 i)                 // a drawn road, or Gariland's own row, gives place i
{
    const u8 *row = road_rows() + 1;
    u8 k, n = row[-1];
    for (k = 0; k < n; k++, row += 3) if (row[1] == i && road_drawn(k)) return 1;
    return 0;
}
static void roads_open(u8 *open)             // per route: 1 drawn, 2 being drawn, 3 that from its end
{
    const u8 *row = road_rows() + 1;
    u8 k, n = row[-1];
    memset(open, 0, ROUTE_N);
    for (k = 0; k < n; k++, row += 3) {
        if (row[0] == 255) continue;
        if (road_drawn(k)) open[row[0] & 127] = 1;
        else if (k == road_now) open[row[0] & 127] = (u8)(2 + (row[0] >> 7));
    }
}

// the story list's entry of location i (RT_NULL: none): location, flag + 1 that makes it wait,
// battle door (u16, 0 none), flag + 1 its victory sets
// A place where the story waits more than once: its first entry not over yet, else its last; a later
// one counts only once its own flag shows it (Igros after its first scene: the party leaves freely).
static u8 story_over(const u8 *s) { return (u8)(s[4] && flag((u8)(s[4] - 1))); }
static const u8 *story(u8 i)
{
    const u8 *s = part(4) + 1, *last = RT_NULL;
    u8 n = part(4)[0];
    for (; n; n--, s += 6) if (s[0] == i) {
        if (last && !flag((u8)(s[1] - 1))) break;
        last = s; if (!story_over(s)) break;
    }
    return last;
}
// the door of the story waiting at the party's place (pack_story.h FP_FROM_MAP), 0: none
static u16 story_waits(u8 i)
{
    const u8 *s = story(i);
    return s && (s[1] == s[4] || flag((u8)(s[1] - 1))) && !story_over(s) ? b16(s + 2) : 0;   // (Gariland's battle: from the start)
}
static u16 story_door(void) { return story_waits(wm.at); }
#define STORY_SCENE(door) ((door) >= FP_SCENE_DOOR)
// The source spins the map into a story battle (LOAD_EVENT mode 1), event 04E's scene before Zeakden's too; the others fade.
#define STORY_SPINS(door) (!STORY_SCENE(door) || (door) == FP_SCENE_DOOR + 32)
u8 shown(u8 i)
{
    return (u8)(i == wm.at || road_reaches(i));
}

// the cheapest chain of drawn routes from wm.at to `to` (Dijkstra on FFT's route costs, 43
// nodes): into wm.path, 0 when none
u8 find_path(u8 to)
{
    u16 dist[LOC_N];
    u8 from[LOC_N], via[LOC_N], done[LOC_N], open[ROUTE_N], i, r, n = 0;
    memset(done, 0, sizeof done); roads_open(open);
    for (i = 0; i < LOC_N; i++) dist[i] = 0xFFFF;
    dist[wm.at] = 0;
    for (;;) {
        u8 u = 0xFF;
        for (i = 0; i < LOC_N; i++) if (!done[i] && dist[i] != 0xFFFF && (u == 0xFF || dist[i] < dist[u])) u = i;
        if (u == 0xFF || u == to) break;
        done[u] = 1;
        for (r = 0; r < ROUTE_N; r++) {
            const u8 *rt = route(r);
            u8 a = rt[0], b = rt[1], v;
            if (open[r] != 1 || (a != u && b != u)) continue;
            v = a == u ? b : a;
            if (dist[u] + rt[2] >= dist[v]) continue;
            dist[v] = (u16)(dist[u] + rt[2]); from[v] = u; via[v] = (u8)(r | (a == u ? 0 : 0x80));
        }
    }
    if (dist[to] == 0xFFFF || to == wm.at) return 0;
    for (i = to; i != wm.at; i = from[i]) n++;
    if (n > sizeof wm.path) return 0;
    wm.legs = n;
    for (i = to; i != wm.at; i = from[i]) wm.path[--n] = via[i];
    return 1;
}

static const u8 *point(u8 leg, u8 k)     // point k of a path leg, in its running order
{
    const u8 *rt = route(wm.path[leg] & 0x7F);
    if (wm.path[leg] & 0x80) k = (u8)(rt[3] - 1 - k);
    return bank + b16(rt + 4) + 4 * k;
}

static void arrive(void)
{
    const u8 *rt = route(wm.path[wm.legs - 1] & 0x7F);
    wm.at = wm.path[wm.legs - 1] & 0x80 ? rt[0] : rt[1];
    wm.moving = 0; wm.x = loc_x(wm.at); wm.y = loc_y(wm.at);
    save.loc = (u8)(wm.at + 1); wm.changed = 1;
}

// Same bounded xorshift family as battle rand15, with an independent durable
// world stream. Idle frames, menu input and child reentry consume no draws.
static u16 world_draw(void *context)
{
    return service_world_draw(context);
}

// A road's end: a random battle there (its door), or 0, by the source's own table and rule
// (wldcore_map_roll_random_encounter): the chance, in a hundred, and one more.
static u16 enc_door;                     // the battle its effect leads to (encounter_fx.inc), 0: none
static u16 road_encounter(u8 road)
{
    const u8 *r;
    u8 k;
    if (!shop) return 0;
    for (r = shop + FSH_ROLL, k = 0; k < FSH_ROLLS; k++, r += 6) if (r[0] == wm.at && r[1] == road)
    {
        if (r[2] < (u8)((u32)(world_draw(&save) & 32767U) * 100 >> 15)) return 0;
        k = r[3] && shop_stock_level(shop + FSH_TIERFLAG, save.flags) >= r[3]
            && !((u32)(world_draw(&save) & 32767U) * 3 >> 15);      // the second formation, once the shops sell enough
        return (u16)(b16(r + 4) + (k ? 10 : 0));
    }
    return 0;
}

static void travel_step(void)            // a pixel a frame along the route's points
{
    const u8 *p = point(wm.leg, (u8)(wm.step + 1));
    s16 tx = s16v(p), ty = s16v(p + 2);
    u8 road;
    wm.x += tx > wm.x ? 1 : tx < wm.x ? -1 : 0;
    wm.y += ty > wm.y ? 1 : ty < wm.y ? -1 : 0;
    if (wm.x != tx || wm.y != ty) return;
    road = (u8)(wm.path[wm.leg] & 0x7F);
    if (++wm.step + 1 < route(road)[3]) return;
    {
        u8 result=world_party_day(&save.world,&save,breed_rules,world_draw,&save);
        const u8 *rt=route(wm.path[wm.leg]&0x7f);
        if(result==WB_INVALID){wm.moving=0;wm.x=loc_x(wm.at);wm.y=loc_y(wm.at);wm.note=NOTE_UNAVAILABLE;return;}
        prop_day(&save.missions.dispatches);
        wm.at=wm.path[wm.leg]&0x80?rt[0]:rt[1];save.loc=(u8)(wm.at+1);wm.changed=1;
    }
    wm.step = 0;
    if (++wm.leg == wm.legs) arrive();
    else if (story_door()) { wm.legs = wm.leg; arrive(); }   // the story stops the party on its way
    if (!story_door() && (enc_door = road_encounter(road)) != 0 && wm.moving) { wm.legs = wm.leg; arrive(); }
}

static u8 leave(u16 result), session_store(void);
static u8 story_leave(u16 door)          // saved first: the effect takes the map's memory
{
    if (!STORY_SPINS(door) || !session_store()) return leave(door);
    wm.changed = 0; wm.screen = SC_STORY; enc_door = door;
    return 1;
}
static u8 travel(void)                   // two points a frame; a place where the story waits starts it
{
    travel_step(); if (wm.moving) travel_step();
    if (wm.moving) return 1;
    if (story_door()) return story_leave(story_door());
    if (enc_door) {                      // saved first: the effect takes the map's memory
        if (session_store()) { wm.changed = 0; wm.screen = SC_MET; } else enc_door = 0;
    }
    return 1;
}

// ------------------------------------------------- a town's services, a field's encounters
// The bank ffsh (FSH3) holds FFT's own prices, stock tiers and item categories, the source's
// table of which town sells what, the two Soldier Office generator rows and the random formations of each
// field. Lists are walked over the item ids rather than materialized: 255 cheap tests cost far
// less than the32-byte buffer a cached list would add to Wm and to every state file.
static u16 wdraw(void) { return (u16)(world_draw(&save) & 32767U); }
static void map_background(s16 cx, s16 cy, u8 decor);
#include "encounter_fx.inc"
static u32 gil(void)
{ return (u32)save.money[0] << 24 | (u32)save.money[1] << 16 | (u32)save.money[2] << 8 | save.money[3]; }
static void gil_set(u32 v)
{
    if (v > 99999999UL) v = 99999999UL;
    save.money[0] = (u8)(v >> 24); save.money[1] = (u8)(v >> 16);
    save.money[2] = (u8)(v >> 8); save.money[3] = (u8)v;
}
#define MG_ITEM_SIZE 16
// ffmg's item record: u16 name, flags, type, reserved, HP MP PA MA SP Move Jump, icon, WP
#define MI_FLAGS 2
#define MI_TYPE 3
#define MI_HP 5
#define MI_ICON 12
#define MI_WP 13
#define MI_PEV 14        // a weapon's W-EV, a shield's or accessory's P-EV
static const u8 *item_rec(u8 id) { return mgb + b16(mgb + 4 + 2 * 1) + (u16)id * MG_ITEM_SIZE; }
static const char *item_name(u8 id)
{ u16 at = b16(item_rec(id)); return at ? (const char *)mgb + at : ""; }
// ffid (tools/item_help.py): FFT's own description, read in place from the archive.
static const char *id_text(u16 k)
{
    u16 at;
    if (!help) return "";
    at = b16(help + 8 + 2 * k);
    return at ? (const char *)help + at : "";
}
static const char *item_help(u8 id) { return id_text(id); }
// Its third table: the effects the source prints under the description ("Cancel:Poison"); its
// sixth, how a piece is held and who may wear it.
static const char *item_effect(u8 id) { return id_text((u16)(768 + id)); }
static const char *item_jobs(u8 id) { return id_text((u16)(1372 + id)); }
static void item_icon(s16 x, s16 y, u8 id)
{
    const u8 *p = mgb + b16(mgb + 4 + 2 * 4) + (u16)item_rec(id)[MI_ICON] * 24;
    RtSprite sp = { 8, 8, p, p + 8, p + 16 };
    draw_sprite(x, y, &sp);
}
// How many of the party can wear it: the job's equipment categories, as management rules it.
#define MG_JOB_SIZE 32
#define MJ_CATS 16
// The job record of a unit's job: the twenty generic careers, then Ramza's own, Delita's, Algus's.
static const u8 *unit_job(const SaveUnit *u)
{
    u8 k = (u8)(u->job >= 0x4A && u->job <= 0x5D ? u->job - 0x4A : u->job == 1 ? 20 : u->job == 4 ? 21 : u->job == 7 ? 22 : 0);
    return mgb + b16(mgb + 4) + (u16)k * MG_JOB_SIZE;
}
static u8 item_fits(const SaveUnit *u, u8 id)
{
    const u8 *j = unit_job(u);
    u8 type = item_rec(id)[MI_TYPE];
    if (type >= 32) return 0;
    if (service_common) return core_equipment_category(service_common, u->job, u->type == 1, prop_word(u->support), type);
    return (u8)((j[MJ_CATS + (type >> 3)] >> (7 - (type & 7))) & 1);
}
// The source's Eqp./All (KCK_07): how many of the item the party wears, and how many it owns,
// worn or in the bag (save_owned_count, guests included). A consumable is never worn: 0/bag.
static u8 item_worn(u8 id) { return (u8)(save_owned_count(&save, id) - save.inv[id]); }
static u8 item_owned(u8 id) { u16 n = save_owned_count(&save, id); return (u8)(n > 99 ? 99 : n); }
#define ID_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define ID_NUM(x,y,n) number(x,y,n)
#define ID_ICON(x,y,id) item_icon(x,y,id)
#define ID_ADV(c) (menu_font()[103 + (u8)(c) - 32])
#define US_TEXT(x,y,t,c,l) text(x,y,t,c,l)
#include "../unit_sheet.inc"
#include "../item_detail.inc"
static void item_detail(u8 id) { item_detail_draw(item_rec(id), id, item_name(id), wm.detail); }
static u16 item_price(u8 id) { return b16(sh_price + 2 * (u16)id); }
static u8 shop_type(void) { return shop && wm.at < LOC_N ? sh_shop[wm.at] : 0; }
// The source's rule (world_shop_build_item_list): the town's bit, 0x8000 >> its location id,
// in the item's availability mask, and a stock tier no higher than variable 0x6f.
static u8 on_sale(u8 id)
{
    const u8 *m;
    if (!shop_type() || !id) return 0;
    m = sh_avail + 2 * (u16)id;
    if (!((wm.at < 8 ? m[0] << wm.at : m[1] << (wm.at - 8)) & 0x80)) return 0;
    return (u8)(sh_tier[id] <= sh_level);
}
static u8 in_tab(u8 id)
{ u8 k = sh_kind[id]; return (u8)(k >= tab_first[wm.cat] && k <= tab_last[wm.cat]); }
static u8 shop_has(u8 id)
{
    if (!in_tab(id)) return 0;
    if(wm.fur)return wm.buy?(u8)(id&&save.poach[id]&&item_price(id)):(u8)(save.inv[id]&&item_price(id));
    return wm.buy ? on_sale(id) : (u8)(save.inv[id] && item_price(id));
}
// The list as a 256-bit set rather than a rescan: walking the ids cost 1.3M cycles a frame on
// the 68000, four times the budget. One pass per trade or page switch, then a byte-skipping
// walk; the set is a static, so no state file grows by it.
static u8 shop_bits[32], shop_n;
static void shop_refresh(void)
{
    u16 i;
    shop_n = 0; memset(shop_bits, 0, sizeof shop_bits);
    for (i = 1; i < 256; i++)
        if (shop_has((u8)i)) { shop_bits[i >> 3] |= (u8)(0x80 >> (i & 7)); shop_n++; }
}
static u8 shop_nth(u8 n)
{
    u8 i, k;
    for (i = 0; i < 32; i++) {
        u8 b = shop_bits[i];
        if (!b) continue;
        for (k = 0; k < 8; k++) if ((b & (u8)(0x80 >> k)) && !n--) return (u8)(8 * (u16)i + k);
    }
    return 0;
}

// The fitting bench. The source's *Best fit* puts the best the store carries on a unit and
// *Try it on* shows what it would make of them; the bench does both at once. The statistics
// come from the campaign's one derivation (unit_stats.inc), the same management shows.
static u8 fit_current(const SaveUnit *u)
{
    u8 k;
    for (k = 0; k < save.n; k++) if (u == &save.unit[k]) return save_raw_current(&save, k);
    for (k = 0; k < GUEST_MAX; k++) if (u == &save.guest[k]) return save_raw_current(&save, (u8)(PARTY_MAX + k));
    return 0;
}
// The units a town's screen lists (world_formation_rebuild_unit_list), eggs never: the Soldier
// Office the monsters, the only ones it renames; a shop the people who are there, guests too.
static SaveUnit *list_unit(u8 n)
{
    u8 k;
    for (k = 0; k < PARTY_MAX + GUEST_MAX; k++) {
        SaveUnit *u = k < PARTY_MAX ? &save.unit[k] : &save.guest[k - PARTY_MAX];
        if (k < PARTY_MAX ? k >= save.n || save_egg(&save, k) : !save_guest_id(&save, (u8)(k - PARTY_MAX))) continue;
        if (wm.screen == SC_RENAME ? u->type != 3 : u->type == 3 || (k < PARTY_MAX && prop_away(&save.missions.dispatches, k))) continue;
        if (!n--) return u;
    }
    return RT_NULL;
}
static u8 list_n(void) { u8 n = 0; while (list_unit(n)) n++; return n; }
// The world map carries no ffcj, so a movement ability's bonus is not added here. The bench
// shows HP, MP, PA, MA and Speed only, which that bonus never touches.
#define UST_JOB(u) unit_job(u)
#define UST_ITEM(id) item_rec(id)
#define UST_CURRENT(u) fit_current(u)
#define UST_MOVE(u,m,j) ((void)(u),(void)(m),(void)(j))
#include "../unit_stats.inc"
// Where it goes, by the slot flags management rules on: head, body, accessory, weapon, shield.
static u8 fit_slot(u8 id)
{
    static const u8 flag_of[5] = { 0x20, 0x10, 0x08, 0x80, 0x40 };
    u8 f = item_rec(id)[MI_FLAGS], i;
    for (i = 0; i < 5; i++) if (f & flag_of[i]) return i;
    return 255;
}
// Beside what it wears: the two hands of a bow leave no room for a shield (equipment_rules.h).
static u8 fit_allowed(const SaveUnit *u, u8 slot, u8 id)
{
    u8 eq[5], k;
    if (!service_common) return item_fits(u, id);
    for (k = 0; k < 5; k++) eq[k] = u->eq[k] ? u->eq[k] : 255;
    return core_equipment_allowed(service_common, u->job, u->type == 1, prop_word(u->support), eq, slot, id);
}
// What the source ranks a slot's items by (world_shop_build_fitting_room_best_fit_equipment): a
// weapon's power, a shield's evasion, the HP of a hat or an armour. It leaves the accessory alone.
static u8 fit_rank(u8 slot, u8 id)
{
    const u8 *r = item_rec(id);
    return slot == 3 ? r[MI_WP] : slot == 4 ? r[MI_PEV] : slot < 2 ? r[MI_HP] : 0;
}
// What the store would put on unit `u`: for the weapon, the shield, the head then the body, the
// slot's best piece it may wear with the others, when that beats what it wears. Each is chosen
// within the gil the ones before it left, so the whole set can always be paid. `worn`: the unit
// wearing it all; `piece`: the set; returns how many, FIT_DEAR when better pieces cost too much.
enum { FIT_PIECES = 4, FIT_DEAR = 128 };
static u8 fit_set(const SaveUnit *u, SaveUnit *worn, u8 *piece, u32 *cost)
{
    static const u8 order[FIT_PIECES] = { 3, 4, 0, 1 };
    u8 k, n = 0, slot, rank, r, best, dear = 0, top;
    u16 id;
    memcpy(worn, u, sizeof *worn);
    *cost = 0;
    for (k = 0; k < FIT_PIECES; k++) {
        slot = order[k]; best = 0;
        top = rank = u->eq[slot] ? fit_rank(slot, u->eq[slot]) : 0;
        for (id = 1; id < 256; id++) {
            if (!on_sale((u8)id) || fit_slot((u8)id) != slot) continue;
            r = fit_rank(slot, (u8)id);
            if (r <= rank || !fit_allowed(worn, slot, (u8)id)) continue;
            if (*cost + item_price((u8)id) > gil()) { if (r > top) top = r; continue; }
            best = (u8)id; rank = r;
        }
        if (top > rank) dear = FIT_DEAR;
        if (!best) continue;
        worn->eq[slot] = best; *cost += item_price(best); piece[n++] = best;
    }
    return (u8)(n | dear);
}
// ENTER asks first, over what it would buy and for how much (the source's checkout prompt,
// world_shop_run_fitting_room_checkout_prompt); only Yes pays.
static void fit_ask(u32 key)
{
    SaveUnit *u = list_unit(wm.trow), worn;
    u8 piece[FIT_PIECES], n, k, slot;
    u32 cost;
    if (key & (K_ESC | K_B)) { wm.ask = 0; return; }
    wm.no = choice_move(wm.no, 2, key);
    if (!(key & (K_ENTER | K_A))) return;
    wm.ask = 0;
    if (wm.no) return;
    n = (u8)(fit_set(u, &worn, piece, &cost) & ~FIT_DEAR);
    gil_set(gil() - cost);
    for (k = 0; k < n; k++) {
        slot = fit_slot(piece[k]);
        if (u->eq[slot]) save.inv[u->eq[slot]]++;      // what comes off goes back to the bag
        u->eq[slot] = piece[k];
    }
    wm.changed = 1;
}

// The source's purchase (world_shop_run_item_purchase_quantity_menu): what the party holds
// counts what it wears too, and the count runs 1..min(gil / price, 99 - held).
static u8 held(u8 id) { return item_owned(id); }      // guests' gear too
static u8 buy_limit(u8 id)
{
    u8 have = held(id);
    u32 n;
    if (have >= 99 || !item_price(id)) return 0;
    n = gil() / item_price(id);
    return (u8)(n < 99U - have ? n : 99U - have);
}
static u8 qty_digits(u8 limit) { return (u8)(limit >= 10 ? 2 : 1); }
// How many, one decimal digit at a time as the source's number entry does: LEFT/RIGHT pick
// the digit, UP/DOWN step it, clamped to 1..limit. ENTER asks Yes / No over the total; No
// goes back to the list, SHIFT/ESC one step back.
static void buy_ask(u32 key)
{
    u8 id = shop_nth(wm.trow), limit = buy_limit(id);
    if (wm.ask == 1) {
        u8 step = (u8)(wm.digit ? 10 : 1);
        if (key & (K_ESC | K_B)) { wm.ask = 0; return; }
        if ((key & K_LEFT) && wm.digit + 1 < qty_digits(limit)) wm.digit++;
        if ((key & K_RIGHT) && wm.digit) wm.digit--;
        if (key & K_UP) wm.qty = (u8)(wm.qty + step <= limit ? wm.qty + step : limit);
        if (key & K_DOWN) wm.qty = (u8)(wm.qty > step ? wm.qty - step : 1);
        if (key & (K_ENTER | K_A)) { wm.ask = 2; wm.no = 0; }
        return;
    }
    if (key & (K_ESC | K_B)) { wm.ask = 1; return; }
    wm.no = choice_move(wm.no, 2, key);
    if (!(key & (K_ENTER | K_A))) return;
    wm.ask = 0;
    if (wm.no || !id || wm.qty > limit) return;
    gil_set(gil() - (u32)item_price(id) * wm.qty);
    save.inv[id] = (u8)(save.inv[id] + wm.qty);
    shop_refresh();
    wm.changed = 1;
}

// FFT sells back at half the shop price; the row leaves the list with its last copy.
static void shop_trade(void)
{
    u8 id = shop_nth(wm.trow);
    u16 price;
    if (!id) return;
    price = item_price(id);
    if(wm.fur) {
        u8 money[4],owned=save.inv[id],stock=save.poach[id],result;
        memcpy(money,save.money,4);result=fur_trade(&save,id,price,wm.buy);
        if(result!=FUR_OK){wm.note=result==FUR_NO_GIL?NOTE_NOGIL:result==FUR_FULL?NOTE_STOCK:NOTE_UNAVAILABLE;return;}
#ifdef __m68k__
        wm.changed=1;rt_save(SAVE_NAME,&save,sizeof save);wm.result=4;
#else
        if(!story_choice_store_file(&save)){memcpy(save.money,money,4);save.inv[id]=owned;save.poach[id]=stock;wm.note=NOTE_UNAVAILABLE;return;}
#endif
        shop_refresh();if(wm.trow>=shop_n)wm.trow=shop_n?(u8)(shop_n-1):0;wm.changed=1;return;
    }
    if (wm.buy) {                         // the item first; how many comes next
        if (held(id) >= 99) { wm.note = NOTE_STOCK; return; }
        if (!buy_limit(id)) { wm.note = NOTE_NOGIL; return; }
        if (!wm.qty || wm.qty > buy_limit(id)) wm.qty = 1;   // the source keeps the last count
        wm.digit = 0; wm.ask = 1;
        return;
    } else {
        gil_set(gil() + (price >> 1)); save.inv[id]--;
        if (!shop_has(id) && wm.trow) wm.trow--;
    }
    shop_refresh();
    wm.changed = 1;
}

// FFT's Soldier Office: a Squire or a Chemist, man or woman, from the source out-of-battle
// generator (the same seeds, variances and draw order breeding.h runs for monsters), equipped
// as the source equips a recruit. Price: the guide's, we have not found it on the disc.
static u8 office_sex(u8 row) { return (u8)(row & 1); }
static u8 office_job(u8 row) { (void)row; return sh_jobs[0]; }   // the source's menu offers only a soldier
static const u8 *office_rec(u8 row) { return sh_office + OFFICE_REC * (u16)office_sex(row); }
static u16 office_price(u8 row) { return b16(office_rec(row) + 15); }
// A generic name no one in the party already wears, as the source's generator draws it.
static void reroll_name(SaveUnit *u)
{
    u8 name, used, i;
    do {
        name = (u8)(muls16((s16)wdraw(), 255) >> 15); used = 0;
        for (i = 0; i < save.n; i++)
            if (&save.unit[i] != u && save.unit[i].type == u->type && save.unit[i].name == name)
                { used = 1; break; }
    } while (used);
    u->name = name;
}
// The source generates the fighter first and shows him; Hire is a second, separate answer.
// The candidate lives in the party's own free slot, which nothing reads until save.n grows.
static void office_make(u8 row)
{
    const u8 *g = office_rec(row);
    SaveUnit *u;
    u8 i, name, used, sex = office_sex(row);
    if (save.n >= PARTY_MAX) { wm.note = NOTE_PARTY; return; }
    u = &save.unit[save.n];
    memset(u, 0, sizeof *u);
    u->job = office_job(row); u->gfx = 255; u->type = sex; u->level = 1;
    u->brave = (u8)((muls16((s16)wdraw(), 31) >> 15) + 40);
    u->faith = (u8)((muls16((s16)wdraw(), 31) >> 15) + 40);
    for (i = 0; i < 5; i++) {
        u32 raw = ((u32)g[i] << 14) + (u32)(muls16((s16)wdraw(), g[5 + i]) >> 1);
        u->raw[i][0] = (u8)(raw >> 16); u->raw[i][1] = (u8)(raw >> 8); u->raw[i][2] = (u8)raw;
    }
    reroll_name(u);
    u->zodiac = wb_birth_sign(breed_rules, (u16)(wdraw() % 365 + 1));
    memcpy(u->eq, g + 10, 5);
    save_start_jp(u);
    save_raw_set(&save, save.n, 0);
    world_party_clear_slot(&save.world, save.n);
    wm.screen = SC_HIRE; wm.trow = 0; wm.card = 0;
}
// Hire: the fighter in the free slot joins, and only now does he cost anything.
static void office_take(u8 row)
{
    if (save.n >= PARTY_MAX) { wm.note = NOTE_PARTY; return; }
    if (gil() < office_price(row)) { wm.note = NOTE_NOGIL; return; }
    gil_set(gil() - office_price(row));
    save.n++;save_generic_source(&save,(u8)(save.n-1),0x4a); wm.changed = 1;
    wm.screen = SC_OFFICE; wm.trow = 0;
}
static const char *unit_label(const SaveUnit *u)
{
    if (u->type == 2) return "Ramza";
    if (u->type == 3) {
        const char *name = monster_formation_name(monster_bank, u->name);
        return name ? name : service_common ? (const char *)(cj_section(service_common, CJ_JOB_NAMES) + 14U * u->job) : "";
    }
    if (u >= save.guest && u < save.guest + GUEST_MAX)
        return save_guest_id(&save, (u8)(u - save.guest)) == 4 ? "Delita" : "Algus";
    return identity ? identity_name(identity, (u16)u->name + (u->type == 1 ? 255 : 0)) : "";
}
static const char *candidate_name(void)
{
    const SaveUnit *u = &save.unit[save.n];
    if (!identity) return "";
    return unit_label(u);
}

static u8 place_rolls(u8 at)             // the place has the source's random battles (road_encounter)
{
    const u8 *r = shop + FSH_ROLL;
    u8 k;
    if (shop) for (k = 0; k < FSH_ROLLS; k++, r += 6) if (r[0] == at) return 1;
    return 0;
}

// A field location: one of its three authored formations, 0 while none is ripped.
static u16 encounter(void)
{
    if (!shop || sh_place[wm.at] < 2) return 0;
    return b16(sh_enc + 2 * (ENC_MAX * (u16)wm.at + wdraw() % ENC_MAX));
}

// A bounded magnetic radius, measured in texture pixels. No destination on hover alone.
static u8 magnet(void)
{
    u8 i, best = 255;
    u16 bd = 401;
    for (i = 0; i < LOC_N; i++) {
        s16 ex = (s16)(loc_x(i) - wm.handx), ey = (s16)(loc_y(i) - wm.handy);
        u16 d;
        if (!shown(i) || ex < -20 || ex > 20 || ey < -20 || ey > 20) continue;
        d = (u16)(ex * ex + ey * ey);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void game_init(void)
{
    u16 size;
#ifndef __m68k__
    release_map();
#endif
    wmcache=idle_sprites=RT_NULL;
    enc_pic=RT_NULL;enc_door=0;enc_step_n=enc_wait=0;
    bank = mgb = shop = scene = help = identity = bar_art = bar_text = RT_NULL;
    strip_decor=decor_ready=fade=0;
    memset(&wm, 0, sizeof wm);
    bank = rt_file("ffwm", &size);
    if (bank && memcmp(bank, "FWM3", 4)) bank = RT_NULL;
    mgb = rt_file("ffmg", &size);
    if (mgb && memcmp(mgb, "FMG5", 4)) mgb = RT_NULL;
    save_load(&save);
    service_gates=rt_file("ffsv",&size);if(!service_bank_valid(service_gates,size))service_gates=RT_NULL;
    service_common=rt_file("ffcj",&size);if(!cj_valid(service_common,size))service_common=RT_NULL;
    // A town without its services is still a map: ffsh only disables them.
    shop = rt_file("ffsh", &size);
    if (shop && !memcmp(shop, "FSH3", 4) && size >= FSH_BYTES && shop[4] == 255) {
        // A TI variable reports its trailing tag bytes too: the bank must fit, not match.
        sh_price = shop + FSH_PRICE; sh_tier = shop + FSH_TIER; sh_kind = shop + FSH_KIND;
        sh_avail = shop + FSH_AVAIL; sh_shop = shop + FSH_TOWN; sh_tierflag = shop + FSH_TIERFLAG;
        sh_place = shop + FSH_PLACE; sh_office = shop + FSH_OFFICE;
        sh_jobs = sh_office + 2 * OFFICE_REC; sh_enc = sh_jobs + 2;
        sh_level = shop_stock_level(sh_tierflag, save.flags);   // flags change only in battle
    } else shop = RT_NULL;
    scene = rt_file("ffsk", &size);
    if (scene && (memcmp(scene, "FSK4", 4) || scene[4] < ROOM_N)) scene = RT_NULL;
    identity = rt_file("ffcp", &size);
    if (!identity_valid(identity, size)) identity = RT_NULL;
    help = rt_file("ffid", &size);
    if (help && (memcmp(help, "FID3", 4) || b16(help + 4) != 256 || b16(help + 6) != 512))
        help = RT_NULL;
    monster_bank=rt_file("ffma",&size);if(!monster_formation_valid(monster_bank,size))monster_bank=RT_NULL;
    bar_art=rt_file("ffbr",&size);if(!bar_art_valid(bar_art,size))bar_art=RT_NULL;
    bar_text=rt_file("ffru",&size);if(!bar_text_valid(bar_text,size))bar_text=RT_NULL;
    breed_rules=rt_file("ffwb",&size);
    if(!world_rules_valid(breed_rules,size)||!save_world_valid(&save))bank=RT_NULL;
    if (bank) {
        map.w = bank[14]; map.h = bank[15];
        stride=b16(part(0));strip_bytes=stride<<4;
        wmcache=malloc((u16)(strip_bytes<<4)+5*156+2*PAGE_PLANE);
        if(!wmcache){bank=RT_NULL;return;}
        idle_sprites=wmcache+(strip_bytes<<4);
        page=idle_sprites+5*156;             // the town screens' own composed page
        p_screen=255;
        zx0_unpack(part(1)+8,idle_sprites);
        memset(strip_tag,255,sizeof strip_tag);
#ifdef __m68k__
        atexit(release_map);
#endif
    }
    rt_state = &wm; rt_state_size = sizeof wm;
}

// A story guest leaves with the event that takes him away (battle_script_dismiss_unit_event_
// instruction), and his gear comes back to the bag: Algus after the terrace (event 03A, flag 20),
// Delita with the chapter's last scene (05A, flag 25).
static void guests_leave(void)
{
    static const u8 gone[2][2] = { { 20, 7 }, { 25, 4 } };
    u8 i, k, g;
    for (i = 0; i < 2; i++) {
        u8 f = (u8)(gone[i][0] - 1);
        if (!(save.flags[f >> 3] >> (f & 7) & 1) || (g = save_guest_find(&save, gone[i][1])) == 255) continue;
        for (k = 0; k < 5; k++) if (save.guest[g].eq[k] && save.inv[save.guest[g].eq[k]] < 99) save.inv[save.guest[g].eq[k]]++;
        save_guest_remove(&save, gone[i][1]); wm.changed = 1;
    }
}
// The story unveils what it opened: the view goes to the road's start, follows its tip (the
// original's pace: two frames of its sixty a pixel, ours are two thirds of its own), the place
// appears at the end, sixteen frames, the next road; then back to the party. A key shows it all.
enum { ROAD_START = 15, ROAD_PLACE = 8, ROAD_PAN = 4 };
static void road_begin(void)
{
    const u8 *row = road_rows() + 1;
    u8 k, n = row[-1], last = 0;
    road_now = ROAD_NONE; road_tip = 0; wm.road = 0;
    for (k = 0; k < n; k++) if (flag((u8)(row[3 * k + 2] - 1))) last = row[3 * k + 2];   // an old save: the latest step only
    if (!last || flag((u8)(MAP_SEEN + last - 1))) return;
    for (k = 0; row[3 * k + 2] != last; k++) ;
    road_now = k; road_wait = ROAD_START;
}
static void road_end(void)
{
    u8 f = (u8)(MAP_SEEN + road_rows()[3 * road_now] - 1);           // (the last row's own flag)
    save.flags[f >> 3] |= (u8)(1U << (f & 7)); wm.changed = 1;
    road_now = ROAD_NONE; wm.road = 0; decor_ready = 0;
    wm.handx = wm.x; wm.handy = wm.y;
}
// the pixel of the road where its tip is; 0 once past its end
static u8 road_at(const u8 *row, s16 *x, s16 *y)
{
    const u8 *rt = route(row[0] & 127), *p = bank + b16(rt + 4);
    u16 t = road_tip;
    u8 k;
    s8 d = 4;
    if (row[0] & 128) { p += 4 * (rt[3] - 1); d = -4; }
    *x = s16v(p); *y = s16v(p + 2);
    for (k = 1; k < rt[3]; k++) {
        s16 dx, dy, n;
        p += d; dx = (s16)(s16v(p) - *x); dy = (s16)(s16v(p + 2) - *y);
        n = dx < 0 ? (s16)-dx : dx; if (dy > n) n = dy; if (-dy > n) n = (s16)-dy;
        if (t < (u16)n) { *x += (s16)(dx * (s16)t / n); *y += (s16)(dy * (s16)t / n); return 1; }
        t -= (u16)n; *x += dx; *y += dy;
    }
    return 0;
}
static u8 road_pan(s16 x, s16 y)         // the view goes there; 1 once it is
{
    s16 dx = (s16)(x - wm.handx), dy = (s16)(y - wm.handy);
    wm.handx += dx > ROAD_PAN ? ROAD_PAN : dx < -ROAD_PAN ? -ROAD_PAN : dx;
    wm.handy += dy > ROAD_PAN ? ROAD_PAN : dy < -ROAD_PAN ? -ROAD_PAN : dy;
    return wm.handx == x && wm.handy == y;
}
static void road_step(u32 key)
{
    const u8 *row = road_rows() + 1 + 3 * road_now;
    u8 n = road_rows()[0], more;
    s16 x, y;
    if (key & (K_ENTER | K_A | K_B | K_ESC)) {
        while (road_now < n && flag((u8)(row[2] - 1))) { road_now++; row += 3; }
        road_end(); return;
    }
    if (road_wait) { road_wait--; return; }
    if (road_now == n || !flag((u8)(row[2] - 1))) { if (road_pan(wm.x, wm.y)) road_end(); return; }
    if (row[0] == 255) { road_now++; return; }
    more = road_at(row, &x, &y);
    if (!road_pan(x, y) && !road_tip) return;
    if (more) {
        u8 b;
        wm.road = 1;
        if (wm.tick % 3U) road_tip++;
        for (b = (u8)((u16)(y < 4 ? 0 : y - 4) >> 3); b <= (u8)((u16)(y + 4) >> 3); b++) strip_tag[b & 15] = 255;
        return;
    }
    wm.road = 2; road_now++; road_tip = 0; road_wait = ROAD_PLACE; decor_ready = 0;
}
void game_scenario(u16 n)                 // the save's location (n: test doors, Gariland + n)
{
    if (bank) guests_leave();
    wm.chapter = (u8)(n / FP_MAP_CHAPTER);            // the story driver's handover code
    n = (u16)(n % FP_MAP_CHAPTER);
    chapter_end_open((u8)(n == FP_MAP_HANDOFF));
    wm.at = save.loc ? (u8)(save.loc - 1) : 6;        // a save before any: Gariland
    wm.sel = wm.at; wm.moving = 0; wm.note = n==1?NOTE_SAVED:0; wm.result = 0;
    if (bank) { wm.x = loc_x(wm.at); wm.y = loc_y(wm.at); }
    wm.handx=wm.x;wm.handy=wm.y;wm.menu=wm.row=0;
    wm.screen=n==2||n==100||n==101?SC_FUR:SC_MAP;wm.fur=(u8)(wm.screen==SC_FUR);
    if(n==101)wm.note=NOTE_UNAVAILABLE;
    wm.trow=wm.ttop=0;wm.buy=1;
    decor_ready=0;road_now=ROAD_NONE;
    if(bank&&flag(1)&&!road_reaches(wm.at)) {           // a save from before the disc's roads, on a place still closed: Gariland
        wm.at=wm.sel=6;save.loc=7;wm.changed=1;wm.x=wm.handx=loc_x(6);wm.y=wm.handy=loc_y(6);
    }
    if(bank&&!wm.screen)road_begin();
}

#include "../../../lib/tilog.h"
static u8 session_store(void);
static u8 leave(u16 result)
{
    tilog("map leave %u at loc %u%s", result, save.loc, wm.changed ? " (session saved)" : "");
    wm.result = result;
    if(!session_store())return 1;
    release_map();
    return 0;
}
static u8 session_store(void)            // what the travels changed, before a program takes over
{
    if (wm.changed) {
#ifdef __m68k__
        u8 ok=rt_save(SAVE_NAME,&save,sizeof save);
#else
        u8 ok=story_choice_store_file(&save);
#endif
        if(!ok){wm.note=NOTE_UNAVAILABLE;return 0;}
    }
    return 1;
}

// The town's own screens. They replace the map until ESC/SHIFT walks back out, so the map's
// cursor, menu and travel keep their meaning untouched.
static u8 town_update(u32 key)
{
    if(wm.screen>=SC_BAR) {
        if(key&(K_ESC|K_B)) {
            if(wm.screen==SC_RUMOR){wm.screen=SC_RUMORS;wm.trow=wm.rrow;wm.ttop=wm.rtop;}
            else {wm.screen=wm.screen==SC_RUMORS?SC_BAR:SC_TOWN;wm.trow=wm.ttop=0;}
            return 1;
        }
        if(wm.screen==SC_BAR) {
            u8 open=service_open(&save,service_gates,0);
            wm.trow=choice_move(wm.trow,open?3:2,key);
            if(key&(K_ENTER|K_A)) {
                if(open&&wm.trow==1)return leave(3);
                wm.screen=wm.trow?SC_TOWN:SC_RUMORS;wm.trow=wm.ttop=0;
            }
        } else if(wm.screen==SC_RUMORS) {
            u8 n=rumor_count();
            wm.trow=choice_move(wm.trow,n?n:1,key);
            if(wm.trow<wm.ttop)wm.ttop=wm.trow;
            if(wm.trow>=wm.ttop+RUMOR_ROWS)wm.ttop=(u8)(wm.trow-RUMOR_ROWS+1);
            if(n&&(key&(K_ENTER|K_A)))rumor_open();
        } else {
            if(key&K_LEFT){if(wm.rpage)wm.rpage--;}
            else if(key&(K_RIGHT|K_ENTER|K_A)) {
                if(wm.rpage<wm.rlast)wm.rpage++;
                else if(key&(K_ENTER|K_A)) {
                    wm.screen=SC_RUMORS;wm.trow=wm.rrow;wm.ttop=wm.rtop;
                }
            }
        }
        return 1;
    }
    if (wm.ask) { if (wm.screen == SC_FIT) fit_ask(key); else buy_ask(key); return 1; }
    if ((key & (K_ESC | K_B)) && !wm.detail && !wm.who) {
        if (wm.card) { wm.card = 0; return 1; }
        wm.screen = (u8)(wm.screen == SC_TOWN ? SC_MAP :
                         wm.screen == SC_SHOP || wm.screen == SC_FIT ? (wm.fur?SC_FUR:SC_STORE) :
                         wm.screen == SC_HIRE || wm.screen == SC_RENAME ? SC_OFFICE : SC_TOWN);
        wm.trow = wm.ttop = 0;
        return 1;
    }
    if (wm.screen == SC_TOWN) {
        wm.trow = choice_move(wm.trow, 5, key);
        if (key & (K_ENTER | K_A)) {
            if (wm.trow == 2 && !fur_open()) { wm.note = NOTE_LATER; return 1; }
            if(wm.trow==2&&!fur_support()){wm.note=NOTE_HUNT;return 1;}
            wm.fur=(u8)(wm.trow==2);
            if(wm.trow==3&&(!bar_art||!bar_text)){wm.note=NOTE_UNAVAILABLE;return 1;}
            wm.screen = (u8)(wm.trow == 4 ? SC_MAP : wm.trow == 3 ? SC_BAR : wm.trow == 2 ? SC_FUR :
                             wm.trow ? SC_OFFICE : SC_STORE);
            wm.trow = wm.ttop = 0; wm.buy = 1;
        }
        return 1;
    }
    if (wm.screen == SC_FUR) {           // the poached hides are a system of their own
        wm.trow = choice_move(wm.trow, 3, key);
        if ((key & (K_ENTER | K_A)) && wm.trow == 2) { wm.screen = SC_TOWN; wm.trow = 0; }
        else if(key&(K_ENTER|K_A)){
            wm.buy=(u8)(wm.trow==0);wm.screen=SC_SHOP;wm.fur=1;wm.trow=wm.ttop=wm.cat=0;shop_refresh();
        }
        return 1;
    }
    if (wm.screen == SC_STORE) {       // Buy / Sell / Fitting room / Leave store
        wm.trow = choice_move(wm.trow, 4, key);
        if (key & (K_ENTER | K_A)) {
            if (wm.trow == 3) { wm.screen = SC_TOWN; wm.trow = wm.ttop = 0; return 1; }
            if (wm.trow == 2) { wm.screen = SC_FIT; wm.trow = wm.ttop = 0; return 1; }
            wm.buy = (u8)(wm.trow == 0); wm.screen = SC_SHOP; wm.trow = wm.ttop = wm.cat = 0;
            wm.detail = 0; shop_refresh();
        }
        return 1;
    }
    if (wm.screen == SC_FIT) {         // the source's Best fit, on one bench
        u8 n = list_n();
        if (n) {
            wm.trow = choice_move(wm.trow, n, key);
            if (key & (K_ENTER | K_A)) {
                SaveUnit worn;
                u8 piece[FIT_PIECES], r = fit_set(list_unit(wm.trow), &worn, piece, &(u32){0});
                if (r & ~FIT_DEAR) { wm.ask = 2; wm.no = 0; } else if (r) wm.note = NOTE_NOGIL;
            }
        }
        if (wm.trow < wm.ttop) wm.ttop = wm.trow;
        if (wm.trow >= wm.ttop + FIT_ROWS) wm.ttop = (u8)(wm.trow - FIT_ROWS + 1);
        return 1;
    }
    if (wm.screen == SC_OFFICE) {
        wm.trow = choice_move(wm.trow, OFFICE_ROWS, key);
        if (key & (K_ENTER | K_A)) {
            if (wm.trow == 3) { wm.screen = SC_TOWN; wm.trow = wm.ttop = 0; }
            else if (wm.trow < 2) { wm.cand = wm.trow; office_make(wm.trow); }
            else { wm.screen = SC_RENAME; wm.trow = wm.ttop = 0; }
        }
        return 1;
    }
    if (wm.screen == SC_HIRE) {       // Hire / Quit / Check status / Ask name again
        if (wm.card) { if (key) wm.card = 0; return 1; }
        wm.trow = choice_move(wm.trow, 4, key);
        if (key & (K_ENTER | K_A)) {
            if (!wm.trow) office_take(wm.cand);
            else if (wm.trow == 1) { wm.screen = SC_OFFICE; wm.trow = 0; }
            else if (wm.trow == 2) wm.card = 1;
            else reroll_name(&save.unit[save.n]);
        }
        return 1;
    }
    if (wm.screen == SC_RENAME) {     // Change name: the monsters
        u8 n = list_n();
        if (n) {
            wm.trow = choice_move(wm.trow, n, key);
            if (key & (K_ENTER | K_A)) { reroll_name(list_unit(wm.trow)); wm.changed = 1; }
        }
        if (wm.trow < wm.ttop) wm.ttop = wm.trow;
        if (wm.trow >= wm.ttop + FIT_ROWS) wm.ttop = (u8)(wm.trow - FIT_ROWS + 1);
        return 1;
    }
    {
        u8 n;
        if (wm.detail) {
            if (key & (K_MODE | K_B | K_ESC | K_ENTER | K_A)) wm.detail = 0;
            else if ((key & (K_LEFT | K_RIGHT | K_F2 | K_F4)) && *item_jobs(shop_nth(wm.trow))) wm.detail ^= 3;   // its second page
            return 1;
        }
        // Who can wear it (3DS KCK_08's note): the source's TRIANGLE on a Buy row
        // (world_shop_handle_item_purchase_menu -> world_shop_run_equip_candidate_step) shows the
        // party, the units that cannot wear the item dimmed, and under the cursor what it would
        // make of that unit. Read only here; [diamond], [shift] or [ESC] go back to the list.
        if (wm.who) {
            if (key & (K_C | K_B | K_ESC)) { wm.who = 0; return 1; }
            wm.wrow = choice_move(wm.wrow, list_n(), key);
            if (wm.wrow < wm.wtop) wm.wtop = wm.wrow;
            if (wm.wrow >= wm.wtop + FIT_ROWS) wm.wtop = (u8)(wm.wrow - FIT_ROWS + 1);
            return 1;
        }
        if ((key & K_C) && wm.buy && !wm.fur && shop_n && list_n() && fit_slot(shop_nth(wm.trow)) < 5) {
            wm.who = 1; wm.wrow = wm.wtop = 0; return 1;
        }
        if (key & (K_F1 | K_F5 | K_LEFT | K_RIGHT)) {      // the source's L1/R1: the next tab, wrapping
            wm.cat = (u8)(key & (K_F1 | K_LEFT) ? (wm.cat ? wm.cat - 1 : SHOP_TABS - 1)
                                     : (wm.cat + 1 < SHOP_TABS ? wm.cat + 1 : 0));
            wm.trow = wm.ttop = 0; shop_refresh();
        }
        if ((key & K_MODE) && shop_n) { wm.detail = 1; return 1; }
        n = shop_n;
        if (n) {
            wm.trow = choice_move(wm.trow, n, key);
            if (key & (K_ENTER | K_A)) {shop_trade();if(wm.result==4)return leave(4);}
            n = shop_n;
        }
        if (!n) wm.trow = 0;
        else if (wm.trow >= n) wm.trow = (u8)(n - 1);
        if (wm.trow < wm.ttop) wm.ttop = wm.trow;
        if (wm.trow >= wm.ttop + SHOP_ROWS) wm.ttop = (u8)(wm.trow - SHOP_ROWS + 1);
        if (wm.ttop && wm.ttop + SHOP_ROWS > n)
            wm.ttop = (u8)(n > SHOP_ROWS ? n - SHOP_ROWS : 0);
        return 1;
    }
}

// CHOICE_MENU.md rule 10 (3DS KCK_09): [MODE] describes the entry the glove points at, in
// the shared help strip. The shop's lists open the item detail instead; RT_NULL where nothing
// is listed (the map itself, a page being read, a panel already open).
static const char *menu_help_text(void)
{
    u8 r = wm.trow;
    if (wm.ask || wm.card || wm.detail || wm.who) return RT_NULL;   // the party: a unit list
    switch (wm.screen) {
    case SC_MAP:
        if (!wm.menu) return RT_NULL;
        r = wm.row;
        return r == 0 ? "Close the menu and move on the map." :
               r == 1 ? "Check the party: equipment, abilities and jobs." :
               r == 2 ? "Look back on the story so far. Not available yet." :
               r == 3 ? "Lessons on how to play. Not available yet." :
               r == 4 ? "Save or load the campaign." : "Game settings. Not available yet.";
    case SC_TOWN:
        return r == 0 ? "Buy and sell weapons, armor and items." :
               r == 1 ? "Hire new soldiers or rename monsters." :
               r == 2 ? "Trade the hides of poached monsters." :
               r == 3 ? "Hear rumors and take on propositions." : "Return to the world map.";
    case SC_STORE:
        return r == 0 ? "Buy weapons, armor and items." :
               r == 1 ? "Sell what the party does not need." :
               r == 2 ? "Buy and equip the best piece this shop sells, one unit at a time." :
                        "Return to the town.";
    case SC_FUR:
        return r == 0 ? "Buy the rare goods made from hides." :
               r == 1 ? "Sell the hides of poached monsters." : "Return to the town.";
    case SC_FIT: return list_n() ? "The best gear this shop sells for this unit: ENTER shows the price, then asks." : RT_NULL;
    case SC_OFFICE:
        return r == 0 ? "Hire a new male soldier." : r == 1 ? "Hire a new female soldier." :
               r == 2 ? "Give a unit of the party a new name." : "Return to the town.";
    case SC_HIRE:
        return r == 0 ? "Take this soldier into the party." : r == 1 ? "Turn this soldier away." :
               r == 2 ? "See this soldier's job, Brave, Faith and sign." :
                        "Ask the soldier for another name.";
    case SC_RENAME: return list_n() ? "Give this monster a new name." : RT_NULL;
    case SC_BAR:
        if (service_open(&save, service_gates, 0) && r == 1) return "Take on propositions: jobs for idle units.";
        return r == 0 ? "Listen to the rumors going around." : "Return to the town.";
    case SC_RUMORS: return rumor_count() ? "Hear this rumor." : RT_NULL;
    }
    return RT_NULL;
}

u8 game_update(void)
{
    u32 key;
    list_repeat(K_UP | K_DOWN);
    key = rt_keys & ~rt_prev;
    wm.tick++;
    if (fade && ++fade >= 17) fade = 0;
    if (!bank || !mgb) return !(key & K_ESC);
    if (enc_door) {                      // the encounter's effect, no key; then its battle
        u16 door = enc_door;
        enc_wait++;
        if (enc_step_n < ENC_END || enc_wait < ENC_FRAMES) return 1;
        enc_door = 0;
        if (enc_pic) { free(enc_pic); enc_pic = RT_NULL; }
        return leave(door);
    }
    if (wm.moving) return travel();
    if (wm.note) { if (key & (K_ENTER | K_A | K_B | K_ESC)) wm.note = 0; return 1; }
    if (wm.handoff && wm.chapter) { chapter_end_update(key); return 1; }
    if (ce_leave && ++ce_leave > 2 * CE_FADE) ce_leave = 0;
    if (wm.handoff) { if (key & (K_ENTER | K_A | K_B | K_ESC)) wm.handoff = 0; return 1; }
    if (road_now != ROAD_NONE) { road_step(key); return 1; }
    // [MODE]'s help: up and down move under it; [MODE], [shift] or [ESC] close it and do
    // nothing else, any other key closes it and acts as usual.
    if (wm.help) { if (key & ~(u32)(K_UP | K_DOWN)) { wm.help = 0; if (key & (K_MODE | K_B | K_ESC)) return 1; } }
    else if ((key & K_MODE) && menu_help_text()) { wm.help = 1; return 1; }
    if (wm.screen) {
        u8 was = wm.screen, row = wm.trow;
        if (!town_update(key)) return 0;
        if ((!fade || fade >= 9) && IN_ROOM(was) != IN_ROOM(wm.screen))   // a fade out keeps going
            { fade = 1; fade_screen = was; fade_trow = row; }
        return 1;
    }
    if ((key & K_F1) && wm.chapter) { chapter_end_open(2); return 1; }   // read the handover again
    if (wm.ask == 2) {                   // [ESC] asks: nothing leaves the game at once
        u8 yes = no_yes_keys(&wm.no);
        if (!wm.no) wm.ask = 0;
        return yes == 2 ? leave(0) : 1;
    }
    if (wm.ask) {
        if (key & (K_ESC | K_B)) { wm.ask = 0; return 1; }
        wm.no = choice_move(wm.no, 2, key);
        if (key & (K_ENTER | K_A)) { wm.ask = 0; return leave(wm.no ? 6 : 2); }   // ffttitle(4) or (3), after pending save flush
        return 1;
    }
    if (key & K_ESC) {if(wm.menu)wm.menu=0;else{wm.ask=2;wm.no=1;}return 1;}
    if (key & (K_C | K_D)) { wm.menu^=1;wm.row=0;return 1; }
    if (wm.menu) {
        if (key & K_B) { wm.menu=0;return 1; }
        wm.row=choice_move(wm.row,6,key);
        if (key & (K_ENTER|K_A)) {
            if (wm.row==1) return leave(1);
            if (!wm.row) wm.menu=0;
            else if (wm.row==4) {wm.ask=1;wm.no=0;}
            else wm.note=NOTE_UNAVAILABLE;
        }
        return 1;
    }
    if (rt_keys & (K_LEFT|K_RIGHT|K_UP|K_DOWN)) {
        if (rt_keys & K_LEFT) wm.handx-=2;
        if (rt_keys & K_RIGHT) wm.handx+=2;
        if (rt_keys & K_UP) wm.handy-=2;
        if (rt_keys & K_DOWN) wm.handy+=2;
        if(wm.handx<0)wm.handx=0;
        if(wm.handy<0)wm.handy=0;
        if(wm.handx>map.w*16-1)wm.handx=map.w*16-1;
        if(wm.handy>map.h*16-1)wm.handy=map.h*16-1;
        wm.sel=magnet();
    } else if (rt_prev & (K_LEFT|K_RIGHT|K_UP|K_DOWN)) {
        wm.sel=magnet();
        if(wm.sel!=255){wm.handx=loc_x(wm.sel);wm.handy=loc_y(wm.sel);}
    }
    if (key & (K_ENTER | K_A)) {
        if (wm.sel==255) {
            wm.handx=wm.x;wm.handy=wm.y;wm.sel=wm.at;
            return 1; // recenter only: a second explicit press is needed to enter
        }
        u16 door = story_door();
        if (wm.sel != wm.at) {
            // The original looks for the story at the place it leaves first: a scene waiting there
            // (Gariland after its battle: event 00D) plays instead of the journey, then the map is
            // back where it was. A battle left before it began still lets the party walk away.
            if (STORY_SCENE(door)) return story_leave(door);
            if (find_path(wm.sel)) { wm.moving = 1; wm.leg = wm.step = 0; }
            else wm.note = NOTE_NOROAD;
        } else {
            if (door && !STORY_SCENE(door)) return story_leave(door);  // its battle
            if (shop_type()) { wm.screen = SC_TOWN; wm.trow = wm.ttop = 0; return 1; }
            if (place_rolls(wm.at)) return 1;                         // its battles are met on the way
            door = encounter();                                  // a field: a random formation
            if (door) return leave(door);
            wm.note = NOTE_LATER;
        }
    }
    return 1;
}

// ---------------------------------------------------------------- drawing
#ifdef WM_REFERENCE
// Original immediate-mode road/marker renderer retained only as a pixel oracle.
static void pset(s16 x, s16 y, u8 c)
{
    u8 *l, *d, m;
    if ((u16)x >= 160 || (u16)y >= 100) return;
    l = (u8 *)rt_light + y * RT_PBYTES + (x >> 3); d = (u8 *)rt_dark + y * RT_PBYTES + (x >> 3);
    m = (u8)(0x80 >> (x & 7));
    if (c & 1) *l |= m; else *l &= (u8)~m;
    if (c & 2) *d |= m; else *d &= (u8)~m;
}

static void line(s16 x0, s16 y0, s16 x1, s16 y1,u8 outline) // road centre / white contour
{
    s16 dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    s16 sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        s16 e2;
        pset(x0,y0,outline?C_WHITE:C_BLACK);
        if(outline) {
            draw_rect(x0-2,y0-2,5,5,C_WHITE);
        }
        if (x0 == x1 && y0 == y1) return;
        e2 = (s16)(2 * e);
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

#endif

// Paint static roads/markers once into each decoded eight-row strip. They use
// the existing cache allocation, so ordinary scrolling only copies the planes.
static void strip_span(u8 *dst,s16 y,s16 x0,s16 x1,u8 color)
{
    u8 first,last,mask,*l,*d;
    if((u16)y>=8||x1<0||x0>=(s16)(stride<<3))return;
    if(x0<0)x0=0;
    if(x1>=(s16)(stride<<3))x1=(s16)((stride<<3)-1);
    first=(u8)((u16)x0>>3);last=(u8)((u16)x1>>3);
    mask=(u8)(255U>>((u16)x0&7));
    l=dst+(u16)y*stride+first;d=l+(stride<<3);
    for(;;l++,d++,first++) {
        u8 m=first==last?(u8)(mask&(255U<<(7-((u16)x1&7)))):mask;
        if(color&1)*l|=m;else *l&=(u8)~m;
        if(color&2)*d|=m;else *d&=(u8)~m;
        if(first==last)return;
        mask=255;
    }
}

static u16 pen;                          // pixels of the road left to draw (one being unveiled)
static void strip_line(u8 *dst,s16 top,s16 x0,s16 y0,s16 x1,s16 y1,u8 outline)
{
    s16 dx,dy,sx,sy,e;
    dx=x1>x0?x1-x0:x0-x1;dy=y1>y0?y0-y1:y1-y0;
    if((y0<top-2&&y1<top-2)||(y0>top+9&&y1>top+9)) {
        u16 n=(u16)(dx>-dy?dx:-dy);
        pen=pen>n?(u16)(pen-n):0;return;
    }
    sx=x0<x1?1:-1;sy=y0<y1?1:-1;e=dx+dy;
    for(;;) {
        s16 e2;
        if(outline) {
            s16 row=y0-top-2,end=row+4;
            for(;row<=end;row++)strip_span(dst,row,x0-2,x0+2,C_WHITE);
        } else strip_span(dst,y0-top,x0,x0,C_BLACK);
        if((x0==x1&&y0==y1)||!pen)return;
        pen--;
        e2=(s16)(2*e);
        if(e2>=dy){e+=dy;x0+=sx;}
        if(e2<=dx){e+=dx;y0+=sy;}
    }
}

// A place's ball, the disc's two kinds (wldcore_map_color_and_draw_dots): a big one over its
// shadow for a castle, a town, Murond Holy Place and Bethla Garrison; a small one for the rest.
typedef struct { s8 dy; u8 half, color; } DotSpan;
static const DotSpan dot_big[] = {
    {-5,2,C_WHITE},{-4,3,C_WHITE},{-3,4,C_WHITE},{-2,4,C_WHITE},{-1,4,C_WHITE},{0,4,C_WHITE},{1,4,C_WHITE},
    {2,3,C_WHITE},{3,3,C_WHITE},{4,3,C_WHITE},{3,1,C_DGRAY},
    {-4,1,C_BLACK},{-3,2,C_BLACK},{-2,3,C_BLACK},{-1,3,C_BLACK},{0,3,C_BLACK},{1,2,C_BLACK},{2,1,C_BLACK},
    {-3,1,C_LGRAY},{-2,2,C_LGRAY},{-1,2,C_LGRAY},{0,2,C_LGRAY},{1,1,C_LGRAY} };
static const DotSpan dot_small[] = {
    {-3,0,C_WHITE},{-2,2,C_WHITE},{-1,2,C_WHITE},{0,3,C_WHITE},{1,2,C_WHITE},{2,2,C_WHITE},{3,0,C_WHITE},
    {-2,0,C_BLACK},{-1,1,C_BLACK},{0,2,C_BLACK},{1,1,C_BLACK},{2,0,C_BLACK},
    {-1,0,C_DGRAY},{0,1,C_DGRAY},{1,0,C_DGRAY} };
static const DotSpan dot_story[] = {               // the small kind where the story waits: room for its colour
    {-3,2,C_WHITE},{-2,3,C_WHITE},{-1,3,C_WHITE},{0,3,C_WHITE},{1,3,C_WHITE},{2,3,C_WHITE},{3,2,C_WHITE},
    {-2,1,C_BLACK},{-1,2,C_BLACK},{0,2,C_BLACK},{1,2,C_BLACK},{2,1,C_BLACK},
    {-1,1,C_LGRAY},{0,1,C_LGRAY},{1,1,C_LGRAY} };
enum { DOT_STORY_N = sizeof dot_story / sizeof *dot_story, DOT_BIG_N = sizeof dot_big / sizeof *dot_big, DOT_SMALL_N = sizeof dot_small / sizeof *dot_small };

// What a place shows: nothing, its ball, a ball whose inside moves, a sword (place_marks).
enum { PLACE_STILL = 1, PLACE_STORY, PLACE_FIELD };
static u8 place_kind(u8 i)
{
    const u8 *s;
    if (!shown(i)) return 0;
    // The original's red places (script variable 0x267 + place at 0): those whose story is not over, all of them
    // at once -- Mandalia and Igros together after Gariland --, not only the one it waits at now.
    s = story(i);
    if (s && !story_over(s)) return PLACE_STORY;
    return place_rolls(i) ? PLACE_FIELD : PLACE_STILL;
}

#ifdef WM_REFERENCE
static void marker(s16 x,s16 y,u8 big,u8 kind)
{
    const DotSpan *p=big?dot_big:kind==PLACE_STORY?dot_story:dot_small;
    u8 n=big?DOT_BIG_N:kind==PLACE_STORY?DOT_STORY_N:DOT_SMALL_N;
    for(;n;n--,p++)draw_rect(x-p->half,y+p->dy,2*p->half+1,1,p->color);
    if(big)pset(x+1,y-2,C_WHITE);
}
#endif
static u8 place_big(u8 i){return loc(i)[4]<2||i==16||i==21;}

static void decorate_strip(u8 *dst,u16 top)
{
    u8 pass,r,k,i,open[ROUTE_N];
    roads_open(open);
    for(pass=0;pass<2;pass++)for(r=0;r<ROUTE_N;r++) {
        const u8 *rt=route(r),*p=bank+b16(rt+4);
        s8 d=4;
        if(!open[r])continue;
        pen=open[r]==1?65535U:road_tip;
        if(open[r]==3){p+=4*(rt[3]-1);d=-4;}
        for(k=0;k+1<rt[3]&&pen;k++,p+=d)
            strip_line(dst,(s16)top,s16v(p),s16v(p+2),s16v(p+d),s16v(p+d+2),!pass);
    }
    for(i=0;i<LOC_N;i++)if(visible[i]&&visible[i]!=PLACE_FIELD) {
        s16 x=loc_x(i),y=(s16)(loc_y(i)-top);
        u8 big=place_big(i),wait=visible[i]==PLACE_STORY,n=big?DOT_BIG_N:wait?DOT_STORY_N:DOT_SMALL_N;
        const DotSpan *p=big?dot_big:wait?dot_story:dot_small;
        if(y<-4||y>12)continue;
        for(;n;n--,p++)strip_span(dst,y+p->dy,x-p->half,x+p->half,p->color);
        if(big)strip_span(dst,y-2,x+1,x+1,C_WHITE);
    }
}

// The marks that move, over the strips. A place whose story is still to come (the original's red ones,
// wldcore_map_pulse_dot_colors): its ball, big or small as the place's kind, whose inside goes
// slowly through the four greys and back, about two seconds. A field whose random battles are
// open (its green ones): a sword, point down, turning on itself: front, three-quarter, edge; light, dark, mask (1 = transparent)
static const u16 field_icon[3][3][11]={
    {{0x0000,0x0800,0x0800,0x7F00,0x1400,0x1400,0x1400,0x1400,0x1400,0x0800,0x0000},
     {0x0000,0x0800,0x0800,0x7F00,0x1400,0x1400,0x1400,0x1400,0x1400,0x0800,0x0000},
     {0xE3FF,0xE3FF,0x007F,0x007F,0x007F,0xC1FF,0xC1FF,0xC1FF,0xC1FF,0xC1FF,0xE3FF}},
    {{0x0000,0x0800,0x0800,0x3E00,0x1C00,0x1C00,0x1C00,0x1C00,0x1C00,0x0800,0x0000},
     {0x0000,0x0800,0x0800,0x3E00,0x1400,0x1400,0x1400,0x1400,0x1400,0x0800,0x0000},
     {0xE3FF,0xE3FF,0x80FF,0x80FF,0x80FF,0xC1FF,0xC1FF,0xC1FF,0xC1FF,0xC1FF,0xE3FF}},
    {{0x0000,0x0800,0x0800,0x1C00,0x0800,0x0800,0x0800,0x0800,0x0800,0x0800,0x0000},
     {0x0000,0x0800,0x0800,0x1C00,0x0800,0x0800,0x0800,0x0800,0x0800,0x0800,0x0000},
     {0xE3FF,0xE3FF,0xC1FF,0xC1FF,0xC1FF,0xE3FF,0xE3FF,0xE3FF,0xE3FF,0xE3FF,0xE3FF}} };
static void place_marks(s16 cx, s16 cy)
{
    static const u8 tone[6] = { C_WHITE, C_LGRAY, C_DGRAY, C_BLACK, C_DGRAY, C_LGRAY };
    u8 i, c = tone[((rt_frame / 10U) & 0xFFU) % 6U], frame = (u8)((rt_frame / 6U) & 3U);
    if (frame == 3) frame = 1;
    for (i = 0; i < LOC_N; i++) {
        s16 x, y;
        if (visible[i] < PLACE_STORY) continue;
        x = (s16)(loc_x(i) - cx); y = (s16)(loc_y(i) - cy);
        if (x < -4 || x > 163 || y < -5 || y > 105) continue;
        if (visible[i] == PLACE_STORY) {
            if (!place_big(i)) { draw_rect(x - 1, y - 1, 3, 3, c); continue; }
            draw_rect(x - 1, y - 3, 3, 5, c); draw_rect(x - 2, y - 2, 5, 3, c);
            if (c != C_WHITE) draw_rect(x + 1, y - 2, 1, 1, C_WHITE);
        } else {
            const u16 (*m)[11] = field_icon[frame];
            RtSprite sp = { 16, 11, m[0], m[1], m[2] };
            draw_sprite(x - 4, y - 5, &sp);
        }
    }
}

static void ramza(s16 x, s16 y)              // eight source idle_sprites poses, feet on the marker
{
    static const u8 ends[8]={3,7,12,16,19,23,28,32};
    u8 phase=0,t=wm.tick&31;
    const u8 *p;
    while(phase<7&&t>=ends[phase])phase++;
    p=idle_sprites+(u16)part(1)[phase]*156;
#ifdef __m68k__
    RtSprite sp = { 16, 26, p, p + 52, p + 104 };
#else
    u16 r[3][26]; u8 i, j;
    RtSprite sp = { 16, 26, r[0], r[1], r[2] };
    for (i = 0; i < 3; i++) for (j = 0; j < 26; j++) r[i][j] = b16(p + i * 52 + 2 * j);
#endif
    draw_sprite(x - 8, y - 22, &sp);
}

static void map_background(s16 cx,s16 cy,u8 decor)
{
    // Story flags stay fixed until this module returns. Arrival may change the
    // visible set; keep the strips when the already-shown destination adds none.
    if(decor&&(!decor_ready||decor_at!=wm.at)) {
        u8 i,changed=(u8)!decor_ready;
        for(i=0;i<LOC_N;i++) {
            u8 v=place_kind(i);
            if(v!=visible[i])changed=1;
            visible[i]=v;
        }
        decor_at=wm.at;decor_ready=1;
        if(changed)memset(strip_tag,255,sizeof strip_tag);
    }
    if(strip_decor!=decor){memset(strip_tag,255,sizeof strip_tag);strip_decor=decor;}
    // Only the visible compressed strips are decoded; a slot survives pixel scrolling.
    {
        u16 y=0;
        u8 sh=(u8)(cx&15),rs=(u8)(16-sh);
        while(y<100) {
            u16 row=(u16)(cy+y),block=row>>3;
            u8 slot=block&15,n=(u8)(8-(row&7)),r;
            const u8 *sl,*sd;
            u8 *dl=(u8 *)rt_light+y*RT_PBYTES,*dd=(u8 *)rt_dark+y*RT_PBYTES;
            if(strip_tag[slot]!=block) {
                zx0_unpack(part(0)+b16(part(0)+4+2*block),wmcache+(u16)slot*strip_bytes);
                if(decor)decorate_strip(wmcache+(u16)slot*strip_bytes,block<<3);
                strip_tag[slot]=(u8)block;
            }
            if(y+n>100)n=(u8)(100-y);
            sl=wmcache+(u16)slot*strip_bytes+(row&7)*stride+((cx>>4)<<1);
            sd=sl+(stride<<3);
            // Same word-aligned copy/shift as battle copy_view; avoid4000
            // individually shifted byte writes on every ordinary scrolling frame.
            for(r=0;r<n;r++,sl+=stride,sd+=stride,dl+=RT_PBYTES,dd+=RT_PBYTES) {
#ifdef __m68k__
                const u16 *a=(const u16 *)sl,*b=(const u16 *)sd;
                PlaneWord *p=(PlaneWord *)dl,*q=(PlaneWord *)dd;
                if(!sh) {
                    const PlaneWord *c=(const PlaneWord *)a,*e=(const PlaneWord *)b;
                    p[0]=c[0];p[1]=c[1];p[2]=c[2];p[3]=c[3];p[4]=c[4];
                    q[0]=e[0];q[1]=e[1];q[2]=e[2];q[3]=e[3];q[4]=e[4];
                } else {
#define WM_COPY(k) p[k]=*(const PlaneWord *)(a+2*k)<<sh|a[2*k+2]>>rs; \
                   q[k]=*(const PlaneWord *)(b+2*k)<<sh|b[2*k+2]>>rs
                    WM_COPY(0);WM_COPY(1);WM_COPY(2);WM_COPY(3);WM_COPY(4);
#undef WM_COPY
                }
#else
                u8 k;
                for(k=0;k<10;k+=2) {
                    WR32(dl,k,sh?RD32(sl,k)<<sh|RD16(sl,k+2)>>rs:RD32(sl,k));
                    WR32(dd,k,sh?RD32(sd,k)<<sh|RD16(sd,k+2)>>rs:RD32(sd,k));
                }
#endif
            }
            y+=n;
        }
    }
}


// ------------------------------------------------- the town's screens
// The source's own arrangement: its room behind everything (ffsk, tools/shop_scene.py: the
// disc's MENU/BK_SHOP.TIM and BK_HONE.TIM, people included), the shared dialogue box at the
// top, the shared action menu at the left and the shared War Funds plate at the bottom right.
// Every menu obeys CHOICE_MENU.md's five rules.
#ifdef WM_ROOM_PICK                      // review door (preview_shop.c): compose any room
u8 wm_room_pick = 1;
#define TOWN_ROOM(office) wm_room_pick
#else
#define TOWN_ROOM(office) ((void)(office), town_room())
#endif
// FFT's generic careers are 0x4A..0x5D; Ramza's own Squire is not one of them, and reading
// outside the table printed rubbish on the PC and nothing on the 68000.
static const char *job_name(u8 job)
{
    if (job < 0x4A || job > 0x5D) return "Squire";
    return (const char *)mgb + b16(mgb + b16(mgb + 4) + (u16)(job - 0x4A) * MG_JOB_SIZE);
}
// The room decompresses into the map's own strip cache: it is 32 KB and idle while a town
// screen is up, so the rooms cost no second allocation. Each owner invalidates the other.
// A town screen is composed once into an off-screen page of two 100-row planes, then blitted:
// the room, the tabs, twelve icons and the two plates cost 419k cycles a frame when redrawn,
// 75k when copied. The room is stored at the runtime's own stride, so it decompresses straight
// into the page. Nothing below row 99 is ever drawn into it.
static void page_blit(void)
{
    s16 y;
    for (y = 0; y < 100; y++) {
        memcpy((u8 *)rt_light + (u16)y * RT_PBYTES, page + (u16)y * RT_PBYTES, 20);
        memcpy((u8 *)rt_dark + (u16)y * RT_PBYTES, page + PAGE_PLANE + (u16)y * RT_PBYTES, 20);
    }
}
// The map's two labels, one style: black, white text, one pixel of air over and under it, as
// wide as the text needs, one pixel off the screen's top edge. The place is centred and the
// day sits at the left; neither ever goes to the foot of the screen.
static void plate(s16 x, const char *s)
{
    s16 w = (s16)(map_menu_width(s) + 8);
    if (x < 0) x = (s16)((160 - w) / 2);
    draw_rect(x, 1, w, 7, C_BLACK);
    text((s16)(x + 4), 2, s, C_WHITE, 158);
}
static void place_plate(const char *name) { plate(-1, name); }
// The chapter is over but the game is not: a small plate at the right says so, and
// [F1] reopens the handover. Both read the flag fftstory passed in, so nothing new
// is stored in the save.
static void chapter_plate(void)
{
    const char *s = "Done F1";
    plate((s16)(160 - map_menu_width(s) - 12), s);
}
// A destination of another pack.
static void handoff_panel(void)
{
    panel(6, 16, 148, 70);
    black(12, 21, "Another chapter");
    black(12, 33, "That place is not in the");
    black(12, 41, "chapter installed here.");
    black(12, 69, "You can keep playing here.");
    black(12, 78, "ENTER or SHIFT");
}
// The day, in its own small panel at the top left, where it has always been.
static void date_plate(void)
{
    static const char months[12][4] = { "Jan","Feb","Mar","Apr","May","Jun",
                                        "Jul","Aug","Sep","Oct","Nov","Dec" };
    char date[7];
    u8 day = save.world.day;
    memcpy(date, months[save.world.month - 1], 3); date[3] = ' ';
    if (day >= 10) { date[4] = (char)('0' + day / 10); date[5] = (char)('0' + day % 10); date[6] = 0; }
    else { date[4] = (char)('0' + day); date[5] = 0; }
    plate(4, date);
}
static void says(const char *name, const char *first, const char *second)
{
    dlg_town_says(wm.screen>=SC_BAR?bar_art+12:scene_face(town_room()),name,first,second);
}
// CHOICE_MENU.md: one renderer, a width fitted to the labels, the same five pixels above the
// first row and below the last, the glove wholly on screen, the glove animated.
// The glove is drawn after the page is blitted, so the layouts live here.
static ChoiceLayout store_box = { 24, 36, 0, 0, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 6, 12, 9, 158, -16, 9 };
static ChoiceLayout office_box = { 24, 36, 104, 49, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 6, 12, 9, 158, -16, 9 };
static void action_menu(const char *title, const char *const *labels, u8 n, u8 grey, u8 centred)
{
    ChoiceLayout *p = &store_box;
    u8 i, w = 0;
    for (i = 0; i < n; i++) { u8 k = map_menu_width(labels[i]); if (k > w) w = k; }
    p->width = (u8)(w + 12);
    p->height = (u8)(13 + 9 * n);
    p->x = centred ? (s16)((160 - p->width) / 2) : 24;
    p->y = centred ? (s16)((100 - p->height) / 2) : 36;
    choice_frame(p, title);
    for (i = 0; i < n; i++) choice_row(p, i, labels[i], i == grey ? C_DGRAY : C_BLACK);
}
// The source's own first menu. Picking a soldier hires one; the screen that follows it in the
// original (its stats, its name) has no reference capture yet, so Change Name stays grey.
// The disc's own labels (WORLD/WORLD.BIN's world-menu strings), not the retranslation's.
static const char *const office_rows_text[OFFICE_ROWS] =
    { "Male fighter", "Female fighter", "Change name", "Leave store" };
// The candidate the guildmaster has just produced: his name, his job and what the source shows
// of him before you take him. The derived statistics belong to management's own page.
static void candidate_card(void)
{
    const SaveUnit *u = &save.unit[save.n];
    static const char *const signs[13] = { "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo",
        "Libra", "Scorpio", "Sagittarius", "Capricorn", "Aquarius", "Pisces", "Serpentarius" };
    draw_rect(8, 16, 144, 62, C_BLACK);
    draw_rect(9, 17, 142, 60, C_WHITE);
    black(13, 20, candidate_name());
    black(13, 29, job_name(u->job));
    black(84, 29, u->type ? "Woman" : "Man");
    black(13, 40, "Brave"); number(48, 40, u->brave);
    black(76, 40, "Faith"); number(111, 40, u->faith);
    black(13, 49, "Level"); number(48, 49, u->level);
    black(76, 49, "Zodiac"); black(111, 49, u->zodiac < 13 ? signs[u->zodiac] : "?");
    black(13, 66, "Any key closes");
}
static void hire_rows(void)
{
    static const char *const rows[4] = { "Hire", "Quit", "Check status", "Ask name again" };
    ChoiceLayout *p = &office_box;
    u8 i, w = 0;
    for (i = 0; i < 4; i++) { u8 k = map_menu_width(rows[i]); if (k > w) w = k; }
    // Four rows between the dialogue band and the plates need an eight-pixel pitch, not nine;
    // the air above the first row and below the last stays equal (CHOICE_MENU.md rule 3).
    p->width = (u8)(w + 12);
    p->pitch = 8;
    p->height = (u8)(13 + 8 * 4);
    p->x = 24; p->y = 34;
    choice_frame(p, candidate_name());
    for (i = 0; i < 4; i++) choice_row(p, i, rows[i], C_BLACK);
}
static void office_rows(void)
{
    ChoiceLayout *p = &office_box;
    u8 r, w = 0;
    p->pitch = 9;
    for (r = 0; r < OFFICE_ROWS; r++) { u8 k = map_menu_width(office_rows_text[r]); if (k > w) w = k; }
    p->width = (u8)(w + 12);
    p->height = (u8)(13 + 9 * OFFICE_ROWS);
    choice_frame(p, "Menu");
    for (r = 0; r < OFFICE_ROWS; r++)
        choice_row(p, r, office_rows_text[r], r == 2 ? C_DGRAY : C_BLACK);
}
static u8 shop_tab_face(u8 t)
{
    u16 i;
    for (i = 1; i < 256; i++) {
        u8 k = sh_kind[i];
        if (k >= tab_first[t] && k <= tab_last[t] && sh_tier[i] && sh_tier[i] < 20) return (u8)i;
    }
    return 0;
}
// The source's tab strip: one icon a category, the chosen one boxed, F1/F5 between them.
static void shop_tabs(void)
{
    u8 t;
    draw_rect(0, 0, 160, 11, C_WHITE); draw_rect(0, 11, 160, 1, C_BLACK);
    for (t = 0; t < SHOP_TABS; t++) {
        s16 x = (s16)(4 + 13 * t);
        u8 id = shop_tab_face(t);
        if (t == wm.cat) {                   // an outline, so the icon stays readable
            draw_rect((s16)(x - 2), 0, 12, 1, C_BLACK); draw_rect((s16)(x - 2), 10, 12, 1, C_BLACK);
            draw_rect((s16)(x - 2), 0, 1, 11, C_BLACK); draw_rect((s16)(x + 9), 0, 1, 11, C_BLACK);
        }
        if (id) item_icon(x, 2, id);
        else text(x, 3, "?", C_DGRAY, 158);
    }
    text(82, 3, "<F1/F5>", C_BLACK, 158);
    text(120, 3, "MODE:info", C_BLACK, 158);
}
// Scroll marks in the shared style: a solid triangle at the box's right edge, only when the
// list runs past it. CHOICE_MENU.md rule 6.
static void scroll_marks(const ChoiceLayout *p, u8 n, u8 shown)
{
    choice_scroll_marks(p,(u8)(wm.ttop!=0),(u8)(wm.ttop+shown<n));
}

#include "../bar_reader.inc"
static ChoiceLayout rumor_box={24,36,0,0,7,CHOICE_TAB,3,1,0,6,12,9,156,0,0};
static void rumor_open(void)
{
    wm.rumor=rumor_nth(wm.trow);if(wm.rumor==255)return;
    {
        u16 at=b16(rumor_record(wm.rumor)+10);u8 n;
        if(at)for(n=bar_text[at++];n;n--,at+=2)
            if(save_profile_set(&save,bar_text[at],bar_text[at+1]))wm.changed=1;
    }
    wm.rlast=(u8)(rumor_record(wm.rumor)[3]-1);wm.rpage=0;
    wm.rrow=wm.trow;wm.rtop=wm.ttop;wm.screen=SC_RUMOR;
}
static void bar_compose(void)
{
    static const char *const rows[]={"Rumor","Leave bar"};
    if(wm.screen==SC_RUMOR) {
        const u8 *r=rumor_record(wm.rumor);
        u16 offset=b16(bar_text+b16(r+12)+2*(u16)wm.rpage);
        bar_reader(bar_art+12,rumor_string(wm.rumor,6),rumor_string(wm.rumor,8)+offset,0);
        return;
    }
    says("Bar owner",wm.screen==SC_BAR?"Welcome. Come in":"What would you",
         wm.screen==SC_BAR?"and relax.":"like to hear?");
    if(wm.screen==SC_BAR) {
        // Same left menu geometry and shared animated glove as the accepted proposal.
        u8 i;
        u8 open=service_open(&save,service_gates,0);
        rumor_box.width=(u8)(map_menu_width(open?"Propositions":"Leave bar")+12);rumor_box.height=open?40:31;
        rumor_box.hand_x=CHOICE_HAND_X(rumor_box.text_x);
        rumor_box.hand_y=CHOICE_HAND_Y(rumor_box.row_y);
        choice_frame(&rumor_box,"Menu");
        for(i=0;i<(open?3:2);i++)choice_row(&rumor_box,i,open&&i==1?"Propositions":rows[open&&i==2?1:i],C_BLACK);
    } else {
        u8 n=rumor_count(),shown=n>RUMOR_ROWS?RUMOR_ROWS:n,i,w=0;
        if(!shown)shown=1;
        for(i=0;i<n;i++) {
            u8 width=map_menu_width(rumor_string(rumor_nth(i),6));if(width>w)w=width;
        }
        if(!n)w=map_menu_width("No rumors now");
        rumor_box.width=(u8)(w+12);rumor_box.height=(u8)(13+9*shown);
        rumor_box.hand_x=CHOICE_HAND_X(rumor_box.text_x);
        rumor_box.hand_y=CHOICE_HAND_Y(rumor_box.row_y);
        choice_frame(&rumor_box,"Rumor");
        if(!n)choice_row(&rumor_box,0,"No rumors now",C_DGRAY);
        for(i=0;i<shown&&wm.ttop+i<n;i++)
            choice_row(&rumor_box,i,rumor_string(rumor_nth((u8)(wm.ttop+i)),6),C_BLACK);
        if(n)scroll_marks(&rumor_box,n,shown);
    }
    war_funds(gil());
}
static ChoiceLayout shop_box =
    { 24, 14, 120, 0, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 16, 12, 9, 158, -16, 9 };
// Everything but the swaying glove. Composed once per change into the page below, because
// redrawing the room, the tabs, twelve icons and the two plates cost 419k cycles a frame.
static void shop_rows(void)
{
    ChoiceLayout *p = &shop_box;
    u8 r, shown = shop_n - wm.ttop > SHOP_ROWS ? SHOP_ROWS : (u8)(shop_n - wm.ttop);
    if (!shop_n) shown = 1;
    p->height = (u8)(13 + 9 * shown);
    shop_tabs();
    choice_frame(p, wm.buy ? "Buy" : "Sell");
    if (!shop_n) black((s16)(p->x + p->text_x), (s16)(p->y + p->row_y), wm.buy ? "Nothing here" : "Nothing to sell");
    for (r = 0; r < shown; r++) {
        u8 id = shop_nth((u8)(wm.ttop + r));
        s16 y = (s16)(p->y + p->row_y + (u16)r * p->pitch);
        item_icon((s16)(p->x + 5), (s16)(y - 1), id);
        black((s16)(p->x + p->text_x), y, item_name(id));
        if(wm.fur||!wm.buy)number((s16)(p->x+76),y,wm.fur&&wm.buy?save.poach[id]:save.inv[id]);
        right((s16)(p->x + p->width - 10), y, wm.fur ? (u16)(item_price(id)>>1) : wm.buy ? item_price(id) : (u16)(item_price(id) >> 1));
    }
    if (shop_n) scroll_marks(p, shop_n, shown);
}

// The purchase window over the list (CHOICE_MENU.md): the item and how many, the total, then
// Yes / No, greyed until the count is confirmed. Its width is the widest row at the largest
// count, so it does not move while the count changes; the digit being set is inverted, in
// cells one pixel apart so it never touches its neighbour.
static ChoiceLayout qty_box =
    { 0, 24, 0, 49, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 6, 12, 9, 158,
      CHOICE_HAND_X(6), CHOICE_HAND_Y(12) };
static void qty_rows(void)
{
    ChoiceLayout *p = &qty_box;
    u8 id = shop_nth(wm.trow), limit = buy_limit(id), digits = qty_digits(limit), k, v = wm.qty;
    u8 w = (u8)(map_menu_width(item_name(id)) + 6 + 5 * digits), total;
    char d[9];
    const char *n = wf_digits(d, (u32)item_price(id) * limit);
    s16 end, y;
    total = (u8)(map_menu_width("Total") + 6 + map_menu_width(n));
    if (total > w) w = total;
    p->width = (u8)(w + 12);
    p->x = (s16)((160 - p->width) >> 1);
    choice_frame(p, "Quantity");
    end = (s16)(p->x + p->width - 6);
    y = (s16)(p->y + p->row_y);
    choice_row(p, 0, item_name(id), C_BLACK);
    for (k = 0; k < digits; k++, v /= 10) {
        char c[2];
        s16 x = (s16)(end - 5 * k - 4);         // 5-pixel cells: one blank pixel apart
        c[0] = (char)('0' + v % 10); c[1] = 0;
        if (wm.ask == 1 && k == wm.digit) {
            draw_rect((s16)(x - 1), (s16)(y - 1), 5, 7, C_BLACK);
            text(x, y, c, C_WHITE, 159);
        } else black(x, y, c);
    }
    choice_row(p, 1, "Total", C_BLACK);
    n = wf_digits(d, (u32)item_price(id) * wm.qty);
    black((s16)(end - map_menu_width(n)), (s16)(y + p->pitch), n);
    choice_row(p, 2, "Yes", wm.ask == 2 ? C_BLACK : C_DGRAY);
    choice_row(p, 3, "No", wm.ask == 2 ? C_BLACK : C_DGRAY);
}

// The bench itself: the party on the left, and under the cursor what the store would put on
// that unit and what it would cost.
static ChoiceLayout fit_box =
    { 20, 14, 124, 0, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 6, 12, 9, 158, -16, 9 };
// What a set changes, on one line: each number as the unit sheet's plate lifts a change out (the
// value it would have, with its triangle: `us_changed`, ../unit_sheet.inc), the weapon's power and
// the shield's evasion first. `all`: every statistic, the changed ones lifted out (asked for, or
// because nothing would change); the power and the evasion are then the piece's own line's.
static void fit_change(s16 x, s16 y, const SaveUnit *was, const SaveUnit *worn, u8 all)
{
    static const char label[7][4] = { "Pow", "Ev", "HP", "MP", "PA", "MA", "Sp" };
    Stats s = unit_stats(was), t = unit_stats(worn);
    u16 v[7][2];
    u8 k, same = 1;
    for (k = 0; k < 2; k++) {
        const SaveUnit *u = k ? worn : was;
        const Stats *q = k ? &t : &s;
        v[0][k] = u->eq[3] ? fit_rank(3, u->eq[3]) : 0;
        v[1][k] = u->eq[4] ? fit_rank(4, u->eq[4]) : 0;
        v[2][k] = q->hp; v[3][k] = q->mp; v[4][k] = q->pa; v[5][k] = q->ma; v[6][k] = q->sp;
    }
    for (k = 0; k < 7; k++) if (v[k][0] != v[k][1]) same = 0;
    all |= same;
    for (k = all ? 2 : 0; k < 7; k++) {
        char d[9];
        u16 then = v[k][1];
        if (!all && then == v[k][0]) continue;
        if (!all && x + 29 + us_width(then, 0) > 144) break;
        x = (s16)(text(x, y, label[k], C_LGRAY, 142) + 2);
        if (then == v[k][0]) { x = (s16)(text(x, y, wf_digits(d, then), C_WHITE, 142) + 5); continue; }
        x = (s16)(x + us_width(then, 0) + 7);
        us_changed(x, y, then, (u8)(then > v[k][0]));
        x = (s16)(x + 5);
    }
}
// The question over the bench: each piece, what it gives against the one it replaces, its
// price; then what the set changes, the total and what would be left.
static ChoiceLayout fit_ask_box =
    { 12, 3, 144, 0, 7, CHOICE_TAB_PLAIN, 3, 1, 0, 6, 12, 9, 158,
      CHOICE_HAND_X(6), CHOICE_HAND_Y(12) };
static u8 fit_yes;                          // the row of its Yes
static void fit_ask_rows(void)
{
    static const char gives[4][4] = { "HP", "HP", "", "Pow" };
    ChoiceLayout *p = &fit_ask_box;
    SaveUnit *u = list_unit(wm.trow), worn;
    u8 piece[FIT_PIECES], n, k;
    u32 cost;
    s16 y = (s16)(p->y + p->row_y), end = (s16)(p->x + p->width - 6);
    char s[28], d[9];
    const char *v;
    n = (u8)(fit_set(u, &worn, piece, &cost) & ~FIT_DEAR);
    fit_yes = (u8)(n + 1);
    p->height = (u8)(13 + 9 * (n + 3));
    strcpy(s, "Buy for "); strcat(s, identity ? unit_label(u) : job_name(u->job)); strcat(s, "?");
    choice_frame(p, s);
    for (k = 0; k < n; k++, y = (s16)(y + 9)) {
        u8 id = piece[k], slot = fit_slot(id), old = u->eq[slot];
        s16 x;
        item_icon((s16)(p->x + 5), (s16)(y - 1), id);
        black((s16)(p->x + 16), y, item_name(id));
        x = (s16)(text((s16)(p->x + 80), y, slot == 4 ? "Ev" : gives[slot], C_DGRAY, 158) + 2);
        x = (s16)(text(x, y, wf_digits(d, old ? fit_rank(slot, old) : 0), C_DGRAY, 158) + 1);
        x = (s16)(text(x, y, ">", C_DGRAY, 158) + 1);
        black(x, y, wf_digits(d, fit_rank(slot, id)));
        v = wf_digits(d, item_price(id));
        black((s16)(end - map_menu_width(v)), y, v);
    }
    draw_rect((s16)(p->x + 1), (s16)(y - 2), (s16)(p->width - 2), 10, C_BLACK);
    fit_change((s16)(p->x + 6), y, u, &worn, 1);
    for (k = 0; k < 2; k++) {
        choice_row(p, (u8)(fit_yes + k), k ? "No" : "Yes", C_BLACK);
        y = (s16)(y + 9);
        text((s16)(p->x + 80), y, k ? "Left" : "Total", C_DGRAY, 158);
        v = wf_digits(d, k ? gil() - cost : cost);
        black((s16)(end - map_menu_width(v)), y, v);
    }
}
// `who`: the item Buy's [diamond] asks about (0: Best fit, each unit's own best piece). A unit
// that cannot wear it, or already does, is dimmed, as the source dims it.
static u8 who_dims(const SaveUnit *u, u8 who)
{
    return who && (!item_fits(u, who) || u->eq[fit_slot(who)] == who);
}
static void fit_rows(u8 who, u8 row, u8 top)
{
    u32 cost = 0;
    ChoiceLayout *p = &fit_box;
    u8 r, n = list_n(), shown = n - top > FIT_ROWS ? FIT_ROWS : (u8)(n - top);
    const SaveUnit *at = list_unit(row);
    SaveUnit worn;
    u8 piece[FIT_PIECES] = { 0 }, set = !n || who ? 0 : fit_set(at, &worn, piece, &cost), id = who ? who : piece[0];
    if (!n) shown = 1;
    p->height = (u8)(13 + 9 * shown);
    choice_frame(p, who ? "Who can equip" : "Best fit");
    if (!n) black((s16)(p->x + p->text_x), (s16)(p->y + p->row_y), "No one to fit");
    for (r = 0; n && r < shown; r++) {
        const SaveUnit *u = list_unit((u8)(top + r));
        s16 y = (s16)(p->y + p->row_y + (u16)r * p->pitch);
        u8 ink = who_dims(u, who) ? C_DGRAY : C_BLACK;
        text((s16)(p->x + p->text_x), y, identity ? unit_label(u) : job_name(u->job), ink, 158);
        text((s16)(p->x + 62), y, job_name(u->job), ink, 158);
    }
    if (n) scroll_marks(p, n, shown);
    draw_rect(20, 64, 124, 18, C_BLACK);
    if (!n) return;
    if (who && who_dims(at, who)) {
        item_icon(23, 66, id);
        text(34, 67, item_name(id), C_WHITE, 110);
        text(24, 75, item_fits(at, who) ? "Already equipped" : "Cannot equip", C_LGRAY, 142);
        return;
    }
    if (who) { memcpy(&worn, at, sizeof worn); worn.eq[fit_slot(who)] = who; cost = item_price(who); set = 1; }
    if (set & ~FIT_DEAR) {
        char d[9];
        const char *v = wf_digits(d, cost);
        if ((set & ~FIT_DEAR) == 1) { item_icon(23, 66, id); text(34, 67, item_name(id), C_WHITE, 110); }
        else { char c[2] = { (char)('0' + (set & ~FIT_DEAR)), 0 }; text(text(24, 67, c, C_WHITE, 110) + 3, 67, "better pieces", C_WHITE, 110); }
        text((s16)(140 - 4 * (s16)strlen(v)), 67, v, C_WHITE, 142);
    } else text(24, 67, set ? "Better gear costs too much" : "Wears the best sold here", C_LGRAY, 142);
    fit_change(24, 75, at, &worn, 0);         // Try it on
}

// Change name: the monsters, each with the name it would be given again.
static void rename_rows(void)
{
    ChoiceLayout *p = &fit_box;
    u8 r, n = list_n(), shown = n - wm.ttop > FIT_ROWS ? FIT_ROWS : (u8)(n - wm.ttop);
    if (!n) shown = 1;
    p->height = (u8)(13 + 9 * shown);
    choice_frame(p, "Change name");
    if (!n) black((s16)(p->x + p->text_x), (s16)(p->y + p->row_y), "No one to name");
    for (r = 0; n && r < shown; r++) {
        const SaveUnit *u = list_unit((u8)(wm.ttop + r));
        s16 y = (s16)(p->y + p->row_y + (u16)r * p->pitch);
        black((s16)(p->x + p->text_x), y, unit_label(u));
        black((s16)(p->x + 62), y, service_common ? (const char *)(cj_section(service_common, CJ_JOB_NAMES) + 14U * u->job) : "");
    }
    if (n) scroll_marks(p, n, shown);
    draw_rect(20, 64, 124, 11, C_BLACK);
    text(24, 67, "ENTER draws another name", C_WHITE, 142);
}
// What the purchase window shows, as one word: a change in it recomposes the page.
static u16 ask_shown(void) { return (u16)(wm.ask | wm.digit << 2 | wm.no << 3 | (u16)wm.qty << 8); }
static void town_compose(void)
{
    static const char *const store_rows[4] = { "Buy", "Sell", "Fitting room", "Leave store" };
    static const char *const fur_rows[3] = { "Buy", "Sell", "Leave store" };
    u8 office = (u8)(wm.screen == SC_OFFICE);
    void *l = rt_light, *d = rt_dark;
    rt_light = page; rt_dark = page + PAGE_PLANE;
    if(wm.screen>=SC_BAR)memcpy(page,bar_art+360,2*PAGE_PLANE);
    else zx0_unpack(scene_room(TOWN_ROOM(office)) + 1, page);
    if(wm.screen>=SC_BAR)bar_compose();
    else if (wm.screen == SC_SHOP && wm.who) {   // replaces the list (CHOICE_MENU.md rule 11)
        fit_rows(shop_nth(wm.trow), wm.wrow, wm.wtop);
        war_funds(gil());
    } else if (wm.screen == SC_SHOP) {          // a list screen keeps the room but takes its height
        shop_rows();
        {
            s16 left = war_funds(gil());
            u8 id = shop_n ? shop_nth(wm.trow) : 0;
            eqp_all((s16)(left - 3), id ? item_worn(id) : 0, id ? item_owned(id) : 0);
        }
        if (wm.ask) qty_rows();
    } else if (wm.screen == SC_FIT) {
        if (wm.ask) fit_ask_rows(); else fit_rows(0, wm.trow, wm.ttop);
        war_funds(gil());
    } else {
        says(town_speaker(),
             wm.screen == SC_HIRE ? "This one is ready." : "Welcome.",
             wm.screen == SC_RENAME ? "Which one needs a name?" :
             office || wm.screen == SC_HIRE ? "What recruit are you after?" :
             wm.screen == SC_FUR ? "Anything from the hunt?" : "What can I do for you?");
        if (office) {
            office_rows();
            office_plates(save.n, PARTY_MAX, office_price(wm.trow < 2 ? wm.trow : 0), gil());
        } else if (wm.screen == SC_HIRE) {
            hire_rows();
            office_plates(save.n, PARTY_MAX, office_price(wm.cand), gil());
        } else if (wm.screen == SC_RENAME) {
            rename_rows();
            war_funds(gil());
        } else if (wm.screen == SC_FUR) {
            action_menu("Menu", fur_rows, 3, 0, 0);      // Buy waits on the poaching loop
            war_funds(gil());
        } else {
            action_menu("Menu", store_rows, 4, 255, 0);
            war_funds(gil());
        }
    }
    rt_light = l; rt_dark = d;
    p_screen = wm.screen; p_cat = wm.cat; p_buy = wm.buy; p_trow = wm.trow;
    p_ttop = wm.ttop; p_n = shop_n; p_gil = gil();
    p_rpage=wm.rpage; p_ask = ask_shown(); p_who = wm.who; p_wrow = wm.wrow; p_wtop = wm.wtop;
}
static void town_page(void)
{
    if (p_screen != wm.screen || p_cat != wm.cat || p_buy != wm.buy || p_trow != wm.trow ||
        p_ttop != wm.ttop || p_n != shop_n || p_gil != gil() || p_rpage!=wm.rpage ||
        p_ask != ask_shown() || p_who != wm.who || p_wrow != wm.wrow || p_wtop != wm.wtop)
        town_compose();
    page_blit();
    if(wm.screen==SC_RUMOR)dlg_continue(151,91,rt_frame,1);
    else if(wm.screen==SC_BAR||wm.screen==SC_RUMORS) {
        if(wm.screen==SC_BAR||rumor_count())choice_cursor_animated(&rumor_box,(u8)(wm.trow-wm.ttop),rt_frame);
    }
    else if (wm.screen == SC_SHOP && wm.ask)
        choice_cursor_animated(&qty_box, (u8)(wm.ask == 1 ? 0 : 2 + wm.no), rt_frame);
    else if (wm.screen == SC_SHOP && wm.who) choice_cursor_animated(&fit_box, (u8)(wm.wrow - wm.wtop), rt_frame);
    else if (wm.screen == SC_SHOP) { if (shop_n) choice_cursor_animated(&shop_box, (u8)(wm.trow - wm.ttop), rt_frame); }
    else if (wm.screen == SC_FIT && wm.ask) choice_cursor_animated(&fit_ask_box, (u8)(fit_yes + wm.no), rt_frame);
    else if (wm.screen == SC_FIT) { if (list_n()) choice_cursor_animated(&fit_box, (u8)(wm.trow - wm.ttop), rt_frame); }
    else if (wm.screen == SC_RENAME) { if (list_n()) choice_cursor_animated(&fit_box, (u8)(wm.trow - wm.ttop), rt_frame); }
    else choice_cursor_animated(wm.screen == SC_OFFICE || wm.screen == SC_HIRE ? &office_box : &store_box,
                                wm.trow, rt_frame);
}

static void town_render(void)
{
    static const char *const town_rows[5] = { "Shop", "Soldier Office", "Fur Shop", "Bar", "Leave" };
    if (wm.screen == SC_TOWN) {
        s16 cx = (s16)(wm.x - 80), cy = (s16)(wm.y - 50);
        rt_clamp_cam(&map, &cx, &cy);
        map_background(cx, cy, 1);
        place_marks(cx, cy);
        ramza((s16)(wm.x - cx), (s16)(wm.y - cy));
        place_plate(loc_name(wm.at));
        action_menu("Town", town_rows, 5, (u8)(fur_open() ? 255 : 2), 1);
        choice_cursor_animated(&store_box, wm.trow, rt_frame);
        war_funds(gil());
        p_screen = 255;                 // the map wrote over nothing of the page, but the
        return;                         // next town screen must be composed again anyway
    }
    town_page();
    if (wm.screen == SC_SHOP && wm.detail && shop_n) item_detail(shop_nth(wm.trow));
    if (wm.screen == SC_HIRE && wm.card) candidate_card();
}

static void world_render(void)
{
    s16 cx, cy;
    u8 i;
    if (!bank || !mgb) { draw_clear(); draw_text(4, 40, "Missing ffwm / ffmg", 0, C_BLACK); return; }
    if (wm.screen) { town_render(); if (!wm.note) return; }
    cx = (s16)((wm.moving?wm.x:wm.handx) - 80); cy = (s16)((wm.moving?wm.y:wm.handy) - 50);
    rt_clamp_cam(&map, &cx, &cy);
    map_background(cx,cy,1);
    place_marks(cx, cy);
    ramza((s16)(wm.x - cx), (s16)(wm.y - cy));
    if (!wm.moving && !wm.menu && road_now == ROAD_NONE) {
        s16 hx=wm.sel==255?wm.handx:loc_x(wm.sel),hy=wm.sel==255?wm.handy:loc_y(wm.sel);
        RtSprite sp = { 32, HAND_H, hand_gfx[0], hand_gfx[1], hand_gfx[2] };
        draw_sprite((s16)(hx - cx - 26), (s16)(hy - cy - 7), &sp);
    }
    place_plate(wm.sel==255?"Move cursor":loc_name(wm.sel));
    date_plate();
    war_funds(gil());               // the same plate as the town screens
    if(wm.menu) {
        static const char *const rows[]={"Move","Formation","Brave Story","Tutorial","Data","Option"};
        static const ChoiceLayout menu={88,43,72,57,3,CHOICE_TAB_PLAIN,3,1,25,6,10,7,158,-20,7};
        choice_frame(&menu,"Menu");
        for(i=0;i<6;i++)choice_row(&menu,i,rows[i],i==2||i==3||i==5?C_DGRAY:C_BLACK);
        if (wm.ask == 1) {               // its two rows, left of the menu
            static const ChoiceLayout data={34,61,46,28,3,CHOICE_TAB_PLAIN,3,1,0,6,10,9,79,-20,7};
            choice_frame(&data,"Data");choice_row(&data,0,"Save",C_BLACK);choice_row(&data,1,"Load",C_BLACK);
            choice_cursor_animated(&data,wm.no,rt_frame);
        } else choice_cursor_animated(&menu,wm.row,rt_frame);
    }
    if (wm.ask == 2 && !wm.screen) {
        no_yes_draw("Quit?", wm.no, rt_frame);
        help_strip("Progress since the last save is lost.");
    }
    if (wm.note) {
        static const char *const notes[] = { "", "No road there yet", "Not ripped yet", "Not available yet",
            "Campaign saved", "Not enough gil", "99 of those already", "The party is full", "Equip Secret Hunt first" };
        panel(20, 36, 120, 22);
        black(26, 40, notes[wm.note]);
        black(26, 48, "ENTER or SHIFT");
    }
    if (wm.chapter && !wm.handoff) chapter_plate();
    if (wm.handoff) handoff_panel();
}

void game_render(void)
{
    if (enc_door) { encounter_draw(); return; }
    if (wm.handoff && wm.chapter && bank && mgb) { chapter_end_render(rt_file("ffflow", RT_NULL)); return; }
    if (fade && fade < 9) {             // the screen that was left, fading out
        u8 s = wm.screen, r = wm.trow;
        wm.screen = fade_screen; wm.trow = fade_trow; world_render(); wm.screen = s; wm.trow = r;
    } else world_render();
    if (wm.help && !fade) { const char *t = menu_help_text(); if (t) help_strip(t); }
    if (fade) fade_draw(fade);
    if (ce_leave) scene_fade(ce_leave);
}

u16 map_result(void) { return wm.result; }
