// Presentation preferences: no tactical state or time advances while this menu is open.
#if defined(FFT_CONFIG) && !defined(FFT_FIXED)
#error FFT_CONFIG requires fixed inspection.
#endif
#ifdef FFT_TURN_TEXTURE
#error Textured rotations were retired from the configuration build to save archive space.
#endif

enum {
#ifdef FFT_REACH_CONTOUR
    CONFIG_MOVE,
#endif
#ifdef FFT_CHAPTER
#ifdef FFT_EDGE_WIDTH_REVIEW
    CONFIG_EDGE,
#endif
    CONFIG_OVER,
#ifdef FFT_STATUS_PICTO
    CONFIG_PICTO,
#endif
#ifdef FFT_FX_BAKED
    CONFIG_FX,
#endif
    CONFIG_CYCLE,
    CONFIG_CAMERA,                 // the AI's turns turn the view: dynamic (the default: actions and walks),
                                   // actions only (fft.h CAM_NO_MOVE), or still (SCENERY_CAM_STILL)
    CONFIG_FACE,                   // moved and acted: the facing opens by itself (the default), or the menu
    // the surface effects drawn at battle entry (surface_pick.inc): forced from here
    CONFIG_WEATHER, CONFIG_DESIGN, CONFIG_SCROLL, CONFIG_MOMENT,
    // read-only: how many effects this battle shows; ENTER lists them (CONFIG_LIST)
    CONFIG_SHOWN,
#endif
#ifdef FFT_CONFIG
    CONFIG_ZOOM, CONFIG_MESH,
#endif
    CONFIG_ROWS
};
// Twelve rows: 7 pixels apart under the title, a 9-pixel bar (the Facing row, 2027-01-01)
#define CONFIG_TIGHT (CONFIG_ROWS > 10)
#ifdef FFT_CHAPTER
// The surface effects' four rows (CONFIG_WEATHER + k): Weather in fx_opt bits 0-3 (9 values),
// Design in scenery bits 5-7 (8), Scroll in fx_opt bits 4-5 (3), Moment in fx_opt bits 6-7 (3:
// auto, day, night; surface_pick.inc); their labels from 16, 25, 33, 36.
// One table, not four cases: the zone holds this module (make zone-check).
#define CONFIG_FX_ROWS 4
static const u8 config_fx_sh[CONFIG_FX_ROWS] = { 0, SCENERY_DESIGN_SHIFT, 4, 6 },
    config_fx_m[CONFIG_FX_ROWS] = { 15, 7, 3, 3 }, config_fx_n[CONFIG_FX_ROWS] = { 9, 8, 3, 3 },
    config_fx_lab[CONFIG_FX_ROWS] = { 16, 25, 33, 36 };
#define CONFIG_FX_P(k) ((k) == 1 ? &st.scenery : &st.fx_opt)
static u8 config_fx(u8 k)
{
    return (u8)(*CONFIG_FX_P(k) >> config_fx_sh[k] & config_fx_m[k]);
}
// The effects this battle shows (user 2026-12-17, 3DS report b4c9d6a4): MOD_SURF's set in
// Work surf_seen (surface.inc surf_note), the original's rain counted; the full-screen list is
// st.config CONFIG_LIST (the DEBUG pages are 2-4)
#define CONFIG_LIST 5
#ifndef SURF_NAMES_AT
#include "surface_ids.h"
#endif
static u8 config_shown(void)
{
    const u8 *s = W ? W->surf_seen : RT_NULL;
    return s && (s[2] & 0x80) ? (u8)(s[0] + (s[2] & 1)) : 0;
}
#endif

