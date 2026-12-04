/* ti3ds: what TiEmu's GUI provides to its core (logging, error boxes), as plain stderr lines. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include "glib.h"

int ti3ds_verbose = 0;

static void say(const char *level, const char *fmt, va_list ap)
{
    fprintf(stderr, "tiemu %s: ", level);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
}
#define LOGFN(fn, level, always) \
    void fn(const gchar *fmt, ...) \
    { va_list ap; if (!(always) && !ti3ds_verbose) return; va_start(ap, fmt); say(level, fmt, ap); va_end(ap); }
LOGFN(tiemu_debug, "debug", 0)
LOGFN(tiemu_info, "info", 0)
LOGFN(tiemu_message, "message", 0)
LOGFN(tiemu_warning, "warning", 1)
LOGFN(tiemu_critical, "critical", 1)
LOGFN(tiemu_error, "error", 1)

int tiemu_err(int err_code, const char *err_str)
{
    if (err_code) fprintf(stderr, "tiemu error %d %s\n", err_code, err_str ? err_str : "");
    return err_code;
}

/* debugger symbol files (interface.c ti68k_debug_load_*): not used */
int iodefs_load(const char *path) { (void)path; return 0; }
int memmap_load(const char *path) { (void)path; return 0; }

/* the calculator's clock: boot wall time (or TI3DS_CLOCK=<unix seconds>) + emulated time */
#include <sys/time.h>
#include <stdint.h>
uint64_t emu_total_cycles(void);
uint32_t emu_cycles_per_frame(void);
static time_t clock_base;

int ti3ds_gettimeofday(struct timeval *tv, void *tz)
{
    uint64_t cps = (uint64_t)emu_cycles_per_frame() * 60, c = emu_total_cycles(), us;
    (void)tz;
    if (!clock_base) {
        const char *e = getenv("TI3DS_CLOCK");
        struct timeval now;
        gettimeofday(&now, NULL);
        clock_base = e ? (time_t)atoll(e) : now.tv_sec;
    }
    if (!cps) cps = 12000000;
    us = c % cps * 1000000 / cps;
    tv->tv_sec = clock_base + (time_t)(c / cps);
    tv->tv_usec = (suseconds_t)us;
    return 0;
}
