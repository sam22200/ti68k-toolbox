/* ti3ds: drives TiEmu's core (upstream/tiemu/src/core, unmodified) the way its GTK GUI does:
   engine.c's cycle budget, calc.c's 50 ms LCD refresh hook, screen.c's plane blending. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "libuae.h"
#include "ti68k_int.h"
#include "ti68k_def.h"
#include "m68k.h"
#include "gscales.h"
#include "images.h"
#include "audio.h"
#include "keydefs.h"
#include "emu.h"
#include "link.h"
#include "monitor.h"
#include "flash.h"

int hw_m68k_run(int n, unsigned maxcycles);
static uint64_t total;          /* emulated cycles since boot */
static uint8_t *pristine;       /* the Flash as the image booted it (states restore from it) */
static uint32_t image_id;
static int booted;
int emu_booted(void) { return booted; }
static int hw_protect = 1;
void emu_set_hw_protect(int on) { hw_protect = on; }
static uint64_t next_refresh;   /* cycle of the next 50 ms LCD hook */
static uint64_t target;         /* the frame end, in absolute emulated cycles */

/* engine.c: cycles per 30 ms loop (HW1 10 MHz, HW2/3 12 MHz, HW4 16 MHz) */
static uint32_t cycles_per_30ms(void)
{
    if (tihw.hw_type == HW1) return 300000;
    if (tihw.hw_type <= HW3) return 360000;
    return 480000;
}

uint32_t emu_cycles_per_frame(void) { return cycles_per_30ms() * 1000 / (30 * EMU_FPS); }
uint64_t emu_total_cycles(void) { return total; }

int emu_boot(const char *img_path)
{
    int err;
    if (booted) { ti68k_exit(); booted = 0; }
    ti68k_config_load_default();
    params.restricted = 1;
    params.hw_protect = hw_protect;
    if ((err = ti68k_load_image(img_path))) { fprintf(stderr, "ti3ds: image %s: error %d\n", img_path, err); return err; }
    if ((err = ti68k_init())) { fprintf(stderr, "ti3ds: init error %d\n", err); return err; }
    if ((err = ti68k_reset())) return err;
    total = 0; next_refresh = 0; target = 0;
    free(pristine);
    pristine = malloc(tihw.rom_size);
    memcpy(pristine, tihw.rom, tihw.rom_size);
    image_id = 2166136261u;
    for (uint32_t i = 0; i < (uint32_t)tihw.rom_size; i++) image_id = (image_id ^ pristine[i]) * 16777619u;
    params.recv_file = 0;
    booted = 1;
    monitor_disarm();                   /* its breakpoints are set again on the next frame */
    return 0;
}

const uint8_t *emu_rom_pristine(void) { return pristine; }
uint32_t emu_image_id(void) { return image_id; }

/* runs up to the absolute cycle `target` (what an instruction overshoots is taken from the next
   call): frame boundaries, and so input timings, depend on the emulated time only */
static void run_to(uint64_t until)
{
    while (total < until) {
        uint32_t before = hw_m68k_get_cycle_count(0), ran;
        uint64_t end = until < next_refresh ? until : next_refresh;
        uint32_t c = end > total ? (uint32_t)(end - total) : 0;
        if (c) {
            if (link_busy())                   /* dbus.c ilp_send: one instruction per step */
                while (link_busy() && hw_m68k_get_cycle_count(0) - before < c) {
                    link_poll();
                    hw_m68k_run(1, 0);
                }
            else if (hw_m68k_run(c / 4 + 1, c) && monitor_break()) {
                /* monitor.c's breakpoints (AMS errors, the frame byte): recorded, run on */
                total += hw_m68k_get_cycle_count(0) - before;
                continue;
            }
            ran = hw_m68k_get_cycle_count(0) - before;
            if (!ran) ran = c;
            total += ran;
        }
        if (total >= next_refresh) {           /* calc.c hid_refresh, every 50 ms */
            if (tihw.hw_type >= HW2) lcd_hook_hw2(1);
            next_refresh += cycles_per_30ms() * 5 / 3;
            if (next_refresh <= total) next_refresh = total + cycles_per_30ms() * 5 / 3;
        }
    }
}

void emu_run_cycles(uint32_t cycles)
{
    if (target < total) target = total;
    target += cycles;
    run_to(target);
}

