/* ti3ds link: sends TI-89 variable files (.89z/.89y/.89g...) into the emulated calculator through
   its link port, speaking the protocol libticalcs speaks to TiEmu's internal link (calc_9x.c
   send_var, dbus_pkt.c framing), with no TiLP library. Replaces TiEmu's dbus.c. */
#ifndef TI3DS_LINK_H
#define TI3DS_LINK_H
#include <stddef.h>
#include <stdint.h>

#define LINK_ARCHIVE_KEEP 0   /* the attribute each variable has in its file */
#define LINK_ARCHIVE_YES 1    /* every variable sent as archived (AMS stores it in Flash) */
#define LINK_ARCHIVE_NO 2

typedef struct {
    char name[18];            /* "folder\name" */
    uint8_t type, attr;
    const uint8_t *block;     /* the file's block: 4 zero bytes + data, without the checksum */
    uint32_t size;            /* data bytes (block size - 4) */
} LinkVar;

/* Parses a TI-89/92+ file (single or group); returns the variable count, -1 if not a TI file. */
int link_parse(const uint8_t *file, size_t len, LinkVar *vars, int max);

/* Starts sending a file's variables; the file buffer must stay valid until link_busy() is 0.
   fast: link_send returns once everything is sent, the CPU unthrottled (host speed);
   otherwise the transfer advances with the emulated time, frame by frame (calculator speed).
   Returns 0, or -1 with link_error() set. */
int link_send(const uint8_t *file, size_t len, int archive, int fast);
int link_busy(void);
const char *link_error(void);       /* "" when the last transfer succeeded */
int link_progress(int *done, int *total);   /* variables sent / to send */
void link_poll(void);               /* emu.c: between CPU steps while busy */
uint64_t link_last_cycles(void);    /* emulated cycles the last transfer took */
#endif
