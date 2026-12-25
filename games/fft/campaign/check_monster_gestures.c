// Every monster technique's own gesture (FMG1, ffme) through the shipped clock and renderer:
// Scenario 161 names its chapter: the bare 61 is another map on the PC and on the TI.
// check_monster_gestures.py generates the cases (job, ability, tick it strikes, ticks) from the disc.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef off
#undef _main
#define _main body_runtime_main
#define game_render body_no_runtime_render
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef game_render
void body_no_runtime_render(void){}
#undef _main
#define _main __main
#else
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#endif
#include "gariland.c"
#include "../body_blit.h"
static u16 checks,failures;static u32 digest=17;
static void check(u32 a,u32 b,u16 line)
{
    checks++;digest=(digest<<1|digest>>31)^a;
    if(a!=b){failures++;
#ifdef __m68k__
        BENCH_VALUE(line);
#else
        printf("monster-gestures line%u: %lu expected%lu\n",line,(unsigned long)a,(unsigned long)b);
#endif
    }
}
#define CHECK(a,b) check((u32)(a),(u32)(b),__LINE__)
static const struct {u8 job;u16 ability;u8 need,ticks[2];} cases[]={
#include "monster_gesture_cases.h"
};
#define CASES (sizeof cases/sizeof *cases)
static u32 pixels(void)                         // by words: thousands of frames on the 68000
{
    u32 hash=17;u8 p,r,x;
    for(p=0;p<2;p++)for(r=0;r<100;r++){
        const u8 *q=(u8 *)(p?rt_dark:rt_light)+(u16)(r*RT_PBYTES);
        for(x=0;x<10;x++)hash=(hash<<1|hash>>31)^RD16(q,x);
    }
    return hash;
}
static void face(u8 dir)
{
    u8 f;for(f=0;f<4;f++){st.unit[0].face=f;if(unit_direction(0,0)==dir)return;}
    CHECK(0,1);
}
// One action of unit 0 from its first tick until its gesture is over (the Ochu's lasts 69 ticks
// past its strike; a battle ends the action first): the clock waits for the
// gesture, never longer, and the picture changes while it plays.
static void action(u16 k,u8 dir,const Cover *c,u8 shots)
{
    u16 n=0,held=0,changes=0,ticks=cases[k].ticks[dir&1];u32 last=0,now;
    st.mode=M_ACT;st.atk=0;st.tgt=1;st.hit=0;st.abil=cases[k].ability;st.act_t=ACT_WIND-1;
    st.unit[0].job=cases[k].job;face(dir);
    while(st.act_t<ACT_HIT+75&&n<300){
        if(monster_body_hold())held++;else st.act_t++;
        CHECK(st.act_t>=ACT_HIT&&W->body_t<cases[k].need,0);
        draw_rect(0,0,160,100,C_LGRAY);
        if(c){ZB(21);draw_unit_covered(80,72,0,0,c);ZE(21);}
        else{ZB(20);draw_unit_covered(80,72,0,0,c);ZE(20);}
        now=pixels();digest=(digest<<1|digest>>31)^now;
        if(now!=last)changes++;
        last=now;n++;
#ifndef __m68k__
        if(shots){char name[40];sprintf(name,"gesture-%03u.png",n);sw_write_png(name,1);}
#endif
    }
    CHECK(W->body_need,cases[k].need);
    CHECK(W->body_ticks[dir&1],ticks);
    CHECK(held,cases[k].need>ACT_HIT-1-ACT_WIND?cases[k].need-(ACT_HIT-1-ACT_WIND):0);
    CHECK(changes>2,1);CHECK(monster_body_acts(0,(u8)(dir&1)),0);
    st.mode=M_MENU;
    for(n=0;n<4;n++){                                  // the same body at rest: what a gesture is measured against
        st.tick=(u16)(8*n);draw_rect(0,0,160,100,C_LGRAY);
        if(c){ZB(23);draw_unit_covered(80,72,0,0,c);ZE(23);}
        else{ZB(22);draw_unit_covered(80,72,0,0,c);ZE(22);}
    }
    st.tick=0;
}
static void trials(s16 only)
{
    Unit *u;u16 size,k,cell;u8 dir,*copy;const u8 *bank;
    CHECK(W!=RT_NULL,1);CHECK(body_gfx[MB_BANKS]!=RT_NULL,1);if(!W||!body_gfx[MB_BANKS])return;
    bank=resource_file("ffme",&size);CHECK(monster_gesture_valid(bank,size),1);
    copy=malloc(size);CHECK(copy!=RT_NULL,1);if(!copy)return;
    memcpy(copy,bank,size);copy[3]='2';CHECK(monster_gesture_valid(copy,size),0);
    memcpy(copy,bank,size);copy[8]=200;CHECK(monster_gesture_valid(copy,size),0);
    memcpy(copy,bank,size);copy[MG_ROWS+7]++;CHECK(monster_gesture_valid(copy,size),0);   // ticks disagree
    memcpy(copy,bank,size);WR16(copy+MG_ROWS+4,0,60000U);CHECK(monster_gesture_valid(copy,size),0);
    CHECK(monster_gesture_valid(bank,MG_ROWS+4),0);free(copy);
    st.mode=M_MENU;st.banner=st.open_stage=st.open_fade=st.end=0;st.morph_mask=0;
    st.rot=0;st.camx=st.camy=0;st.pending[0].state=0;st.tick=0;
    u=&st.unit[0];u->hp=u->max_hp=50;u->dc=3;u->team=TEAM_GUEST;u->gfx=255;
    memset(&u->statuses,0,sizeof u->statuses);
    for(cell=0;cell<MAP_N;cell++){unit_place(u,cell);if(!unit_in_water(0))break;}
    ensure_scene(st.rot);W->cover[0].depth=0;W->cover[0].wet=0;
    if(only>=0){                                 // a film, --before: without the bank
        if(only>=1000){only=(s16)(only-1000);body_gfx[MB_BANKS]=RT_NULL;}
        action((u16)only,0,RT_NULL,1);failures=0;return;}
    for(k=0;k<CASES;k++)action(k,(u8)(k&3),k&4?&W->cover[0]:RT_NULL,0);   // some behind scenery
#ifndef __m68k__
    {u32 both=digest;u16 n=checks;                    // the PC alone: every facing, both ways
     for(k=0;k<CASES;k++)for(dir=0;dir<8;dir++)action(k,(u8)(dir&3),dir&4?&W->cover[0]:RT_NULL,0);
     printf("monster-gestures every facing: %u checks\n",(u16)(checks-n));digest=both;checks=n;}
#endif
}
#ifndef __m68k__
int main(int n,char **v){sw_init(161);trials((s16)(n>1?atoi(v[1]):-1));printf("monster-gestures %08lX failures %u checks %u\n",(unsigned long)digest,failures,checks);return failures!=0;}
#else
void _main(void){body_runtime_main();trials(-1);BENCH_VALUE(digest);BENCH_VALUE(failures);BENCH_VALUE(checks);}
#endif
