// The campaign's battle program (campaign/ENGINE.md M4): every chapter, fftbat(n): 100 + an
// Orbonne door, 200 + a Gariland door. Its modules' bank (ffbm) is built from it.
#define FFT_BATTLE
#define FFT_SOURCE_CAMERA
#if defined(FFT_MODULE) && !defined(RT_DRAW_ROWS)
#define RT_DRAW_ROWS 100               // the core's planes (native_battle.c): at rt.h's 128 a monster's
#endif                                 // body below the screen wrote over what follows the dark plane
#include "../fft.c"
