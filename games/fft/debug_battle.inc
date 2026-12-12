// Hidden debug aids (SCREENS on the TI; direct in builds without modules). st.dbg holds them
// for the current battle; tools/fftmem.py set writes the same byte from the PC (live RAM).
// In Settings (MODE/CATALOG), [alpha] opens the DEBUG page: God mode, Fast AI, Cast action,
// Skip this fight ("Skip this fight?" No/Yes). Skipping takes every enemy out: the next turn
// start finds the victory, then the rewards, aftermath and session save run as in play.
//
// CAST ACTION is how an effect is put on screen on demand instead of waiting for the AI to
// pick it: the page names ANY unit of the board, ally or enemy, and one of ITS own actions
// (Attack, its command's abilities, its Secondary's), and ENTER hands that unit the turn and
// opens its reach -- the ordinary M_AIM, so the preview, the hit chance, the camera and the
// effect are the ones the battle draws. The lists live here because `known`/`known2` are
// SCREENS'; the reach is the core's, so the page only returns DEBUG_CAST and config.inc's
// `debug_cast_begin` does the turn and the `aim` (module images have no relocations, and
// SCREENS cannot call MOD_MOVEMENT itself).

// The entry the page is standing on, and how many there are. The list itself is the core's
// (config.inc `debug_action`): its tail is the effect index, and `ffex` is read with
// `resource_file`, which this module does not have. The core publishes both in this module's
// context before the input and before the drawing, so a module build reads them from there.
#if MOD_CORE
#define DBG_ACTION(who, k, cnt) debug_action((who), (k), (cnt))
#else
static u16 debug_published(u8 who, u8 k, u8 *count)
{
    (void)who; (void)k;
    *count = M.cast_ref ? M.cast_ref : 1;
    return M.cast_ability;
}
#define DBG_ACTION(who, k, cnt) debug_published((who), (k), (cnt))
#endif

// The next unit of the board with a body, in either direction: every team, KO included, since
// a KO unit is exactly what a death or a crystal has to be filmed on.
static u8 debug_unit_step(u8 who, s8 d)
{
    u8 i;
    for (i = 0; i < NUNIT; i++) {
        who = (u8)((who + NUNIT + d) % NUNIT);
        if (st.unit[who].max_hp) return who;
    }
    return who;
}

static u8 debug_cast_keys(void)
{
    u8 count;
    if (!st.unit[st.dbg_act].max_hp) st.dbg_act = debug_unit_step(st.dbg_act, 1);
    // Kept in step every frame, not only at ENTER: `fftmem.py battle` then prints the action
    // the page is standing on, and a scripted run walks the list without a screenshot.
    st.dbg_abil = DBG_ACTION(st.dbg_act, st.dbg_row, &count);
    if (input_pressed(K_UP | K_DOWN)) st.config_row ^= 1;
    if (input_pressed(K_LEFT | K_RIGHT)) {
        s8 d = input_pressed(K_RIGHT) ? 1 : -1;
        if (st.config_row) st.dbg_row = (u8)((st.dbg_row + count + d) % count);
        else { st.dbg_act = debug_unit_step(st.dbg_act, d); st.dbg_row = 0; }
    }
    if (input_pressed(K_ESC | K_B)) { st.config = 2; st.config_row = 2; return 1; }
    if (input_pressed(K_A | K_ENTER)) {
        st.config = 0; W->hold = W->frz = 0;
        return DEBUG_CAST;                       // config.inc: the turn, then the reach
    }
    return 1;
}

static void debug_cast_draw(void)
{
    u8 count;
    u16 ab = DBG_ACTION(st.dbg_act, st.dbg_row, &count);
    const Unit *u = &st.unit[st.dbg_act];
    draw_rect(0, 0, RT_W, RT_H, C_WHITE);
    draw_text(4, 1, "CAST ACTION", F_MEDIUM, C_BLACK);
    if (st.config_row) { draw_rect(3, 45, 154, 12, C_BLACK); draw_rect(4, 46, 152, 10, C_LGRAY); }
    else { draw_rect(3, 27, 154, 12, C_BLACK); draw_rect(4, 28, 152, 10, C_LGRAY); }
    draw_text(8, 30, "Unit", F_SMALL, C_BLACK);
    draw_text(8, 48, "Action", F_SMALL, C_BLACK);
    draw_text(52, 30, unit_name(st.dbg_act), F_SMALL, C_BLACK);
    draw_text(52, 48, ab == NO_ABIL ? "Attack" : ABIL_NAME(ab), F_SMALL, C_BLACK);
    draw_text(120, 30, u->team == TEAM_ENEMY ? "enemy" : u->team == TEAM_GUEST ? "guest" : "ally",
              F_SMALL, u->hp ? C_BLACK : C_DGRAY);
    draw_text(4, 70, "Its MP is filled, its reach opens.", F_SMALL, C_BLACK);
    draw_text(4, 93, "<>:pick  ENTER:aim  ESC:back", F_SMALL, C_BLACK);
}

static void debug_skip(void)
{
    u8 i; Unit *u = st.unit;
    for (i = 0; i < NUNIT; i++, u++) if (u->team == TEAM_ENEMY) u->hp = 0;
    st.config = 0; st.ai = AI_OFF; st.mode = M_CLOCK; W->hold = W->frz = 0;
}

