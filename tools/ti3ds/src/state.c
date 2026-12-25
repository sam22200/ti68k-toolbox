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
#include "keydefs.h"
#include "state.h"
#include "monitor.h"
#include "session.h"
#include "audio.h"

#define MAGIC "T3S1"
/* extension X1 (after the Flash blocks; older states load without it): what TiEmu keeps outside
   its own states and an exact replay needs: the hardware tick and its phase, pending interrupts,
   the keyboard, the calculator clock */
extern unsigned int hw_update_timer, cycle_count, timer_mask;
extern int pending_ints, key_change, on_change;
extern TiKey key_states[NB_MAX_KEYS];   /* an enum: 1 byte with ARM EABI short enums, 4 on x86 */
int64_t ti3ds_clock_us(void);
extern int currIntLev;
void ti3ds_clock_set_us(int64_t us);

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
static uint8_t *t3s_undelta(const uint8_t *d, size_t n, size_t *outn, char *err, size_t errlen);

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
    {   /* rtc3_state_save writes the clock into io3 0x45-0x49 for TiEmu's states: a save must not
           change the running machine (checkpoints happen mid-run), so those bytes come back */
        uint8_t keep[5];
        if (tihw.io3_size > 0x49) memcpy(keep, tihw.io3 + 0x45, 5);
        rtc3_state_save();
        if (tihw.io3_size > 0x49) memcpy(tihw.io3 + 0x45, keep, 5);
    }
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
    {
        int64_t us = ti3ds_clock_us();
        put(&b, "X1\0\0", 4);
        put32(&b, hw_update_timer); put32(&b, cycle_count); put32(&b, timer_mask);
        put32(&b, (uint32_t)pending_ints); put32(&b, (uint32_t)key_change); put32(&b, (uint32_t)on_change);
        put32(&b, (uint32_t)(us & 0xFFFFFFFF)); put32(&b, (uint32_t)((uint64_t)us >> 32));
        put32(&b, NB_MAX_KEYS);
        for (i = 0; i < NB_MAX_KEYS; i++) put32(&b, (uint32_t)key_states[i]);
        {   /* X2: the emulated time line, so frames fall on the same cycles after a load */
            uint64_t t, rf, tg;
            emu_timeline_get(&t, &rf, &tg);
            put(&b, "X2\0\0", 4);
            put32(&b, (uint32_t)t); put32(&b, (uint32_t)(t >> 32));
            put32(&b, (uint32_t)rf); put32(&b, (uint32_t)(rf >> 32));
            put32(&b, (uint32_t)tg); put32(&b, (uint32_t)(tg >> 32));
        }
        put(&b, "X3\0\0", 4);                 /* X3: UAE's prefetch word and interrupt level */
        put32(&b, regs.irc); put32(&b, regs.ir); put32(&b, (uint32_t)currIntLev);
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
    int i, n, x3 = 0;
    uae_u16 x3_irc = 0, x3_ir = 0;
    if (len >= 10 && !memcmp(buf, "T3SD", 4)) {         /* a delta: rebuilt from its base on the SD */
        size_t n;
        uint8_t *full = t3s_undelta(buf, len, &n, err, errlen);
        if (!full) return -1;
        i = t3s_load(full, n, err, errlen);
        free(full);
        return i;
    }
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
    if (r.at + 4 <= r.n && !memcmp(r.p + r.at, "X1\0\0", 4)) {
        uint32_t lo, hi;
        int64_t us;
        r.at += 4;
        hw_update_timer = get32(&r); cycle_count = get32(&r); timer_mask = get32(&r);
        pending_ints = (int)get32(&r); key_change = (int)get32(&r); on_change = (int)get32(&r);
        lo = get32(&r); hi = get32(&r);
        us = (int64_t)(((uint64_t)hi << 32) | lo);
        n = (int)get32(&r);
        for (i = 0; i < n && i < NB_MAX_KEYS; i++) key_states[i] = (TiKey)get32(&r);
        if (r.bad) goto bad;
        if (r.at + 4 <= r.n && !memcmp(r.p + r.at, "X2\0\0", 4)) {
            uint64_t t, rf, tg;
            r.at += 4;
            t = get32(&r); t |= (uint64_t)get32(&r) << 32;
            rf = get32(&r); rf |= (uint64_t)get32(&r) << 32;
            tg = get32(&r); tg |= (uint64_t)get32(&r) << 32;
            if (r.bad) goto bad;
            emu_timeline_set(t, rf, tg);
        }
        if (r.at + 4 <= r.n && !memcmp(r.p + r.at, "X3\0\0", 4)) {
            r.at += 4;
            x3 = 1;
            x3_irc = (uae_u16)get32(&r); x3_ir = (uae_u16)get32(&r); currIntLev = (int)get32(&r);
            if (r.bad) goto bad;
        }
        ti3ds_clock_set_us(us);
    }
    rtc3_state_load();
    lcd_planebufs[0] = lcd_planebufs[1] = lcd_planebufs[2] = NULL;   /* no grey planes of the */
    ngc = 1;                                        /* previous screen: the LCD until new ones */
    regs.s = (regs.sr >> 13) & 1;                   /* MakeFromSR must not swap the stacks */
    MakeFromSR();
    m68k_setpc(v);
    if (x3) { regs.irc = x3_irc; regs.ir = x3_ir; }
    monitor_disarm();                   /* breakpoints are not in states: set them again */
    audio_reload();                     /* no sound for what differs between two states */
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
int ti68k_state_save(const char *filename);
/* the ROM and Flash image paths stored at the end of a TiEmu .sav (SAV_INFO.str_offset) */
static int sav_paths(const char *path, char **rom, char **tib)
{
    FILE *f = fopen(path, "rb");
    long so, len;
    long hdr[9];
    int ok = 0;
    *rom = *tib = NULL;
    if (!f) return -1;
    if (fseek(f, (long)sizeof(IMG_INFO), SEEK_SET) || fread(hdr, sizeof hdr, 1, f) != 1) goto out;
    so = hdr[8];                                        /* SAV_INFO.str_offset */
    if (fseek(f, so, SEEK_SET) || fread(&len, sizeof len, 1, f) != 1 || len <= 0 || len > 4096) goto out;
    *rom = malloc((size_t)len);
    if (fread(*rom, 1, (size_t)len, f) != (size_t)len) goto out;
    if (fread(&len, sizeof len, 1, f) != 1 || len <= 0 || len > 4096) goto out;
    *tib = malloc((size_t)len);
    ok = fread(*tib, 1, (size_t)len, f) == (size_t)len;
out:
    fclose(f);
    if (!ok) { free(*rom); free(*tib); *rom = *tib = NULL; }
    return ok ? 0 : -1;
}

/* state.c's ti68k_state_parse compares the image paths stored in the .sav with params.rom_file
   and params.tib_file: take them from the file, the image itself is checked by its header. */
int tiemu_sav_import(const char *path, char *err, size_t errlen)
{
    int r;
    if (sav_paths(path, &params.rom_file, &params.tib_file)) {
        snprintf(err, errlen, "not a TiEmu 3.04 x86-64 state");
        return -1;
    }
    r = ti68k_state_load(path);
    if (r) snprintf(err, errlen, "TiEmu state rejected (error %d: another image?)", r);
    return r;
}

/* The running machine as a TiEmu 3.04 x86-64 .sav, which the Docker TiEmu (ti-emu) boots from.
   TiEmu refuses a state whose stored image paths differ from its own: they are copied from a
   state that TiEmu saved itself (ref). TiEmu keeps neither the hardware tick nor the held keys
   (T3S1's extensions): save at a moment with no key down. */
int tiemu_sav_export(const char *path, const char *ref, char *err, size_t errlen)
{
    char *rom0 = params.rom_file, *tib0 = params.tib_file, *rom, *tib;
    int r;
    if (sav_paths(ref, &rom, &tib)) { snprintf(err, errlen, "%s: not a TiEmu 3.04 x86-64 state", ref); return -1; }
    params.rom_file = rom; params.tib_file = tib;
    {   /* rtc3_state_save (called by the save) writes the clock into io3: keep the running machine */
        uint8_t keep[5];
        if (tihw.io3_size > 0x49) memcpy(keep, tihw.io3 + 0x45, 5);
        r = ti68k_state_save(path);
        if (tihw.io3_size > 0x49) memcpy(tihw.io3 + 0x45, keep, 5);
    }
    params.rom_file = rom0; params.tib_file = tib0;
    free(rom); free(tib);
    if (r) snprintf(err, errlen, "cannot write %s (error %d)", path, r);
    return r;
}
#else
int tiemu_sav_import(const char *path, char *err, size_t errlen)
{
    (void)path; snprintf(err, errlen, "TiEmu states are imported on the PC host");
    return -1;
}
int tiemu_sav_export(const char *path, const char *ref, char *err, size_t errlen)
{
    (void)path; (void)ref; snprintf(err, errlen, "TiEmu states are written on the PC host");
    return -1;
}
#endif

/* ---- T3SD (state.h) ---- */
uint32_t t3s_fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) { h ^= *p++; h *= 16777619u; }
    return h;
}

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* offset of the Flash block count in a T3S1, 0 if malformed */
static size_t t3s_blocks_at(const uint8_t *p, size_t n)
{
    size_t at = 20 + 22 * 4;
    int i;
    if (n < at || memcmp(p, MAGIC, 4)) return 0;
    for (i = 0; i < 3; i++) {                     /* io, io2, io3 */
        if (at + 4 > n) return 0;
        at += 4 + rd32(p + at);
    }
    at += rd32(p + 16);                           /* RAM */
    at += (5 + 64 + 4 + 5) * 4;                   /* the misc hardware fields */
    return at + 4 <= n ? at : 0;
}