/* states carry the emulated time line (total, the next LCD refresh, the frame target) */
void emu_timeline_get(uint64_t *t, uint64_t *refresh, uint64_t *tgt) { *t = total; *refresh = next_refresh; *tgt = target; }
void emu_timeline_set(uint64_t t, uint64_t refresh, uint64_t tgt) { total = t; next_refresh = refresh; target = tgt; }

void emu_frame(void) { emu_run_cycles(emu_cycles_per_frame()); }

/* screen.c gp_seq: the planes summed per grey level count */
static const int gp_seq[9][8] = {
    { -1 }, { 0, -1 }, { -1 }, { 0, 0, 1, -1 }, { -1 }, { -1 }, { -1 },
    { 2, 0, 1, 0, 1, 0, -1 }, { 1, 0, 2, 0, 0, 1, 0, -1 },
};

int emu_lcd(uint8_t *out, int *levels)
{
    int l, x, y, n = ngc;
    memset(out, 0, EMU_LCD_W * EMU_LCD_H);
    if (n < 1 || n > 8 || gp_seq[n][0] < 0) n = 1;
    *levels = n;
    if (!tihw.on_off) return 0;
    for (l = 0; l < 8 && gp_seq[n][l] >= 0; l++) {
        const uint8_t *p = lcd_planebufs[gp_seq[n][l]];
        if (!p) p = &tihw.ram[tihw.lcd_adr];
        for (y = 0; y < EMU_LCD_H; y++)
            for (x = 0; x < EMU_LCD_W; x++)
                out[y * EMU_LCD_W + x] += (p[y * 30 + (x >> 3)] >> (7 - (x & 7))) & 1;
    }
    return 1;
}

uint32_t emu_lcd_hash(void)
{
    static uint8_t buf[EMU_LCD_W * EMU_LCD_H];
    int levels, i;
    uint32_t h = 2166136261u;
    emu_lcd(buf, &levels);
    h = (h ^ (uint32_t)levels) * 16777619u;
    for (i = 0; i < EMU_LCD_W * EMU_LCD_H; i++) h = (h ^ buf[i]) * 16777619u;
    return h;
}

void emu_key(int tikey, int down)
{
    if (tikey >= 0 && tikey < MAX_TIKEYS) { ti68k_kbd_set_key(tikey, down); audio_key(tikey, down); }
}

#define K(n) { #n, TIKEY_##n }
static const struct { const char *name; int key; } keys[] = {
    K(DOWN), K(RIGHT), K(UP), K(LEFT), K(HAND), K(SHIFT), K(DIAMOND), K(2ND),
    K(3), K(2), K(1), K(F8), K(W), K(S), K(Z), K(6), K(5), K(4), K(F3), K(E), K(D), K(X),
    K(9), K(8), K(7), K(F7), K(R), K(F), K(C), K(STORE), K(COMMA), K(PARIGHT), K(PALEFT),
    K(F2), K(T), K(G), K(V), K(SPACE), K(TAN), K(COS), K(SIN), K(F6), K(Y), K(H), K(B),
    K(DIVIDE), K(P), K(ENTER2), K(LN), K(F1), K(U), K(J), K(N), K(POWER), K(MULTIPLY),
    K(APPS), K(CLEAR), K(F5), K(I), K(K), K(M), K(EQUALS), K(NU), K(ESCAPE), K(MODE),
    K(PLUS), K(O), K(L), K(THETA), K(BACKSPACE), K(NEGATE), K(PERIOD), K(0), K(F4), K(Q),
    K(A), K(ENTER1), K(MINUS), K(ON), K(ALPHA), K(EE), K(CATALOG), K(HOME), K(PIPE),
    /* aliases (ti-key names) */
    { "ENTER", TIKEY_ENTER1 }, { "ESC", TIKEY_ESCAPE }, { "DEL", TIKEY_BACKSPACE },
    { "STO", TIKEY_STORE }, { "(", TIKEY_PALEFT }, { ")", TIKEY_PARIGHT }, { ",", TIKEY_COMMA },
    { "SECOND", TIKEY_2ND }, { "SHIFT", TIKEY_SHIFT }, { "DIAMOND", TIKEY_DIAMOND },
    { "-", TIKEY_MINUS }, { "+", TIKEY_PLUS }, { "*", TIKEY_MULTIPLY }, { "/", TIKEY_DIVIDE },
    { "^", TIKEY_POWER }, { "=", TIKEY_EQUALS }, { ".", TIKEY_PERIOD }, { "(-)", TIKEY_NEGATE },
    { "|", TIKEY_PIPE },
};
#undef K

