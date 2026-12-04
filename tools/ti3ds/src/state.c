/* ti3ds T3S1 states: what TiEmu's state.c saves (registers, I/O, RAM, Ti68kHardware's misc
   fields, changed Flash blocks), field by field in little-endian, plus the timer/grey fields. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libuae.h"
#include "ti68k_int.h"
#include "ti68k_def.h"
#include "flash.h"
#include "rtc_hw3.h"
#include "images.h"
#include "gscales.h"
#include "emu.h"
#include "state.h"

#define MAGIC "T3S1"

typedef struct { uint8_t *p; size_t n, cap; } Buf;
static void put(Buf *b, const void *d, size_t n)
{
    if (b->n + n > b->cap) {
        b->cap = (b->n + n) * 2;
        b->p = realloc(b->p, b->cap);
    }
    memcpy(b->p + b->n, d, n); b->n += n;
}
static void put32(Buf *b, uint32_t v)
{
    uint8_t x[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put(b, x, 4);
}

typedef struct { const uint8_t *p; size_t n, at; int bad; } Rd;
static const uint8_t *get(Rd *r, size_t n)
{
    const uint8_t *p = r->p + r->at;
    if (r->bad || r->at + n > r->n) { r->bad = 1; return NULL; }
    r->at += n; return p;
}
static uint32_t get32(Rd *r)
{
    const uint8_t *p = get(r, 4);
    return p ? p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24 : 0;
}

uint32_t emu_image_id(void);

size_t t3s_save(uint8_t **out)
{
    Buf b = { 0 };
    int i;
    MakeSR();
    put(&b, MAGIC, 4);
    put32(&b, (uint32_t)tihw.calc_type); put32(&b, emu_image_id());
    put32(&b, (uint32_t)tihw.rom_size); put32(&b, (uint32_t)tihw.ram_size);
    for (i = 0; i < 16; i++) put32(&b, regs.regs[i]);
    put32(&b, regs.usp); put32(&b, regs.isp); put32(&b, regs.sr); put32(&b, m68k_getpc());
    put32(&b, (uint32_t)regs.stopped); put32(&b, regs.spcflags);
    put32(&b, (uint32_t)tihw.io_size); put(&b, tihw.io, (size_t)tihw.io_size);
    put32(&b, (uint32_t)tihw.io2_size); put(&b, tihw.io2, (size_t)tihw.io2_size);
    put32(&b, (uint32_t)tihw.io3_size); put(&b, tihw.io3, (size_t)tihw.io3_size);
    put(&b, tihw.ram, (size_t)tihw.ram_size);
    rtc3_state_save();
    put32(&b, (uint32_t)tihw.on_off); put32(&b, tihw.lcd_adr); put32(&b, (uint32_t)tihw.contrast);
    put32(&b, (uint32_t)tihw.protect); put32(&b, tihw.archive_limit);
    for (i = 0; i < 64; i++) put32(&b, (uint32_t)tihw.ram_exec[i]);
    put32(&b, (uint32_t)tihw.rtc3_beg.s); put32(&b, (uint32_t)tihw.rtc3_beg.ms);
    put32(&b, (uint32_t)tihw.rtc3_load.s); put32(&b, (uint32_t)tihw.rtc3_load.ms);
    put32(&b, tihw.timer_value); put32(&b, tihw.timer_init); put32(&b, tihw.rtc_value);
    put32(&b, (uint32_t)tihw.on_key); put32(&b, (uint32_t)tihw.lcd_tick);
    put32(&b, (uint32_t)wsm.nblocks);
    for (i = 0; i < wsm.nblocks; i++) {
        put32(&b, (uint32_t)(wsm.changed[i] != 0));
        if (wsm.changed[i]) put(&b, &tihw.rom[i << 16], 65536);
    }
    *out = b.p;
    return b.n;
}

const uint8_t *emu_rom_pristine(void);

int t3s_load(const uint8_t *buf, size_t len, char *err, size_t errlen)
{
    Rd r = { buf, len, 0, 0 };
    const uint8_t *p;
    uint32_t v;
    int i, n;
    if (len < 24 || memcmp(buf, MAGIC, 4)) { snprintf(err, errlen, "not a ti3ds state"); return -1; }
    r.at = 4;
    if (get32(&r) != (uint32_t)tihw.calc_type || get32(&r) != emu_image_id()
        || get32(&r) != (uint32_t)tihw.rom_size || get32(&r) != (uint32_t)tihw.ram_size) {
        snprintf(err, errlen, "state made with another calculator image");
        return -1;
    }
    for (i = 0; i < 16; i++) regs.regs[i] = get32(&r);
    regs.usp = get32(&r); regs.isp = get32(&r);
    regs.sr = (uae_u16)get32(&r);
    v = get32(&r);
    regs.stopped = (flagtype)get32(&r); regs.spcflags = get32(&r);
    if ((uint32_t)tihw.io_size != get32(&r) || !(p = get(&r, (size_t)tihw.io_size))) goto bad;
    memcpy(tihw.io, p, (size_t)tihw.io_size);
    if ((uint32_t)tihw.io2_size != get32(&r) || !(p = get(&r, (size_t)tihw.io2_size))) goto bad;
    memcpy(tihw.io2, p, (size_t)tihw.io2_size);
    if ((uint32_t)tihw.io3_size != get32(&r) || !(p = get(&r, (size_t)tihw.io3_size))) goto bad;
    memcpy(tihw.io3, p, (size_t)tihw.io3_size);
    if (!(p = get(&r, (size_t)tihw.ram_size))) goto bad;
    memcpy(tihw.ram, p, (size_t)tihw.ram_size);
    tihw.on_off = (int)get32(&r); tihw.lcd_adr = get32(&r); tihw.contrast = (int)get32(&r);
    tihw.protect = (int)get32(&r); tihw.archive_limit = get32(&r);
    for (i = 0; i < 64; i++) tihw.ram_exec[i] = (int)get32(&r);
    tihw.rtc3_beg.s = (time_t)get32(&r); tihw.rtc3_beg.ms = (int)get32(&r);
    tihw.rtc3_load.s = (time_t)get32(&r); tihw.rtc3_load.ms = (int)get32(&r);
    tihw.timer_value = (uint8_t)get32(&r); tihw.timer_init = (uint8_t)get32(&r);
    tihw.rtc_value = (uint8_t)get32(&r); tihw.on_key = (int)get32(&r);
    tihw.lcd_tick = get32(&r);
    n = (int)get32(&r);
    if (r.bad || n != wsm.nblocks) goto bad;
    for (i = 0; i < n; i++) {
        int changed = (int)get32(&r);
        if (changed) {
            if (!(p = get(&r, 65536))) goto bad;
            memcpy(&tihw.rom[i << 16], p, 65536);
        } else if (wsm.changed[i])                    /* back to the boot image's block */
            memcpy(&tihw.rom[i << 16], emu_rom_pristine() + (i << 16), 65536);
        wsm.changed[i] = changed;
    }
    if (r.bad) goto bad;
    rtc3_state_load();
    lcd_planebufs[0] = lcd_planebufs[1] = lcd_planebufs[2] = NULL;   /* no grey planes of the */
    ngc = 1;                                        /* previous screen: the LCD until new ones */
    regs.s = (regs.sr >> 13) & 1;                   /* MakeFromSR must not swap the stacks */
    MakeFromSR();
    m68k_setpc(v);
    return 0;
