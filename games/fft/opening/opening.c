// The battle program (campaign/ENGINE.md M4), Orbonne by default (its doors: 0..5).
#define FFT_BATTLE
#define FFT_DEFAULT_CHAPTER 0
#define FFT_SOURCE_CAMERA
#ifdef __m68k__
#include <stddef.h>          // this unit has no tigcclib.h: offsetof for fft.c's asm layout asserts,
#include <alloc.h>           // HeapAvail for missing_message (fft.c includes it only without RT_CYCLES)
#endif
#include "../fft.c"
#ifndef __m68k__
u8 chapter_completed(void) { return st.open_handoff; }
#endif
