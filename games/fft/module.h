// Battle-engine modules (campaign/ENGINE.md, core milestone): parts of fft.c compiled apart as
// position-independent images (tools/module.py), kept in two matching archive banks and copied into one zone
// of the core program when used (the only RAM an unpatched Titanium runs code from:
// ti68k-c-patterns.md § interrupts). A module reaches the core only through this context,
// written into the module's copy (its symbol M) after each load.
// Included by fft.c after the Work type, with FFT_MODULES (core: the loader) or FFT_MODULE
// (a module's own build: the core's names become the context's).
// Include shared rule/data expectations, so an older AI cannot bypass new rules.
#include "fx_args.h"                  // what the effect image is handed (FX250)
#include "fx_keep.h"                  // ...and the kept picture's shared state (FX248/249)
#include "fx_baked.h"                 // ...and the wash's resolved entry (FX251-253)
#define MOD_ABI 103U  // 103: BattleBag holds the JP shares and the poached items; 102: KoCtx hands out the LZSA1 decoder; 101: AREA_UI and AI_SETUP swap numbers (fft.h); 100: MOD_SURF (32), the
              // surface effects; State keeps the DEBUG page's forcing
#define MOD_SIG ((u16)(sizeof(State) * 3 + sizeof(Work) + sizeof(ModCtx) + sizeof(Save) + sizeof(BattleBag) + 257U*MOD_ABI))
// Cold bootstrap allocates existing blocks and binds resident archive/cache pointers.
typedef struct {
    const u8 **p_flow_bank,**p_flow_ui,**p_wgfx,**p_abank,**p_cgfx,**p_common,**p_charge_ticks,**p_job_sets;
    const Ability **p_abilities;const Job **p_jobs;const char **p_job_names;const Item **p_items;
    State **p_battle_state;void **p_rt_state;u16 *p_rt_state_size;
    u8 **p_vbuf,**p_sbuf,**p_navbuf;u16 *p_nav_capacity;u16 (**p_acache)[UNIT_FB/2];u16 **p_ac_key,**p_ac_age;
    const PlaneWord **p_sl_l,**p_sl_m,**p_sc_l,**p_sc_m;
    u16 campaign_flow;                   // resident build policy, shared images serve both entries
} CoreBoot;
// THE KO MONSTERS' RENDERER IS MOD_BODY'S (op 252, 2026-12-06): what it reaches back for in
// the resident, behind ONE context pointer -- every image carries a whole ModCtx, so eight
// fields would have grown each of them, the zone and the companion's exact envelope by 32
// bytes; this grows them by 4, and the table is data the resident already holds.
typedef struct {
    const u8 *const *ko_gfx;
    u16 (**acache)[UNIT_FB/2];
    u16 **ac_key,**ac_age;
    u32 (*cover_bytes)(s16 y,s16 b0,u8 depth,u8 n,u8 *tail);
    const u8 *(*object_frame)(u8 i);
    u16 (*morph_bits)(u8 r);
    u8 (*morph_first)(void);
    u8 *ac_live;                        // the pose cache's live entries (surface.inc lends the rest)
#ifdef __m68k__
    u8 *(*lzsa1)(const u8 *s asm("%a0"),u8 *d asm("%a1")) __attribute__((__regparm__(2)));  // a gesture's picture
#endif
} KoCtx;
// A BATTLE'S COLD LOAD (MOD_SCENARIO, 2026-12-14): chapter_load and the party/objective binding
// write the resident's own names, so the image gets their addresses behind one transient
// pointer (the union below: no ModCtx grows). It runs from vbuf, never the zone, since it calls
// RESOURCES, PARTY and NATURE there (scenario_load.inc).
typedef struct {
    Work **w; u8 **sbuf; u16 *scene_capacity; u8 *scene_shifts; u8 **vbuf; u16 (**acache)[UNIT_FB/2];
    const u8 **cgfx,**igfx,**ugfx,**cdesc,**contour_gfx,**ko_gfx,**body_gfx,*const *abank;
    u8 *chapter_now,*encounter_units,*mod_id,*story_after,*map_w,*map_h;
    u16 *map_n,*sc_bytes,*sc_plane; s16 *sc_h,*sc_top;
    const UnitDef **unit_defs; const Tile **map_tiles; u8 **scene_l,**scene_d;
    u16 (*mod_call)(u8 id,u8 op,u8 a); void *(*mod_context)(u8 id);
    const u8 *(*resource_file)(const char *name,u16 *size); u8 **navbuf; u16 *nav_capacity;
    void (*turn_start)(void); void (*turn_end)(u8 moved,u8 acted);  // the opening's launch (ops 4, 5)
    const u8 *(*unit_frame)(u8 rot,u8 i); void (*cam_target)(s16 *tx,s16 *ty);
    void (*actor_reset)(void); void (*save_view_find)(void); void (*rand_seed)(u16 s);
    u16 (*rt_ticks)(void); const u16 *scen_n;   // the battle's launch (op 6)
} ScenRefs;
typedef struct {
    u16 sig;                            // MOD_SIG, from the module's own build
    union {                             // transient input, never gameplay/save state
        struct {u16 cast_ability;u8 cast_actor,cast_ref;};
        u8 *chapter_story_after;         // RESOURCES20 cold script flags
        const CoreBoot *boot;          // RESOURCES13: cold pointer bindings, no gameplay state
        const ScenRefs *scen_refs;     // SCENARIO1/2: the resident names a cold load writes
        const SceneBuffer *scene_request; // RESOURCES10: validated cold map/scene replacement
        struct {u16 art_size;const u8 *art_bank;}; // PARTY16: cold FMB1 validation
        Unit *stats_unit;                // resident -> PARTY9 only
        char *window_out;               // resident -> RESULTS1 only
        char *forecast_out;              // resident -> NUMBERS5 only
        CastBatch *cast_batch_out;        // resident -> TARGETS1/3 or SAVE7 only
        Save *save_out;                  // resident -> shared-block Save reader254; never the zone
        struct {u16 desc_size,interface_size;}; // RESOURCES14: catalogue size in desc_size;
                                        // RESOURCES12: AMS's free RAM / 16 in desc_size
        const u8 *chapter_ugfx;          // SAVE6 -> resident: the chapter's unit frames
        struct {s16 body_x,body_y;const Cover *body_cover;u8 body_rot;}; // COMPANION253
        const FxArgs *fx_args;           // FX250: the shapes and the program player
    };
    u16 math_r;                        // second halfword for the companion's maths ops
    u16 math_base;                     // ...and the third (weapon_amount's base roll)
    u8 map_w, map_h;
    u16 map_n;                         // the chapter's sizes, as they are at load (fft.h)
    u8 unit_count;                      // validated encounter count, storage remains13 slots
    s16 sc_h, sc_top;
    u16 sc_bytes, sc_plane;
    State *state;
    Work *w;
    const Ability *abilities;
    const Tile *map_tiles;
    const u8 *contour_gfx, *cdesc;
    const u8 **views;
    u8 *highlight_seq;
    u16 (*rand15)(void);
    AbId (*known)(u8 who, u8 k);
    AbId (*known2)(u8 who, u8 k);       // the Secondary command's list
    AbId (*known_cmd)(u8 who, u8 k);    // whichever of the two the turn menu is listing
    void (*spread_start)(u8 who, u8 c, u8 limit, u8 *dist, u8 *from, u8 out, const u8 *need, u16 left);
    u8 (*spread_go)(u16 n);
    void (*bfs)(u8 who, u8 *from);
    u16 (*charge_query)(u8 a,u8 t,AbId ab,u8 flags,u16 roll);
    u8 (*skill_cost)(u8 who,AbId ab);
    u16 (*magic_amount)(u8 a,u8 t,u16 spec);
    u16 (*magic_heal)(u8 a,u8 t,AbId ab,u8 query);
    u8 (*skill_kind)(u8 a,u8 t,AbId ab);
    u8 (*magic_hit)(u8 a,u8 t,AbId ab,u8 execute);
    u16 (*special)(u8 a,u8 t,AbId ab,u8 query); // the companion image (MOD_COMPANION), any caller
    u16 (*target_query)(u8 who,u16 criterion); // bit15: ability applicability;255/254/253/252: validity/reaction/critical/Jump; who 251: the unit at that offset in deep water
    u16 (*weapon_amount)(u8 a,u8 t,u8 weapon,u8 critical,u16 roll,u8 awake,u8 charge,u16 base_roll);
    // The three the damage maths reach back for, now that they live in the
    // companion image rather than the resident (fft.c, "THE DAMAGE MATHS").
    u16 (*attack_weapon_damage)(u8 a,u8 t,u8 weapon,u8 crit,u16 r,u8 awake,u8 charge);
    u8 (*attack_side)(u8 a,u8 t);
    u16 (*punch_strike)(u8 a,u8 t,AbId ab,u16 r);
    void (*knockback)(u8 a,u8 t);
    s16 (*zodiac_xa)(const Unit *a, const Unit *t, s16 xa);
    const Tile *(*tile_at)(s16 x, s16 z);
    u16 (*node_at)(s16 x,s16 z,u8 layer);
    u8 (*unit_place)(Unit *u,u8 cell);
    u8 (*unit_at_cell)(u8 cell);
    u8 (*cursor_place)(u8 cell);
    Dst *D;
    void **rt_light, **rt_dark;
    void (*world_of)(u8 rot,s16 u,s16 v,s16 *x,s16 *z);
    void (*view_of)(u8 rot, s16 x, s16 z, s16 *u, s16 *v);
    s16 (*scene_x)(u8 rot, s16 u, s16 v);
    s16 (*scene_y)(s16 u, s16 v);
    void (*draw_unit_covered)(s16 sx,s16 sy,u8 rot,u8 i,const Cover *c);
    u8 **scene_l;
    const Item *items;
    void (*ui_text)(s16 x, s16 y, const char *s, u8 color, s16 limit);
    u8 (*ui_width)(const char *s);
    u8 (*put_s)(char *s, u8 n, const char *t);
    u8 (*put_n)(char *s, u8 n, u16 v);
    const char *(*unit_name)(u8 i);
    void (*text_into)(u16 *l, u16 *d, s16 x, s16 y, const char *s, u8 color);
    void (*unit_card_battle)(u8 i,u8 layout,u8 part,u8 context);
    const u8 *(*fx_index)(u16 *count);    // the effect index (fx_bank.h): the DEBUG page's list
    u8 (*area_paint)(u8 who);             // pure card-cache preparation/blits, never an image load
    void (*draw_hand)(s16 x, s16 y);
    void (*copy_box)(const u16 *l, const u16 *d, u8 x, u8 y, u8 words, u8 rows);
    void (*draw_rect)(s16 x, s16 y, s16 w, s16 h, u8 color);
    void (*draw_text)(s16 x, s16 y, const char *s, u8 font, u8 color);
    u8 (*job_level)(const Unit *u);
    u8 (*hand_weapon)(const Unit *u,u8 hand);   // resident helpers shared instead of copied per image
    u8 (*restore_ability)(AbId ab);
#ifdef FFT_CHAPTER
    const u8 **opening_story, **pgfx;
    u8 (*can_use)(u8 who,AbId ab);        // reused former unused opening_after binding
#endif
#ifdef FFT_ACTOR_BANK
    const u8 *(*actor_frame)(u16 logical, u8 slot);
#endif
    void (*cover)(u16 *cm, s16 fx, s16 fy, u8 depth);
    void (*ensure_scene)(u8 rot);
    void (*copy_view)(void);
    Feet (*unit_feet)(u8 rot, u8 i);
    u8 (*unit_direction)(u8 rot, u8 i);
    void (*draw_sprite)(s16 x, s16 y, const RtSprite *s);
    u32 *rt_keys, *rt_prev;
    u8 *scene_rot, *vbuf_rot;
    const u8 *const *ctx_body_gfx;      // the wide monster body banks (COMPANION253)
    u8 *ctx_vbuf;                       // the depth they read,
    u16 ctx_vplane;
    u8 (*ctx_unit_flash)(u8 i);         // the three unit questions the bodies ask
    u8 (*ctx_unit_in_water)(u8 i);
    u8 (*ctx_unit_pose)(u8 i);
    const KoCtx *ctx_ko;                // MOD_BODY's KO poses (op 252)
    const u8 *cgfx;
    // THE EFFECT IMAGE'S THREE (campaign/COMBAT_FX.md). The keep's state, which
    // it writes; the dimming, which is asm the resident links; and the weapon,
    // which the focused unit swings. Unconditional fields: `MOD_SIG` must not
    // depend on whether a build carries the layer, or the core would refuse the
    // images that do not.
    FxKeep *fx_keep;
    void (*ctx_fx_dark)(void);
    void (*ctx_draw_weapon)(s16 sx,s16 sy,u8 i,u8 depth);
    // ...and the wash's PREPARATION, which moved there too (fx_baked.h): the
    // resolved entry both halves read, the decompressor the resident links and
    // the two pool blocks it unpacks into.
    // ONE POINTER AND NOT FIVE. The decompressor and the pool's two blocks
    // ride in `FxBaked` instead, because every image carries a whole `ModCtx`
    // and the companion's envelope is exact: five pointers here pushed its
    // image 14 bytes past `FFT_CORE_COMPANION_MAX` and the bank failed
    // validation ("Missing data"), which is the same trap the byte-loop block
    // moves fell into (campaign/COMBAT_FX.md).
    FxBaked *fx_baked;
#ifdef FFT_CHAPTER
    u8 (*ranged_reach)(u8 a, u8 o, u8 c); // a255: fill manual mask for actor o/origin c
    u8 (*rt_load)(const char *name, void *data, u16 size);
    u8 (*rt_save)(const char *name, const void *data, u16 size);
    const void *(*rt_file)(const char *name, u16 *size);   // SAVE6: the chapter's banks
    u8 (*load_save)(Save *out);          // shared cold reader in the pre-reserved companion
    const Job *jobs;
    const UnitDef *unit_defs;
    const u8 *common, *charge_ticks, *igfx,*flow_bank,*flow_ui;
    u16 *rt_seed;
#endif
    long __attribute__((__stkparm__)) (*divsi3)(long a, long b);   // GCC's helpers: stack
    long __attribute__((__stkparm__)) (*mulsi3)(long a, long b);   // arguments
    unsigned long __attribute__((__stkparm__)) (*udivsi3)(unsigned long a,unsigned long b);
} ModCtx;