bad:
    snprintf(err, errlen, "truncated or inconsistent state");
    return -1;
}

int t3s_save_file(const char *path)
{
    uint8_t *b = NULL;
    size_t n = t3s_save(&b);
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(b, 1, n, f) == n;
    if (f) fclose(f);
    free(b);
    return ok ? 0 : -1;
}

int t3s_load_file(const char *path, char *err, size_t errlen)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    long n;
    int r;
    if (!f) { snprintf(err, errlen, "cannot open %s", path); return -1; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) n = 0;
    fclose(f);
    r = t3s_load(b, (size_t)n, err, errlen);
    free(b);
    return r;
}

#ifdef TI3DS_TIEMU_SAV
#include "state.h"
int ti68k_state_load(const char *filename);
/* state.c's ti68k_state_parse compares the image paths stored in the .sav with params.rom_file
   and params.tib_file: take them from the file, the image itself is checked by its header. */
int tiemu_sav_import(const char *path, char *err, size_t errlen)
{
    FILE *f = fopen(path, "rb");
    long so, len;
    long hdr[9];
    int r;
    if (!f) { snprintf(err, errlen, "cannot open %s", path); return -1; }
    if (fseek(f, (long)sizeof(IMG_INFO), SEEK_SET) || fread(hdr, sizeof hdr, 1, f) != 1) goto bad;
    so = hdr[8];                                        /* SAV_INFO.str_offset */
    if (fseek(f, so, SEEK_SET) || fread(&len, sizeof len, 1, f) != 1 || len <= 0 || len > 4096) goto bad;
    params.rom_file = malloc((size_t)len);
    if (fread(params.rom_file, 1, (size_t)len, f) != (size_t)len) goto bad;
    if (fread(&len, sizeof len, 1, f) != 1 || len <= 0 || len > 4096) goto bad;
    params.tib_file = malloc((size_t)len);
    if (fread(params.tib_file, 1, (size_t)len, f) != (size_t)len) goto bad;
    fclose(f);
    r = ti68k_state_load(path);
    if (r) snprintf(err, errlen, "TiEmu state rejected (error %d: another image?)", r);
    return r;
bad:
    fclose(f);
    snprintf(err, errlen, "not a TiEmu 3.04 x86-64 state");
    return -1;
}
#else
int tiemu_sav_import(const char *path, char *err, size_t errlen)
{
    (void)path; snprintf(err, errlen, "TiEmu states are imported on the PC host");
    return -1;
}
#endif
