// Shared AMS supervisor. The installed ffpack supplies the chapter's sequence.
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#define SAVE_SCREEN                    // for the programs it runs too (RT_LOADING, rt_ti.c)
#include <tigcclib.h>
#ifdef FFT_STORY_LOG                    // the supervisor's event log: a debug build only, since
#include "../../../lib/tilog.h"         // it stays in RAM for the whole battle (586 bytes, 2026-12-13)
#else
#define tilog(...) ((void)0)
#endif
#define SAVE_OFFSETS_ONLY
#include "save.h"
#include "pack_story.h"
#include "save_progress.h"
#include "child_program.h"
#include "data/now_loading.h"
static const unsigned char *package_file(const char *name,unsigned short *size)
{
    char sym[12];unsigned short n=(unsigned short)strlen(name);
    SYM_ENTRY *e;const unsigned char *p;
    if(n>8)return 0;
    sym[0]=0;memcpy(sym+1,name,n+1);e=SymFindPtr(sym+n+1,0);
    if(!e||!e->handle)return 0;
    p=(const unsigned char *)HeapDeref(e->handle);*size=*(const unsigned short *)p;
    return p+2;
}
static void progress_read(FpProgress *state)
{
    unsigned short n;const unsigned char *p=package_file(SAVE_NAME,&n);
    save_progress_read(p,p?n:0,state);
}
static void progress_reset(void)
{
    SYM_ENTRY *e=SymFindPtr(SYMSTR(SAVE_NAME),0);
    if(e){if(e->flags.bits.archived)EM_moveSymFromExtMem(SYMSTR(SAVE_NAME),HS_NULL);SymDel(SYMSTR(SAVE_NAME));}
}
// The loading picture, on auto-int 1 from a program's launch to its first frame (rt_ti.c calls it
// on): a black screen, then after half a second FFT's "Now loading", half a second out of two
// halves (the original's second is half of our waits). It repaints its rows because AMS writes
// BUSY and the modifier keys there while it launches a program.
static unsigned long load_seen;        // the 20 Hz clock at the last call
static unsigned short load_ticks;
DEFINE_INT_HANDLER(load_picture)
{
    unsigned long now=FiftyMsecTick;unsigned char *p=(unsigned char *)LCD_MEM;unsigned short y,on;
    if(now-load_seen>4){               // a new wait: the last program had the screen
        load_ticks=0;
        for(y=0;y<LCD_SIZE/4;y++)((unsigned long *)p)[y]=0xFFFFFFFFUL;
    }
    load_seen=now;
    if(load_ticks++&3)return;
    on=load_ticks&128;
    for(y=0,p+=86*30;y<14;y++,p+=30){
        unsigned long *q=(unsigned long *)p;
        q[0]=q[1]=q[2]=q[3]=q[4]=0xFFFFFFFFUL;
        if(on&&y<10){q[3]=~now_loading[y][0];q[4]=~now_loading[y][1];}
    }
}
static unsigned short package_call(unsigned char program,unsigned short arg)
{
    static const char *const names[]={"","fftscn","fftbat","fftdep","ffttitle","fftmap","fftmng"};
    char command[24];volatile unsigned short result=0;INT_HANDLER old;
    sprintf(command,"%s(%u)",names[program],arg);
    tilog("story call %s free %lu max %lu",command,HeapAvail(),HeapMax());
    old=GetIntVec(AUTO_INT_1);
    load_seen=FiftyMsecTick-5;
    SetIntVec(AUTO_INT_1,load_picture);
    TRY                                // an error goes on to HOME, without our handler
        result=(unsigned short)chapter(command);
    FINALLY
        SetIntVec(AUTO_INT_1,old);
    ENDFINAL
    release_twin(names[program]);
    tilog("story back %s -> %u free %lu max %lu",command,result,HeapAvail(),HeapMax());
    return result;
}
static void package_notice(unsigned char result,const FpNotice *notice)
{
    static const char *const messages[]={"","Install FFT core","Invalid FFT core","Install chapter pack",
        "Invalid chapter pack","Core/pack mismatch","Missing file","Damaged/mixed file",
        "Earlier chapter needed","Next chapter needed"};
    tilog("story stop %u %s",result,notice->bad);
    ClrScr();FontSetSys(F_4x6);
    printf_xy(2,25,"%s",messages[result]);
    if(notice->bad[0])printf_xy(2,38,"%s",notice->bad);
    if(notice->requested!=FP_NONE)printf_xy(2,51,"Install chapter %u",notice->requested);
    printf_xy(2,76,"Saves kept. ENTER to exit.");
    GKeyFlush();ngetchx();
}
/* The battle runs its modules from a heap block (fft.c mod_zone): an unpatched Titanium
   freezes there. GCC4TI's _execute_in_ghost_space test: HW3Patch in Flash clears a word of
   EX_stoBCD (ROM table entry 0xC0), in RAM it leaves 0x100 at 0xAC. */
static unsigned char hw3patch_missing(void)
{
    const unsigned char *ex=(*(const unsigned char *const **)0xC8)[0xC0];
    return HW_VERSION>=3&&*(const unsigned short *)(ex+92)&&*(const unsigned long *)0xAC!=0x100;
}
void _main(void)
{
    FpNotice notice;unsigned char result;ESI args;unsigned short arg=0;
    InitArgPtr(args);if(GetArgType(args)==POSINT_TAG)arg=GetIntArg(args);
    tilog("story start %u free %lu max %lu",arg,HeapAvail(),HeapMax());
    if(hw3patch_missing()){
        tilog("story stop HW3Patch missing");
        ClrScr();FontSetSys(F_4x6);
        printf_xy(2,25,"HW3Patch required: run");
        printf_xy(2,38,"hw3patch() once, see INSTALL.");
        printf_xy(2,76,"Saves kept. ENTER to exit.");
        GKeyFlush();ngetchx();push_shortint(0);return;
    }
    result=fp_story(package_file,package_call,progress_read,progress_reset,arg,&notice);
    if(result)package_notice(result,&notice);
    tilog("story end %u",result);
    push_shortint(0);
}
