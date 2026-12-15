/* ti3ds: where the emulated CPU spends its cycles, per instruction address (patches/0007).
 *
 * While on, every executed instruction adds its cycles (datasheet ones when they are on) to
 * the counter of its address: RAM per word, the Flash ROM per 16 bytes. Cycles spent in
 * the ROM are also charged to the RAM instruction that entered it (the jsr of a ROM call,
 * or the instruction an interrupt cut), so a hot memcpy has callers. The buffers are
 * allocated when profiling starts and freed when it is reset, so a server that never
 * profiles pays one test per instruction. Reading it back gives every non-zero counter;
 * the client maps addresses to functions (games/fft/tools/ti3ds_prof.py). RAM instructions
 * are also counted ("hits"): the hits of a function's first instruction are its calls, which
 * is how games/fft/tools/resident_report.py tells a cold function from a hot one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cycles.h"
#include "profile.h"

#define RAM_WORDS  (0x40000 / 2)
#define ROM_BASE   0x200000u
#define ROM_END    0xC00000u
#define ROM_SHIFT  4
#define ROM_SLOTS  ((ROM_END - ROM_BASE) >> ROM_SHIFT)

static uint64_t *ram, *rom, *site, other, total;
static uint32_t *hits;
static unsigned last_pc, entry;

static void hit(unsigned pc, unsigned cycles)
{
    total += cycles;
    if (pc < 0x40000) { ram[pc >> 1] += cycles; hits[pc >> 1]++; }
    else {
        if (last_pc < 0x40000) entry = last_pc;          /* the RAM instruction that left RAM */
        site[entry >> 1] += cycles;
        if (pc >= ROM_BASE && pc < ROM_END) rom[(pc - ROM_BASE) >> ROM_SHIFT] += cycles;
        else other += cycles;
    }
    last_pc = pc;
}

int profile_start(void)
{
    if (!ram) ram = calloc(RAM_WORDS, sizeof *ram);
    if (!rom) rom = calloc(ROM_SLOTS, sizeof *rom);
    if (!site) site = calloc(RAM_WORDS, sizeof *site);
    if (!hits) hits = calloc(RAM_WORDS, sizeof *hits);
    if (!ram || !rom || !site || !hits) { profile_reset(); return -1; }
    memset(ram, 0, RAM_WORDS * sizeof *ram);
    memset(rom, 0, ROM_SLOTS * sizeof *rom);
    memset(site, 0, RAM_WORDS * sizeof *site);
    memset(hits, 0, RAM_WORDS * sizeof *hits);
    other = total = 0; last_pc = entry = 0;
    ti3ds_profile_hook = hit;
    return 0;
}

void profile_stop(void) { ti3ds_profile_hook = 0; }

void profile_reset(void)
{
    profile_stop();
    free(ram); free(rom); free(site); free(hits); ram = rom = site = 0; hits = 0;
}

int profile_on(void) { return ti3ds_profile_hook == hit; }

/* {"total":N,"other":N,"ram":[[addr,cycles],...],"rom":[...],"sites":[[ram addr,ROM cycles],...],
 * "hits":[[ram addr,executions],...]}: every non-zero
 * counter. Returns a malloc'ed string (its length in *len), or NULL. */
char *profile_json(size_t *len)
{
    size_t cap = 1 << 16, n = 0, i;
    char *s = malloc(cap);
    int first;
#define PUT(...) do { int w_; while ((w_ = snprintf(s + n, cap - n, __VA_ARGS__)) >= (int)(cap - n)) \
        { char *t_ = realloc(s, cap *= 2); if (!t_) { free(s); return NULL; } s = t_; } n += (size_t)w_; } while (0)
    if (!s) return NULL;
    PUT("{\"on\": %d, \"total\": %llu, \"other\": %llu, \"ram\": [", profile_on(),
        (unsigned long long)total, (unsigned long long)other);
    for (first = 1, i = 0; ram && i < RAM_WORDS; i++)
        if (ram[i]) { PUT("%s[%zu,%llu]", first ? "" : ",", i << 1, (unsigned long long)ram[i]); first = 0; }
    PUT("], \"rom\": [");
    for (first = 1, i = 0; rom && i < ROM_SLOTS; i++)
        if (rom[i]) { PUT("%s[%u,%llu]", first ? "" : ",", ROM_BASE + ((unsigned)i << ROM_SHIFT), (unsigned long long)rom[i]); first = 0; }
    PUT("], \"sites\": [");
    for (first = 1, i = 0; site && i < RAM_WORDS; i++)
        if (site[i]) { PUT("%s[%zu,%llu]", first ? "" : ",", i << 1, (unsigned long long)site[i]); first = 0; }
    PUT("], \"hits\": [");
    for (first = 1, i = 0; hits && i < RAM_WORDS; i++)
        if (hits[i]) { PUT("%s[%zu,%lu]", first ? "" : ",", i << 1, (unsigned long)hits[i]); first = 0; }
    PUT("]}");
#undef PUT
    *len = n;
    return s;
}
