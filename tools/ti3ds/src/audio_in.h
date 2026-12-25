/* What audio.c (the battle, the event list) and audio_screens.c (every other screen) share. */
#ifndef TI3DS_AUDIO_IN_H
#define TI3DS_AUDIO_IN_H
#include "audio.h"
#include "monitor.h"
#define RAM 0x40000u
enum { S_CONFIRM = 1, S_CANCEL = 2, S_CURSOR = 3, S_REFUSED = 5, S_PAGE = 6, S_TEXT_PAGE = 0x2D, S_ERROR = 0x30, S_LETTER = 0x73, S_DONE = 0x85 };
extern const uint8_t *au_m;                          /* the calculator's RAM */
extern uint32_t au_now;
extern int au_ambient;                               /* an ambience was started */
extern int au_won;                                   /* a battle was won since the world map was last seen */
void au_put(int kind, int id, int arg);
void au_play(int tune, int fade);                    /* the music from now on, 0 = none; nothing when it already plays */
uint32_t au_rd32(uint32_t a);
unsigned au_rd16(uint32_t a);
unsigned au_get(uint32_t a, unsigned n);             /* RAM or Flash; 0 outside */
int au_block(uint32_t p, uint32_t size);             /* p: an AMS block malloc made for `size` bytes */
/* journal.c */
#define jot(...) do { if (au_journal) monitor_event(__VA_ARGS__); } while (0)
void journal_battle(uint32_t state, uint32_t module, uint32_t descriptor);      /* 0: no battle */
void journal_reset(void);                            /* the RAM was replaced */
/* audio_screens.c */
int story_tables(const uint8_t *b, size_t n);        /* tables.bin's says and cues (audio_rip.py script_cues) */
void story_reset(int in_battle);
void story_frame(uint32_t dialog, uint32_t key, int offset, int beat);
void screens_frame(void);                            /* a frame without a battle */
void screens_leave(void);                            /* a battle starts, or the RAM was replaced */
#endif
