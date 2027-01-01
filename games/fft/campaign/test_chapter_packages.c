/* Shared package parser and the actual supervisor policy, PC and real 68000. */
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#include "../../../tools/m68kbench/bench.h"
#else
#include <stdio.h>
#include <stdlib.h>
#endif
#include "pack_story.h"

static unsigned char core[4096],pack[8192],saved[3202];
static unsigned short core_n,pack_n,checks,failures,calls,stop_at,map_returns;
static unsigned short programs[64],arguments[64],reset_count;
static unsigned long hash=17;
static const char *hidden,*short_file;
static unsigned char same_name(const char *a,const char *b)
{unsigned short n=(unsigned short)strlen(a);return n==strlen(b)&&!memcmp(a,b,n);}
#ifndef __m68k__
typedef struct {char name[9];unsigned char *p;unsigned short n;} Cached;
static Cached cache[128];static unsigned short cache_n;   /* core + chapter: 77 on 2026-12-04 */
#endif
static const unsigned char *actual_file(const char *name,unsigned short *size)
{
#ifdef __m68k__
    char sym[12];unsigned short n=(unsigned short)strlen(name);SYM_ENTRY *e;const unsigned char *p;
    sym[0]=0;memcpy(sym+1,name,n+1);e=SymFindPtr(sym+n+1,0);if(!e)return 0;
    p=HeapDeref(e->handle);*size=*(const unsigned short *)p;return p+2;
#else
    unsigned short i;char path[64];FILE *f;long n;
    for(i=0;i<cache_n;i++)if(same_name(cache[i].name,name)){*size=cache[i].n;return cache[i].p;}
    sprintf(path,"%s.payload",name);f=fopen(path,"rb");if(!f)return 0;
    fseek(f,0,SEEK_END);n=ftell(f);rewind(f);if(n>65520||cache_n==128){fclose(f);return 0;}
    i=cache_n++;strcpy(cache[i].name,name);cache[i].n=(unsigned short)n;
    cache[i].p=malloc(n);if(fread(cache[i].p,1,n,f)!=(unsigned long)n)exit(2);fclose(f);
    *size=cache[i].n;return cache[i].p;
#endif
}
static const unsigned char *read_file(const char *name,unsigned short *size)
{
    const unsigned char *p;
    if(hidden&&same_name(name,hidden))return 0;
    if(same_name(name,"ffcore")){*size=core_n;p=core;}
    else if(same_name(name,"ffpack")){*size=pack_n;p=pack;}
    else p=actual_file(name,size);
    if(p&&short_file&&same_name(name,short_file))(*size)--;
    return p;
}
static void check(unsigned short ok,unsigned short line)
{
    checks++;hash=((hash<<3)|(hash>>29))^ok;
    hash&=0xffffffffUL;
    if(!ok){failures++;
#ifndef __m68k__
        printf("package failure at %u\n",line);
#else
        BENCH_VALUE(line);
#endif
    }
}
#define CHECK(x) check((x)!=0,__LINE__)
static void repair(unsigned char *p)
{
    unsigned short end=fp_word(p+4),c=fp_check(p,(unsigned short)(end-2));
    p[end-2]=(unsigned char)(c>>8);p[end-1]=(unsigned char)c;
}
static void progress(FpProgress *s)
{memcpy(s->flags,saved+4,32);s->flow=saved[3114];}
static void reset(void)
{memset(saved+4,0,32);saved[3114]=0;reset_count++;}
static unsigned char lose_once,lose_code;  /* the code: why, 0 a battle left (over_code.h) */
static unsigned short map_door;   /* what the map answers once: the story's waiting place */
static unsigned short child(unsigned char program,unsigned short arg)
{
    programs[calls]=program;arguments[calls]=arg;calls++;
    if(calls==stop_at)return 0;
    if(program==FP_BATTLE&&lose_once){lose_once=0;return lose_code;}   /* lost: nothing saved */
    if(program==FP_BATTLE&&arg/100==1)saved[4]|=1;
    if(program==FP_BATTLE&&arg/100==2){saved[4]|=2;saved[3114]=4;}
    if(program==FP_BATTLE&&arg==1000)saved[4]|=4;
    if(program==FP_BATTLE&&arg==1200)saved[4]|=128;
    if(program==FP_BATTLE&&arg==1400)saved[5]|=1;
    if(program==FP_BATTLE&&arg==1600)saved[5]|=4;
    if(program==FP_BATTLE&&arg==1700)saved[5]|=16;
    if(program==FP_BATTLE&&arg==1800)saved[5]|=128;
    if(program==FP_BATTLE&&arg==2000)saved[6]|=32;
    if(program==FP_BATTLE&&arg==2200)saved[6]|=64;
    if(program==FP_SCENE&&arg==25)saved[5]|=32;
    if(program==FP_SCENE&&arg==26)saved[5]|=64;
    if(program==FP_SCENE&&arg==27)saved[6]|=1;
    if(program==FP_SCENE&&arg==28)saved[6]|=2;
    if(program==FP_SCENE&&arg==29)saved[6]|=4;
    if(program==FP_SCENE&&arg==30)saved[6]|=8;
    if(program==FP_SCENE&&arg==31)saved[6]|=16;
    if(program==FP_SCENE&&arg==33)saved[7]|=1;
    if(program==FP_SCENE&&arg==1)saved[3114]=1;
    if(program==FP_SCENE&&arg==16)saved[4]|=8;
    if(program==FP_SCENE&&arg==17)saved[4]|=16;
    if(program==FP_SCENE&&arg==18)saved[4]|=32;
    if(program==FP_SCENE&&arg==19)saved[4]|=64;
    if(program==FP_SCENE&&arg==21)saved[5]|=2;
    if(program==FP_SCENE&&arg==24)saved[5]|=8;
    if(program==FP_DEPLOY&&arg==200)saved[3114]=2;
    if(program==FP_SCENE&&arg==2)saved[3114]=3;
    if(program==FP_MAP){
        if(map_door){unsigned short r=map_door;map_door=0;return r;}
        if(map_returns==1)return 1;
        if(map_returns==2)return 2;
        if(map_returns==3){map_returns=0;return 9999;}  /* a band no chapter carries (99) */
        if(map_returns)map_returns--;
        return 0;
    }
    if(program==FP_MANAGE)map_returns=0;
    if(program==FP_TITLE&&arg==3){map_returns=0;return 3;}
    return 1;
}
/* What the handover puts in the map's argument: the code, plus the chapter the
   player should install next once this one is over (FP_MAP_LAST: none follows). */
