/* ti3ds: what a running program does, measured inside the emulator instead of polled over HTTP.
 *
 *  - load: the byte a game writes once per frame (FFT: State.tick) is watched by a write
 *    breakpoint; at each write, the cycles since the last one -- busy (the CPU awake) and the
 *    whole period -- go into the statistics. A period over 1/30 s is a frame the calculator
 *    could not keep at 30 fps. With `ti3ds_datasheet` on (cycles.c) the counts are the
 *    MC68000's, so this is the real calculator's load, ExtGraph and asm included.
 *  - errors: code breakpoints on AMS's ER_throwVar and ERD_dialog (ROM calls 0x153, 0x151):
 *    every error AMS raises or shows ("Memory", "Protected memory"...) becomes an event.
 *  - heap: AMS's handle table walked once a frame: free bytes, the largest free block, the
 *    lowest of both since the last reset (Orbonne's battle runs a few hundred bytes from out
 *    of memory).
 *  - watches: named RAM values; a change becomes an event, and /until runs the emulator
 *    until one reaches a value without a round trip per frame.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libuae.h"
#include "ti68k_int.h"
#include "ti68k_def.h"
#include "bkpts.h"
#include "m68k.h"
#include "cycles.h"
#include "emu.h"
#include "monitor.h"

#define RAM_SIZE 0x40000u
#define HANDLE_TABLE 0x7FCE                     /* AMS 2/3: HeapDeref reads the table pointer here */
#define ROMCALLS 0xC8                           /* the ROM call table's address */
#define RC_ER_THROWVAR 0x153
#define RC_ERD_DIALOG 0x151

/* ---- events ---- */
#define EV_N 512
static struct { uint64_t seq, frame; char text[100]; } ev[EV_N];
static uint64_t ev_seq;                         /* the next event's number */
static uint64_t cur_frame;

void monitor_event(const char *fmt, ...)
{
    va_list ap;
    int i = (int)(ev_seq % EV_N);
    ev[i].seq = ev_seq++;
    ev[i].frame = cur_frame;
    va_start(ap, fmt);
    if (vsnprintf(ev[i].text, sizeof ev[i].text, fmt, ap) >= (int)sizeof ev[i].text) {    /* cut: no half letter */
        char *e = ev[i].text + sizeof ev[i].text - 1;
        while (e > ev[i].text && (e[-1] & 0xC0) == 0x80) e--;
        if (e > ev[i].text && (e[-1] & 0xC0) == 0xC0) e--;
        *e = 0;
    }
    va_end(ap);
}

static void json_str(char *out, size_t n, size_t *at, const char *s)
{
    for (; *s && *at + 2 < n; s++) {
        if (*s == '"' || *s == '\\') out[(*at)++] = '\\';
        out[(*at)++] = ((unsigned char)*s >= 32) ? *s : ' ';
    }
}

size_t monitor_events_json(uint64_t since, char *out, size_t n)
{
    size_t at = (size_t)snprintf(out, n, "{\"ok\": true, \"next\": %llu, \"events\": [", (unsigned long long)ev_seq);
    uint64_t s = since, first = ev_seq > EV_N ? ev_seq - EV_N : 0;
    int k = 0;
    if (s < first) s = first;
    for (; s < ev_seq && at + 160 < n; s++) {
        int i = (int)(s % EV_N);
        at += (size_t)snprintf(out + at, n - at, "%s{\"seq\": %llu, \"frame\": %llu, \"text\": \"", k++ ? ", " : "",
                               (unsigned long long)ev[i].seq, (unsigned long long)ev[i].frame);
        json_str(out, n, &at, ev[i].text);
        at += (size_t)snprintf(out + at, n - at, "\"}");
    }
    if (at < n) at += (size_t)snprintf(out + at, n - at, "]}");
    return at;
}

