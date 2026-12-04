/* TiEmu's core reads the host clock for the HW2/HW3 real-time clocks: ti3ds gives it the
   emulated time instead (src/glue.c), so the calculator's clock pauses with the emulation and
   a replay from a state is deterministic. */
#ifndef TI3DS_GETTIMEOFDAY_H
#define TI3DS_GETTIMEOFDAY_H
#include <sys/time.h>
int ti3ds_gettimeofday(struct timeval *tv, void *tz);
#define gettimeofday ti3ds_gettimeofday
#endif
