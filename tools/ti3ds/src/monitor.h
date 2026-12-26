/* ti3ds: in-emulator measurement (monitor.c): load per game frame, AMS errors, heap margin,
   watched values and their events, run-until conditions. */
#ifndef TI3DS_MONITOR_H
#define TI3DS_MONITOR_H
#include <stdint.h>
#include <stddef.h>
void monitor_event(const char *fmt, ...);
size_t monitor_events_json(uint64_t since, char *out, size_t n);
char *monitor_journal(int max);                 /* the last events, for a bug report */
void monitor_arm(void);                         /* error breakpoints; after a boot or a state load */
void monitor_disarm(void);
int monitor_armed(void);
int monitor_break(void);                        /* hw_m68k_run stopped on a breakpoint: 1 = ours */
int monitor_frame_byte(uint32_t addr);          /* the byte written once per game frame (0: off) */
void monitor_load_reset(void);
size_t monitor_load_json(char *out, size_t n);
void monitor_heap_reset(void);
void monitor_heap_every(int frames, uint32_t low);
void monitor_heap_frame(uint32_t transient, uint32_t tick);   /* the draw's malloc bytes, the frame byte (monitor.c) */
size_t monitor_heap_json(char *out, size_t n);
uint32_t monitor_read(uint32_t addr, int len);
int monitor_watch_add(const char *name, uint32_t addr, int len);
int monitor_watch_get(const char *name, uint32_t *addr, int *len);
void monitor_watch_clear(void);
int monitor_heap_fine(void);                    /* this frame in quarters, a heap walk after each */
void monitor_heap_slice(void);
void monitor_frame(uint64_t frame);             /* after each emulated frame */
#endif