#ifdef FFT_SURFACE                               // ...and Surface: a water or terrain effect forced
#define DEBUG_ROWS 5                             // (surface.inc reads st.dbg_surf, st.dbg_zone)
#include "surface_ids.h"
#endif
#ifndef DEBUG_ROWS
#define DEBUG_ROWS 4                             // God mode, Fast AI, Cast action, Skip this fight
#endif
static u8 debug_config(void)
{
    if (st.config == 4) return debug_cast_keys();
    if (st.config == 3) {                        // "Skip this fight?": No unless Yes is picked
        if (input_pressed(K_UP | K_DOWN)) st.config_row ^= 1;
        if (input_pressed(K_A | K_ENTER) && st.config_row) debug_skip();
        else if (input_pressed(K_A | K_ENTER | K_ESC | K_B)) { st.config = 2; st.config_row = 3; }
        return 1;
    }
    if (input_pressed(K_ESC | K_B | K_MODE | K_CATALOG)) { st.config = 0; W->hold = W->frz = 0; return 1; }
    if (input_pressed(K_DOWN)) st.config_row = st.config_row < DEBUG_ROWS - 1 ? st.config_row + 1 : 0;
    else if (input_pressed(K_UP)) st.config_row = st.config_row ? st.config_row - 1 : DEBUG_ROWS - 1;
    if (st.config_row < 2) { if (input_pressed(K_A | K_ENTER | K_LEFT | K_RIGHT)) st.dbg ^= (u8)(1 << st.config_row); }
#ifdef FFT_SURFACE
    else if (st.config_row == 4) {               // the effect, 0: the map's own
        if (input_pressed(K_LEFT | K_RIGHT))
            st.dbg_surf = (u8)((st.dbg_surf + (input_pressed(K_RIGHT) ? 1 : SURF_COUNT)) % (SURF_COUNT + 1));
    }
#endif
    else if (input_pressed(K_A | K_ENTER)) {
        if (st.config_row == 2) { st.config = 4; st.config_row = 0; st.dbg_act = st.act; st.dbg_row = 0; }
        else { st.config = 3; st.config_row = 0; }
    }
    return 1;
}

static void debug_draw(void)
{
    u8 row, y;                                   // (no pointer table: module images have no relocations)
    if (st.config == 4) { debug_cast_draw(); return; }
    draw_rect(0, 0, RT_W, RT_H, C_WHITE);
    draw_text(4, 1, "DEBUG", F_MEDIUM, C_BLACK);
    for (row = 0; row < DEBUG_ROWS; row++) {
        y = (u8)(DEBUG_ROWS > 4 ? 20 + 14 * row : 24 + 17 * row);
        if (row == (st.config == 3 ? 3 : st.config_row)) { draw_rect(3, y - 3, 154, 12, C_BLACK); draw_rect(4, y - 2, 152, 10, C_LGRAY); }
        draw_text(8, y, row == 0 ? "God mode" : row == 1 ? "Fast AI" : row == 2 ? "Cast action" :
                  row == 3 ? "Skip this fight" : "Surface", F_SMALL, C_BLACK);
        if (row < 2) draw_text(120, y, st.dbg & (1 << row) ? "On" : "Off", F_SMALL, C_BLACK);
#ifdef FFT_SURFACE
        if (row == 4) {                          // its order in the catalogue (SURF_LABELS); the zone
            char n[4];                           // is fftmem.py's (st.dbg_zone)
            n[put_n(n, 0, st.dbg_surf)] = 0;
            draw_text(120, y, n, F_SMALL, C_BLACK);
        }
#endif
    }
    if (st.config == 3) {                        // the question, its hand on No or Yes
        draw_rect(30, 34, 100, 34, C_BLACK); draw_rect(31, 35, 98, 32, C_WHITE);
        draw_text(36, 38, "Skip this fight?", F_SMALL, C_BLACK);
        draw_text(50, 48, "No", F_SMALL, C_BLACK); draw_text(50, 57, "Yes", F_SMALL, C_BLACK);
        draw_text(42, 48 + 9 * st.config_row, ">", F_SMALL, C_BLACK);
    }
    draw_text(4, 93, "ENTER:toggle  ESC:back", F_SMALL, C_BLACK);
}

// God mode, just before a blow or an area lands (resident hook at ACT_HIT): the allied side's
// (player and guests: Agrias, Delita...) damaging blows kill enemies; enemy actions and any
// damage (friendly fire included) on the allied side miss. The ordinary commit then applies
// them (KO, rewards, reactions unchanged). Covers single blows and area batches (W->cast);
// deferred weapon panel/line victims are not rewritten.
static void debug_hit(void)
{
    u8 i, actor = W->cast.phase == CAST_BATCH_READY ? W->cast.actor : st.atk;
    u8 mine = st.unit[actor].team != TEAM_ENEMY;
    if (W->cast.phase == CAST_BATCH_READY) {
        for (i = 0; i < NUNIT; i++) if (W->cast.mask & (1U << i)) {
            CastVictim *v = &W->cast.victim[i];
            if (st.unit[i].team != TEAM_ENEMY && (!mine || v->effect == AB_DAMAGE)) v->hit = 0;
            else if (st.unit[i].team == TEAM_ENEMY && mine && v->effect == AB_DAMAGE) { v->hit = 1; v->amount = 999; }
        }
        return;
    }
    if (st.unit[st.tgt].team != TEAM_ENEMY && (!mine || (st.effect_kind & EFFECT_KIND_MASK) == AB_DAMAGE)) st.hit = 0;
    else if (st.unit[st.tgt].team == TEAM_ENEMY && mine && (st.effect_kind & EFFECT_KIND_MASK) == AB_DAMAGE) { st.hit = 1; st.dmg = 999; }
}
#ifndef FFT_MODULES
void debug_hit_direct(void){debug_hit();}   // builds without modules call it from the resident
#endif
