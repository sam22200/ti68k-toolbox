// The picture between two programs (built by ../tools/loading.py into data/ffload.bin): a black
// screen, FFT's "Now loading" pulsing through the four grays, or a place's name held up.
// fftstory copies it to its STACK: a battle's heap has no room for it (a supervisor 486 bytes
// longer changed the effect sets a battle can draw, 2026-12-26). So it is position-independent.
// Entries, 4 bytes apart after the magic (loading.py): interrupt, start, finish, leave, enter.
// The program's side of it: runtime/platform-ti68k/rt_ti.c, RT_LOADING.
//
// The user's rhythm (2026-12-26): two pulses, then two quick ones "like the disc that ends its
// load", white held longest, a little chance in each length; none around a place's name.
typedef unsigned char u8;typedef unsigned short u16;typedef short s16;typedef unsigned long u32;
#define API __attribute__((__stkparm__))
#define LCD ((u8 *)0x4C00)
#define ROW 30
#define NAP() (*(volatile u8 *)0x600005=0x1D)       // sleep until an interrupt
#include "data/now_loading.h"
enum { P_SCENE=1, P_BATTLE, P_DEPLOY, P_TITLE, P_MAP, P_MANAGE };   // pack_story.h's programs
enum { BLACK, PULSE, NAME, DARK };                   // DARK: a pulse's black and fade in, no word
enum { STEP_TITLE=1, STEP_OVERLAY=5 };               // scene.c: the steps that show a name
static volatile u16 now;                             // 256 Hz
static u8 *volatile light,*dark;                     // the gray planes; 0: LCD_MEM, no gray yet
static volatile u8 mode,busy;
static u8 last,held,pulse,part;
static u16 left,seed;

static void text(u8 gray)
{
    u8 y;
    for(y=0;y<10;y++){
        u32 *l=(u32 *)(light+(86+y)*ROW+12),*d=(u32 *)(dark+(86+y)*ROW+12);
        u32 a=~now_loading[y][0],b=~now_loading[y][1];
        l[0]=gray&1?0xFFFFFFFFUL:a;l[1]=gray&1?0xFFFFFFFFUL:b;
        d[0]=gray&2?0xFFFFFFFFUL:a;d[1]=gray&2?0xFFFFFFFFUL:b;
    }
}
static void next_part(void)
{
    static const u8 gray[6]={2,1,0,1,2,3};
    static const u8 length[2][6]={{20,20,110,20,20,40},{10,10,30,10,10,18}};   // 1/256 s
    static const u8 chance[2][6]={{7,7,63,7,7,31},{0,0,15,0,0,15}};
    u8 quick;
    if(++part==6){part=0;if(++pulse==4)pulse=0;}    // (a load longer than the four: again)
    quick=pulse>1;
    seed^=seed<<7;seed^=seed>>9;seed^=seed<<8;
    left=length[quick][part]+(seed&chance[quick][part]);
    text(gray[part]);
    // busy bit 1: the four pulses are not all shown yet; bit 0: one is on screen
    if(part!=5)busy|=1;else if(pulse==3)busy=0;else busy&=2;
}
void tick(void)
{
    now++;
    if(!light){                        // AMS writes BUSY and the modifier keys there at a launch
        u32 *p=(u32 *)(LCD+94*ROW);u8 n;
        if(!(now&3))for(n=0;n<6*ROW/4;n++)*p++=0xFFFFFFFFUL;
    }else if(mode==PULSE&&!--left)next_part();
}
__attribute__((__interrupt_handler__)) void interrupt(void){tick();}

// The next program, before its launch. set: the scene's, its steps from 12 or 20 (scene.c); none:
// one of a chapter's stories, kept together in one variable (scenes.py CHAPTER).
// save: 1 a save asked for (the title's), 2 a scene that goes on from the battle it follows.
API void enter(u16 program,u16 save,const u8 *set,u16 chance)
{
    u8 was=held;u16 n;
    held=0;mode=BLACK;
    if(program==P_SCENE){
        u8 step=set?set[set[3]=='2'?20:12]:0;
        if(step!=STEP_TITLE&&step!=STEP_OVERLAY)mode=save&2?DARK:PULSE;
        else held=step==STEP_OVERLAY&&set[11]==1;   // only a name: it stays up while the next loads
    }else if(program==P_BATTLE)mode=was?NAME:PULSE;
    else if(program==P_DEPLOY||(program==P_MAP&&last!=P_MANAGE))mode=PULSE;
    last=program==P_TITLE&&save?P_MANAGE:(u8)program;    // a save asked from the map returns at once
    seed=chance|1;light=0;
    if(mode!=NAME)for(n=0;n<960;n++)((u32 *)LCD)[n]=0xFFFFFFFFUL;
}
// The program's grays have just started, auto-int 1 masked. GrayOn copied the screen to the dark
// plane and cleared the light one, a dark gray screen: the same picture in both is black.
API void start(u8 *l,u8 *d)
{
    u16 n;
    for(n=0;n<750;n++){if(n>=94*ROW/4)((u32 *)d)[n]=0xFFFFFFFFUL;((u32 *)l)[n]=((u32 *)d)[n];}
    part=5;pulse=255;left=80;busy=mode==PULSE?2:0;
    dark=d;light=l;
}
static void wait(u16 from,u16 n){while((u16)(now-from)<n)NAP();}
static void sweep(s16 x,u8 deeper)      // a column of the name: light gray, dark gray, black
{
    u8 *l,*d,b,y;
    if(x<0||x>=160)return;
    b=(u8)(0x80>>(x&7));l=light+36*ROW+(x>>3);d=dark+36*ROW+(x>>3);
    for(y=0;y<28;y++,l+=ROW,d+=ROW){
        if(deeper==2)*l|=b;
        else if(!(*d&b)){if(deeper){*d|=b;*l&=(u8)~b;}else *l|=b;}
    }
}
static void shade(u8 *l,u8 *d,const u8 *sl,const u8 *sd,u8 k)     // sl/sd, k levels darker
{
    u16 n;u8 j;
    for(n=0;n<750;n++){
        u32 a=((const u32 *)sl)[n],b=((const u32 *)sd)[n],c;
        for(j=k;j;j--){c=a|b;a=b|~a;b=c;}
        ((u32 *)l)[n]=a;((u32 *)d)[n]=b;
    }
}
// The program's first picture is ready in hl/hd: the pulses run to their end or the name leaves
// left to right, then the picture comes up in l/d from black.
API void finish(u8 *l,u8 *d,const u8 *hl,const u8 *hd)
{
    u16 from;s16 x;u8 k;
    if(mode==BLACK)return;
    while(busy)NAP();
    from=now;
    if(mode==NAME)for(x=0;x<172;x++){wait(from,(u16)x+(x>>1));sweep(x,0);sweep(x-6,1);sweep(x-12,2);}
    mode=BLACK;
    for(k=2;k;k--){from=now;shade(l,d,hl,hd,k);wait(from,24);}
}
enum { HOLD, CUT, FADE };              // rt_ti.c: RT_LEAVE
// The program ends: its picture goes down to black in l/d, at once, or stays (a name).
API void leave(u8 *l,u8 *d,u32 how)
{
    u8 k;u16 from;
    mode=BLACK;
    if(how==CUT)shade(l,d,l,d,3);
    else if(how==FADE)for(k=0;k<3;k++){from=now;shade(l,d,l,d,1);wait(from,24);}
    light=0;
}
