// A BATTLE'S COLD LOAD, MOD_SCENARIO's image (2026-12-14): what game_scenario did in the resident
// before the turns start -- chapter_load (the chapter's banks, sizes, Work and terrain graph) and
// the door's party, monsters and objective. ~2 KB the resident no longer carries.
//
// It writes the resident's own names, so each is reached through the table the core hands over
// (ScenRefs, module.h): the macros below turn the original source's names into those cells.
// It runs from the view buffer, not the zone, since it calls RESOURCES, PARTY and NATURE there;
// the core's door (scen_call, fft.c) composes the view and the scene again afterwards.
#include "campaign/luck.h"
#define SR (M.scen_refs)
#undef W
#undef igfx
#undef ugfx
#undef cdesc
#undef contour_gfx
#undef encounter_units
#undef map_w
#undef map_h
#undef map_n
#undef sc_h
#undef sc_top
#undef sc_bytes
#undef sc_plane
#undef unit_defs
#undef map_tiles
#undef acache
#undef cgfx
#undef vbuf
#undef ko_gfx
#undef body_gfx
#undef abank
#undef mod_call
#undef mod_context
#undef resource_file
#undef navbuf
#undef nav_capacity
// RESOURCES 10's answer, copied into the resident's names (before the macros below: the
// context's members carry the same names)
static void scen_adopt(const ModCtx *m)
{
    const ScenRefs *r=SR;
    *r->contour_gfx=m->contour_gfx; *r->ugfx=m->chapter_ugfx; *r->cdesc=m->cdesc; *r->igfx=m->igfx;
    *r->encounter_units=m->unit_count; *r->map_w=m->map_w; *r->map_h=m->map_h; *r->map_n=m->map_n;
    *r->sc_h=m->sc_h; *r->sc_top=m->sc_top; *r->sc_bytes=m->sc_bytes; *r->sc_plane=m->sc_plane;
    *r->unit_defs=m->unit_defs; *r->map_tiles=m->map_tiles;
}
#define W (*SR->w)
#define igfx (*SR->igfx)
#define ugfx (*SR->ugfx)
#define cdesc (*SR->cdesc)
#define contour_gfx (*SR->contour_gfx)
#define encounter_units (*SR->encounter_units)
#define map_w (*SR->map_w)
#define map_h (*SR->map_h)
#define map_n (*SR->map_n)
#define sc_h (*SR->sc_h)
#define sc_top (*SR->sc_top)
#define sc_bytes (*SR->sc_bytes)
#define sc_plane (*SR->sc_plane)
#define unit_defs (*SR->unit_defs)
#define map_tiles (*SR->map_tiles)
#define acache (*SR->acache)
#define cgfx (*SR->cgfx)
#define vbuf (*SR->vbuf)
#define ko_gfx (*SR->ko_gfx)
#define body_gfx (SR->body_gfx)
#define abank (SR->abank)
#define sbuf (*SR->sbuf)
#define scene_capacity (*SR->scene_capacity)
#define scene_shifts (*SR->scene_shifts)
#define chapter_now (*SR->chapter_now)
#define story_after (*SR->story_after)
#define mod_id (*SR->mod_id)
#define scene_l (*SR->scene_l)
#define scene_d (*SR->scene_d)
#define mod_call(id, op, a) SR->mod_call((id), (op), (a))
#define mod_context(id) ((ModCtx *)SR->mod_context(id))
#define resource_file(name, size) SR->resource_file((name), (size))
#define navbuf (*SR->navbuf)
#define nav_capacity (*SR->nav_capacity)
#include "nav_reserve.inc"