#ifdef FFT_MODULE
// The archive builder reads this symbol and entry even without C callers.
const u16 mod_context_size __attribute__((used))=sizeof(ModCtx);
u16 mod_entry(u8 op,u8 a) __attribute__((externally_visible));
#if defined(SURF_PART) && SURF_PART > 0
// A surface part (surface.inc, campaign/SURFACE_FX.md "Base and parts"): an image run beside
// MOD_SURF's base, on the base's context -- no copy of its own (~450 bytes of RAM a part).
ModCtx *mod_mp __attribute__((externally_visible));
#define M (*mod_mp)
#else
ModCtx M = { MOD_SIG };                 // in the image (tools/module.py: one section)
#endif
#define map_w (M.map_w)
#define map_h (M.map_h)
#define map_n (M.map_n)
#define encounter_units (M.unit_count)
#define sc_h (M.sc_h)
#define sc_top (M.sc_top)
#define sc_bytes (M.sc_bytes)
#define sc_plane (M.sc_plane)
#undef st
#define st (*M.state)
#define W (M.w)
#define abilities (M.abilities)
#define map_tiles (M.map_tiles)
#define contour_gfx (M.contour_gfx)
#define cdesc (M.cdesc)
#define views (M.views)
#define hl_seq (*M.highlight_seq)
#define rand15 M.rand15
#define known M.known
#define known2 M.known2
#define known_cmd M.known_cmd
#define can_use M.can_use
#define spread_start M.spread_start
#define spread_go M.spread_go
#define bfs M.bfs
#define hit_chance(a,t) magic_hit(a,t,NO_ABIL,0)
#define charge_query M.charge_query
#define skill_cost M.skill_cost
#define magic_amount M.magic_amount
#define magic_heal M.magic_heal
#define skill_kind M.skill_kind
#define magic_hit M.magic_hit
#define special M.special
#define magic_target(t) M.target_query(t,255)
#define magic_applicable(t,ab) ((u8)M.target_query(t,(u16)(ab)|32768U))
#define weapon_amount M.weapon_amount
#define attack_weapon_damage M.attack_weapon_damage
#define attack_side M.attack_side
#define punch_strike(a,t,ab,r) M.punch_strike((a),(t),(ab),(r))
#define roll_hit(a,t) magic_hit(a,t,NO_ABIL,1)
#define knockback M.knockback
#if MOD_PART(MOD_AI) || MOD_PART(MOD_FORMULA) || MOD_PART(MOD_ACTION) || MOD_PART(MOD_COMMAND) || MOD_PART(MOD_COMBAT) || MOD_PART(MOD_NUMBERS)
#define skill_hit formula_hit
#define skill_amount formula_amount
#endif
#define zodiac_xa M.zodiac_xa
#define tile_at M.tile_at
#define node_at M.node_at
#define unit_place M.unit_place
#define unit_at_cell M.unit_at_cell
#define cursor_place M.cursor_place
#define ranged_reach M.ranged_reach
#define D (*M.D)
#define rt_light (*M.rt_light)
#define rt_dark (*M.rt_dark)
#define world_of M.world_of
#define view_of M.view_of
#define scene_x M.scene_x
#define scene_y M.scene_y
#define draw_unit_covered M.draw_unit_covered
#define scene_l (*M.scene_l)
// The depth plane is the colour plane plus one plane's worth; the core sets the
// two that way and nothing else may (fft.c: `scene_d = sbuf + SC_PLANE`).
#define scene_d (scene_l + SC_PLANE)
#define fx_keep_on    (M.fx_keep->on)
#define fx_keep_what  (M.fx_keep->what)
#define fx_keep_slice (M.fx_keep->slice)
#define scene_ver     (M.fx_keep->ver)
#define fx_slide_d    (M.fx_keep->slide_d)
#define fx_slide_y0   (M.fx_keep->slide_y0)
#define fx_slide_n    (M.fx_keep->slide_n)
#define FXB           (*M.fx_baked)
#define fx_dark       (*M.ctx_fx_dark)
#define draw_weapon   M.ctx_draw_weapon
#define items (M.items)
#define ui_text M.ui_text
#define ui_width M.ui_width
#define put_s M.put_s
#define put_n M.put_n
#define unit_name M.unit_name
#define text_into M.text_into
#define unit_card_battle M.unit_card_battle
#define area_paint M.area_paint
#define draw_hand M.draw_hand
#define copy_box M.copy_box
#define draw_rect M.draw_rect
#define draw_text M.draw_text
#define job_level M.job_level
#define opening_story (*M.opening_story)
#define pgfx (*M.pgfx)
#define actor_frame M.actor_frame
#define cover(cm, fx, fy, depth) M.cover(cm, fx, fy, depth)   // (W->cover: a field too)
#define ensure_scene M.ensure_scene
#define copy_view M.copy_view
#define unit_feet M.unit_feet
#define unit_direction M.unit_direction
#define draw_sprite M.draw_sprite
#define rt_keys (*M.rt_keys)
#define rt_prev (*M.rt_prev)
#define scene_rot (*M.scene_rot)
#define vbuf_rot (*M.vbuf_rot)
#define body_gfx (M.ctx_body_gfx)
#define unit_flash M.ctx_unit_flash
#define unit_in_water M.ctx_unit_in_water
#define unit_pose M.ctx_unit_pose
#if MOD_PART(MOD_BODY)
#define lzsa1_asm M.ctx_ko->lzsa1
#define ko_gfx (*M.ctx_ko->ko_gfx)
#define acache (*M.ctx_ko->acache)
#define ac_key (*M.ctx_ko->ac_key)
#define ac_age (*M.ctx_ko->ac_age)
#define ac_live (*M.ctx_ko->ac_live)
#define cover_bytes M.ctx_ko->cover_bytes
#define object_frame M.ctx_ko->object_frame
#define morph_bits M.ctx_ko->morph_bits
#define morph_first M.ctx_ko->morph_first
#endif
#if MOD_PART(MOD_SURF)
#define cover_bytes M.ctx_ko->cover_bytes    // the water tiles' cover (surface.inc)
#endif
#define vbuf (M.ctx_vbuf)
#define vplane (M.ctx_vplane)
#define cgfx (M.cgfx)
#define rt_load M.rt_load
#define rt_save M.rt_save
#define rt_file M.rt_file
#define job_sets cj_section(common,CJ_JOB_SETS) // one cold PARTY lookup, no duplicate binding
#define job_names ((const char *)cj_section(common,CJ_JOB_NAMES))   // the Status plate (status_header.inc)
#define jobs (M.jobs)
#define unit_defs (M.unit_defs)
#define common (M.common)
#define charge_ticks (M.charge_ticks)
#define igfx (M.igfx)
#define flow_bank (M.flow_bank)
#define flow_ui (M.flow_ui)
#define rt_seed (*M.rt_seed)
#ifndef FFT_MODULE_ARITH_MASK
#define FFT_MODULE_ARITH_MASK 7
#endif
#if FFT_MODULE_ARITH_MASK & 1
long __attribute__((__stkparm__,externally_visible)) __divsi3(long a, long b) { return M.divsi3(a, b); }
#endif
#if FFT_MODULE_ARITH_MASK & 2
unsigned long __attribute__((__stkparm__,externally_visible)) __udivsi3(unsigned long a,unsigned long b) { return M.udivsi3(a,b); }
#endif
#if FFT_MODULE_ARITH_MASK & 4
long __attribute__((__stkparm__,externally_visible)) __mulsi3(long a, long b) { return M.mulsi3(a, b); }
#endif
#endif
