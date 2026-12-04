/* ti3ds states: a portable little-endian format (T3S1) the PC and the 3DS share, since TiEmu's
   .sav is a raw dump of host structs (pointers, longs) that differs between x86-64 and ARM. */
#ifndef TI3DS_STATE_H
#define TI3DS_STATE_H
#include <stddef.h>
#include <stdint.h>

/* the whole machine (registers, I/O, RAM, misc hardware, the Flash blocks that differ from the
   boot image) into a malloc'd buffer; returns its size, 0 on failure */
size_t t3s_save(uint8_t **out);
int t3s_load(const uint8_t *buf, size_t len, char *err, size_t errlen);   /* 0 = ok */
int t3s_save_file(const char *path);
int t3s_load_file(const char *path, char *err, size_t errlen);

/* PC host only: a TiEmu 3.04 x86-64 .sav (ti-emu save NAME) for the same image */
int tiemu_sav_import(const char *path, char *err, size_t errlen);
#endif