static unsigned short map_arg(const unsigned char *flags,unsigned short code)
{
    unsigned short n=fp_word(pack+28);
    return (unsigned short)(code+FP_MAP_CHAPTER*(fp_flag(flags,fp_word(pack+26))
        ?(n!=FP_NONE&&n<FP_MAP_LAST?n:FP_MAP_LAST):0));
}
static void prepare(unsigned char flags,unsigned char flow)
{
    memset(saved,0x5a,sizeof saved);memcpy(saved,"FSV4",4);memset(saved+4,0,32);
    saved[4]=flags;saved[3114]=flow;calls=stop_at=map_returns=reset_count=lose_once=lose_code=map_door=0;
    hidden=short_file=0;
}
static void trials(void)
{
    unsigned short n,i,j,start;unsigned char original,value;const unsigned char *p;char bad[9];FpNotice notice;
    p=actual_file("ffcore",&core_n);if(!p||core_n>sizeof core){CHECK(0);return;}memcpy(core,p,core_n);
    p=actual_file("ffpack",&pack_n);if(!p||pack_n>sizeof pack){CHECK(0);return;}memcpy(pack,p,pack_n);
    CHECK(fp_size(core,core_n,1));CHECK(fp_size(pack,pack_n,0));
    CHECK(fp_letter(pack,0)=='o');CHECK(fp_letter(pack,1)=='g');CHECK(fp_letter(pack,9)=='y');CHECK(fp_letter(pack,10)=='e');CHECK(fp_letter(pack,11)=='4');CHECK(fp_letter(pack,12)=='x');CHECK(fp_letter(pack,13)=='5');CHECK(fp_letter(pack,14)=='3');CHECK(fp_letter(pack,15)=='6');CHECK(fp_letter(pack,16)=='7');CHECK(fp_letter(pack,17)=='8');CHECK(fp_letter(pack,18)=='v');CHECK(fp_letter(pack,19)=='9');CHECK(fp_letter(pack,20)=='1');CHECK(fp_letter(pack,21)=='2');CHECK(fp_letter(pack,22)=='0');CHECK(fp_letter(pack,23)=='w');CHECK(!fp_letter(pack,24));
    for(i=0;i<48;i++)CHECK(!fp_size(pack,i,0));
    CHECK(fp_size(pack,(unsigned short)(pack_n-6),0));
#ifdef __m68k__
    BENCH_BEGIN(60);
#endif
    CHECK(fp_preflight(read_file,bad)==FP_OK);
#ifdef __m68k__
    BENCH_END(60);
#endif
    for(i=0;i<2;i++){
        unsigned char *data=i?pack:core;
        unsigned short size=i?pack_n:core_n;
        for(j=0;j<size;j++){
            data[j]^=1;CHECK(!fp_size(data,size,(unsigned char)!i));data[j]^=1;
        }
    }
    hidden="ffcore";CHECK(fp_preflight(read_file,bad)==FP_MISSING_CORE);
    hidden="ffpack";CHECK(fp_preflight(read_file,bad)==FP_MISSING_PACK);
    hidden="ffgr0";CHECK(fp_preflight(read_file,bad)==FP_MISSING_FILE);CHECK(same_name(bad,"ffgr0"));hidden=0;
    short_file="ffgr0";CHECK(fp_preflight(read_file,bad)==FP_BAD_FILE);short_file=0;
    pack[8]^=1;repair(pack);CHECK(fp_preflight(read_file,bad)==FP_WRONG_CORE);pack[8]^=1;repair(pack);
    original=pack[48];pack[48]=0;repair(pack);CHECK(!fp_size(pack,pack_n,0));pack[48]=original;repair(pack);
    original=pack[52];pack[52]=pack[48];repair(pack);CHECK(!fp_size(pack,pack_n,0));pack[52]=original;repair(pack);
    original=pack[57];pack[57]=2;repair(pack);CHECK(!fp_size(pack,pack_n,0));pack[57]=original;repair(pack);
    /* Resume every persisted pilot boundary without replaying a committed step. */
    for(i=0;i<6;i++){
        static const unsigned char flags[6]={0,1,1,1,3,3},flow[6]={0,0,1,2,4,4};
        static const unsigned char first[6]={FP_SCENE,FP_SCENE,FP_DEPLOY,FP_SCENE,FP_MAP,FP_MAP}; /* 1: Ovelia's abduction */
        prepare(flags[i],flow[i]);
        CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
        CHECK(programs[0]==first[i]);CHECK(!reset_count);
        CHECK(saved[1000]==0x5a&&saved[3201]==0x5a);CHECK(saved[4]==3);CHECK(saved[3114]==4);
    }
    /* The source asks to save once the Academy is over (TEST.EVT event 0x008, CallFunction
       0x43 function 6): the shipped pack marks that step, and only it. */
    start=fp_word(pack+38);
    for(i=0;i<fp_word(pack+32);i++){
        const unsigned char *s=pack+start+i*FP_STEP_BYTES;
        CHECK(s[1]==((s[0]==FP_SCENE&&(fp_word(s+2)==1||fp_word(s+2)==33))?FP_SAVE_PROMPT:
            ((s[0]==FP_DEPLOY&&(fp_word(s+2)==1000||fp_word(s+2)==1200||fp_word(s+2)==1400||fp_word(s+2)==1700||fp_word(s+2)==1800||fp_word(s+2)==2000))||(s[0]==FP_SCENE&&(fp_word(s+2)==16||fp_word(s+2)==18||fp_word(s+2)==23||fp_word(s+2)==26||fp_word(s+2)==29||fp_word(s+2)==31||fp_word(s+2)==32)))?FP_FROM_MAP:0));
    }
    for(i=1;i<=10;i++){
        unsigned char before[3202];prepare(0,0);stop_at=i;memcpy(before,saved,sizeof before);
        CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
        if(i==6){   /* the Save screen: declining it is no quit, the deployment follows */
            CHECK(programs[3]==FP_SCENE&&arguments[3]==22&&programs[4]==FP_SCENE&&arguments[4]==1);
            CHECK(programs[5]==FP_TITLE&&arguments[5]==3&&programs[6]==FP_DEPLOY);continue;
        }
        CHECK(calls==i);
        CHECK(saved[1000]==before[1000]&&saved[3201]==before[3201]);
    }
    /* Saved at the prompt (flow 1): Continue resumes at the deployment, no second prompt. */
    prepare(1,1);CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(programs[0]==FP_DEPLOY&&programs[1]==FP_SCENE&&programs[2]==FP_BATTLE);
    prepare(3,4);CHECK(fp_story(read_file,child,progress,reset,1,&notice)==FP_OK);CHECK(reset_count==1);
    prepare(0,0);CHECK(fp_story(read_file,child,progress,reset,99,&notice)==FP_OK);
    CHECK(programs[0]==FP_BATTLE&&arguments[0]==105);CHECK(programs[1]==FP_SCENE&&arguments[1]==22);
    CHECK(programs[2]==FP_SCENE&&arguments[2]==1);CHECK(programs[3]==FP_TITLE&&arguments[3]==3&&programs[4]==FP_DEPLOY);
    /* A normal start: a lost battle goes back to the title, Continue replays the battle. */
    prepare(1,3);lose_once=1;CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_OK);
    CHECK(programs[0]==FP_TITLE&&programs[1]==FP_BATTLE&&arguments[1]==200);
    CHECK(programs[2]==FP_TITLE&&programs[3]==FP_BATTLE&&arguments[3]==200);
    CHECK(programs[4]==FP_MAP);CHECK(saved[4]==3);CHECK(arguments[2]==0);
    /* Lost for a reason: the Game Over first, once; a new title after it knows nothing of it. */
    prepare(1,3);lose_once=1;lose_code=OVER_WHO+6;CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_OK);
    CHECK(programs[2]==FP_TITLE&&(arguments[2]&~OVER_FILES)==(OVER_ARG|(OVER_WHO+6)));
    CHECK(programs[3]==FP_BATTLE&&arguments[3]==200&&programs[4]==FP_MAP);CHECK(saved[4]==3);
    /* The chapter goes on from the map (Mandalia, below): nothing is announced. */
    CHECK(arguments[4]==map_arg(saved+4,0));
    /* A step marked save_prompt offers the Save screen once it completes. */
    prepare(1,3);start=fp_word(pack+38)+7*FP_STEP_BYTES;original=pack[start+1];pack[start+1]=FP_SAVE_PROMPT;repair(pack);
    CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(programs[0]==FP_BATTLE&&programs[1]==FP_TITLE&&arguments[1]==3&&programs[2]==FP_MAP);
    pack[start+1]=4;repair(pack);CHECK(!fp_size(pack,pack_n,0));pack[start+1]=original;repair(pack);
    /* The scene that waits there (Ramza's father, on leaving Gariland): it alone, then the map. */
    prepare(3,4);map_door=FP_SCENE_DOOR+16;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_SCENE&&arguments[1]==16&&programs[2]==FP_MAP);CHECK(saved[4]==11);
    /* ...and Mandalia is no story door before it. */
    prepare(3,4);map_door=1000;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_BATTLE&&programs[2]==FP_MAP);
    /* The chain that waits on the world map (Mandalia): nothing of it runs until the map
       answers its door; then its deployment, its battle and the scene that follows at once
       (event 018), and the map again. */
    prepare(11,4);CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==1&&programs[0]==FP_MAP&&arguments[0]==map_arg(saved+4,0));
    prepare(11,4);map_door=1000;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==5&&programs[1]==FP_DEPLOY&&arguments[1]==1000&&programs[2]==FP_BATTLE&&arguments[2]==1000);
    CHECK(programs[3]==FP_SCENE&&arguments[3]==17);
    CHECK(programs[4]==FP_MAP&&arguments[4]==map_arg(saved+4,0));CHECK(saved[4]==31);
    /* Arriving at Igros: its castle's scene (event 01A), the citadel at once (event 01C), then
       the map: Sweegy Woods waits there. */
    prepare(31,4);map_door=FP_SCENE_DOOR+18;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_SCENE&&arguments[1]==18&&programs[2]==FP_SCENE&&arguments[2]==19);
    CHECK(programs[3]==FP_MAP&&arguments[3]==map_arg(saved+4,0));CHECK(saved[4]==127);
    /* Sweegy Woods: its deployment, its battle, then the map. Dorter: the same with Wiegraf's scene
       (event 022, which sets nothing) between the two and the hut's (event 025) at once after it. */
    prepare(127,4);map_door=1200;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_DEPLOY&&arguments[1]==1200&&programs[2]==FP_BATTLE&&arguments[2]==1200);
    CHECK(programs[3]==FP_MAP&&arguments[3]==map_arg(saved+4,0));CHECK(saved[4]==255&&!saved[5]);
    prepare(255,4);map_door=1400;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==6&&programs[1]==FP_DEPLOY&&arguments[1]==1400&&programs[2]==FP_SCENE&&arguments[2]==20);
    CHECK(programs[3]==FP_BATTLE&&arguments[3]==1400&&programs[4]==FP_SCENE&&arguments[4]==21);
    CHECK(programs[5]==FP_MAP&&arguments[5]==map_arg(saved+4,0));CHECK(saved[4]==255&&saved[5]==3);
    /* The Cellar of Sand Mouse, at Zeklaus Desert: its deployment, its battle and the room
       under it (event 02B); still there for a
       save made once the Windmill was over, before the cellar was in the game. */
    prepare(255,4);saved[5]=3;map_door=1700;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==5&&programs[1]==FP_DEPLOY&&arguments[1]==1700&&programs[2]==FP_BATTLE&&arguments[2]==1700);
    CHECK(programs[3]==FP_SCENE&&arguments[3]==25&&programs[4]==FP_MAP&&arguments[4]==map_arg(saved+4,0));CHECK(saved[4]==255&&saved[5]==51);
    prepare(255,4);saved[5]=15;map_door=1700;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==5&&programs[1]==FP_DEPLOY&&programs[2]==FP_BATTLE&&programs[3]==FP_SCENE&&programs[4]==FP_MAP&&saved[5]==63);
    /* The Windmill, on arriving at Fovoham Plains: the scene before it (event 044, which sets nothing),
       its deployment, its battle and the scene after it (event 04C), and the map is told on that very
       call that the chapter ended during the run. */
    /* Igros again on the way: Larg's scene (event 02D) and the map; still there for a save made once the Windmill
       was over, before the scene was in the game. */
    prepare(255,4);saved[5]=51;map_door=FP_SCENE_DOOR+26;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_SCENE&&arguments[1]==26&&programs[2]==FP_MAP&&arguments[2]==map_arg(saved+4,0));CHECK(saved[4]==255&&saved[5]==115);
    prepare(255,4);saved[5]=63;map_door=FP_SCENE_DOOR+26;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_SCENE&&programs[2]==FP_MAP&&saved[5]==127);
    /* The Thieves' Fort, by Mandalia: its deployment, its battle, the scene after it (event 034) and the Beoulve residence's (event 036); still there for a save made once the Windmill was
       over, before the fort was in the game. */
    prepare(255,4);saved[5]=115;map_door=1800;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==6&&programs[1]==FP_DEPLOY&&arguments[1]==1800&&programs[2]==FP_BATTLE&&arguments[2]==1800);
    CHECK(programs[3]==FP_SCENE&&arguments[3]==27&&programs[4]==FP_SCENE&&arguments[4]==28&&programs[5]==FP_MAP&&arguments[5]==map_arg(saved+4,0));CHECK(saved[4]==255&&saved[5]==243&&saved[6]==3);
    prepare(255,4);saved[5]=127;map_door=1800;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==6&&programs[1]==FP_DEPLOY&&programs[2]==FP_BATTLE&&programs[3]==FP_SCENE&&programs[4]==FP_SCENE&&programs[5]==FP_MAP&&saved[5]==255&&saved[6]==3);
    /* A save made once the fort was won, before the residence was in the game: it plays first. */
    prepare(255,4);saved[5]=243;saved[6]=1;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[0]==FP_SCENE&&arguments[0]==28&&programs[1]==FP_MAP);CHECK(saved[6]==3);
    /* Igros once more: Dycedarg's room (event 038), the residence at dusk (event 03A) and the map; still there for a save made once the Windmill was over. */
    prepare(255,4);saved[5]=243;saved[6]=3;map_door=FP_SCENE_DOOR+29;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_SCENE&&arguments[1]==29&&programs[2]==FP_SCENE&&arguments[2]==30&&programs[3]==FP_MAP&&arguments[3]==map_arg(saved+4,0));CHECK(saved[5]==243&&saved[6]==15);
    prepare(255,4);saved[5]=255;saved[6]=3;map_door=FP_SCENE_DOOR+29;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_SCENE&&programs[2]==FP_SCENE&&programs[3]==FP_MAP&&saved[6]==15);
    /* A save made after the room, before the dusk was in the game: it plays first. */
    prepare(255,4);saved[5]=243;saved[6]=7;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[0]==FP_SCENE&&arguments[0]==30&&programs[1]==FP_MAP&&saved[6]==15);
    /* Mandalia Plains again: the reed flute (event 03C) and the map; still there for a save made once the Windmill was over. */
    prepare(255,4);saved[5]=243;saved[6]=15;map_door=FP_SCENE_DOOR+31;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_SCENE&&arguments[1]==31&&programs[2]==FP_MAP&&arguments[2]==map_arg(saved+4,0));CHECK(saved[5]==243&&saved[6]==31);
    prepare(255,4);saved[5]=255;saved[6]=15;map_door=FP_SCENE_DOOR+31;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_SCENE&&programs[2]==FP_MAP&&saved[6]==31);
    /* Lenalia Plateau: its deployment, its battle and the map; still there for a save made once the Windmill was over. */
    prepare(255,4);saved[5]=243;saved[6]=31;map_door=2000;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_DEPLOY&&arguments[1]==2000&&programs[2]==FP_BATTLE&&arguments[2]==2000);
    CHECK(programs[3]==FP_MAP&&arguments[3]==map_arg(saved+4,0));CHECK(saved[5]==243&&saved[6]==63);
    prepare(255,4);saved[5]=255;saved[6]=31;map_door=2000;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==4&&programs[1]==FP_DEPLOY&&programs[2]==FP_BATTLE&&programs[3]==FP_MAP&&saved[6]==63);
    prepare(255,4);saved[5]=243;saved[6]=63;map_door=FP_SCENE_DOOR+23;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==6&&programs[1]==FP_SCENE&&arguments[1]==23&&programs[2]==FP_DEPLOY&&arguments[2]==1600);
    CHECK(programs[3]==FP_BATTLE&&arguments[3]==1600&&programs[4]==FP_SCENE&&arguments[4]==24);
    CHECK(programs[5]==FP_MAP&&arguments[5]==map_arg(saved+4,0));CHECK(saved[4]==255&&saved[5]==255&&saved[6]==63);
    /* Fort Zeakden: the scene before it (event 04F, which sets nothing), its deployment, its battle, the chapter's last
       scene (event 05A), the Save screen, then the map says the chapter is over. */
    prepare(255,4);saved[5]=255;saved[6]=63;map_door=FP_SCENE_DOOR+32;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==7&&programs[1]==FP_SCENE&&arguments[1]==32&&programs[2]==FP_DEPLOY&&arguments[2]==2200&&programs[3]==FP_BATTLE&&arguments[3]==2200);
    CHECK(programs[4]==FP_SCENE&&arguments[4]==33&&programs[5]==FP_TITLE&&arguments[5]==3);
    CHECK(programs[6]==FP_MAP&&arguments[6]==map_arg(saved+4,FP_MAP_HANDOFF));CHECK(saved[6]==127&&saved[7]==1);
    /* A save made once Fort Zeakden was won, before its last scene was in the game: it plays first. */
    prepare(255,4);saved[5]=255;saved[6]=127;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[0]==FP_SCENE&&arguments[0]==33&&programs[1]==FP_TITLE&&programs[2]==FP_MAP&&saved[7]==1);
    /* A save made once Dorter was won, before the hut was in the game: it plays first. */
    prepare(255,4);saved[5]=1;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[0]==FP_SCENE&&arguments[0]==21&&programs[1]==FP_MAP);CHECK(saved[5]==3);
    /* A save made after the office, before the citadel was in the game: it plays first. */
    prepare(63,4);CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[0]==FP_SCENE&&arguments[0]==19&&programs[1]==FP_MAP);CHECK(saved[4]==127);
    /* A save made once Mandalia was won, before that scene was in the game: it plays first. */
    prepare(15,4);CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[0]==FP_SCENE&&arguments[0]==17&&programs[1]==FP_MAP);CHECK(saved[4]==31);
    /* Leaving the deployment is no quit: the map, and the chain still waits there. */
    prepare(11,4);map_door=1000;stop_at=2;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_DEPLOY&&programs[2]==FP_MAP&&arguments[2]==map_arg(saved+4,0));CHECK(saved[4]==11);
    /* Lost: the title; Continue is back on the map with the battle still to win. */
    prepare(11,4);map_door=1000;lose_once=1;CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_OK);
    CHECK(calls==6&&programs[3]==FP_BATTLE&&programs[4]==FP_TITLE&&programs[5]==FP_MAP);CHECK(saved[4]==11);
    /* A battle of the map alone: left, the map; lost, the Game Over too. */
    prepare(127,4);map_door=1000;lose_once=1;lose_code=OVER_PARTY;stop_at=5;CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_OK);
    CHECK(programs[2]==FP_BATTLE&&programs[3]==FP_TITLE&&(arguments[3]&~OVER_FILES)==(OVER_ARG|OVER_PARTY));
    prepare(127,4);map_door=1000;lose_once=1;CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_OK);
    CHECK(programs[2]==FP_BATTLE&&programs[3]==FP_MAP);
    /* Won already: that door is an ordinary battle of the map. */
    prepare(127,4);map_door=1000;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==3&&programs[1]==FP_BATTLE&&programs[2]==FP_MAP);
    /* A direct start (Continue door 2) still stops at HOME. */
    prepare(1,3);lose_once=1;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==1);
    prepare(3,4);map_returns=1;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);CHECK(programs[1]==FP_MANAGE);
    prepare(255,4);saved[5]=255;saved[6]=127;saved[7]=1;map_returns=2;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(programs[1]==FP_TITLE&&arguments[1]==3);
    /* Already complete when it opened, so no announcement -- but the chapter number
       still rides the call, for the marker the map keeps. */
    CHECK(programs[2]==FP_MAP&&arguments[2]==map_arg(saved+4,1));
    CHECK(arguments[0]==map_arg(saved+4,0));
    /* A destination whose band this pack does not carry reopens the map with the
       panel instead of ending the program: the player keeps their session. */
    prepare(3,4);map_returns=3;CHECK(fp_story(read_file,child,progress,reset,2,&notice)==FP_OK);
    CHECK(calls==2&&programs[1]==FP_MAP&&arguments[1]==map_arg(saved+4,FP_MAP_HANDOFF));
    prepare(0,0);hidden="ffpack";CHECK(fp_story(read_file,child,progress,reset,1,&notice)==FP_MISSING_PACK);
    CHECK(!calls&&!reset_count&&saved[1000]==0x5a);
    prepare(0,0);pack[25]=1;pack[44]=0;pack[45]=7;repair(pack);
    CHECK(fp_story(read_file,child,progress,reset,1,&notice)==FP_PREVIOUS);CHECK(notice.requested==7);
    CHECK(!calls&&!reset_count);CHECK(fp_story(read_file,child,progress,reset,0,&notice)==FP_PREVIOUS);
    CHECK(programs[0]==FP_TITLE&&arguments[0]==2);
    pack[25]=pack[45]=0;pack[44]=255;pack[45]=255;repair(pack);
    /* A future chapter may reuse the same assets under another battle band. */
    original=pack[52];pack[52]=40;              /* a band no route takes (the Studio ships from 3) */
    start=fp_word(pack+38);
    for(i=0;i<fp_word(pack+32);i++){
        unsigned char *s=pack+start+i*8;
        if(s[0]!=FP_SCENE&&fp_word(s+2)==200){s[2]=15;s[3]=160;}   /* door 4000 */
    }
    repair(pack);CHECK(fp_size(pack,pack_n,0));CHECK(fp_letter(pack,39)=='g');CHECK(!fp_letter(pack,1));
    /* Invalid offset/count words must be rejected before any indexed read. */
    for(i=30;i<=40;i+=2){value=pack[i];pack[i]=255;repair(pack);CHECK(!fp_size(pack,pack_n,0));pack[i]=value;repair(pack);}
    (void)n;(void)original;
}
#ifndef __m68k__
int main(void)
{
    unsigned short i;trials();printf("packages %08lX failures %u checks %u\n",hash,failures,checks);
    for(i=0;i<cache_n;i++)free(cache[i].p);
    return failures!=0;
}
#else
void _main(void)
{trials();BENCH_VALUE(hash);BENCH_VALUE(failures);BENCH_VALUE(checks);}
#endif