int emu_key_by_name(const char *name)
{
    unsigned i;
    char up[16];
    for (i = 0; name[i] && i < sizeof up - 1; i++) up[i] = (char)toupper((unsigned char)name[i]);
    up[i] = 0;
    for (i = 0; i < sizeof keys / sizeof *keys; i++)
        if (!strcmp(keys[i].name, up)) return keys[i].key;
    return -1;
}

const char *emu_key_name(int tikey)
{
    unsigned i;
    for (i = 0; i < sizeof keys / sizeof *keys; i++)
        if (keys[i].key == tikey) return keys[i].name;
    return "?";
}

uint8_t *emu_ram(void) { return tihw.ram; }
uint32_t emu_ram_size(void) { return tihw.ram_size; }
uint8_t *emu_rom(void) { return tihw.rom; }
uint32_t emu_rom_size(void) { return tihw.rom_size; }
uint32_t emu_rom_base(void) { return tihw.rom_base; }

int emu_read(uint32_t addr, uint8_t *out, uint32_t len)
{
    if (addr < tihw.ram_size && len <= tihw.ram_size - addr) { memcpy(out, tihw.ram + addr, len); return 0; }
    if (addr >= tihw.rom_base && addr - tihw.rom_base + len <= tihw.rom_size) {
        memcpy(out, tihw.rom + (addr - tihw.rom_base), len); return 0;
    }
    return -1;
}

int emu_write_ram(uint32_t addr, const uint8_t *in, uint32_t len)
{
    if (addr < tihw.ram_size && len <= tihw.ram_size - addr) { memcpy(tihw.ram + addr, in, len); return 0; }
    /* Flash too, straight into its image (no program/erase cycle): an archived variable
       patched in place, e.g. the Studio's preview rewriting a descriptor's effects block */
    if (addr >= tihw.rom_base && addr - tihw.rom_base + len <= tihw.rom_size) {
        uint32_t o = addr - tihw.rom_base, b;
        memcpy(tihw.rom + o, in, len);
        for (b = o >> 16; len && b <= (o + len - 1) >> 16; b++) wsm.changed[b] = 1;   /* states keep the block */
        return 0;
    }
    return -1;
}

const char *emu_calc_name(void)
{
    switch (tihw.calc_type) {
    case TI89t: return "TI-89 Titanium";
    case TI89: return "TI-89";
    case TI92p: return "TI-92 Plus";
    case V200: return "Voyage 200";
    default: return "TI-92";
    }
}

/* remote debug: the 68000's registers and the words at PC, as JSON */
size_t emu_cpu_json(char *out, size_t n)
{
    size_t at;
    int i;
    uint32_t pc;
    MakeSR();
    pc = m68k_getpc();
    at = (size_t)snprintf(out, n, "{\"ok\": true, \"pc\": \"%06x\", \"sr\": \"%04x\", \"stopped\": %d, "
                          "\"usp\": \"%06x\", \"isp\": \"%06x\", \"d\": [", pc, regs.sr, regs.stopped ? 1 : 0,
                          regs.usp, regs.isp);
    for (i = 0; i < 8 && at < n; i++) at += (size_t)snprintf(out + at, n - at, "%s\"%08x\"", i ? ", " : "", regs.regs[i]);
    if (at < n) at += (size_t)snprintf(out + at, n - at, "], \"a\": [");
    for (i = 0; i < 8 && at < n; i++) at += (size_t)snprintf(out + at, n - at, "%s\"%08x\"", i ? ", " : "", regs.regs[8 + i]);
    if (at < n) at += (size_t)snprintf(out + at, n - at, "], \"at_pc\": \"");
    for (i = 0; i < 8 && at < n; i++) {
        uint8_t w[2] = { 0, 0 };
        emu_read(pc + 2 * i, w, 2);
        at += (size_t)snprintf(out + at, n - at, "%02x%02x%s", w[0], w[1], i < 7 ? " " : "");
    }
    if (at < n) at += (size_t)snprintf(out + at, n - at, "\", \"cycles\": %llu}", (unsigned long long)total);
    return at;
}
