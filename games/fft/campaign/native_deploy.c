#define RT_SAVE_ATOMIC
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#include <tigcclib.h>
#undef _main
#define _main deploy_runtime_main
#define RT_TILOG                       // saves logged (lib/tilog.h, ti-mem log)
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#include "deploy.c"
#include "child_program.h"
/* [MODE] ends a run with FP_DEPLOY_FORMATION: the Formation runs as a child of this program
   (fftstory stays as HEAD built it: its bytes stay in the heap for the whole battle), then
   the deployment again, from the placement it kept in the save. The child's result is
   dropped from the estack, so only this program's own result is left for fftstory. */
void _main(void)
{
    for(;;){
        ESI top;
        deploy_runtime_main();
        if(chapter_completed()!=FP_DEPLOY_FORMATION)break;
        top=top_estack;chapter("fftmng(" FP_TEXT(FP_MANAGE_FORMATION) ")");top_estack=top;release_twin("fftmng");
    }
    push_shortint((short)chapter_completed());
}
