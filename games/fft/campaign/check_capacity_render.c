// Real renderer/Status with a private13-record descriptor and existing sprites.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef _main
#define _main capacity_runtime_main
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#else
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#endif
#define game_scenario capacity_source_scenario
#define game_update capacity_source_update
#ifdef RT_CYCLES
#define FFT_MEASURE
#endif
#include "gariland.c"
#undef game_scenario
#undef game_update
static u8 ko_board;
// battle-fx walks ONE ability. Which one is a build switch, because an effect's
// cost is its own: CAP_FX_ABIL=<id> names any entry of the ffex index, and the
// two historical flags stay as they were.
#ifndef CAP_FX_ABIL
# ifdef CAP_FX_STASIS
#  define CAP_FX_ABIL 0x09b
# else
#  define CAP_FX_ABIL 0x0a5
# endif
#endif
static u8 fx_walk;          // battle-fx: step through M_ACT for the effect gate
static u8 ko_original_job;
u8 game_update(void){
#ifdef CAP_MENU
    // Static13-actor UI frame: actual renderer/cache budget, no AI/turn work.
    FRAME_BEGIN();st.tick++;W->actor_budget=1;W->actor_misses=W->actor_mirror=0;W->ac_now++;
    // battle-fx walks the engine's own action timeline, in BOTH builds, so the gate
    // compares like with like: the difference is the effect layer, not the action state.
    // The action's clock, stepped the way attack_step steps it -- the wash HOLDS
    // it one tick short of the impact, so a carrier that simply counted act_t up
    // would walk straight past the effect and price a frame that never happens.
    // Filming plays it once, in order; the cycle gate loops it so every frame of
    // it is measured. Those are two different things and the modulo once made a
    // film of an effect jumping about.
#if defined(FFT_FX_IMAGE) && defined(FFT_FX_BAKED)
    /* The bank's unpack on the wind-up is a known stall (fx_baked.inc marks it), but
       with --fx-image that code runs in MOD_FX and sets the image's own frame_stall,
       not the one frame_end reads: the loop's second wind-up then counted as an
       ordinary 692k frame. Same condition as fx_wash_hold's borrow. */
    if(fx_walk&&st.act_t==ACT_WIND&&fx_washes())frame_stall=1;
#endif
#ifdef RT_CYCLES_FILM
    if(fx_walk)fx_walk_step(0);
#else
    if(fx_walk)fx_walk_step(1);
#endif
    /* AND THE CAMERA, EVERY FRAME. game_scenario places it once, which is right
       for an effect that stands still -- but an effect may MOVE the framing:
       Meteor's camera climbs to meet the rock and comes back down with it
       (fx_cam_rise). Placed once, that pan is invisible, and a film that cannot
       show it is a film of the wrong thing. The game calls cam_target on every
       frame too. */
    if(fx_walk){s16 tx,ty;cam_target(&tx,&ty);st.camx=tx;st.camy=ty;}
    /* the staged action is longer than ACT_END now, and the walk has to reach its end
       or the cycle check stops covering the half where the wash and the spike overlap */
    return 1;
#else
#ifdef CAP_KO
    if(ko_board){
    FRAME_BEGIN();st.tick++;W->actor_budget=1;W->actor_misses=W->actor_mirror=0;W->ac_now++;
    if(ko_board==2)st.morph_t=(u8)((rt_frame%5)*8);
    if(ko_board==3&&rt_frame==15){st.unit[0].job=133;st.unit[0].hp=0;st.unit[0].dc=3;}
    if(ko_board==3&&rt_frame==35){st.unit[0].job=ko_original_job;st.unit[0].hp=st.unit[0].max_hp;}
    return 1;}
#endif
#ifdef CAP_FX_LIVE
    {
        // The battle actually running: the engine's own update, its camera easing,
        // its unit poses, its damage number and its end of turn. The sword art is
        // fired into it once and nothing here touches the action again -- a frozen
        // carrier can price a frame but it cannot show what the player sees. It is
        // its own build because the static UI carrier plus the whole battle update
        // is 4,266 bytes over what one 68000 variable holds.
        u8 go=capacity_source_update();
        if(rt_frame==20&&st.mode!=M_ACT&&NUNIT>10){
            act_start(8,10);
            st.abil=CAP_FX_ABIL;
            st.effect_kind=AB_DAMAGE;st.hit=1;st.dmg=48;
        }
        return go;
    }
#endif
    return capacity_source_update();
#endif
}
void game_scenario(u16 scenario)
{
    ko_board=0;
    capacity_source_scenario(261);   // Gariland's door 61 with its chapter: the 68000 scenario module has no FFT_DEFAULT_CHAPTER and reads a bare 61 as Orbonne's
    if(!W)return;
#ifdef CAP_SURF
    st.dbg_surf=CAP_SURF;      // --surf: a surface effect forced, the DEBUG page's way
#endif
#ifdef CAP_FX_LIVE
    st.ai=AI_OFF;st.open_stage=st.open_fade=st.banner=0;st.turn=0;
#endif
#ifdef CAP_MENU
    st.mode=scenario?M_ACTS:M_MENU;st.ai=AI_OFF;st.turn=0;
    st.open_stage=st.open_fade=st.banner=0;st.act=st.sel=U_RAMZA;
    st.menu=st.sub=0;W->win_n=W->win_m=0;W->win_k[0]=0;
    fx_walk=(u8)(scenario==2);
    if(fx_walk){st.mode=M_ACT;st.atk=(u8)(NUNIT>8?8:0);st.tgt=(u8)(NUNIT>10?10:(NUNIT>1?1:0));st.act_t=ACT_WIND;
        /* The combat core sets this from the ability; a harness has to set it too.
           Left alone it is whatever the allocation held, and the two CPUs then read
           a different primitive out of fx_table -- one dimmed, the other did not. */
        st.effect_kind=AB_DAMAGE;
        /* ...and that it LANDS. Without it the walk prices a miss: the victim
           takes no pain (fx_play.inc) and the result is a Miss plate, which is
           the one case of an effect nobody needs the cost of. */
        st.hit=1;st.dmg=48;
        /* Night Sword by default: a measured hold shorter than the window, so the
           walk crosses both the washed and the clear half. CAP_FX_STASIS keeps
           0x09b, and CAP_FX_ABIL=<id> prices any other baked effect. */
        st.abil=CAP_FX_ABIL;
        /* The camera the engine would choose for this action, placed at once.
           This carrier never calls the game's own update, so nothing eases the
           camera here -- and an effect that stands 70 px above its victim is
           framed by where the camera IS, not by where it was going. Measuring
           and filming a framing the player will never see is measuring nothing. */
        {s16 tx,ty;cam_target(&tx,&ty);st.camx=tx;st.camy=ty;}}
#endif
#ifdef CAP_STATUS
    if(scenario==1||scenario==2) {
        st.sel=(u8)(NUNIT-1);st.mode=M_STATUS;st.page=(u8)(scenario-1);
        W->status_i=0;W->status_page=255;
    }
#endif
#ifdef CAP_KO
    if(scenario>=3&&scenario<=5){
        static const u8 jobs_ko[6]={133,100,97,109,106,94};u8 i;
        ko_board=1;st.mode=M_MENU;st.ai=AI_OFF;st.open_stage=st.open_fade=st.banner=0;
        st.morph_mask=0;st.end=0;st.act=st.sel=U_RAMZA;
        for(i=0;i<NUNIT;i++){
            if(scenario==5){if(!i)ko_original_job=st.unit[i].job;continue;}
            st.unit[i].job=jobs_ko[i%6];st.unit[i].hp=0;st.unit[i].dc=3;
            st.unit[i].face=i&3;st.unit[i].team=TEAM_ENEMY;
            memset(&st.unit[i].statuses,0,sizeof st.unit[i].statuses);st.pending[i].state=0;
        }
        if(scenario==4){ko_board=2;st.morph_mask=(u16)((1U<<NUNIT)-1);
            for(i=0;i<NUNIT;i++)st.unit[i].dc=DC_CRYSTAL;}
        if(scenario==5)ko_board=3;
    }
#endif
    // 6..: the board of scenario0 with scenario-5 of the13 actors wearing a wide body,
    // their jobs taken from the bank itself, so any bank exercises all its families.
    // 100*f+5+n: the same board with every body in the f-th family instead, so one
    // family's cost is measured on the same cells as any other.
#ifdef CAP_BODY
    if(scenario>=1000){                          // all thirteen in one job: its own cost
        u8 i;
        for(i=0;i<NUNIT;i++){st.unit[i].job=(u8)(scenario-1000);st.unit[i].gfx=255;}
    } else if(scenario>=6){
        u8 i,j=MB_JOB0,tries,n=(u8)(scenario-5);
        if(n>NUNIT)n=NUNIT;
        for(i=(u8)(NUNIT-n);i<NUNIT;i++){        // one job per family the banks draw
            for(tries=0;tries<MB_JOBS&&!monster_body_of(j);tries=(u8)(tries+3))
                if((j=(u8)(j+3))>=MB_JOB0+MB_JOBS)j=MB_JOB0;
            if(tries>=MB_JOBS)return;
            st.unit[i].job=j;st.unit[i].gfx=255;
            if((j=(u8)(j+3))>=MB_JOB0+MB_JOBS)j=MB_JOB0;}}
#endif
}
static u32 identity(void)
{
    return (u32)NUNIT<<24|(u32)st.sel<<16|(u16)st.unit[NUNIT-1].hp;
}
#ifndef __m68k__
int main(int argc,char **argv)
{
    SwScript script;unsigned i,limit;if(argc!=5)return 2;
    limit=(unsigned)atoi(argv[2]);if(sw_load_script(&script,argv[3]))return 3;
    sw_init((u16)atoi(argv[1]));
    for(i=0;i<limit;i++){
        if(!sw_step(sw_script_keys(&script,rt_frame)))break;
        // A film on the PC, one PNG a frame, when the destination carries a %d.
        // The 68000 films through RT_CYCLES_FILM; the live-battle carrier is
        // 3,894 bytes too big for one 68000 variable with the effect layer in,
        // so this is how a real action gets watched until that layer moves into
        // a module. The two renderers are checked equal frame by frame elsewhere.
        if(strchr(argv[4],'%')){char path[512];sprintf(path,argv[4],i);sw_write_png(path,1);}
#ifdef CAP_FX_TRACE
        {   /* the Effects Studio's map (kept images): the bank image this frame shows, as
               fx_play.inc picks it, and the wash's tick; -1 outside the wash */
            int img=-1;
            if(fx_wash_t&&fx_wash_t<fxb_ticks&&fxb_frames)img=(int)((u16)((u16)((fx_wash_t-1)*fxb_frames)/fxb_ticks));
            printf("fxshow %u %u %d\n",i,(unsigned)fx_wash_t,img);
        }
#endif
    }
    #if defined(FFT_FX_KEEP) && !defined(__m68k__)
    {extern unsigned long fx_keep_served,fx_keep_baked,fx_keep_slid;
     extern long fx_keep_left_min,fx_keep_left_max,fx_keep_tries;
     extern unsigned char fx_keep_when[64],fx_keep_when_n; unsigned char q;
     printf("kept picture: %lu served, %lu slid, %lu composed; compositions at act_t",
            fx_keep_served,fx_keep_slid,fx_keep_baked);
     for(q=0;q<fx_keep_when_n;q++)printf(" %u",fx_keep_when[q]);
     printf("\n");}
#endif
printf("capacity checksum %04X identity %08lX\n",sw_checksum(),(unsigned long)identity());
    return sw_write_png(argv[4],1);
}
#else
void _main(void){capacity_runtime_main();BENCH_VALUE(identity());}
#endif
