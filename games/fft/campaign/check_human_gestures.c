// A human attacker's gestures (skill fft-unit-gestures) through the shipped clock and renderer,
// on Ramza: check_human_gestures.py names each case's ability, the range of the weapon in hand
// (0: bare hands), its kind and the action's wait. Film: argv case [+100: the poses before].
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#include "gariland.c"
static u16 checks,failures;static u32 digest=17;
#define CHECK(a,b) do{long x_=(long)(a),y_=(long)(b);checks++;digest=(digest<<1|digest>>31)^(u32)x_;\
    if(x_!=y_){failures++;printf("human-gestures line%d case%d tick%d: %ld expected %ld\n",__LINE__,at,tick,x_,y_);}}while(0)
static const struct {u16 ability;u8 reach,kind,need;} cases[]={
#include "human_gesture_cases.h"
};
#define CASES (sizeof cases/sizeof *cases)
static u8 me;static s16 at,tick;
static u32 pixels(void)
{
    u32 hash=17;u16 p,k;
    for(p=0;p<2;p++)for(k=0;k<100*RT_PBYTES;k++)hash=(hash<<1|hash>>31)^((u8 *)(p?rt_dark:rt_light))[k];
    return hash;
}
static u8 arm(u8 reach)                         // the first weapon of that range
{
    u8 k;if(!reach)return 255;
    for(k=1;k<128;k++)if(items[k].wp&&items[k].reach==reach)return k;
    return 255;
}
static void face(u8 dir)
{
    u8 f;for(f=0;f<4;f++){st.unit[me].face=f;if(unit_direction(0,me)==dir)return;}
}
static void action(u16 k,u8 dir,u8 shots,u8 before)
{
    u8 held=0,blade=0,kinds=0,prev=255,pose;u32 now,last=0;u16 changes=0;char name[40];
    u8 light=cases[k].kind==GK_SUMMON?CHARGE_SUMMON:cases[k].kind==GK_SPELL||cases[k].kind==GK_RUIN?CHARGE_SPELL:0;
    s16 last_t=light?ACT_BLOW-1:ACT_HIT-1;
    at=(s16)k;tick=0;
    st.unit[me].eq[EQ_WEAPON]=arm(cases[k].reach);st.unit[me].eq[EQ_SHIELD]=255;
    st.mode=M_ACT;st.atk=me;st.tgt=(u8)(me?0:1);st.hit=0;st.abil=cases[k].ability;st.act_t=ACT_WIND-1;st.hand=0;face(dir);
    for(;st.act_t<ACT_HIT+8&&tick<120;tick++){
        if(monster_body_hold()){held++;if(light)CHECK(st.act_t,ACT_BLOW-1);}else st.act_t++;   // the lights: before the blow
        if(st.act_t>=ACT_WIND&&st.act_t<ACT_BLOW)CHECK(W->charge?W->gest[1]:0,light);
        else CHECK(W->charge,0);
        if(!tick){
            CHECK(W->gest_blow,cases[k].kind==GK_FIST?1:cases[k].kind!=GK_STRIKE&&cases[k].kind!=GK_RUIN?0:cases[k].reach==1?2:1);CHECK(W->body_need,cases[k].need);
            if(before){W->gest_blow=st.abil==NO_ABIL&&cases[k].reach?1+(cases[k].reach==1):0;memset(W->gest,0,sizeof W->gest);W->body_need=0;}
        }
        draw_rect(0,0,160,100,C_LGRAY);draw_unit_covered(80,72,0,me,RT_NULL);
        now=pixels();digest=(digest<<1|digest>>31)^now;changes+=now!=last;last=now;
        if(blade_pose(me)>1)blade=1;
        pose=armed_pose(me);if(!pose)pose=(u8)(32+unit_pose(me));
        {u8 d=unit_direction(0,me),own=armed_pose(me);      // the picture on screen is that pose's own
         if(!own&&unit_pose(me)>=P_GEST)own=(u8)(unit_pose(me)-P_GEST);
         if(own)CHECK(W->actor_key[me],ACTOR_KEY(ACTOR_ARMED+st.unit[me].gfx*UNIT_BODY_N+(d>>1)*(UNIT_BODY_N/2)+(d&1)*(UNIT_BODY_N/4)+own-1));}
        if(st.act_t<ACT_HIT&&pose!=prev){kinds++;prev=pose;}
        if(shots){sprintf(name,"gesture-%03d.png",tick);sw_write_png(name,1);}
    }
    if(before)return;
    CHECK(st.act_t,ACT_HIT+8);
    CHECK(held,cases[k].need>last_t-ACT_WIND?cases[k].need-(last_t-ACT_WIND):0);
    CHECK(blade,(cases[k].kind==GK_STRIKE||cases[k].kind==GK_RUIN)&&cases[k].reach==1);
    if(cases[k].kind==GK_CROUCH||cases[k].kind==GK_HALF)CHECK(kinds,1);   // still in the original
    else CHECK(kinds>1,1);
    CHECK(changes>1,1);
}
static void charge(u8 dir,u8 shots)             // a spell being charged: it sways, still from the back
{
    u16 changes=0;u32 now,last=0;char name[40];
    at=-1;st.mode=M_MENU;st.pending[me].state=1;face(dir);
    for(tick=0;tick<40;tick++){
        st.tick=(u16)tick;draw_rect(0,0,160,100,C_LGRAY);draw_unit_covered(80,72,0,me,RT_NULL);
        now=pixels();digest=(digest<<1|digest>>31)^now;changes+=now!=last;last=now;
        if(shots){sprintf(name,"gesture-%03d.png",tick);sw_write_png(name,1);}
    }
    if(!shots)CHECK(changes,dir&1?1:5);
    st.pending[me].state=0;st.tick=0;
}
int main(int n,char **v)
{
    s16 only=(s16)(n>1?atoi(v[1]):-1);u8 dir=(u8)(n>2?atoi(v[2]):0);u16 k,cell;Unit *u;
    sw_init(161);me=(u8)CD(RAMZA);u=&st.unit[me];
    st.mode=M_MENU;st.banner=st.open_stage=st.open_fade=st.end=0;st.morph_mask=0;
    st.rot=0;st.camx=st.camy=0;st.pending[me].state=0;st.tick=0;
    u->hp=u->max_hp=50;u->dc=3;memset(&u->statuses,0,sizeof u->statuses);
    for(cell=0;cell<MAP_N;cell++){unit_place(u,cell);if(!unit_in_water(me))break;}
    ensure_scene(st.rot);W->cover[me].depth=0;W->cover[me].wet=0;
    if(only>=0){k=(u16)(only%100);if(k>=CASES)charge(dir,1);else action(k,dir,1,only>=100);return 0;}
    for(k=0;k<CASES;k++)for(dir=0;dir<4;dir++)action(k,dir,0,0);
    for(dir=0;dir<4;dir++)charge(dir,0);
    printf("human-gestures %08lX failures %u checks %u\n",(unsigned long)digest,failures,checks);
    return failures!=0;
}
