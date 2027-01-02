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
#include "pack_format.h"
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
// ffload's two images (tools/loading.py) run from the stack: what they weigh would come out of a
// battle's heap. The second one, the package checks, is copied for each check only.
#define IMAGE_BYTES 1600
static unsigned short package_check(char *bad,const unsigned char *p,unsigned short n)
{
    typedef unsigned short (*Check)(FpRead,char *,const unsigned char *,unsigned short) __attribute__((__stkparm__));
    unsigned long image[IMAGE_BYTES/4];unsigned short size;const unsigned char *code=package_file("ffload",&size);
    if(!code)return bad?FP_MISSING_CORE:0;
    memcpy(image,code+IMAGE_BYTES,IMAGE_BYTES);
    return ((Check)image)(package_file,bad,p,n);
}
#define fp_preflight(read,bad) ((unsigned char)package_check(bad,0,0))
#define fp_size(p,n,core) package_check(0,p,n)
#include "pack_story.h"
#include "save_progress.h"
#include "child_program.h"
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
// ffload's first image, the picture between two programs, on auto-int 1 while one is launched.
static unsigned char *loading;
typedef void (*LoadingEnter)(unsigned short,unsigned short,const unsigned char *,unsigned short) __attribute__((__stkparm__));
// The abduction goes on from Orbonne's battle: black between the two, never "Now loading" (the
// user, 2027-01-01: the source cuts nothing there). fftscn's set, tools/scenes.py CHAPTER.
#define GOES_ON 22
static unsigned short package_call(unsigned char program,unsigned short arg)
{
    static const char *const names[]={"","fftscn","fftbat","fftdep","ffttitle","fftmap","fftmng"};
    char command[24];volatile unsigned short result=0;INT_HANDLER old;unsigned short n;
    sprintf(command,"%s(%u)",names[program],arg);
    tilog("story call %s free %lu max %lu",command,HeapAvail(),HeapMax());
    old=GetIntVec(AUTO_INT_1);
    {
        char set[8];
        sprintf(set,"ffs%u",arg);
        ((LoadingEnter)(loading+20))(program,(arg==3)|(program==FP_SCENE&&arg==GOES_ON)<<1,package_file(set,&n),(unsigned short)FiftyMsecTick);
    }
    SetIntVec(AUTO_INT_1,(INT_HANDLER)(loading+4));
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
        "Earlier chapter needed","Next chapter needed","HW3Patch required"};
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
    FpNotice notice;unsigned char result;ESI args;unsigned short arg=0,n;
    unsigned long image[IMAGE_BYTES/4];const unsigned char *p;
    InitArgPtr(args);if(GetArgType(args)==POSINT_TAG)arg=GetIntArg(args);
    tilog("story start %u free %lu max %lu",arg,HeapAvail(),HeapMax());
    if(hw3patch_missing()){
        tilog("story stop HW3Patch missing");
        notice.bad[0]=0;notice.requested=FP_NONE;
        package_notice(10,&notice);push_shortint(0);return;
    }
    p=package_file("ffload",&n);
    if(p)memcpy(image,p,sizeof image);     // missing: the preflight stops before any program
    loading=(unsigned char *)image;
    result=fp_story(package_file,package_call,progress_read,progress_reset,arg,&notice);
    if(result)package_notice(result,&notice);
    tilog("story end %u",result);
    push_shortint(0);
}