static u8 scen_chapter(u8 c)
{
    u16 i;
    const u8 *surface;
    SceneBuffer request;request.slot=&sbuf;request.capacity=&scene_capacity;request.shifts=&scene_shifts;
    W = RT_NULL; igfx = RT_NULL; chapter_now = 0; encounter_units = 0; contour_gfx = RT_NULL;ko_gfx=RT_NULL;memset(body_gfx,0,MB_FILES*sizeof *body_gfx);
    scene_l=scene_d=RT_NULL;
    if (!vbuf || !acache || !cgfx) return 0;
    // A cold load resets transient inputs; the image adopts the reset names above.
    mod_id=0; // cdesc/igfx change; never reuse the previous chapter's binding
    mod_call(MOD_RESOURCES,255,0);mod_context(MOD_RESOURCES)->scene_request=&request;
    i=mod_call(MOD_RESOURCES,10,c);
    scen_adopt(mod_context(MOD_RESOURCES));
    if(!i){igfx=RT_NULL;return 0;}
    {u16 size;ko_gfx=resource_file("ffko",&size);
     if(ko_gfx&&!monster_ko_valid(ko_gfx,size)){ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}
     {char name[5];u8 b;                  // ffmb, ffmc, ffmd, then the gestures' ffme
      name[0]=name[1]='f';name[2]='m';name[4]=0;
      for(b=0;b<MB_FILES;b++){
          name[3]=(char)('b'+b);
          body_gfx[b]=resource_file(name,&size);
          if(body_gfx[b]){
              ModCtx *ctx;
              // checked here, not in PARTY: a bigger PARTY would grow every battle's zone
              if(b==MB_BANKS){if(monster_gesture_valid(body_gfx[b],size))continue;goto bad;}
              mod_call(MOD_PARTY,255,0);ctx=mod_context(MOD_PARTY);
              ctx->art_bank=body_gfx[b];ctx->art_size=size;
              if(mod_call(MOD_PARTY,16,0))continue;
          bad:memset(body_gfx,0,MB_FILES*sizeof *body_gfx);ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}}}}
#ifdef FFT_ACTOR_BANK
    if(ko_gfx){u16 k;u32 total=0;
        for(k=0;k<ACTOR_BANKS&&abank[k];k++)total+=RD16(abank[k],0);
        if(total>=32768U-256){ko_gfx=RT_NULL;igfx=RT_NULL;return 0;}}
#endif
    surface=cdesc+i;
    W = (Work *)(sbuf + scene_capacity);
    memset(W, 0, sizeof(Work) + (u16)scene_shifts * sizeof(BodyShift));
    W->bshift = (BodyShift *)(W + 1); W->bshift_n = scene_shifts;
    if(!nav_reserve(MAP_N,2)){W=RT_NULL;igfx=RT_NULL;encounter_units=0;return 0;}
    W->surface=surface+SURFACE_HEADER;
    W->surface_flags=surface[3]=='2'?SURFACE_TERRAIN:0;
    mod_id=0;mod_call(MOD_RESOURCES,255,0);mod_context(MOD_RESOURCES)->chapter_story_after=&story_after;
    mod_call(MOD_RESOURCES,20,0);         // rebinds to this chapter's Work/map first
    mod_call(MOD_MOVEMENT,9,0);           // movement_profile()
    {ModCtx *c;mod_call(MOD_MOVEMENT,255,0);c=mod_context(MOD_MOVEMENT);   // edges(3): Gariland's
     c->cast_ability=3;mod_call(MOD_MOVEMENT,0,255);}                     // units all have Jump 3
    scene_l = sbuf; scene_d = sbuf + SC_PLANE;
    mod_id = 0;                                // the modules' context: this chapter's
    chapter_now = (u8)(c + 1);
    return 1;
}

#include "job_bodies.inc"
#include "unit_traits.inc"
#include "campaign/save.h"
#include "field_battle.inc"
#include "unit_extra.inc"
#include "names_apart.inc"
// the chapter's guests and objective (objective_bind; the opening's too): 0 when it has none
static u8 scen_objective(void)
{
    u8 ok=(u8)mod_call(MOD_RESOURCES,16,(u8)(chapter_now-1));
    if(ok&2)mod_call(MOD_PARTY,15,0);
    st.weather=calendar_weather();           // rain, storm: Fire, Lightning, bows, marshes (weather_rules.h)
    unit_extra();job_bodies();battle_traits();
    if(ok)ok=(u8)mod_call(MOD_RESOURCES,15,(u8)(chapter_now-1));
    if(!ok){W=RT_NULL;igfx=RT_NULL;}
    return ok;
}

// the door's party (PARTY 13: 1 when the player places the units), its monsters, its objective
static u8 scen_party(u8 n)
{
    const UnitDef *source=unit_defs;UnitDef defs[UNIT_CAPACITY];const u8 *who[FIELD_MAX];
    u8 manual,road=ROAD_BATTLE!=0,drawn=road||(CD(PARTY)&16);
    if(drawn){mod_call(MOD_PARTY,11,0);if(road)field_draw(defs,who);else party_levels(defs);unit_defs=defs;mod_id=0;}   // (11: the save read)
    manual=(u8)mod_call(MOD_PARTY,13,n);
    if(CD(PARTY)&2||STAGED)names_apart();
    if(drawn){unit_defs=source;mod_id=0;if(road)field_done(who);}
    if(W->nature_units)mod_call(MOD_NATURE,1,0);
    return scen_objective()?manual:0xFF;
}

