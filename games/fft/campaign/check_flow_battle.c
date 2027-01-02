// Bounded source-backed campaign flow checks; screenshots are review candidates.
#if defined(FLOW_GARILAND_RESULTS_ONLY)||defined(FLOW_GARILAND_AFTERMATH_ONLY)
#define FLOW_GARILAND_LATE_ONLY
#endif
#if defined(FLOW_GARILAND_EARLY_ONLY)||defined(FLOW_GARILAND_LATE_ONLY)
#define FLOW_GARILAND_ONLY
#endif
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef _main
#define _main flow_runtime_main
#define game_render flow_no_frame_render // fixture draws real screens explicitly after runtime setup
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef game_render
void flow_no_frame_render(void){}
#undef _main
#define _main __main
#undef off
#endif
#include "flow_battle.c"
#include "save.h"
#ifndef __m68k__
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>
static const char *out;
#endif
static u16 checks,failures;
static u32 hash=17;
static u32 upper_screen(void)
{
    u16 n=48*RT_PBYTES;u32 h=17;
    const u8 *p=rt_light,*q=rt_dark;
    while(n--){h=(h<<1|h>>31)^*p++;h=(h<<1|h>>31)^*q++;}
    return h;
}
static void check(u8 ok
#ifndef __m68k__
                  ,u16 line
#endif
                  )
{
    checks++;hash=(hash<<3)+(hash>>29)+ok;
    if(!ok){failures++;
#ifndef __m68k__
        printf("flow failure line %u\n",line);
#else
        BENCH_VALUE(checks); // native ordinal; PC failures retain their source line
#endif
    }
}
#ifdef __m68k__
#define CHECK(v) check((v))
#else
#define CHECK(v) check((v),__LINE__)
#endif
// Split the instrumented native late fixture at the scene/results boundary.
// Results still execute the full setup; the companion checks every prefix
// assertion. The complete PC fixture retains all assertions in one run.
#ifdef FLOW_GARILAND_RESULTS_ONLY
#define PRECHECK(v) ((void)(v))
#else
#define PRECHECK(v) CHECK(v)
#endif
static void flush_save(void)
{
#ifdef __m68k__
    if(sv_data){
        if(sv_data!=(const u8 *)battle_state+sizeof(State)) {
            failures++;BENCH_VALUE(0xBADC0DE); // pending bytes must survive Work/module teardown
        }
        save_write();sv_data=0;
    }
#endif
}
static void shot(
#ifndef __m68k__
                 const char *name
#else
                 void
#endif
                 )
{
    u8 i,p,x;u16 y;
    if(st.open_stage||st.open_fade)for(i=0;i<100;i++) {
        rt_prev=rt_keys;rt_keys=0;game_update();game_render();
    }
    for(i=0;i<16;i++){W->actor_budget=255;W->ac_now++;W->hold=W->frz=0;game_render();}
    for(p=0;p<2;p++)for(y=0;y<100;y++)for(x=0;x<20;x++)
        hash=(hash<<3)+(hash>>29)+(p?((u8 *)rt_dark):((u8 *)rt_light))[y*RT_PBYTES+x];
#ifndef __m68k__
    if(out){char p[512];snprintf(p,sizeof p,"%s/%s.png",out,name);sw_write_png(p,1);}
#else
    BENCH_SHOT(rt_dark);
#endif
}
#ifdef __m68k__
#define SHOT(name) shot()
#else
#define SHOT(name) shot(name)
#endif
#ifndef __m68k__
// Gariland's quarrel (event 11, map_cue.inc): as Ramza's first turn starts, once, Delita and the
// thief standing; the battle's own faces come back after it.
static void quarrel(u8 delita)
{
    u16 k;u8 i,face[UNIT_CAPACITY],turned=0,seen=0;
    game_scenario(200);st.unit[U_RAMZA].ct=100;             // (his turn first)
    if(!delita){st.unit[0].hp=0;st.unit[0].dc=3;}
    for(k=0;k<2000&&(st.act!=U_RAMZA||st.mode!=M_MENU||st.open_stage||st.open_fade||st.banner||!st.rounds);k++) {
        u8 was=st.open_stage;
        rt_prev=rt_keys;rt_keys=was&&k&1?K_ENTER:0;CHECK(game_update());
        if(!was)for(i=0;i<NUNIT;i++)face[i]=st.unit[i].face;    // (its update ends the turn before)
        game_render();
        if(st.open_stage==6){if(!seen){seen=1;CHECK(st.act==U_RAMZA);}
            for(i=0;i<NUNIT;i++)turned|=st.unit[i].face!=face[i];}
        else if(was==6)for(i=0;i<NUNIT;i++)CHECK(st.unit[i].face==face[i]);
    }
    CHECK(k<2000);CHECK(seen==delita&&turned==delita);CHECK(!map_cue(U_RAMZA));
    rt_prev=rt_keys=0;
}
// A battle's first sequence, from the sky where the source's camera comes down (MS_SKY, tools/sky_openings.py):
// all white, then down to the line's own framing in one move, without a line; a key lands at once.
static void sky_opening(u16 door,u8 falls)
{
    u8 pass;s16 land=0;
    for(pass=0;pass<2;pass++) {
        u16 k,i,ink=0;s16 last=-RT_H,at[6];u8 on;
        game_scenario(door);rt_prev=rt_keys=0;st.open_stage=0;map_start(0);game_render();   // (0: from nothing, not on from its own line)
        CHECK(SKY_SEQ(map_first(0))==falls&&(st.quit==SKY_FALL)==falls);
        if(!falls)return;
        for(i=0;i<RT_H*RT_PBYTES;i++)ink|=((u8 *)rt_light)[i]|((u8 *)rt_dark)[i];
        CHECK(!ink&&st.camy==-SKY_TOP);
        for(k=0;k<200&&st.quit==SKY_FALL;k++) {
            CHECK(st.camy>=last&&W->dialog_key==0xFFFF);last=st.camy;
            rt_prev=0;rt_keys=pass&&k==9?K_ENTER:0;CHECK(game_update());game_render();
        }
        CHECK(pass?k==10:k>25&&k<120);
        at[0]=st.camx;at[1]=st.camy;memcpy(at+2,W->f2f,8);on=W->f2f_on;   // the first line's framing: no second move
        for(i=0;i<40;i++){rt_prev=rt_keys=0;CHECK(game_update());game_render();}
        CHECK(!st.quit&&st.open_stage&&W->dialog_key==st.open_beat&&st.camy>=0);
        CHECK(on==W->f2f_on&&(on?!memcmp(at+2,W->f2f,8):at[0]==st.camx&&at[1]==st.camy));
        if(pass)CHECK(land==(W->f2f_on?W->f2f[1]:st.camy));
        land=W->f2f_on?W->f2f[1]:st.camy;
    }
}
// A battle's opening shows its field on every frame once it has landed: a turn that aims at someone not there yet
// (IN_LATER) left the map, three blank frames (Mandalia, the user, 2027-01-01).
static void never_blank(u16 door)
{
    u16 k,i,blank=0;u8 landed=0;
    game_scenario(door);rt_prev=rt_keys=0;
    for(k=0;k<4000&&!(st.mode==M_MENU||(landed&&!st.open_stage));k++) {
        u16 ink=0;
        rt_prev=0;rt_keys=k%12==11&&landed?K_ENTER:0;CHECK(game_update());game_render();
        if(st.open_fade||st.quit==SKY_FALL||!st.open_stage)continue;
        for(i=0;i<RT_H*RT_PBYTES;i++)ink|=((u8 *)rt_light)[i]|((u8 *)rt_dark)[i];
        landed|=ink!=0;if(landed&&!ink)blank++;
    }
    if(blank||!landed)printf("opening %u: %u blank frames\n",door,blank);
    CHECK(landed&&!blank&&k<4000);rt_prev=rt_keys=0;
}
// The Windmill Shed's three cues (events 48, 49, 4A), each after the one before: Delita's turn,
// Wiegraf's once he has 3/4 of his HP or less, Ramza's; none without its speakers.
static u8 seen_by(u8 i,u8 rot)                    // MOVE_SEEN: that unit's tile shows in that view
{
    u16 c=UNIT_CELL(&st.unit[i]);
    return (u8)(cdesc[CD(MOVE_SEEN)+(c>>1)]>>((c&1)*4+rot)&1);
}
static void windmill_lines(u8 split)              // the lines under way, to their end: the camera still while one is read
{                                                 // (split 0, 1: every line's; 2: its own choice, never on two who fit)
    u16 k,at=0,n=0,who=RD16(map_seq(st.open_stage),3);s16 to[4],cx=0,cy=0;
    u8 i,q,stage=st.open_stage,face[UNIT_CAPACITY],cue=map_seq(stage)[2]&MS_CUE,beat=255,on=0,shown[4]={0,0,0,0};
    for(i=0;i<NUNIT;i++){face[i]=st.unit[i].face;if(who>>i&1)for(q=0;q<4;q++)shown[q]+=seen_by(i,q);}
    for(k=0;k<4000&&st.open_stage==stage&&!(n&&st.open_fade);k++) {
        // each line stays 40 frames before its key: the longest glide of the map takes 28
        rt_prev=rt_keys;rt_keys=k-at>38&&k%40>38?K_ENTER:0;CHECK(game_update());game_render();
        if(st.open_stage!=stage||st.open_fade||st.open_beat==CUE_NEW||st.turn||W->f2f_on&F2F_DUE)continue;
        if(st.open_beat!=beat) {
            beat=st.open_beat;n++;at=k;
            for(q=0;q<4;q++)CHECK(shown[q]<=shown[st.rot]);     // no other view shows more of the speakers
        }
        if(k-at==37) {
            memcpy(to,W->f2f,sizeof to);cx=st.camx;cy=st.camy;on=W->f2f_on;CHECK(split>1||on==split);
            for(i=0;!(who>>i&1);i++);for(q=(u8)(i+1);q<NUNIT&&!(who>>q&1);q++);
            if(q<NUNIT&&!(who>>(q+1))) {         // two speakers: split when they are not on the screen together, only then
                Feet a=unit_feet(st.rot,i),b=unit_feet(st.rot,q);
                CHECK(on==(abs(a.x-b.x)>F2F_NEAR_W||abs(a.y-b.y)>F2F_NEAR_H));
                CHECK(on||(a.x>=cx&&b.x>=cx&&a.x<=cx+RT_W&&b.x<=cx+RT_W&&a.y>=cy&&b.y>=cy&&a.y<=cy+RT_H&&b.y<=cy+RT_H));
            }
        }
        else if(k-at>37)CHECK(W->f2f_on==on&&(on?!memcmp(to,W->f2f,sizeof to):cx==st.camx&&cy==st.camy));
    }
    CHECK(k<4000&&n>1);rt_prev=rt_keys=0;
    if(cue)for(i=0;i<NUNIT;i++)CHECK(st.unit[i].face==face[i]);
}
// The slot onto the tile farthest from that unit (far), or one hidden in the view under way and seen in another.
static u8 windmill_place(u8 i,u8 from,u8 far)
{
    u8 x,z,to=UNIT_CELL(&st.unit[i]);s16 best=-1;
    Feet a=unit_feet(st.rot,from);
    for(z=0;z<MAP_H;z++)for(x=0;x<MAP_W;x++) {
        s16 d;Feet f;u8 q,seen=0;
        unit_place(&st.unit[i],(u8)(z*MAP_W+x));f=unit_feet(st.rot,i);
        for(q=0;q<4;q++)seen|=(u8)(seen_by(i,q)<<q);
        d=far?(s16)(abs(f.x-a.x)+2*abs(f.y-a.y)):(s16)(!(seen>>st.rot&1)&&seen);
        if(far&&seen!=15)continue;
        if(d>best&&d){best=d;to=(u8)(z*MAP_W+x);}
    }
    unit_place(&st.unit[i],to);return best>0;
}
static void windmill(u8 blow)
{
    Unit *w;
    game_scenario(1600);w=&st.unit[1];
    CHECK(st.unit[0].gfx==UG_DELITA&&w->gfx==UG_WIEGRAF&&w->hp==w->max_hp);
    CHECK(!map_cue(1)&&!map_cue(U_RAMZA)&&!map_cue(2));
    st.unit[U_RAMZA].hp=0;CHECK(!map_cue(0));st.unit[U_RAMZA].hp=st.unit[U_RAMZA].max_hp;
    w->hp=1;CHECK(!map_cue(1));w->hp=w->max_hp;             // (Delita has not spoken yet)
    CHECK(map_cue(0));windmill_lines(2);CHECK(!st.open_stage);CHECK(!map_cue(0)&&!map_cue(1)&&!map_cue(U_RAMZA));
    w->hp=(s16)(w->max_hp*3/4+1);CHECK(!map_cue(1));
    w->hp=(s16)(w->max_hp*3/4);CHECK(!map_cue(0)&&!map_cue(U_RAMZA));CHECK(map_cue(1));
    {   // both on one screen: one still camera between them
        u8 at=UNIT_CELL(&st.unit[U_RAMZA]);
        if(blow){CHECK(windmill_place(U_RAMZA,1,1));windmill_lines(2);}      // (the second run: as far as the map goes)
        else{unit_place(&st.unit[U_RAMZA],(u8)(UNIT_CELL(w)-MAP_W));windmill_lines(0);}
        unit_place(&st.unit[U_RAMZA],at);
    }
    CHECK(!map_cue(1));
    {   // behind the scenery: the battle turns to a view that shows them, then he speaks
        u8 rot,at=UNIT_CELL(&st.unit[U_RAMZA]);
        for(rot=0;rot<4&&!(st.rot=rot,windmill_place(U_RAMZA,1,0));rot++);
        CHECK(rot<4);scene_rot=vbuf_rot=255;
        CHECK(map_cue(U_RAMZA));windmill_lines(2);CHECK(st.rot!=rot);CHECK(!map_cue(U_RAMZA)&&!map_cue(0)&&!map_cue(1));
        unit_place(&st.unit[U_RAMZA],at);
    }
    // the battle ends as he comes down to a quarter, the others standing
    CHECK(W->goal);w->hp=(s16)(w->max_hp*3/10);CHECK(battle_outcome()==END_NONE);
    w->hp=(s16)(w->max_hp/4);CHECK(battle_outcome()==END_VICTORY);
    if(blow){w->hp=0;w->dc=3;CHECK(battle_outcome()==END_VICTORY);}     // (a strong party: one blow)
    // his word after it (event 4B): he is there, the other enemies too until they all leave
    {
        u16 k;
        end_battle(END_VICTORY);
        for(k=0;k<300&&!(st.open_stage&&map_seq(st.open_stage)&&map_seq(st.open_stage)[2]&MS_AFTER&&!st.open_fade);k++) {
            rt_prev=rt_keys;rt_keys=0;CHECK(game_update());game_render();
        }
        CHECK(k<300&&!(st.scene_hide&6)&&w->hp);
        windmill_lines(2);
    }
}
#endif
static void trials(void)
{
    u8 i;u16 selected=0;Save input;
    CHECK(flow_bank&&flow_ui&&W);if(!flow_bank||!W)return;
    // The preserved pilot fixture is FSV8. Use the real migration reader,
    // including its new service tail, rather than requiring its old file size.
    CHECK(save_load(&input)&&!memcmp(input.magic,SAVE_MAGIC,4)&&input.n==7);
#ifdef FLOW_FIRST_FRAME_ONLY
    game_scenario(261);
    for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_ENEMY){st.unit[i].hp=0;st.unit[i].dc=3;}
    {
        u32 before;
        for(i=0;i<16;i++){W->actor_budget=255;W->ac_now++;game_render();}
        before=upper_screen();end_battle(END_VICTORY);W->actor_budget=255;game_render();
        CHECK(upper_screen()==before);CHECK(!st.story_done&&!st.open_stage&&st.open_clock==0);
        SHOT("kill-first-frame");
    }
    return;
