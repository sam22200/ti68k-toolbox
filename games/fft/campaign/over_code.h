#ifndef FFT_OVER_CODE_H
#define FFT_OVER_CODE_H
// Why a battle was lost, from fftbat's return value to ffttitle's Game Over screen. fftbat
// returns 0 (left), 1 (won) or one of these: the whole party, or OVER_WHO + the place of the
// lost person's name among ffcp's speakers. ffttitle(OVER_ARG | it) shows it, then the title;
// OVER_FILES: a later pack's title, which only continues.
enum { OVER_PARTY = 2, OVER_WHO };
#define OVER_ARG 0x100
#define OVER_FILES 0x200
#endif
