#define RT_SAVE_ATOMIC
// The battle program fftbat (battle.c): returns the continuation flag (the chapter handed over)
// after the grayscale runtime has restored AMS.
#define USE_TI89
#define MIN_AMS 200
#define RETURN_VALUE
#define RT_LOADING                     // the picture between two programs: loading.c
#define RT_LEAVE() 2
#define RT_GRAY_COPY_PRESENT           // reviewed fixed plane addresses avoid TiEmu frame reversal
#ifndef RT_DRAW_ROWS
#define RT_AMS_TEXT                    // draw_text: "Missing data" and "Not enough RAM" only
#define RT_DRAW_ROWS 100               // fixed buffers need only the visible LCD rows
#endif
#include <tigcclib.h>
#undef _main
#define _main battle_runtime_main
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE   // test/tool-only engine entries are left out (resident budget)
#include "battle.c"
void _main(void)
{
    u8 handoff;
    battle_runtime_main();
    handoff = battle_state ? st.open_handoff : 0;
    final_release();                   // the buffers, the modules, the State: no atexit (nothing here calls exit)
    push_shortint(handoff);
}