#endif
    game_scenario(261);
    for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_PLAYER&&st.unit[i].x<MAP_W)selected|=(u16)(1U<<st.unit[i].slot);
    if(input.flags[0]&2) {
        prepare_rewards();save_campaign();flush_save();return;
    }
#ifndef FLOW_GARILAND_LATE_ONLY
    CHECK(selected==0x5d&&st.party_in); // selected0,2,3,4,6; reserve1,5 stay in the save
    CHECK(st.unit[U_RAMZA].max_hp==52);
    for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_PLAYER&&st.unit[i].x<MAP_W) {
        u8 j;for(j=0;j<input.deploy_n;j++)if(input.deploy[j][0]==st.unit[i].slot)break;
        CHECK(j<input.deploy_n&&st.unit[i].x==input.deploy[j][1]&&st.unit[i].z==input.deploy[j][2]);
    }
    SHOT("gariland-deployed");
    game_scenario(200);CHECK(st.open_stage==OPEN_GATE);
    for(i=0;i<NUNIT;i++)CHECK(!st.unit[i].ct);
    SHOT("gariland-before-dialogue");
    for(i=0;i<NUNIT;i++)CHECK(!st.unit[i].ct);
#ifndef __m68k__
    sky_opening(200,1);quarrel(1);quarrel(0);
