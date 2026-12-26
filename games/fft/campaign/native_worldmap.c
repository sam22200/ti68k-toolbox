// The world map as a program: fftmap() returns what the campaign does next (worldmap.c).
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#define RT_LOADING                     // fftstory keeps "Now loading" up until the first frame
#include <tigcclib.h>
#undef _main
#define _main map_runtime_main
#define RT_TILOG                       // saves logged (lib/tilog.h, ti-mem log)
#define RT_SAVE_ATOMIC
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#include "worldmap.c"
void _main(void) { u16 result;map_runtime_main();result=map_result();push_shortint((short)(result==4&&!rt_save_committed()?5:result)); }
