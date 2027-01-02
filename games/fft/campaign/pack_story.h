#ifndef FFT_PACK_STORY_H
#define FFT_PACK_STORY_H
#include "pack_format.h"
#include "over_code.h"
enum { FP_TITLE=4, FP_MAP, FP_MANAGE };
typedef struct {unsigned char flags[32],flow;} FpProgress;
typedef unsigned short (*FpCall)(unsigned char,unsigned short);
typedef void (*FpProgressRead)(FpProgress *);
typedef struct {unsigned short requested;char bad[9];} FpNotice;
/* Child programs may compact the AMS heap or write saves. Reacquire all archive
   and save pointers after every child; no manifest pointer crosses a call. */
static unsigned char fp_story(FpRead read,FpCall call,FpProgressRead progress,
                             void (*reset)(void),unsigned short arg,FpNotice *notice)
{
    const unsigned char *p,*step;
    unsigned short n,k,id,prerequisite,next,completion,handoff,door,entered=0,over=0;
    unsigned char result,saved=0,done,said=0;
    FpProgress state;
    notice->requested=FP_NONE;
    result=fp_preflight(read,notice->bad);if(result)return result;
    notice->bad[0]=0;
    p=read("ffpack",&n);id=fp_word(p+6);prerequisite=fp_word(p+24);
    if(arg==1&&prerequisite){notice->requested=fp_word(p+44);return FP_PREVIOUS;}
    /* Later packs expose Continue directly, so an unavailable New Game cannot
       overwrite a slot before the first chapter has been installed. */
    /* A normal start goes back to the title when a step ends without handing over (a lost
       or quit battle, an abandoned scene): Game Over -> title as in FFT. Only the session
       changed since the last Save; Continue reloads a slot. `over`: the battle just lost,
       shown before the title (over_code.h); 0 for one the player left. */
title:
    if(!arg){
        n=over>1?(unsigned short)(OVER_ARG|over|(prerequisite?OVER_FILES:0)):prerequisite?2:0;
        over=0;if(!call(FP_TITLE,n))return FP_OK;
    }
    if(arg==1)reset();
    if(arg==99){
        p=read("ffpack",&n);
        if(fp_letter(p,0)=='o'&&call(FP_BATTLE,105)!=1)return FP_OK;
    }
loaded:
    progress(&state);p=read("ffpack",&n);
    completion=fp_word(p+26);
    said=fp_flag(state.flags,completion);   /* already over when we got here: say nothing */
    if(prerequisite&&!fp_flag(state.flags,prerequisite)){
        notice->requested=fp_word(p+44);return FP_PREVIOUS;
    }
    /* The story is one line of steps. A chain the player starts by entering a place on the
       world map begins with a FP_FROM_MAP step: the line stops there (`door`: what the map
       answers for it) until the map answers it, then runs on to the next such step. */
steps:
    door=0;
    for(k=0;;k++){
        p=read("ffpack",&n);
        if(!fp_size(p,n,0)||fp_word(p+6)!=id)return FP_BAD_PACK;
        if(k>=fp_word(p+32))break;
        step=p+fp_word(p+38)+k*FP_STEP_BYTES;
        if(fp_needed(step,state.flags,state.flow)){
            unsigned char op=step[0],flags=step[1];unsigned short argument=fp_word(step+2);
            if(flags&FP_FROM_MAP){
                door=op==FP_SCENE?FP_SCENE_DOOR+argument:argument;
                if(entered!=door)break;
                entered=0;
            }
            over=call(op,argument);
            if(op==FP_BATTLE?over!=1:!over){
                if(op==FP_DEPLOY&&door)break;          /* left before the battle: back on the map */
                if(!arg)goto title;
                return FP_OK;
            }
            over=0;
            if(flags&FP_SAVE_PROMPT)call(FP_TITLE,3);   /* SHIFT/ESC declines */
            progress(&state);
        }
    }
    next=fp_word(p+28);
    if(!fp_word(p+42)){
        if(fp_flag(state.flags,completion)&&next!=FP_NONE){notice->requested=next;return FP_NEXT;}
        return FP_OK;
    }
    /* A pack with a world map does not end with its last story battle: FFT lets the
       player keep travelling, hiring, shopping and taking random fights. So the map
       stays open, is told the chapter is over, and explains the handover -- once when
       it happens, and again whenever a destination belongs to a pack not installed. */
    for(;;){
        unsigned short r;
        done=fp_flag(state.flags,completion);
        if(done&&!said){saved=FP_MAP_HANDOFF;said=1;}
        handoff=done?(next!=FP_NONE&&next<FP_MAP_LAST?next:FP_MAP_LAST):0;
        r=call(FP_MAP,(unsigned short)(saved+FP_MAP_CHAPTER*handoff));saved=0;
        if(!r)return FP_OK;
        if(r==1)call(FP_MANAGE,0);
        else if(r==2)saved=call(FP_TITLE,3)==3;
        else if(r==6){                 /* Load: the save has its own place in the story */
            if(call(FP_TITLE,4)==2){entered=over=0;goto loaded;}
        }
        else if(r==3){unsigned short m,arg=100;do{m=call(FP_MANAGE,arg);arg=m==3?101:100;}while(m==2||m==3);}
        else if(r==4||r==5)saved=r==4?100:101;
        else if(r==door){entered=r;progress(&state);goto steps;}
        else{
            p=read("ffpack",&n);
            if(!fp_size(p,n,0))return FP_BAD_PACK;
            if(r<100||r>=25500||!fp_letter(p,(unsigned char)(r/100-1)))saved=FP_MAP_HANDOFF;
            else if(r%100){            /* a random battle met on the road: the party is placed, then
                                          its band's battle; lost, the game is over, as a story's */
                if(call(FP_DEPLOY,r)&&(over=call(FP_BATTLE,(unsigned short)(r-r%100)))!=1&&!arg)goto title;
            }
            else if((over=call(FP_BATTLE,r))>1&&!arg)goto title;
        }
        progress(&state);          /* a battle entered from the map may have ended the chapter */
    }
}
#endif