#endif
#ifdef FLOW_GARILAND_EARLY_ONLY
    return;
#endif
#endif
    // The Potion trophy holder's crystal is taken: its trophy still counts, as in the
    // original. KO allies stay ordinary KO.
    game_scenario(261);
    for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_ENEMY){st.unit[i].hp=0;st.unit[i].dc=3;}
    prepare_rewards();PRECHECK(st.reward_n==3&&st.reward_bonus==2000);
    st.unit[2].dc=DC_CRYSTAL;st.unit[3].dc=DC_GONE;st.unit[3].x=255;
    st.unit[7].hp=0;st.unit[7].dc=2;
    st.reward_ready=0;st.reward_base=0;st.unit[1].money_modifier=0;prepare_rewards();PRECHECK(st.reward_bonus==0);
    st.unit[1].money_modifier=20;st.reward_ready=0;st.reward_base=0;
#ifndef FLOW_GARILAND_ONLY
    {
        u32 before;u8 j;
        st.end=END_VICTORY;              // (everyone stopped, a monster too: fft.c unit_frame)
        for(j=0;j<16;j++){W->actor_budget=255;W->ac_now++;game_render();}
        st.end=0;before=upper_screen();
        end_battle(END_VICTORY); // the kill's actual first render, before any update
        W->actor_budget=255;game_render();
        CHECK(upper_screen()==before); // no darkening/congratulations before dialogue
        CHECK(!st.story_done&&!st.open_stage&&st.open_clock==0);
    }