// The hidden DEBUG page's "Cast action" (debug_battle.inc): the page names the unit and the
// entry, and answers DEBUG_CAST; the turn and the reach are done HERE, because `aim` belongs to
// the core (MOD_MOVEMENT) and MOD_CONFIG cannot call it. A unit of any team may be handed the turn:
// the clock then ends on it, as it would have on its own turn.
#define DEBUG_CAST 2
#ifdef FFT_CHAPTER
#if !defined(FFT_MODULES)     // one piece, or MOD_CONFIG's image (2026-12-14: out of the resident)
#ifndef FXI_ENTRY
#define FXI_ENTRY 12                    // fx_bank.h: an index entry's bytes
#endif
// Entry k of a unit's debug action list: Attack, its command's abilities, its Secondary's,
// and then EVERY ability the effect index names. That tail is what makes the page useful for
// the effects: Orbonne's eleven units know ONE Sword Art between them, so the other ten banks
// could not be put on screen at all. An ability nobody learned casts all the same -- the page
// skips `can_use` on purpose, and `skill_range` reads the ability table, not what the unit
// learned. `ffex` is the core's (fx_bank.h): MOD_CONFIG reads it through `fx_index` (ModCtx);
// an ability that is both learned and indexed simply appears twice.
static u16 debug_action(u8 who, u8 k, u8 *count)
{
    u8 n1 = (u8)known(who, 255), n2 = (u8)known2(who, 255), n3 = 0;
#if defined(FFT_FX_BAKED) || defined(FFT_MODULE)
    u16 nfx = 0;
#ifdef FFT_MODULE
    const u8 *e = M.fx_index ? M.fx_index(&nfx) : RT_NULL;
#else
    const u8 *e = fx_index(&nfx);
#endif
    n3 = (u8)nfx;
#endif
    *count = (u8)(1 + n1 + n2 + n3);
    if (!k) return NO_ABIL;                      // Attack: the weapon, the menu's first entry
    k--;
    if (k < n1) return known(who, k);
    k = (u8)(k - n1);
    if (k < n2) return known2(who, k);
#if defined(FFT_FX_BAKED) || defined(FFT_MODULE)
    k = (u8)(k - n2);
    if (e && k < n3) { const u8 *r = e + (u16)FXI_ENTRY * k; return (u16)((u16)r[0] << 8 | r[1]); }
#endif
    return NO_ABIL;
}

#endif
#if MOD_CORE
static void debug_cast_begin(void)
{
    Unit *u = &st.unit[st.dbg_act];
    st.act = st.sel = st.dbg_act;
    st.ai = AI_OFF; st.ai_t = 0; st.moved = st.acted = 0;
    st.menu = MN_MOVE; st.sub = st.skill = st.skill2 = 0;
    u->mp = u->max_mp;                 // the one refusal a cast asked for by hand must not hit
    if (W) { W->ai_k = 0; W->frz = W->frz_n = W->frz_h = 0; W->hold = 0; }
    cursor_place(UNIT_CELL(u));
    aim(st.dbg_abil);
    hl_seq++;
}
#endif
#endif   // FFT_CHAPTER


