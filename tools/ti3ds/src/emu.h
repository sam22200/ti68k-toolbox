/* ti3ds: the emulated calculator as the hosts (PC, 3DS) and the HTTP API see it. */
#ifndef TI3DS_EMU_H
#define TI3DS_EMU_H
#include <stdint.h>
#include <stddef.h>

#define EMU_LCD_W 160
#define EMU_LCD_H 100
#define EMU_FPS 60

int emu_boot(const char *img_path);     /* load a TiEmu .img, init, reset; 0 = ok */
int emu_booted(void);                   /* an image is loaded and running */
void emu_set_hw_protect(int on);        /* takes effect at the next boot */
void emu_frame(void);                   /* one 1/60 s of emulated time */
void emu_run_cycles(uint32_t cycles);   /* as many cycles, LCD refreshed as TiEmu does */
uint32_t emu_cycles_per_frame(void);
uint64_t emu_total_cycles(void);
void emu_timeline_get(uint64_t *total, uint64_t *next_refresh, uint64_t *target);
void emu_timeline_set(uint64_t total, uint64_t next_refresh, uint64_t target);

/* LCD as grey levels: out[y*160+x] in 0..*levels (0 = white, *levels = black, TiEmu's
   blend of the captured planes); returns 0 when the LCD is off. */
int emu_lcd(uint8_t *out, int *levels);
uint32_t emu_lcd_hash(void);           /* FNV-1a of the level bitmap + level count */

void emu_key(int tikey, int down);      /* TIKEY_* (keydefs.h) */
int emu_key_by_name(const char *name);  /* "ENTER", "F1", "a", "2ND"... -> TIKEY_*, -1 */
const char *emu_key_name(int tikey);

uint8_t *emu_ram(void);                 /* 256 KB */
uint32_t emu_ram_size(void);
uint8_t *emu_rom(void);                 /* Flash */
uint32_t emu_rom_size(void);
uint32_t emu_rom_base(void);
int emu_read(uint32_t addr, uint8_t *out, uint32_t len);   /* RAM or Flash by TI address */
int emu_write_ram(uint32_t addr, const uint8_t *in, uint32_t len);   /* RAM, or Flash in place */
const char *emu_calc_name(void);
size_t emu_cpu_json(char *out, size_t n);  /* registers, SR, the words at PC */
#endif