size_t t3s_delta(const uint8_t *st, size_t n, const uint8_t *base, size_t bn, const char *base_name, uint8_t **out)
{
    size_t sa = t3s_blocks_at(st, n), ba = t3s_blocks_at(base, bn), at, bat, nl = strlen(base_name);
    uint32_t nb, bnb, i;
    const uint8_t **bblk;
    Buf b = { 0 };
    uint8_t len2[2] = { (uint8_t)nl, (uint8_t)(nl >> 8) };
    *out = NULL;
    if (!sa || !ba || nl > 1000) return 0;
    nb = rd32(st + sa); bnb = rd32(base + ba);
    if (!(bblk = calloc(bnb ? bnb : 1, sizeof *bblk))) return 0;
    for (i = 0, bat = ba + 4; i < bnb; i++) {     /* the base's changed blocks, by index */
        if (bat + 4 > bn) { free(bblk); return 0; }
        if (rd32(base + bat)) { if (bat + 4 + 65536 > bn) { free(bblk); return 0; } bblk[i] = base + bat + 4; bat += 65536; }
        bat += 4;
    }
    put(&b, "T3SD", 4); put32(&b, t3s_fnv(base, bn)); put(&b, len2, 2); put(&b, base_name, nl);
    put(&b, st + 4, sa + 4 - 4);                  /* everything up to and with the block count */
    for (i = 0, at = sa + 4; i < nb; i++) {
        uint32_t f;
        if (at + 4 > n) { free(b.p); free(bblk); return 0; }
        f = rd32(st + at); at += 4;
        if (!f) { put32(&b, 0); continue; }
        if (at + 65536 > n) { free(b.p); free(bblk); return 0; }
        if (i < bnb && bblk[i] && !memcmp(bblk[i], st + at, 65536)) put32(&b, 2);   /* as in the base */
        else { put32(&b, 1); put(&b, st + at, 65536); }
        at += 65536;
    }
    put(&b, st + at, n - at);                     /* the X1/X2/X3 extensions */
    free(bblk);
    *out = b.p;
    return b.n;
}

