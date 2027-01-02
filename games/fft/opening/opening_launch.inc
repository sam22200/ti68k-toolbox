#include "../campaign/luck.h"
// THE OPENING'S LAUNCH: the battle started after the beats (opening_battle) and a story start's
// first frame (opening_start). Once a battle, so with modules it is MOD_SCENARIO's (op 4, 5:
// scenario_load.inc, run from the view buffer, which opening_battle invalidates anyway); without
// them the resident's (opening.inc). Moved out of the resident 2026-12-15 for the pose rings.
static void opening_battle(u8 direct)
{
    u8 i,on=st.open_next;                       // on from a line (map_transition): its picture stays, no cut
    st.open_stage=st.open_next=0;st.mode=M_BROWSE;st.end=0;st.banner=0;st.ai=0;
    scene_rot=vbuf_rot=0xFF;W->bg_ok=W->frz=W->hold=0;
    for(i=0;i<NUNIT;i++){
        W->cover[i].rot=0xFF;W->feet_k[i]=0;
        if((u8)(st.unit[i].x-128)<64)st.unit[i].x-=128;     // skipped before they came in (mapcold.inc IN_LATER)
    }
    turn_start();
    if(direct){
        while(st.act!=U_RAMZA)turn_end(0,0);
        st.ai=AI_OFF;st.mode=M_MENU;
    }else bn_start(BN_START);
    {u8 saved=W->actor_budget;W->actor_budget=255;for(i=0;i<NUNIT;i++)if(!unit_monster(&st.unit[i]))unit_frame(st.rot,i);W->actor_budget=saved;}   // (a monster has no human frame: garbage unpacked over the heap)
    st.open_seen=on;if(on)cam_clamp(&st.camx,&st.camy);else cam_target(&st.camx,&st.camy);
    hl_seq++;
}

static void opening_start(u16 n)
{
#if defined(FFT_MEASURE) && defined(RT_CYCLES) && !defined(FFT_MODULES) && !defined(FFT_MODULE)   // (modules: the door)
    frame_stall=1; // restart/scene-bank preparation, not an ordinary animation frame
#endif
    memset(&st,0,sizeof st);if(!W)return;
    rt_seed=(u16)(n||rt_file("fftseed",RT_NULL)?97:97+luck_clock());rand_seed(rt_seed);   // (97: the doors, the PC, a seeded check)
#ifndef FFT_MODULE
    SURF_SEED(); // (the surface effects' own draw, surface_door.inc; MOD_SCENARIO: its door)
#endif
#if defined(FFT_MODULES) || defined(FFT_MODULE)   // (FFT_MODULE: this image is MOD_SCENARIO)
    // RESOURCES returns before PARTY loads; the chapter's resolved prefix is not
    // retained in ModCtx's input union, which already holds chapter_ugfx.
    {u8 prefix=(u8)mod_call(MOD_RESOURCES,11,(u8)(chapter_now-1));save_view_find();mod_call(MOD_PARTY,12,prefix);}
#else
    opening_setup((u8)chapter_route((u8)(chapter_now-1)));
#endif
    if(!objective_bind())return;
    actor_reset();
    cam_target(&st.camx,&st.camy);
    if(n==5){st.open_stage=OPEN_DONE;return;} // AMS chapter-loader injection door: over at once
    if(n==1||n==2){
        opening_battle(n==1);
        if(n==2)st.ai_all=1;
    }else map_start(0);                              // in the scene player's fade
}