// THE OPENING'S LAUNCH (opening/opening_launch.inc): the resident's names it calls, through the
// table; the banner and the beats are modules of the zone, called as the resident does.
#define turn_start() SR->turn_start()
#define turn_end(m, a) SR->turn_end((m), (a))
#define unit_frame(r, i) SR->unit_frame((r), (i))
#define cam_target(x, y) SR->cam_target((x), (y))
#define actor_reset() SR->actor_reset()
#define save_view_find() SR->save_view_find()
#define rand_seed(v) SR->rand_seed(v)
#define objective_bind() scen_objective()
#define bn_start(k) mod_call(MOD_PARTY, 7, (k))
#include "camera_clamp.h"
static void opening_battle(u8 direct);
static void map_start(u8 after)                 // the resident's, with the launch called here: a
{                                               // scen_call from inside this image would copy it
    mod_call(MOD_BEATS, 2, after);              // over itself
    if (W->f2f_on & 0x80) mod_call(MOD_STAGE, 0, 0);   // map_framing: the sky's fall, who comes in later hidden
    if (st.open_stage == OPEN_BEGIN) opening_battle(0);
}
#include "opening/opening_launch.inc"

// THE BATTLE'S LAUNCH (game_scenario, fft.c: its chapter-and-modules path, moved 2026-12-15):
// n = chapter * 100 + door, read from the resident (an entry takes a byte)
static void scen_launch(u16 n)
{
    u8 manual;
    u8 c = (u8)(n < 100 ? FFT_DEFAULT_CHAPTER : n / 100 - 1);   // the chapter, then its door
    if(W){memset(&W->mime,0,sizeof W->mime);W->move_post=W->move_owner=W->trap_message=W->ai_memo=0;}
    n %= 100;
    if (chapter_now != c + 1 && !scen_chapter(c)) return;
    if (CD(START)) {                            // a story start: beats before the battle
        opening_start(n);
#ifdef FFT_CONTOUR_DEFAULT
        st.reach_contour=1; // isolated benchmark control, ordinary battles default to full tiles
#endif
        return;
    }
    if (!W) return;
#ifdef FFT_ACTOR_BANK
    actor_reset();                              // every actor decoded again, at once
#endif
    {   // a new draw each battle; the tests: fixed; a check's fixed draw: the archived variable
        // fftseed's first word (ti3ds_ram.py SEED: fluidity and ram-check play the same rolls
        // whatever the packages' sizes do to the clock; absent on a player's calculator)
        const u16 *f = (const u16 *)rt_file("fftseed", RT_NULL);
        rt_seed = n ? n : f ? *f : (u16)(SR->rt_ticks() + luck_clock());
    }
    rand_seed(rt_seed);
    save_view_find();manual=scen_party((u8)n);  // the party, monsters and objective
    if(manual==0xFF)return;
#ifdef FFT_CONTOUR_DEFAULT
    st.reach_contour=1;
#endif
    if(manual){cam_target(&st.camx,&st.camy);map_start(0);return;}
    st.cue=0xFE;                                // a test door: no line in the battle's middle (map_cue.inc)
    turn_start();
    while (n && n != 16 && !st.end && st.act != U_RAMZA) turn_end(0, 0); // terminal doors cannot wait for Ramza
    if(st.end)return;                           // do not overwrite the terminal mode with a test door
    mod_call(MOD_PARTY,14,(u8)n);
    if (!n) bn_start(BN_START);                 // a battle: its objective first
    cam_target(&st.camx, &st.camy);
    hl_seq++;
}

// 1: chapter_load(a); 2: door a's party, monsters and objective (0xFF: no); 3: objective_bind;
// 4: opening_start(a); 5: opening_battle(a); 6: game_scenario(*scen_n)
u16 mod_entry(u8 op, u8 a)
{
    if (op == 6) { scen_launch(*SR->scen_n); return 0; }
    if (op == 4) { opening_start(a); return 0; }
    if (op == 5) { opening_battle(a); return 0; }
    return op == 1 ? scen_chapter(a) : op == 2 ? scen_party(a) : scen_objective();
}