/* the last events as a JSON array of "-12.3 s  text", for a bug report; malloc */
char *monitor_journal(int max)
{
    size_t n = (size_t)max * 220 + 8, at = 1;
    char *out = malloc(n);
    uint64_t s = ev_seq > EV_N ? ev_seq - EV_N : 0;
    if (!out) return NULL;
    if (ev_seq - s > (uint64_t)max) s = ev_seq - (uint64_t)max;
    out[0] = '[';
    for (; s < ev_seq; s++) {
        int i = (int)(s % EV_N);
        at += (size_t)snprintf(out + at, n - at, "%s\"-%.1f s  ", at > 1 ? ", " : "", (double)(cur_frame - ev[i].frame) / EMU_FPS);
        json_str(out, n, &at, ev[i].text);
        out[at++] = '"';
    }
    out[at++] = ']'; out[at] = 0;
    return out;
}

/* ---- breakpoints: AMS errors, the frame byte ---- */
static uint32_t er_throw, erd_dialog, frame_addr;
static int armed;

static uint32_t rd32(uint32_t a)
{
    uint8_t b[4];
    if (emu_read(a, b, 4)) return 0;
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}
static uint16_t rd16(uint32_t a)
{
    uint8_t b[2];
    if (emu_read(a, b, 2)) return 0;
    return (uint16_t)(b[0] << 8 | b[1]);
}

/* (Re)set the breakpoints this module owns: after a boot or a state load, and when the frame
   byte changes. They live in TiEmu's lists, which no state carries. */
void monitor_arm(void)
{
    uint32_t table = rd32(ROMCALLS);
    if (er_throw) ti68k_bkpt_del_address(er_throw);
    if (erd_dialog) ti68k_bkpt_del_address(erd_dialog);
    er_throw = erd_dialog = 0;
    if (table >= emu_rom_base() && table < emu_rom_base() + emu_rom_size()) {
        er_throw = rd32(table + 4 * RC_ER_THROWVAR);
        erd_dialog = rd32(table + 4 * RC_ERD_DIALOG);
        if (er_throw) ti68k_bkpt_add_address(er_throw);
        if (erd_dialog) ti68k_bkpt_add_address(erd_dialog);
    }
    armed = 1;
}
void monitor_disarm(void) { armed = 0; }
int monitor_armed(void) { return armed; }

/* ---- load ---- */
#define HIST 20                                 /* 25k-cycle buckets of busy cycles per frame */
static struct {
    uint64_t frames, busy_sum, period_sum, slow, dropped;
    uint32_t busy_max, period_max, hist[HIST];
    uint32_t ticks[HIST];                       /* frames per period in 256 Hz ticks, rounded */
    uint32_t last_cyc;                          /* hw_m68k cycle counter at the last write */
    uint64_t last_stop;
    int have;
} ld;

static uint32_t frame_period(void)              /* cycles in 1/30 s at this calculator's clock */
{
    return emu_cycles_per_frame() * EMU_FPS / 30;
}

void monitor_load_reset(void) { memset(&ld, 0, sizeof ld); }

static void frame_written(void)
{
    uint32_t cyc = hw_m68k_get_cycle_count(0);
    if (ld.have) {
        uint32_t period = cyc - ld.last_cyc;
        uint32_t stop = (uint32_t)(ti3ds_stopped_cycles - ld.last_stop);
        uint32_t busy = period > stop ? period - stop : 0;
        if (period > 4000) {                    /* a second write within one frame is not a frame */
            ld.frames++;
            ld.busy_sum += busy; ld.period_sum += period;
            if (busy > ld.busy_max) ld.busy_max = busy;
            if (period > ld.period_max) ld.period_max = period;
            ld.hist[busy / 25000 < HIST ? busy / 25000 : HIST - 1]++;
            {   /* the runtime paces on auto-int 1 (256 Hz): a frame lasts a whole number of them */
                uint32_t tick = emu_cycles_per_frame() * EMU_FPS / 256, k = (period + tick / 2) / tick;
                ld.ticks[k < HIST ? k : HIST - 1]++;
            }
            if (busy > frame_period()) ld.slow++;
            if (period > frame_period() + frame_period() / 2) ld.dropped++;
        } else return;
    }
    ld.have = 1;
    ld.last_cyc = cyc;
    ld.last_stop = ti3ds_stopped_cycles;
}