#ifdef FFT_MODULES
// Avoid loading a module on ordinary game frames; the chapter core is near64K.
static u8 config_update(void)
{
    u8 r;
#ifdef FFT_CHAPTER
    // [MODE]'s help in the turn menus (menu_help.inc, in MOD_TURN): asked on [MODE], and on
    // every frame it is shown -- MOD_TURN is then in the zone anyway, it draws the strip.
    if (W && (W->help || input_pressed(K_MODE)) && mod_call(MOD_TURN, 8, 0)) return 1;
#endif
    if (!st.config && !input_pressed(K_MODE|K_CATALOG
#ifdef FFT_CHAPTER
                                     |K_C           // [diamond] held: another unit's reach, below
#endif
                                     )
#ifdef FFT_CHAPTER
        && !input_released(K_C)                      // ... until it is let go
#endif
        ) return 0;
    r = (u8)mod_call(MOD_CONFIG,2,0);
#ifdef FFT_CHAPTER
    if (r == DEBUG_CAST) { debug_cast_begin(); return 1; }
#endif
    return r;
}
static void config_draw(void)
{
    mod_call(MOD_CONFIG,3,0);
}
#else
#ifdef FFT_CHAPTER
#include "debug_battle.inc"
#endif
static u8 config_update(void)
{
    if (!W) return 0;
#ifdef FFT_CHAPTER
#if MOD_CORE
    if (help_key()) return 1;                  // menu_help.inc; with modules MOD_TURN's, from the gate
#endif
    // [diamond] looking around: the Move reach of the living unit under the cursor, as the
    // source's free cursor shows it (battle_state_handle_default_state, CROSS); [shift] goes
    // back to the turn menu, and make_path_cell walks the active unit only. In SCREENS, behind
    // the resident's key test above: the resident pays nothing, and SCREENS stays under the
    // execution zone (9,534 of MOD_ZONE's 9,540; a [diamond]-closes branch did not fit).
    if (!st.config && input_pressed(K_C) && !st.ai && !st.turn && st.mode == M_BROWSE) {
        u8 o;
        for (o = 0; o < NUNIT && (UNIT_CELL(&st.unit[o]) != CURSOR_CELL || !st.unit[o].hp || o == st.act); o++) {}
        if (o < NUNIT) { st.sel = o; st.mode = M_TARGET; W->reach_wait = o + 1; W->reach_go = 0; hl_seq++; return 1; }
    }
    // ... shown while [diamond] is held: letting it go hides it, the cursor where it was
    // (3DS report KCK_03, the user's own rule).
    if (!st.config && input_released(K_C) && st.mode == M_TARGET && st.sel != st.act) {
        st.mode = M_BROWSE; st.sel = st.act; W->reach_wait = 0; hl_seq++; return 1;
    }
#endif
    if (st.config) {
#ifdef FFT_CHAPTER
        if (st.config == CONFIG_LIST) {           // the list: any of these keys back to the Settings
            if (input_pressed(K_A | K_ENTER | K_ESC | K_B | K_CATALOG | K_MODE)) st.config = 1;
            return 1;
        }
        if (st.config >= 2) {
            u8 r = debug_config();
#if MOD_CORE
            if (r == DEBUG_CAST) { debug_cast_begin(); return 1; }
#endif
            return r;                  // in SCREENS: the resident's wrapper above opens the reach
        }
        if (input_pressed(K_D)) { st.config = 2; st.config_row = 0; return 1; }   // hidden: [alpha]
#endif
        if (input_pressed(K_CATALOG | K_ESC | K_B
#ifdef FFT_CHAPTER
                          | K_MODE
#endif
                         )) {
            st.config = 0; W->hold = W->frz = 0;
            return 1;                       // consume close, including CATALOG's legacy APPS
        }
#if defined(FFT_CONFIG) || defined(FFT_CHAPTER)
        if (input_pressed(K_DOWN)) {
            if(++st.config_row==CONFIG_ROWS)st.config_row=0;
        }else if(input_pressed(K_UP))st.config_row=st.config_row ? st.config_row-1 : CONFIG_ROWS-1;
#endif
        if (input_pressed(K_A | K_ENTER | K_LEFT | K_RIGHT)) {
#ifdef FFT_CHAPTER
#ifdef FFT_EDGE_WIDTH_REVIEW
            if(st.config_row==CONFIG_EDGE && (st.scenery&2)) {
                st.scenery^=1;scene_rot=vbuf_rot=255;W->bg_ok=0;hl_seq++;
            }else
#endif
            // the tiles the scenery hides: the Move's dots inverted (the default), whole, or every
            // marker over the scenery (st.over); RIGHT/ENTER forward, LEFT back
            if(st.config_row==CONFIG_OVER){
                u8 v=st.over ? 2 : st.scenery&SCENERY_HIDDEN_WHOLE ? 1 : 0;
                v=input_pressed(K_LEFT) ? (u8)(v ? v-1 : 2) : (u8)(v<2 ? v+1 : 0);
                st.over=(u8)(v==2);
                st.scenery=(u8)((st.scenery&~SCENERY_HIDDEN_WHOLE)|(v==1 ? SCENERY_HIDDEN_WHOLE : 0));
                hl_seq++;
            }
#ifdef FFT_STATUS_PICTO
            if(st.config_row==CONFIG_PICTO){st.scenery^=SCENERY_NO_PICTO;hl_seq++;}
#endif
#ifdef FFT_FX_BAKED
            // The decoded effects off, and the battle plays its ordinary action:
            // `fx_baked_for` reads the bit and leaves every bank shut, so
            // `fx_washes()` falls back to what a build with no `ffex` does.
            if(st.config_row==CONFIG_FX){st.scenery^=SCENERY_NO_FX;hl_seq++;}
#endif
            if(st.config_row==CONFIG_CYCLE)st.scenery^=SCENERY_CYCLE_LIVE;   // kept by a won battle's save
            if(st.config_row==CONFIG_FACE)st.dbg^=FACE_BY_HAND;
            // dynamic -> actions only -> still, LEFT back; the save keeps it (save.inc)
            if(st.config_row==CONFIG_CAMERA){
                u8 v=st.scenery&SCENERY_CAM_STILL ? 2 : st.dbg&CAM_NO_MOVE ? 1 : 0;
                v=input_pressed(K_LEFT) ? (u8)(v ? v-1 : 2) : (u8)(v<2 ? v+1 : 0);
                st.scenery=(u8)((st.scenery&~SCENERY_CAM_STILL)|(v==2 ? SCENERY_CAM_STILL : 0));
                st.dbg=(u8)((st.dbg&~CAM_NO_MOVE)|(v==1 ? CAM_NO_MOVE : 0));
            }
            if(st.config_row==CONFIG_SHOWN){if(input_pressed(K_A|K_ENTER))st.config=CONFIG_LIST;return 1;}
            // Weather (auto, or one of fxpick WEATHERS), Design (a new draw, the map's own, a
            // fixed one), Scroll (all, scroll OK, OK or degraded), Moment (auto, day, night):
            // RIGHT/ENTER forward, LEFT back; the battle draws again at once (SURF_KEY), a won
            // battle's save keeps them
            {
                u8 k=(u8)(st.config_row-CONFIG_WEATHER),v,n;
                if(k<CONFIG_FX_ROWS){
                    u8 *p=CONFIG_FX_P(k);
                    v=config_fx(k);n=config_fx_n[k];
                    v=input_pressed(K_LEFT) ? (u8)(v ? v-1 : n-1) : (u8)(v+1<n ? v+1 : 0);
                    *p=(u8)((*p&~(config_fx_m[k]<<config_fx_sh[k]))|v<<config_fx_sh[k]);
                }
            }
#endif
#ifdef FFT_REACH_CONTOUR
            if(st.config_row==CONFIG_MOVE){
                // full tiles -> contour (when its masks exist) -> dots, LEFT the other way
                u8 s=st.reach_contour;
                do s=input_pressed(K_LEFT) ? (u8)(s ? s-1 : REACH_DOTS) : (u8)(s<REACH_DOTS ? s+1 : 0);
                while(s==1&&!contour_gfx);
                st.reach_contour=s;hl_seq++;
            }
#endif
#ifdef FFT_CONFIG
            if(st.config_row==CONFIG_ZOOM){
                st.pzoom ^= 1;
                if (st.perspective) {
                    st.pdist = st.pzoom ? 80 : 40; st.ppitch = st.pzoom ? 6 : 1;
                }
                pvalid=0;
            }else if(st.config_row==CONFIG_MESH){st.pwire^=1;pvalid=0;}
#endif
        }
        return 1;
    }
    if (input_pressed(K_CATALOG
#ifdef FFT_CHAPTER
                      | K_MODE
#endif
                     )) {
        if (!st.ai && !st.banner && !st.morph_mask && !st.turn && st.want == 0xFF
#ifdef FFT_CONFIG
            && !st.ptrans
#endif
#ifdef FFT_CINEMA
            && !st.cphase
#endif
            && st.mode != M_ACT && st.mode != M_WALK && st.mode != M_END) {
            st.config = 1; st.config_row = 0;
#if defined(FFT_CHAPTER) && defined(FFT_EDGE_WIDTH_REVIEW)
            st.scenery=(st.scenery&1)|(views[0]&&RD16(views[0],2) ? 2 : 0);
#endif
            return 1;
        }
        rt_keys &= ~K_APPS;                 // a blocked CATALOG must not open the turn list
    }
    return 0;
}

