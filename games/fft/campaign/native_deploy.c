#define RT_SAVE_ATOMIC
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#define RT_LOADING                     // the picture between two programs: loading.c
#define RT_LEAVE() 2
#include <tigcclib.h>
#undef _main
#define _main deploy_runtime_main
#define RT_TILOG                       // saves logged (lib/tilog.h, ti-mem log)
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#include "deploy.c"
void _main(void){deploy_runtime_main();push_shortint((short)chapter_completed());}
