/* ti3ds link: TiEmu's dbus.c "direct file" mappers (df_*) kept, libticalcs replaced by a
   state machine sending what calc_9x.c send_var sends, packet by packet:
     PC->TI RTS(size, type, "folder\name")   TI->PC ACK, CTS (or SKP: refused)
     PC->TI ACK, XDP(4 zero bytes + data)    TI->PC ACK
     PC->TI EOT                              TI->PC ACK
   Archived/protected variables travel with type 0x27, locked ones 0x26 (as libticalcs 1.1.9). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libuae.h"
#include "ti68k_int.h"
#include "ti68k_def.h"
#include "ports.h"
#include "m68k.h"
#include "dbus.h"
#include "link.h"
#include "emu.h"

/* ---- dbus.c's interface, for ports.c / hw.c / m68k.c / interface.c ---- */
CableHandle *cable_handle = NULL;
CalcHandle *calc_handle = NULL;
int recfile_flag = 0;
static int sip;                       /* a transfer is in progress */
static int t2f_data, t2f_flag;        /* TI -> host */
static int f2t_data, f2t_flag;        /* host -> TI */

static void df_reinit(void) { t2f_flag = f2t_flag = 0; }
static void df_putbyte(uint8_t arg)
{
    t2f_data = arg; t2f_flag = 1;
    if (!sip) io_bit_set(0x0d, 7);    /* nobody listening: SLE=1, as with recv_file off */
}
static uint8_t df_getbyte(void) { f2t_flag = 0; return (uint8_t)f2t_data; }
static int df_checkread(void)
{
    if (f2t_flag) io_bit_set(0x0d, 5);   /* rx reg full */
    return f2t_flag;
}

void (*hw_dbus_reinit)(void) = df_reinit;
void (*hw_dbus_putbyte)(uint8_t) = df_putbyte;
uint8_t (*hw_dbus_getbyte)(void) = df_getbyte;
int (*hw_dbus_checkread)(void) = df_checkread;
int hw_dbus_init(void) { df_reinit(); return 0; }
int hw_dbus_reset(void) { df_reinit(); return 0; }
int hw_dbus_exit(void) { return 0; }
int recfile(void) { recfile_flag = 0; return 0; }
int send_ti_file(const char *filename) { (void)filename; return -1; }

/* ---- TI file parsing ---- */
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int link_parse(const uint8_t *f, size_t len, LinkVar *vars, int max)
{
    char folder[9];
    int n, i, count = 0;
    if (len < 0x52 || (memcmp(f, "**TI89**", 8) && memcmp(f, "**TI92P*", 8))) return -1;
    memcpy(folder, f + 0x0A, 8); folder[8] = 0;
    n = rd16(f + 0x3A);
    if (0x3C + 16 * (size_t)n + 4 > len) return -1;
    for (i = 0; i < n; i++) {
        const uint8_t *e = f + 0x3C + 16 * i;
        uint32_t off = rd32(e), end = rd32(e + 16);   /* next entry's offset, or the file size */
        char name[9];
        memcpy(name, e + 4, 8); name[8] = 0;
        if (e[12] == 0x1F) { strcpy(folder, name); continue; }   /* folder entry */
        if (end > len || off + 6 > end || count >= max) return -1;
        LinkVar *v = &vars[count++];
        if (folder[0]) snprintf(v->name, sizeof v->name, "%s\\%s", folder, name);
        else snprintf(v->name, sizeof v->name, "%s", name);
        v->type = e[12]; v->attr = e[13];
        v->block = f + off;
        v->size = end - off - 4 - 2;                   /* minus the zeros and the checksum */
    }
    return count;
}

/* ---- transfer state machine ---- */
#define MID_PC 0x08
enum { C_VAR = 0x06, C_CTS = 0x09, C_XDP = 0x15, C_SKP = 0x36, C_SID = 0x47, C_ACK = 0x56,
       C_ERR = 0x5A, C_DMP = 0x6F, C_TG2 = 0x70, C_DEL = 0x88, C_RUN = 0x89, C_EOT = 0x92,
       C_REQ = 0xA2, C_IND = 0xB7, C_RTS = 0xC9, C_RSE = 0xCA };
enum { W_ACK_RTS, W_CTS, W_ACK_XDP, W_ACK_EOT, W_DONE };

#define MAXVARS 512
static LinkVar vars[MAXVARS];
static int nvars, cur, waitfor, archive_mode;
static uint8_t tx[65536 + 16];
static uint32_t txlen, txpos;
static uint8_t rx[65536 + 16];
static uint32_t rxlen;
static uint64_t last_move, started, took;
static char err[128];

static int has_data(uint8_t cmd)
{
    switch (cmd) {
    case C_VAR: case C_XDP: case C_SKP: case C_SID: case C_REQ: case C_RTS: case C_RSE:
    case C_DEL: case C_RUN: case C_IND: case C_DMP: case C_TG2: return 1;
    default: return 0;
    }
}

static void put_packet(uint8_t cmd, const uint8_t *a, uint32_t alen, const uint8_t *b, uint32_t blen)
{
    uint32_t len = alen + blen, i;
    uint16_t sum = 0;
    tx[0] = MID_PC; tx[1] = cmd;
    if (!a && !b) { tx[2] = tx[3] = 0; txlen = 4; txpos = 0; return; }
    tx[2] = (uint8_t)len; tx[3] = (uint8_t)(len >> 8);
    if (alen) memcpy(tx + 4, a, alen);
    if (blen) memcpy(tx + 4 + alen, b, blen);
    for (i = 0; i < len; i++) sum += tx[4 + i];
    tx[4 + len] = (uint8_t)sum; tx[5 + len] = (uint8_t)(sum >> 8);
    txlen = len + 6; txpos = 0;
}

