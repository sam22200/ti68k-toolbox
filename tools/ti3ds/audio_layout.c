// Compiled with tigcc -S by audio_layout.py only, once per program (-DSCREEN=n): the 68000 offsets
// of what the 3DS emulator's sounds read in RAM (src/audio.c the battle, src/audio_screens.c the
// rest). The game and its own checks never compile this file.
#if SCREEN == 0
#include "../../games/fft/campaign/native_title.c"
#elif SCREEN == 1
#include "../../games/fft/campaign/native_scene.c"
#elif SCREEN == 2
#include "../../games/fft/campaign/native_deploy.c"
#elif SCREEN == 3
#include "../../games/fft/campaign/native_worldmap.c"
#elif SCREEN == 4
#include "../../games/fft/campaign/native_manage.c"
#else
#include "../../games/fft/tools/state_layout.c"
#undef S
#undef F
#endif
#define S(n,v) const unsigned short layout_##n = (unsigned short)(v);
#define F(n,t,f) S(n##__##f, offsetof(t,f))
#if SCREEN == 0
S(Title, sizeof title)
F(Title,TitleState,screen) F(Title,TitleState,row) F(Title,TitleState,answer) F(Title,TitleState,notice)
F(Title,TitleState,result) F(Title,TitleState,action) F(Title,TitleState,help) F(Title,TitleState,quit)
#elif SCREEN == 1
S(Scene, sizeof st) S(SceneWork, sizeof(Work)) F(SceneWork,Work,dialog) F(SceneWork,Work,dialog_key)
F(Scene,State,step) F(Scene,State,open_stage) F(Scene,State,open_beat) F(Scene,State,open_reveal) F(Scene,State,open_offset)
F(Scene,State,open_fade) F(Scene,State,choice_row) F(Scene,State,done)
F(Scene,State,set_id) F(Scene,State,skip_ask)
#elif SCREEN == 2
S(Deploy, sizeof dp)
F(Deploy,Deployment,row) F(Deploy,Deployment,col) F(Deploy,Deployment,unit) F(Deploy,Deployment,n) F(Deploy,Deployment,confirm)
F(Deploy,Deployment,note) F(Deploy,Deployment,done) F(Deploy,Deployment,placed) F(Deploy,Deployment,squad)
#elif SCREEN == 3
S(Map, sizeof wm)
F(Map,Wm,at) F(Map,Wm,moving) F(Map,Wm,menu) F(Map,Wm,row) F(Map,Wm,screen) F(Map,Wm,trow) F(Map,Wm,buy) F(Map,Wm,cat)
F(Map,Wm,detail) F(Map,Wm,ask) F(Map,Wm,qty) F(Map,Wm,digit) F(Map,Wm,no) F(Map,Wm,card) F(Map,Wm,rpage) F(Map,Wm,note)
F(Map,Wm,chapter) F(Map,Wm,handoff) F(Map,Wm,help) F(Map,Wm,result) F(Map,Wm,who) F(Map,Wm,wrow) F(Map,Wm,fur) F(Map,Wm,road) S(Save, sizeof(Save)) F(Save,Save,n) F(Save,Save,money)
#elif SCREEN == 4
S(Manage, sizeof mg)
F(Manage,Mg,screen) F(Manage,Mg,unit) F(Manage,Mg,row) F(Manage,Mg,top) F(Manage,Mg,confirm) F(Manage,Mg,note) F(Manage,Mg,detail)
F(Manage,Mg,help) F(Manage,Mg,job_pos) F(Manage,Mg,job_anim) F(Manage,Mg,remove) F(Manage,Mg,remove_row) F(Manage,Mg,lcat)
F(Manage,Mg,inv_all)
#else                                                 // the battle: what state_layout.c does not list
F(State,State,want) F(State,State,sub) F(State,State,skill) F(State,State,page) F(State,State,deny) F(State,State,path)
F(State,State,path_n) F(State,State,push_cell) F(State,State,reward_page) F(State,State,quit) F(State,State,walk_t) F(State,State,hand) F(State,State,open_reveal)
F(State,State,open_offset) F(State,State,pick) F(State,State,weather) F(Unit,Unit,eq) F(Item,Item,wp) F(Tile,Tile,water)
F(ModCtx,ModCtx,state) F(ModCtx,ModCtx,w) F(ModCtx,ModCtx,map_tiles) F(ModCtx,ModCtx,cdesc) F(ModCtx,ModCtx,items) F(ModCtx,ModCtx,common)
F(ModCtx,ModCtx,igfx) F(ModCtx,ModCtx,pgfx) S(CD_UNIT_NAMES, 2 * CD_UNIT_NAMES)
F(Work,Work,path_step) F(Work,Work,gest) F(Work,Work,charge) F(Work,Work,dialog) F(Work,Work,dialog_key)
S(Item, sizeof(Item)) S(Tile, sizeof(Tile)) S(CD_SOURCE_MAP, 2 * CD_SOURCE_MAP) S(CD_PARTY, 2 * CD_PARTY)
S(Pending__state, (char *)&st.pending[0].state - (char *)&st.pending[0])
#endif