/* T3SD -> T3S1 (what gateway.py's rebuild_t3sd does on the PC): the base named inside is read from
   the data folder and must still hash the same; NULL with err set otherwise */
static uint8_t *t3s_undelta(const uint8_t *d, size_t n, size_t *outn, char *err, size_t errlen)
{
    size_t nl = n >= 10 ? (size_t)(d[8] | d[9] << 8) : 0, tn, bn = 0, sa, ba, at, bat;
    uint32_t nb, bnb, i;
    char name[1024], path[1300];
    uint8_t *t, *base = NULL;
    const uint8_t **bblk = NULL;
    Buf b = { 0 };
    FILE *f;
    long l;
    if (n < 10 + nl || nl >= sizeof name) { snprintf(err, errlen, "bad T3SD state"); return NULL; }
    memcpy(name, d + 10, nl); name[nl] = 0;
    if (strstr(name, "..") || name[0] == '/') { snprintf(err, errlen, "bad T3SD base %s", name); return NULL; }
    snprintf(path, sizeof path, "%s/%s", session_root(), name);
    if ((f = fopen(path, "rb"))) {
        fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
        if (l > 0 && (base = malloc((size_t)l)) && fread(base, 1, (size_t)l, f) == (size_t)l) bn = (size_t)l;
        fclose(f);
    }
    if (!bn) { free(base); snprintf(err, errlen, "base state %s missing", name); return NULL; }
    if (t3s_fnv(base, bn) != rd32(d + 4)) { free(base); snprintf(err, errlen, "base state %s changed", name); return NULL; }
    tn = n - 10 - nl + 4;                         /* the T3S1 with marked blocks */
    if (!(t = malloc(tn))) { free(base); snprintf(err, errlen, "out of memory"); return NULL; }
    memcpy(t, MAGIC, 4); memcpy(t + 4, d + 10 + nl, tn - 4);
    sa = t3s_blocks_at(t, tn); ba = t3s_blocks_at(base, bn);
    if (!sa || !ba) goto bad;
    nb = rd32(t + sa); bnb = rd32(base + ba);
    if (!(bblk = calloc(bnb ? bnb : 1, sizeof *bblk))) goto bad;
    for (i = 0, bat = ba + 4; i < bnb; i++) {
        if (bat + 4 > bn) goto bad;
        if (rd32(base + bat)) { if (bat + 4 + 65536 > bn) goto bad; bblk[i] = base + bat + 4; bat += 65536; }
        bat += 4;
    }
    put(&b, t, sa + 4);
    for (i = 0, at = sa + 4; i < nb; i++) {
        uint32_t fl;
        if (at + 4 > tn) goto bad;
        fl = rd32(t + at); at += 4;
        if (fl == 2) {                            /* as in the base */
            if (i >= bnb || !bblk[i]) goto bad;
            put32(&b, 1); put(&b, bblk[i], 65536);
        } else if (fl == 1) {
            if (at + 65536 > tn) goto bad;
            put32(&b, 1); put(&b, t + at, 65536); at += 65536;
        } else put32(&b, 0);
    }
    put(&b, t + at, tn - at);
    free(t); free(base); free(bblk);
    *outn = b.n;
    return b.p;
bad:
    free(t); free(base); free(bblk); free(b.p);
    snprintf(err, errlen, "bad T3SD state");
    return NULL;
}