static void send_rts(void)
{
    const LinkVar *v = &vars[cur];
    uint8_t b[32], type = v->type, attr = v->attr;
    size_t n = strlen(v->name);
    if (archive_mode == LINK_ARCHIVE_YES) attr = 3;
    else if (archive_mode == LINK_ARCHIVE_NO) attr = 0;
    if (attr == 1) type = 0x26;
    else if (attr == 2 || attr == 3) type = 0x27;
    b[0] = (uint8_t)v->size; b[1] = (uint8_t)(v->size >> 8);
    b[2] = (uint8_t)(v->size >> 16); b[3] = (uint8_t)(v->size >> 24);
    b[4] = type; b[5] = (uint8_t)n;
    memcpy(b + 6, v->name, n); b[6 + n] = 0;
    put_packet(C_RTS, b, (uint32_t)n + 7, NULL, 0);
    waitfor = W_ACK_RTS;
}

static void finish(const char *e)
{
    snprintf(err, sizeof err, "%s", e ? e : "");
    if (e) { io_bit_set(0x0d, 7); df_reinit(); }
    took = emu_total_cycles() - started;
    sip = 0; waitfor = W_DONE; txlen = txpos = 0;
}

/* a whole packet arrived from the calculator */
static void on_packet(uint8_t cmd)
{
    char msg[96];
    if (cmd == C_ERR) { txpos = 0; return; }          /* checksum error: resend */
    switch (waitfor) {
    case W_ACK_RTS:
        if (cmd == C_ACK) waitfor = W_CTS;
        else goto bad;
        break;
    case W_CTS:
        if (cmd == C_CTS) {
            /* ACK then XDP: queue the ACK now, the XDP once it is out (see link_poll) */
            put_packet(C_ACK, NULL, 0, NULL, 0);
            waitfor = W_ACK_XDP;
        } else if (cmd == C_SKP) {
            snprintf(msg, sizeof msg, "%s refused by the calculator (SKP %02x)", vars[cur].name,
                     rxlen > 4 ? rx[4] : 0);
            finish(msg);
        } else goto bad;
        break;
    case W_ACK_XDP:
        if (cmd == C_ACK) { put_packet(C_EOT, NULL, 0, NULL, 0); waitfor = W_ACK_EOT; }
        else goto bad;
        break;
    case W_ACK_EOT:
        if (cmd != C_ACK) goto bad;
        if (++cur < nvars) send_rts(); else finish(NULL);
        break;
    }
    return;
bad:
    snprintf(msg, sizeof msg, "%s: unexpected packet %02x", vars[cur].name, cmd);
    finish(msg);
}

void link_poll(void)
{
    uint64_t now = emu_total_cycles();
    if (!sip) return;
    if (t2f_flag) {                                     /* a byte from the calculator */
        uint8_t b = (uint8_t)t2f_data;
        t2f_flag = 0;
        io_bit_set(0x0d, 6);                           /* tx reg empty */
        hw_m68k_irq(4);
        last_move = now;
        if (rxlen < sizeof rx) rx[rxlen++] = b;
        if (rxlen >= 4) {
            uint32_t need = 4 + (has_data(rx[1]) ? (uint32_t)(rx[2] | rx[3] << 8) + 2 : 0);
            if (rxlen >= need) { rxlen = 0; on_packet(rx[1]); }
        }
        return;
    }
    if (txpos < txlen && !f2t_flag) {                   /* the next byte to the calculator */
        f2t_data = tx[txpos++]; f2t_flag = 1;
        io_bit_set(0x0d, 5);
        hw_m68k_irq(4);
        last_move = now;
        if (txpos == txlen && waitfor == W_ACK_XDP && tx[1] == C_ACK) {
            /* the ACK after CTS is out: queue the data packet right behind it */
            static const uint8_t zero[4] = { 0, 0, 0, 0 };
            put_packet(C_XDP, zero, 4, vars[cur].block + 4, vars[cur].size);
            txpos = 0;
        } else if (txpos == txlen) txlen = txpos = 0;
        return;
    }
    if (now - last_move > 12000000ull * 10)             /* 10 emulated seconds without a byte */
        finish("timeout: the calculator stopped answering (not at HOME?)");
}

int link_send(const uint8_t *file, size_t len, int archive, int fast)
{
    if (sip) { snprintf(err, sizeof err, "a transfer is already running"); return -1; }
    nvars = link_parse(file, len, vars, MAXVARS);
    if (nvars <= 0) { snprintf(err, sizeof err, "not a TI-89 variable file"); return -1; }
    archive_mode = archive; cur = 0; rxlen = 0; err[0] = 0;
    df_reinit();
    sip = 1;
    started = last_move = emu_total_cycles();
    send_rts();
    if (fast) {
        while (sip) emu_run_cycles(emu_cycles_per_frame());
    }
    return err[0] ? -1 : 0;
}

int link_busy(void) { return sip; }
const char *link_error(void) { return err; }
int link_progress(int *done, int *total) { *done = cur; *total = nvars; return sip; }
uint64_t link_last_cycles(void) { return took; }
