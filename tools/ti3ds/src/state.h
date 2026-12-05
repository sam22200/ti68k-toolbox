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

/* T3SD, a state for bug reports: a T3S1 whose Flash blocks equal to a base state's (the pushed
   build, which the PC has) are only marked (flag 2), so ~260 KB instead of ~2.9 MB; layout:
   "T3SD", u32 FNV-1a of the base file, u16 name length, base name (e.g. builds/x/state.t3s),
   then the T3S1 bytes after its magic. gateway.py rebuilds the T3S1; t3s_load takes one too, its
   base read from the data folder (the bug-fix verification states, verify.h). 0 = not possible. */
size_t t3s_delta(const uint8_t *st, size_t n, const uint8_t *base, size_t bn, const char *base_name, uint8_t **out);
uint32_t t3s_fnv(const uint8_t *p, size_t n);

/* PC host only: a TiEmu 3.04 x86-64 .sav (ti-emu save NAME) for the same image */
int tiemu_sav_import(const char *path, char *err, size_t errlen);
/* PC host only: the running machine as such a .sav, image paths copied from REF (one TiEmu saved) */
int tiemu_sav_export(const char *path, const char *ref, char *err, size_t errlen);
#endif