int monitor_frame_byte(uint32_t addr)
{
    if (frame_addr) ti68k_bkpt_del_range(frame_addr, frame_addr, BK_WRITE);
    frame_addr = addr;
    monitor_load_reset();
    if (addr) ti68k_bkpt_add_range(addr, addr, BK_WRITE);
    return 0;
}

size_t monitor_load_json(char *out, size_t n)
{
    size_t at;
    int i;
    double f = ld.frames ? (double)ld.frames : 1;
    at = (size_t)snprintf(out, n, "{\"ok\": true, \"frame_byte\": \"%06x\", \"datasheet\": %d, \"frames\": %llu, "
                          "\"period_budget\": %u, \"busy_mean\": %.0f, \"busy_max\": %u, \"period_mean\": %.0f, "
                          "\"period_max\": %u, \"fps\": %.2f, \"over_budget\": %llu, \"dropped\": %llu, "
                          "\"busy_hist_25k\": [",
                          frame_addr, ti3ds_datasheet, (unsigned long long)ld.frames, frame_period(),
                          ld.busy_sum / f, ld.busy_max, ld.period_sum / f, ld.period_max,
                          ld.period_sum ? (double)emu_cycles_per_frame() * EMU_FPS * ld.frames / ld.period_sum : 0,
                          (unsigned long long)ld.slow, (unsigned long long)ld.dropped);
    for (i = 0; i < HIST && at < n; i++) at += (size_t)snprintf(out + at, n - at, "%s%u", i ? ", " : "", ld.hist[i]);
    if (at < n) at += (size_t)snprintf(out + at, n - at, "], \"period_ticks\": [");
    for (i = 0; i < HIST && at < n; i++) at += (size_t)snprintf(out + at, n - at, "%s%u", i ? ", " : "", ld.ticks[i]);
    if (at < n) at += (size_t)snprintf(out + at, n - at, "]}");
    return at;
}

/* hw_m68k_run stopped on a breakpoint; returns 1 when it was one of ours */
int monitor_break(void)
{
    uint32_t pc = m68k_getpc();
    if (bkpts.type == BK_TYPE_CODE) {
        if (pc == er_throw || pc == erd_dialog) {
            uint32_t sp = m68k_areg(regs, 7);
            monitor_event("AMS %s %u (pc %06x, from %06x)", pc == er_throw ? "error" : "error dialog",
                          rd16(sp + 4), pc, rd32(sp));
        }
        regs.spcflags |= SPCFLAG_DBSKIP;        /* run that instruction past the breakpoint */
        return 1;
    }
    if (bkpts.type == BK_TYPE_RANGE || bkpts.type == BK_TYPE_ACCESS) {
        frame_written();
        return 1;
    }
    if (bkpts.type == BK_TYPE_PROTECT)          /* TiEmu freezes the calculator: say where */
        monitor_event("hardware protection: execution at %06x", pc);
    return 0;
}

/* ---- heap ---- */
static struct { uint32_t free, maxblock, min_free, min_maxblock, blocks; int valid;
                uint32_t draw_n, draw_min_free, draw_min_maxblock, draw_blk_min, draw_blk_max, draw_win, draw_tick; int draw_frames; } hp;
/* A PROGRAM'S OWN FRAME (2026-12-20, FFT's ram-check): set by /heap?transient=BYTES&tick=ADDR.
   FFT's battle-start draw takes its part (malloc(transient), no air kept) and gives it back
   within the same game frame (surface_door.inc surf_load), while a game frame spans several
   emulated ones: a walk every 30 emulated frames saw that dip or missed it by phase. With a
   transient size, a walk that finds that block counts in draw_* (its own floor), and with the
   game's frame byte, the other walks count only on an emulated frame where it changed, once
   the draw has come and gone (the surface layer installed): the heap between two game frames. */
