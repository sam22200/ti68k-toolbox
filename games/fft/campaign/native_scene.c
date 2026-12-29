#define RT_SAVE_ATOMIC
// The scene player as a packed program: fftscn(k) plays ffs<k>, returns 1 once it is over.
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#ifndef RT_CYCLES                      // (no caller's picture under ti-cycles)
#define RT_LOADING                     // the picture between two programs: loading.c
#endif
#define RT_LEAVE() scene_leave()
#define RT_GRAY_COPY_PRESENT           // as the battle's: a turn's picture stays 0.2 s, and TiEmu (the 3DS app) then
#define RT_DRAW_ROWS 100               // showed the one before it, its grey planes read from two addresses in turn
#include <tigcclib.h>
#undef _main
#define _main scene_runtime_main
#define RT_TILOG                       // saves logged (lib/tilog.h, ti-mem log)
unsigned short scene_leave(void);
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#include "scene.c"
void _main(void) { scene_runtime_main(); push_shortint(chapter_completed()); }
