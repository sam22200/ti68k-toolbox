#define RT_SAVE_ATOMIC
// The scene player as a packed program: fftscn(k) plays ffs<k>, returns 1 once it is over.
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#define RT_LOADING                     // fftstory keeps "Now loading" up until the first frame
#include <tigcclib.h>
#undef _main
#define _main scene_runtime_main
#define RT_TILOG                       // saves logged (lib/tilog.h, ti-mem log)
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#include "scene.c"
void _main(void) { scene_runtime_main(); push_shortint(chapter_completed()); }