static void __attribute__((noinline)) config_line(u8 y,const char *t){draw_text(8,y,t,F_SMALL,C_BLACK);}
static void config_draw(void)
{
#ifndef FFT_CONFIG
    // Compact chapter settings; strings live in the existing shared archive tail.
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define chapter_ui CONTOUR_REF_chapter_ui
#else
    static const char chapter_ui[50][24]={"SETTINGS","Move: full tiles","Move: contour","ENTER:toggle  ESC:back",
        "Edges: 1px","Edges: 2px","Edges: unavailable","Hidden tiles: inverted","Tiles: over scenery",
        "Status icons: shown","Status icons: hidden","Effects: decoded","Effects: plain",
        "F2/F4: every unit","F2/F4: living units","Move: dots",
        "Weather: auto","Weather: clear","Weather: sun","Weather: cloud","Weather: rain",
        "Weather: storm","Weather: fog","Weather: wind","Weather: snow",
        "Design: new each battle","Design: the map's own","Design: fixed 1","Design: fixed 2",
        "Design: fixed 3","Design: fixed 4","Design: fixed 5","Design: fixed 6",
        "Scroll: all effects","Scroll: smooth only","Scroll: smooth, light",
        "Moment: auto","Moment: day","Moment: night","Hidden tiles: whole",
        "Effects shown:","EFFECTS SHOWN","ESC:back","Original rain","No effect",
        "Camera: dynamic","Camera: still","Camera: actions only",
        "Facing: automatic","Facing: from the menu"};
#endif
#ifdef FFT_CHAPTER
    if (st.config == CONFIG_LIST) {              // one line per effect shown, the Studio's names
        const u8 *s = W ? W->surf_seen : RT_NULL, *f;
        const char *nm = RT_NULL;
        u8 i, y = 14;
        draw_rect(0,0,RT_W,RT_H,C_WHITE);
        draw_text(4,1,chapter_ui[41],F_MEDIUM,C_BLACK);
        if (s && (s[2] & 0x80)) {
            if ((f = rt_file("ffsurf1", RT_NULL)) != RT_NULL) nm = (const char *)f + RD16(f, 4) + SURF_NAMES_AT;
            if (s[1] < 8) { config_line(y,chapter_ui[17+s[1]]); y += 7; }   // Weather: ...
            if (s[2] & 2) { config_line(y,chapter_ui[38]); y += 7; }        // Moment: night
            if (s[2] & 1) { config_line(y,chapter_ui[43]); y += 7; }
            for (i = 0; i < s[0] && i < 8; i++) {
                const char *t = nm;
                u8 k = s[3 + i];
                if (t) while (k--) while (*t++) ;
                config_line(y,t ? t : "?"); y += 7;
            }
        }
        if (!config_shown()) config_line(y,chapter_ui[44]);
        draw_text(4,93,chapter_ui[42],F_SMALL,C_BLACK);
        return;
    }
    if (st.config >= 2) { debug_draw(); return; }
#endif
    draw_rect(0,0,RT_W,RT_H,C_WHITE);
    draw_text(4,1,chapter_ui[0],F_MEDIUM,C_BLACK);
    {
        u8 row;
        for(row=0;row<CONFIG_ROWS;row++) {
            u8 label=st.reach_contour==REACH_DOTS ? 15 : st.reach_contour ? 2 : 1,
               y=CONFIG_TIGHT ? 11+7*row : CONFIG_ROWS>8 ? 12+9*row : CONFIG_ROWS>5 ? 13+10*row : 28+(CONFIG_ROWS>4?14:18)*row;   // nine rows fit above the footer at 9 pixels
#ifdef FFT_EDGE_WIDTH_REVIEW
            if(row==CONFIG_EDGE)label=(st.scenery&2) ? 4+(st.scenery&1) : 6;
#endif
            if(row==CONFIG_OVER)label=st.over ? 8 : st.scenery&SCENERY_HIDDEN_WHOLE ? 39 : 7;
#ifdef FFT_STATUS_PICTO
            if(row==CONFIG_PICTO)label=(st.scenery&SCENERY_NO_PICTO) ? 10 : 9;
#endif
#ifdef FFT_FX_BAKED
            if(row==CONFIG_FX)label=(st.scenery&SCENERY_NO_FX) ? 12 : 11;
#endif
            if(row==CONFIG_CYCLE)label=(st.scenery&SCENERY_CYCLE_LIVE) ? 14 : 13;
            if(row==CONFIG_CAMERA)label=(st.scenery&SCENERY_CAM_STILL) ? 46 : st.dbg&CAM_NO_MOVE ? 47 : 45;
            if(row==CONFIG_FACE)label=(st.dbg&FACE_BY_HAND) ? 49 : 48;
            if((u8)(row-CONFIG_WEATHER)<CONFIG_FX_ROWS)label=(u8)(config_fx_lab[row-CONFIG_WEATHER]+config_fx((u8)(row-CONFIG_WEATHER)));
#ifdef FFT_CHAPTER
            if(row==CONFIG_SHOWN){                // read-only, inverted: white on black
                char b[24]; const char *l=chapter_ui[40]; u8 j=0,n=config_shown();
                while(l[j]&&j<20){b[j]=l[j];j++;}
                b[j++]=' ';if(n>9)b[j++]=(char)('0'+n/10);b[j++]=(char)('0'+n%10);b[j]=0;
                draw_rect(3,y-3+CONFIG_TIGHT,154,12-3*CONFIG_TIGHT,row==st.config_row ? C_LGRAY : C_WHITE);draw_rect(4,y-2+CONFIG_TIGHT,152,10-3*CONFIG_TIGHT,C_BLACK);
                ui_text(8,y,b,C_WHITE,RT_W);     // (draw_text only ORs: no white)
                continue;
            }
#endif
            if(row==st.config_row){draw_rect(3,y-3+CONFIG_TIGHT,154,12-3*CONFIG_TIGHT,C_BLACK);draw_rect(4,y-2+CONFIG_TIGHT,152,10-3*CONFIG_TIGHT,C_LGRAY);}
            config_line(y,chapter_ui[label]);
        }
    }
#else
    const char *labels[CONFIG_ROWS]; u8 values[CONFIG_ROWS],i,y=38;
#ifdef FFT_CHAPTER
    if (st.config >= 2) { debug_draw(); return; }
#endif
#ifdef FFT_REACH_CONTOUR
    labels[CONFIG_MOVE]=st.reach_contour==REACH_DOTS ? "Move: dots" : !contour_gfx ? "No contours" :
        st.reach_contour ? "Move: contour" : "Move: full tiles";
    values[CONFIG_MOVE]=st.reach_contour;
#endif
#ifdef FFT_CONFIG
    labels[CONFIG_ZOOM]=st.pzoom ? "Wide view" : "Close view";
    labels[CONFIG_MESH]=st.pwire ? "Filled wireframe" : "Textured";
    values[CONFIG_ZOOM]=!st.pzoom;values[CONFIG_MESH]=st.pwire;
#endif
    draw_clear();
    draw_text(4,1,"CONFIGURATION",F_MEDIUM,C_BLACK); draw_rect(3,11,154,1,C_BLACK);
#ifdef FFT_REACH_CONTOUR
    draw_text(5,18,"NORMAL VIEW",F_SMALL,C_BLACK);
    y=30;
#else
    draw_text(5,18,"PERSPECTIVE VIEW",F_SMALL,C_BLACK);
#endif
    for(i=0;i<CONFIG_ROWS;i++){
#if defined(FFT_CONFIG) && defined(FFT_REACH_CONTOUR)
        if(i==CONFIG_ZOOM){draw_text(5,47,"PERSPECTIVE VIEW",F_SMALL,C_BLACK);y=59;}
#endif
        if(st.config_row==i){
            draw_rect(3,y-3,154,12,C_BLACK); draw_rect(4,y-2,152,10,C_LGRAY);
        }
        draw_rect(7,y-1,7,7,C_BLACK); draw_rect(8,y,5,5,C_WHITE);
        if(values[i])config_line(y,"x");
        draw_text(21,y,labels[i],F_SMALL,C_BLACK);
#ifdef FFT_REACH_CONTOUR
        y+=18;
#else
        y+=21;
#endif
    }
#endif
#ifndef FFT_CONFIG
    if(!CONFIG_TIGHT)draw_text(4,93,chapter_ui[3],F_SMALL,C_BLACK);   // twelve rows leave it no room
#else
    draw_text(4,93,"ENTER:toggle  ESC:back",F_SMALL,C_BLACK);
#endif
}
#endif
