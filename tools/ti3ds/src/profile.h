/* ti3ds: cycles per instruction address while profiling is on (profile.c, patches/0007). */
#ifndef TI3DS_PROFILE_H
#define TI3DS_PROFILE_H
#include <stddef.h>
#include <stdint.h>
int profile_start(void);          /* zero the counters and count; -1 when out of memory */
void profile_stop(void);          /* stop counting, keep the counters */
void profile_reset(void);         /* stop and free */
int profile_on(void);
char *profile_json(size_t *len);  /* every non-zero counter, malloc'ed */
#endif
