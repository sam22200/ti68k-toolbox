// Compiled with tigcc -S by fftmem.py only: the 68000 offsets of the campaign battle's
// State/Unit, from the battle program's own translation unit (the whole of
// campaign/native_battle.c, so every configuration macro matches), read from RAM by fftmem.py.
#include "../campaign/native_battle.c"
#define S(n,v) const unsigned short layout_##n = (unsigned short)(v);
#define F(t,f) S(t##__##f, offsetof(t,f))
S(State, sizeof(State)) S(Unit, sizeof(Unit)) S(Save, sizeof(Save)) S(BattleBag, sizeof(BattleBag)) S(UNITS, UNIT_CAPACITY) S(ORDER, ORDER_N)
F(State,rot) F(State,cx) F(State,cz) F(State,mode) F(State,sel) F(State,tick) F(State,unit)
F(State,act) F(State,turns) F(State,moved) F(State,acted) F(State,atk) F(State,act_t) F(State,gain) F(State,lvup) F(State,tgt) F(State,hit)
F(State,crit) F(State,dmg) F(State,abil) F(State,end) F(State,ai) F(State,ai_t) F(State,auto_units)
F(State,rounds) F(State,banner) F(State,open_handoff) F(State,open_stage) F(State,reward_ready)
/* the opening beat and its clock: a scripted run tells a pre-battle dialogue
   from a hung battle without a screenshot (ti89-emulator) */
F(State,open_beat) F(State,open_clock)
F(State,camx) F(State,camy) F(State,menu) F(State,dbg) F(State,banner_t) F(State,turn) F(State,turn_t) F(State,want) F(State,ai_o)
/* the hidden DEBUG page and its cast, so a scripted run drives it by RAM, not by eye */
F(State,config) F(State,config_row) F(State,dbg_act) F(State,dbg_row) F(State,dbg_abil)
F(Unit,x) F(Unit,z) F(Unit,gfx) F(Unit,team) F(Unit,face) F(Unit,job) F(Unit,level) F(Unit,name)
F(Unit,female) F(Unit,status) F(Unit,hp) F(Unit,max_hp) F(Unit,mp) F(Unit,max_mp) F(Unit,ct)
F(Unit,dc) F(Unit,exp) F(Unit,kos) F(Unit,slot) F(Unit,cell)
/* what takes a unit out of the picture: airborne and other flags, the scene's hide mask */
F(Unit,status_flags) F(State,scene_hide) F(State,reach) F(State,path_i)
/* the renderer's per-unit state in Work, found in RAM by its first cover's signature */
S(Cover, sizeof(Cover)) F(Cover,x) F(Cover,y) F(Cover,depth) F(Cover,rot) F(Cover,r0) F(Cover,r1) F(Cover,cm)
F(Cover,bx) F(Cover,bd) F(Cover,b0) F(Cover,b1) F(Cover,bvalid) F(Cover,bc)
F(Work,cover) F(Work,actor_key) F(Work,actor_ent) F(Work,feet) S(Feet, sizeof(Feet)) S(COVER_H, COVER_H)
/* the HUD plates: the unit each side shows (pan_fk[side][0], 1-based) once whole (pan_ok) */
F(Work,pan_fk) F(Work,pan_ok) F(State,cursor_cell)
/* every panel and menu due this frame drawn; the bottom-right menu's key (mode first) and parts
   (win_n == win_m: whole): check_fluidity.py times the menus and plates the player waits on */
F(Work,hud_ok) F(Work,win_k) F(Work,win_n) F(Work,win_m)
/* the reach rings: a completed pass's style once patched to the screen, on rows y0..y1 */
F(Work,ring_style) F(Work,ring_y0) F(Work,ring_y1)
/* the surface effects' draw options (Settings): a scripted run forces them (check_fx_limits.py) */
F(State,fx_opt) F(State,scenery)
/* ...and the DEBUG page's forced surface effect and its zone: a part copied in (check_fx_limits.py);
   the zone also re-keys the layer after the Studio preview patches the descriptor (studio/fxprev.py) */
F(State,dbg_surf) F(State,dbg_zone)
/* the KO-to-loot freeze: the battle waits, no HUD nor cursor, the camera on that unit -- the
   Studio's effect film (tools/ti3ds/src/fxfilm.c) holds it to frame a window */
F(State,morph_mask) F(State,morph_t)
/* a unit's deferred action (Charge, a spell's charge): a state made by RAM, B3's note */
F(State,pending) S(Pending, sizeof st.pending[0])
/* its command-state nibble (Charging 8): the charge star above the head, KCK_04 */
F(Unit,statuses)
/* the 3DS emulator's sounds (tools/ti3ds/src/audio.c, offsets in audio_layout.h): what the menus,
   the walk and the opening's dialogue show, and the module's bindings, found by their State pointer:
   the chapter descriptor names the map, the items their source ids */
F(State,sub) F(State,skill) F(State,page) F(State,deny) F(State,path) F(State,path_n) F(State,walk_t)
F(State,hand) F(State,open_fade) F(State,open_reveal) F(State,open_offset) F(State,pick) F(Unit,eq)
F(ModCtx,state) F(ModCtx,w) F(ModCtx,map_tiles) F(ModCtx,cdesc) F(ModCtx,items) F(Work,path_step)
S(Item, sizeof(Item)) F(Item,wp) S(Tile, sizeof(Tile)) F(Tile,water) S(CD_SOURCE_MAP, 2 * CD_SOURCE_MAP)
