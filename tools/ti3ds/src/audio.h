/* ti3ds: FFT's original music and sound effects, on the 3DS only. audio.c turns what the game
   does into sound events, read in the calculator's RAM: nothing runs in the game. audio_3ds.c
   plays them; the PC host only traces them (--audio, GET /audio). The sounds come from the
   user's disc: games/fft/tools/audio_rip.py. */
#ifndef TI3DS_AUDIO_H
#define TI3DS_AUDIO_H
#include <stddef.h>
#include <stdint.h>
/* AU_FADE: id = frames; a tune asked during a fade starts at its end. AU_TUNE: a short tune over
   the music, which fades out and comes back. AU_OFF: a sustained effect ends. */
enum { AU_MUSIC = 1, AU_FADE, AU_SFX, AU_TUNE, AU_OFF };
typedef struct { uint32_t frame; uint8_t kind; uint16_t id; } AuEvent;
int audio_tables(const char *path);                  /* tables.bin; 0 = read. Without it: no battle sound */
void audio_frame(uint64_t frame);                    /* after each emulated frame (session.c) */
void audio_reload(void);                             /* the RAM was replaced: no difference taken across it */
int audio_next(uint32_t *cursor, AuEvent *out);      /* 1 = an event copied, the cursor moved on */
size_t audio_json(uint32_t since, char *out, size_t n);
#endif