static uint32_t heap_transient, heap_tick;      /* bytes of the draw's malloc; the frame byte's address */
static uint32_t tick_last;
static int tick_have, tick_moved, draw_live, draw_done;

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void heap_walk(int counted)        /* counted: a frame's walk (0: a request's, values only; 2: within a frame) */
{
    static uint32_t pairs[2 * 4000];             /* start, end of every block */
    const uint8_t *ram = emu_ram();
    uint32_t table = (uint32_t)ram[HANDLE_TABLE] << 24 | (uint32_t)ram[HANDLE_TABLE + 1] << 16 |
                     (uint32_t)ram[HANDLE_TABLE + 2] << 8 | ram[HANDLE_TABLE + 3];
    uint32_t n = 0, h, i, prev, gap, freeb = 0, maxb = 0;
    uint32_t want = heap_transient ? ((heap_transient + 1) & ~1u) + 2 : 0;  /* malloc: + its handle word */
    int transient = 0;
    if (table < 0x100 || table >= RAM_SIZE) { hp.valid = 0; return; }
    for (h = 1; h < 4000 && table + 4 * h + 4 <= RAM_SIZE; h++) {
        uint32_t at = table + 4 * h, p = (uint32_t)ram[at] << 24 | (uint32_t)ram[at + 1] << 16 |
                      (uint32_t)ram[at + 2] << 8 | ram[at + 3], w, size;
        if (p < 0x100 || p >= RAM_SIZE) continue;
        w = (uint32_t)ram[p - 2] << 8 | ram[p - 1];
        size = ((w & 0x7FFF) - 1) * 2;
        if (!size || size > RAM_SIZE || p + size > RAM_SIZE) continue;
        /* (or up to 8 bytes more: AMS splits a free block only when the rest is 10 bytes or
           more, else it hands over the whole block -- measured on the real AMS 2026-12-20, a
           4,000-byte hole: requests leaving 0-8 bytes got 4,000, one leaving 10 got its own
           size and a free rest. Gariland with the still poses: 4 bytes left, a 4,790-byte
           block for a 4,786 one, and the draw went unseen) */
        if (want && size >= want && size <= want + 8) transient = 1;
        pairs[2 * n] = p - 2; pairs[2 * n + 1] = p + size; n++;
    }
    if (!n) { hp.valid = 0; return; }
    {                                           /* by address; the gaps are the free blocks */
        qsort(pairs, n, 2 * sizeof(uint32_t), cmp_u32);
        prev = pairs[1];
        for (i = 1; i < n; i++) {
            gap = pairs[2 * i] > prev ? pairs[2 * i] - prev : 0;
            freeb += gap; if (gap > maxb) maxb = gap;
            if (pairs[2 * i + 1] > prev) prev = pairs[2 * i + 1];
        }
        gap = RAM_SIZE > prev ? RAM_SIZE - prev : 0;      /* the heap runs to the end of RAM */
        freeb += gap; if (gap > maxb) maxb = gap;
    }
    hp.free = freeb; hp.maxblock = maxb; hp.blocks = n;
    if (!counted) return;
    if (want) {
        if (transient) {                        /* the draw's frame: its own minimum, and the blocks
                                                   it holds (constant: nothing else allocated) */
            if (!hp.draw_n || freeb < hp.draw_min_free) hp.draw_min_free = freeb;
            if (!hp.draw_n || maxb < hp.draw_min_maxblock) hp.draw_min_maxblock = maxb;
            if (!hp.draw_n || n < hp.draw_blk_min) hp.draw_blk_min = n;
            if (!hp.draw_n || n > hp.draw_blk_max) hp.draw_blk_max = n;
            if (!draw_live) {                   /* a window: one a pass (surface_door.inc runs the draw
                                                   again with the tiles lent), all in one game frame */
                if (!hp.draw_win) { hp.draw_tick = tick_last; hp.draw_frames = 1; }
                else if (tick_last != hp.draw_tick) hp.draw_frames++;
                hp.draw_win++;
            }
            hp.draw_n++; draw_live = 1;
            return;
        }
        if (draw_live) { draw_live = 0; draw_done = 1; }
        if (counted == 2 || (heap_tick && (!draw_done || !tick_moved))) return;
    }
    if (!hp.valid || freeb < hp.min_free) hp.min_free = freeb;
    if (!hp.valid || maxb < hp.min_maxblock) hp.min_maxblock = maxb;
    hp.valid = 1;
}

/* The draw's block may live less than an emulated frame (Mandalia: seen or missed by phase,
   2026-12-26): until the first walk between two game frames, a frame is walked in quarters. */
