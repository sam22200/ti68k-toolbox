/* ti3ds: the CPU's sleep accounting and the optional datasheet timings (cycles.c, patches/0005). */
#ifndef TI3DS_CYCLES_H
#define TI3DS_CYCLES_H
extern int ti3ds_datasheet;                    /* 1: MOVEM and register shifts as the MC68000 datasheet */
extern unsigned long long ti3ds_stopped_cycles; /* cycles the CPU spent stopped, since boot */
extern void (*ti3ds_profile_hook)(unsigned pc, unsigned cycles); /* profile.c, patches/0007 */
unsigned ti3ds_cycles(unsigned opcode, unsigned next, const unsigned int *d);
#endif
