#ifndef TI3DS_AUDIO_3DS_H
#define TI3DS_AUDIO_3DS_H
#include <stddef.h>
void audio_start(const char *dir, int priority);     /* the player's thread; silent without its files or the DSP firmware */
/* each frame of the main loop: the volumes 0-4, silent while the microphone records, the pause */
void audio_set(int music, int sfx, int hush, int pause);
const char *audio_problem(void);                     /* why nothing plays, for the user; NULL = it plays */
void audio_stop(void);
size_t audio_status(char *out, size_t n);            /* JSON fields */
#endif