int monitor_heap_fine(void) { return heap_transient && !hp.valid; }
void monitor_heap_slice(void) { heap_walk(2); }

void monitor_heap_reset(void) { hp.valid = 0; hp.draw_n = hp.draw_win = 0; draw_live = draw_done = 0; tick_have = 0; }
void monitor_heap_frame(uint32_t transient, uint32_t tick) { heap_transient = transient; heap_tick = tick; }

size_t monitor_heap_json(char *out, size_t n)
{
    heap_walk(!heap_transient);                 /* (a request's walk is no frame boundary) */
    return (size_t)snprintf(out, n, "{\"ok\": %s, \"blocks\": %u, \"free\": %u, \"max_block\": %u, "
                            "\"min_free\": %u, \"min_max_block\": %u, \"draw_walks\": %u, \"draw_min_free\": %u, "
                            "\"draw_min_max_block\": %u, \"draw_blocks\": [%u, %u], \"draw_windows\": %u, \"draw_game_frames\": %d}", hp.valid ? "true" : "false",
                            hp.blocks, hp.free, hp.maxblock, hp.min_free, hp.min_maxblock, hp.draw_n,
                            hp.draw_min_free, hp.draw_min_maxblock, hp.draw_blk_min, hp.draw_blk_max, hp.draw_win, hp.draw_frames);
}

/* ---- watches ---- */
#define W_N 16
static struct { char name[24]; uint32_t addr; int len; uint32_t last; int have; } wt[W_N];
static int heap_every;                          /* frames between heap walks (0: never) */
static uint32_t heap_low;                       /* an event when the largest block falls below */

uint32_t monitor_read(uint32_t addr, int len)
{
    uint8_t b = 0;
    if (len == 4) return rd32(addr);
    if (len == 2) return rd16(addr);
    emu_read(addr, &b, 1);
    return b;
}

int monitor_watch_add(const char *name, uint32_t addr, int len)
{
    int i, free_i = -1;
    for (i = 0; i < W_N; i++) {
        if (wt[i].name[0] && !strcmp(wt[i].name, name)) { free_i = i; break; }
        if (!wt[i].name[0] && free_i < 0) free_i = i;
    }
    if (free_i < 0) return -1;
    snprintf(wt[free_i].name, sizeof wt[free_i].name, "%s", name);
    wt[free_i].addr = addr; wt[free_i].len = len == 4 || len == 2 ? len : 1; wt[free_i].have = 0;
    return 0;
}
void monitor_watch_clear(void) { memset(wt, 0, sizeof wt); }

int monitor_watch_get(const char *name, uint32_t *addr, int *len)
{
    int i;
    for (i = 0; i < W_N; i++)
        if (wt[i].name[0] && !strcmp(wt[i].name, name)) { *addr = wt[i].addr; *len = wt[i].len; return 0; }
    return -1;
}

void monitor_heap_every(int frames, uint32_t low) { heap_every = frames; heap_low = low; }

/* after each emulated frame (session.c) */
void monitor_frame(uint64_t frame)
{
    int i;
    cur_frame = frame;
    for (i = 0; i < W_N; i++) {
        uint32_t v;
        if (!wt[i].name[0]) continue;
        v = monitor_read(wt[i].addr, wt[i].len);
        if (wt[i].have && v != wt[i].last) monitor_event("%s %u -> %u", wt[i].name, wt[i].last, v);
        wt[i].last = v; wt[i].have = 1;
    }
    if (heap_tick) {                            /* the game's frame byte moved during this emulated frame */
        uint8_t t = 0;
        emu_read(heap_tick, &t, 1);
        tick_moved = tick_have && t != tick_last; tick_last = t; tick_have = 1;
    }
    if (heap_every && frame % (uint64_t)heap_every == 0) {
        uint32_t before = hp.valid ? hp.min_maxblock : 0xFFFFFFFF;
        heap_walk(1);
        if (hp.valid && heap_low && hp.maxblock < heap_low && hp.min_maxblock < before)
            monitor_event("heap low: largest free block %u, %u free", hp.maxblock, hp.free);
    }
}