#else
    end_battle(END_VICTORY);
#endif
    PRECHECK(st.reward_base==500&&st.reward_bonus==2000&&st.reward_n==3);
    rt_prev=rt_keys=0;PRECHECK(game_update());
    SHOT("gariland-after-dialogue");
    // The field as the fight left it: the enemies go before Ramza's line, not at once (event 00C).
    PRECHECK(!st.scene_hide&&st.unit[7].hp==0&&st.unit[7].dc==2);
    PRECHECK(W->dialog_face!=255);
    // Complete the actual post-scene fade/handoff rather than bypassing it.
    // [SHIFT] asks first, No under the glove; Yes leaves.
    rt_prev=0;rt_keys=K_B;PRECHECK(game_update()&&st.quit==1&&!st.story_done);
    rt_prev=0;rt_keys=K_UP;PRECHECK(game_update()&&st.quit==2);
    rt_prev=0;rt_keys=K_ENTER;PRECHECK(game_update());
    for(i=0;i<24;i++){rt_prev=rt_keys;rt_keys=0;PRECHECK(game_update());game_render();}
    PRECHECK(st.story_done&&!st.open_stage&&st.mode==M_END&&st.end==END_VICTORY);
#ifndef FLOW_GARILAND_AFTERMATH_ONLY
    for(i=0;i<3;i++) {
        st.open_clock=160; // settled review; production starts each page at zero
        CHECK(st.reward_page==i);SHOT(i==0?"victory-1":i==1?"victory-2":"victory-3");
        rt_prev=0;rt_keys=i&1?K_A:K_ENTER;CHECK(game_update());
        CHECK(!st.open_clock);
        if(i<2){rt_prev=rt_keys;rt_keys=0;CHECK(game_update());CHECK(st.open_clock==1);}
    }
    CHECK(st.reward_page==LAST_PAGE);   // the field again, then the sky (brave_faith_ui.inc)
    for(i=0;i<250&&(rt_prev=rt_keys=0,game_update());i++)game_render();
    CHECK(i>=60&&i<250);
    CHECK(st.open_handoff); // normal result confirmation saves and returns to the supervisor
    flush_save();
#endif
}
#ifndef __m68k__
int main(int argc,char **argv)
{
    out=argc>1?argv[1]:RT_NULL;if(argc>2&&*argv[2]=='w'){sw_init(1600);sky_opening(1600,1);windmill(0);windmill(1);{static const u16 door[]={100,200,1000,1200,1400,1600,1700,1800,2000};u8 i;for(i=0;i<9;i++)never_blank(door[i]);}}
    else {sw_init(261);trials();}
    printf("flow %08lX failures %u checks %u\n",(unsigned long)hash,failures,checks);return failures!=0;
}
#else
void _main(void)
{
    void *planes;
    flow_runtime_main();planes=malloc(2*RT_PSIZE);rt_dark=planes;rt_light=(u8 *)planes+RT_PSIZE;
    trials();BENCH_VALUE(hash);BENCH_VALUE(failures);BENCH_VALUE(checks);
    free(planes);
}
#endif
