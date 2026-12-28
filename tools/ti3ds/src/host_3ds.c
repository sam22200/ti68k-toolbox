/* ti3ds 3DS host: the TI-89 Titanium LCD on the top screen; on the bottom one a touch keyboard,
   commands, files and settings, pairing, the journal and the bug reporter (snapshot or timeline,
   annotation, dictation), the bug-fix verification menu (verify.h); the pad mapped to TI keys, the circle pad to shortcuts, the HTTP control
   API on the Wi-Fi (http.c / api.c, as the PC host). Bug reports: bug.h, and the SamWhispers note
   (FFT68k_3DS_SamWhispers_Bug_Reporting_v2): voice to the paired PC's gateway, SD first, resent
   until the PC confirms. The UI follows the user's mockups: rounded anti-aliased widgets, Noto Sans
   (build/gen/uifont.h, gen-font.py). */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include "emu.h"
#include "link.h"
#include "state.h"
#include "audio.h"
#include "audio_3ds.h"
#include "session.h"
#include "http.h"
#include "png.h"
#include "bug.h"
#include "verify.h"
#include "uifont.h"
#include "fxfilm.h"

#define ROOT "sdmc:/ti89"
#define TOP_W 400
#define BOT_W 320
#define SCR_H 240
#ifndef TI3DS_GIT
#define TI3DS_GIT "dev"
#endif

extern void (*api_host_info)(char *out, size_t n);
extern void (*api_host_verify)(int open);
extern int (*api_host_studio)(const char *act, const char *query, char *out, size_t n);
static u16 top_img[TOP_W * SCR_H], bot_img[BOT_W * SCR_H];   /* framebuffer layout (rotated) */
static int top_dirty = 1, bot_dirty = 1;
static char toast[80];
static int toast_frames;
static float host_fps = 60, speed_pct = 100, emu_ms, cpu_x;   /* emu_ms: per emulated frame; cpu_x: New 3DS boost measured */
static LightLock emu_lock, snap_lock;      /* emu_lock: the calculator; snap_lock: the LCD copy, stats */
static volatile int emu_run, emu_frames_in_sec;
static u64 emu_ticks, emu_calls, snap_seq;
static uint8_t lcd_snap[EMU_LCD_W * EMU_LCD_H], lcd_view[EMU_LCD_W * EMU_LCD_H];
static int snap_levels = 1, view_levels = 1, emu_core = -1;
static volatile u8 held_shared[128];        /* TI keys held on the pad/touch, applied between frames */
static u32 ip;
static int quit;

static void say(const char *msg) { snprintf(toast, sizeof toast, "%s", msg); toast_frames = 150; bot_dirty = 1; }

/* ================= drawing toolkit (RGB565, rotated framebuffers) ================= */
static u16 *tgt = bot_img;
static int tgt_w = BOT_W;
static void target(u16 *buf, int w) { tgt = buf; tgt_w = w; }
static inline u16 RGB(int r, int g, int b) { return (u16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
static inline u16 mix(u16 d, u16 s, int a)
{
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31, sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
    return (u16)(((dr + (sr - dr) * a / 255) << 11) | ((dg + (sg - dg) * a / 255) << 5) | (db + (sb - db) * a / 255));
}
static inline u16 *at(int x, int y) { return &tgt[x * SCR_H + (SCR_H - 1 - y)]; }
static inline void pset(int x, int y, u16 c) { if (x >= 0 && x < tgt_w && y >= 0 && y < SCR_H) *at(x, y) = c; }
static inline void pblend(int x, int y, u16 c, int a)
{
    if (a <= 0 || x < 0 || x >= tgt_w || y < 0 || y >= SCR_H) return;
    if (a >= 255) *at(x, y) = c; else *at(x, y) = mix(*at(x, y), c, a);
}
static void fill(int x, int y, int w, int h, u16 c)
{
    int i, j;
    for (i = x; i < x + w; i++) for (j = y; j < y + h; j++) pset(i, j, c);
}
/* coverage of a pixel by a disc (4x4 samples) */
static int disc_cover(float cx, float cy, float r, int x, int y)
{
    int n = 0, i, j;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) {
        float dx = x + (i + 0.5f) / 4 - cx, dy = y + (j + 0.5f) / 4 - cy;
        n += dx * dx + dy * dy <= r * r;
    }
    return n * 255 / 16;
}
/* a rounded rectangle, anti-aliased corners, vertical gradient top -> bottom */
static void round_grad(int x, int y, int w, int h, int r, u16 top, u16 bot)
{
    int i, j;
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (j = 0; j < h; j++) {
        u16 c = h > 1 ? mix(top, bot, j * 255 / (h - 1)) : top;
        for (i = 0; i < w; i++) {
            int cx = i < r ? r : i >= w - r ? w - r : -1, cy = j < r ? r : j >= h - r ? h - r : -1;
            if (cx >= 0 && cy >= 0) pblend(x + i, y + j, c, disc_cover((float)cx, (float)cy, (float)r, i, j));
            else pset(x + i, y + j, c);
        }
    }
}
static void round_rect(int x, int y, int w, int h, int r, u16 c) { round_grad(x, y, w, h, r, c, c); }
static void round_border(int x, int y, int w, int h, int r, u16 fillc, u16 border)
{
    round_rect(x, y, w, h, r, border);
    round_rect(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, fillc);
}
static void circle(int cx, int cy, float r, u16 c)
{
    int x, y;
    for (y = (int)(cy - r - 1); y <= cy + r + 1; y++)
        for (x = (int)(cx - r - 1); x <= cx + r + 1; x++) pblend(x, y, c, disc_cover(cx + 0.5f, cy + 0.5f, r, x, y));
}

/* text: UTF-8 through the generated atlases, alpha-blended */
static const UiGlyph *glyph_of(const UiFont *f, unsigned cp)
{
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->g[m].cp == cp) return &f->g[m];
        if (f->g[m].cp < cp) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}
static unsigned utf8(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = p[0];
    if (c < 0x80) { (*s)++; return c; }
    if ((c & 0xE0) == 0xC0 && p[1]) { *s += 2; return (c & 31) << 6 | (p[1] & 63); }
    if ((c & 0xF0) == 0xE0 && p[1] && p[2]) { *s += 3; return (c & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63); }
    (*s)++;
    return '?';
}
static int text_w(const UiFont *f, const char *s)
{
    int w = 0;
    while (*s) { const UiGlyph *g = glyph_of(f, utf8(&s)); w += g ? g->adv : 4; }
    return w;
}
static int text(const UiFont *f, int x, int y, const char *s, u16 c)
{
    int x0 = x;
    while (*s) {
        const UiGlyph *g = glyph_of(f, utf8(&s));
        int i, j;
        if (!g) { x += 4; continue; }
        for (j = 0; j < g->h; j++)
            for (i = 0; i < g->w; i++) pblend(x + g->x + i, y + g->y + j, c, f->alpha[g->at + j * g->w + i]);
        x += g->adv;
    }
    return x - x0;
}
static void text_c(const UiFont *f, int x, int y, int w, const char *s, u16 c) { text(f, x + (w - text_w(f, s)) / 2, y, s, c); }
static void text_r(const UiFont *f, int right, int y, const char *s, u16 c) { text(f, right - text_w(f, s), y, s, c); }
/* wrapped text in a box; returns the lines used */
static int text_wrap(const UiFont *f, int x, int y, int w, int maxlines, const char *s, u16 c)
{
    char line[160];
    int n = 0;
    while (*s && n < maxlines) {
        const char *p = s, *brk = NULL;
        size_t k;
        while (*p) {
            const char *q = p;
            char tmp[160];
            utf8(&q);
            k = (size_t)(q - s) < sizeof tmp - 1 ? (size_t)(q - s) : sizeof tmp - 1;
            memcpy(tmp, s, k); tmp[k] = 0;
            if (text_w(f, tmp) > w) break;
            if (*p == ' ') brk = p;
            if (*p == '\n') { brk = p; p++; break; }
            p = q;
        }
        if (*p && brk && brk > s) p = brk + 1;
        if (p == s) { const char *q = s; utf8(&q); p = q; }
        k = (size_t)(p - s) < sizeof line - 1 ? (size_t)(p - s) : sizeof line - 1;
        memcpy(line, s, k); line[k] = 0;
        if (k && (line[k - 1] == '\n' || line[k - 1] == ' ')) line[k - 1] = 0;
        text(f, x, y + n * f->line, line, c);
        n++;
        s = p;
    }
    return n;
}

/* colours (the mockups' dark theme) */
#define C_BG RGB(21, 23, 28)
#define C_SURF RGB(34, 37, 45)
#define C_SURF2 RGB(43, 47, 56)
#define C_BORDER RGB(60, 65, 77)
#define C_TXT RGB(241, 243, 247)
#define C_MUTED RGB(154, 161, 174)
#define C_ACCENT RGB(61, 123, 224)
#define C_ACCENT2 RGB(91, 149, 240)
#define C_DANGER RGB(229, 72, 77)
#define C_WARN RGB(245, 165, 36)
#define C_OK RGB(63, 185, 80)
#define C_2ND RGB(244, 197, 66)
#define C_ALPHA RGB(125, 179, 255)
#define C_INK RGB(22, 24, 28)
#define C_PEN RGB(230, 30, 40)

/* icons, vector-drawn in a 16x16 box */
enum { I_SAVE, I_LOAD, I_CAMERA, I_BUG, I_PAUSE, I_SPEED, I_RESET, I_HOME, I_LOG, I_POWER, I_FILE, I_STATE, I_MIC, I_CHECK };
static void icon(int k, int x, int y, u16 c, u16 bg)
{
    int i;
    switch (k) {
    case I_SAVE: round_rect(x + 1, y + 1, 14, 14, 2, c); fill(x + 4, y + 2, 8, 5, bg); fill(x + 4, y + 10, 8, 4, bg); break;
    case I_LOAD: round_rect(x + 1, y + 3, 7, 4, 1, c); round_rect(x + 1, y + 5, 14, 10, 2, c); break;
    case I_CAMERA: round_rect(x + 1, y + 4, 14, 10, 2, c); fill(x + 5, y + 2, 6, 3, c); circle(x + 8, y + 9, 3.2f, bg); circle(x + 8, y + 9, 1.8f, c); break;
    case I_BUG: circle(x + 8, y + 9, 5, c); circle(x + 8, y + 3, 2.5f, c);
        for (i = 0; i < 3; i++) { fill(x + 1, y + 6 + 3 * i, 3, 1, c); fill(x + 12, y + 6 + 3 * i, 3, 1, c); }
        fill(x + 8, y + 5, 1, 9, bg); break;
    case I_PAUSE: round_rect(x + 3, y + 2, 4, 12, 1, c); round_rect(x + 9, y + 2, 4, 12, 1, c); break;
    case I_SPEED: for (i = 0; i < 6; i++) { fill(x + 1 + i, y + 2 + i, 1, 12 - 2 * i, c); fill(x + 8 + i, y + 2 + i, 1, 12 - 2 * i, c); } break;
    case I_RESET: circle(x + 8, y + 8, 6.5f, c); circle(x + 8, y + 8, 4.5f, bg); fill(x + 8, y + 1, 7, 6, bg);
        for (i = 0; i < 4; i++) fill(x + 9 + i, y + 1 + i, 1, 7 - 2 * i, c); break;
    case I_HOME: for (i = 0; i < 7; i++) fill(x + 8 - i, y + 2 + i, 2 * i + 1, 1, c); fill(x + 3, y + 9, 11, 6, c); fill(x + 7, y + 11, 3, 4, bg); break;
    case I_LOG: for (i = 0; i < 4; i++) round_rect(x + 2, y + 2 + 4 * i, i == 3 ? 8 : 12, 2, 1, c); break;
    case I_POWER: circle(x + 8, y + 9, 6.5f, c); circle(x + 8, y + 9, 4.5f, bg); fill(x + 6, y + 1, 5, 6, bg); fill(x + 7, y + 1, 3, 8, c); break;
    case I_FILE: round_rect(x + 3, y + 1, 10, 14, 2, c); fill(x + 5, y + 5, 6, 1, bg); fill(x + 5, y + 8, 6, 1, bg); fill(x + 5, y + 11, 4, 1, bg); break;
    case I_STATE: round_rect(x + 2, y + 2, 12, 12, 3, c); circle(x + 8, y + 8, 2.5f, bg); break;
    case I_MIC: circle(x + 8, y + 7, 5.5f, c); circle(x + 8, y + 7, 4, bg); fill(x + 2, y + 1, 12, 7, bg);
        round_rect(x + 5, y + 1, 6, 9, 3, c); fill(x + 7, y + 12, 2, 3, c); fill(x + 5, y + 14, 6, 1, c); break;
    case I_CHECK: for (i = 0; i < 5; i++) fill(x + 2 + i, y + 7 + i, 3, 3, c);
        for (i = 0; i < 9; i++) fill(x + 6 + i, y + 10 - i, 3, 3, c);
        break;
    }
}

/* ================= top screen: the LCD, scaled, filtered, coloured ================= */
static const char *scale_names[] = { "x2  (320×200)", "x2.4  (384×240)", "Plein écran" };
static const char *filter_names[] = { "Pixels nets", "Lissé", "Sharp-bilinéaire" };
static const char *palette_names[] = { "TI 4 gris", "LCD TiEmu", "Gris", "Contraste" };
static const u8 anchors[4][4][3] = {
    { { 0xC4, 0xCC, 0xAE }, { 0x93, 0x9C, 0x84 }, { 0x5C, 0x65, 0x52 }, { 0x22, 0x28, 0x20 } },
    { { 0xCF, 0xE0, 0xCE }, { 0x9D, 0xAB, 0x9E }, { 0x60, 0x6D, 0x67 }, { 0x22, 0x2E, 0x31 } },
    { { 0xF0, 0xF0, 0xF0 }, { 0xA8, 0xA8, 0xA8 }, { 0x60, 0x60, 0x60 }, { 0x10, 0x10, 0x10 } },
    { { 0xFF, 0xFF, 0xFF }, { 0xAA, 0xAA, 0xAA }, { 0x55, 0x55, 0x55 }, { 0x00, 0x00, 0x00 } },
};
static int lut_x0[TOP_W], lut_wx[TOP_W], lut_y0[SCR_H], lut_wy[SCR_H];
static int out_x, out_y, out_w, out_h, lut_key = -1;
static u16 pal[256];
static uint8_t inten[EMU_LCD_W * EMU_LCD_H], lcd_lv[EMU_LCD_W * EMU_LCD_H];

static void axis(int *i0, int *w, int out, int in, int filter)
{
    int i;
    for (i = 0; i < out; i++) {
        if (filter == 0) { i0[i] = i * in / out; w[i] = 0; continue; }
        int k = filter == 2 ? (out / in > 1 ? out / in : 1) : 1;
        int big = in * k;
        int pos = ((2 * i + 1) * big * 256 / out - 256) / 2;
        if (pos < 0) pos = 0;
        int p0 = pos >> 8, f = pos & 255;
        if (p0 >= big - 1) { p0 = big - 1; f = 0; }
        int s0 = p0 / k, s1 = (p0 + 1) / k;
        if (s1 >= in) s1 = in - 1;
        i0[i] = s0;
        w[i] = s1 == s0 ? 0 : f;
    }
}

static void set_palette(int which)
{
    int v, c;
    if (which < 0 || which > 3) which = 0;
    for (v = 0; v < 256; v++) {
        int d = (255 - v) * 3, seg = d / 255, f = d % 255;
        u8 rgb[3];
        if (seg >= 3) { seg = 2; f = 255; }
        for (c = 0; c < 3; c++)
            rgb[c] = (u8)(anchors[which][seg][c] + (anchors[which][seg + 1][c] - anchors[which][seg][c]) * f / 255);
        pal[v] = RGB(rgb[0], rgb[1], rgb[2]);
    }
}

static void render_top(void)
{
    int scale = config_get_int("scale", 1), filter = config_get_int("filter", 2);
    int ghost = config_get_int("ghost", 0), levels, x, y, key;
    static uint8_t prev[EMU_LCD_W * EMU_LCD_H];
    static int last_palette = -1;
    u16 bgc;
    if (config_get_int("palette", 0) != last_palette) { last_palette = config_get_int("palette", 0); set_palette(last_palette); }
    key = scale * 16 + filter;
    if (key != lut_key) {
        lut_key = key;
        out_w = scale == 0 ? 320 : scale == 1 ? 384 : 400;
        out_h = scale == 0 ? 200 : 240;
        out_x = (TOP_W - out_w) / 2; out_y = (SCR_H - out_h) / 2;
        axis(lut_x0, lut_wx, out_w, EMU_LCD_W, filter);
        axis(lut_y0, lut_wy, out_h, EMU_LCD_H, filter);
    }
    {
        static uint8_t last[EMU_LCD_W * EMU_LCD_H];
        static int last_levels = -1, last_key = -1, last_pal = -1;
        memcpy(lcd_lv, lcd_view, sizeof lcd_lv);           /* the emulation thread's last frame */
        levels = view_levels;
        if (levels == last_levels && key == last_key && last_palette == last_pal
            && !memcmp(last, lcd_lv, sizeof last) && !ghost) return;
        memcpy(last, lcd_lv, sizeof last);
        last_levels = levels; last_key = key; last_pal = last_palette;
    }
    for (x = 0; x < EMU_LCD_W * EMU_LCD_H; x++) {
        int v = 255 - lcd_lv[x] * 255 / levels;
        if (ghost) v = (v + prev[x]) >> 1;
        prev[x] = (uint8_t)v;
        inten[x] = (uint8_t)v;
    }
    bgc = RGB(16, 17, 20);
    for (x = 0; x < TOP_W; x++) {
        u16 *col = top_img + x * SCR_H;
        int ox = x - out_x;
        if (ox < 0 || ox >= out_w) { for (y = 0; y < SCR_H; y++) col[y] = bgc; continue; }
        int sx = lut_x0[ox], wx = lut_wx[ox], sx1 = sx + (wx ? 1 : 0);
        for (y = 0; y < SCR_H; y++) {
            int oy = y - out_y, v;
            if (oy < 0 || oy >= out_h) { col[SCR_H - 1 - y] = bgc; continue; }
            int sy = lut_y0[oy], wy = lut_wy[oy];
            const uint8_t *r0 = inten + sy * EMU_LCD_W;
            if (!wx && !wy) v = r0[sx];
            else {
                const uint8_t *r1 = wy ? r0 + EMU_LCD_W : r0;
                int a = r0[sx] * (256 - wx) + r0[sx1] * wx;
                int b = r1[sx] * (256 - wx) + r1[sx1] * wx;
                v = (a * (256 - wy) + b * wy) >> 16;
            }
            col[SCR_H - 1 - y] = pal[v];
        }
    }
}

/* the REC badge, drawn on the top framebuffer after the copy (never in captures) */
/* the game is paused while the bug panels are open: say so on the top screen too */
static void pause_banner(u16 *fb, const char *msg)
{
    target(fb, TOP_W);
    round_rect(8, 8, 384, 24, 12, RGB(20, 20, 24));
    text(&font_bold, 18, 12, msg, C_TXT);
    target(bot_img, BOT_W);
}

static void rec_badge(u16 *fb)
{
    char t[24];
    unsigned s = (unsigned)(session_rec_frames() / 60);
    target(fb, TOP_W);
    round_rect(8, 8, 92, 22, 11, RGB(20, 20, 24));
    circle(20, 18, 5, (session_frames() / 30) & 1 ? C_DANGER : RGB(140, 40, 44));
    snprintf(t, sizeof t, "REC %u:%02u", s / 60, s % 60);
    text(&font_bold, 32, 11, t, C_TXT);
    target(bot_img, BOT_W);
}

/* ================= the touch keyboard (TI-89 Titanium) ================= */
enum { K_NORMAL, K_2ND, K_ALPHA, K_DIAMOND, K_ARROW };
typedef struct { short x, y, w, h; const char *label, *key, *sub; u8 style; } Key;
#define PAD_X 272
#define PAD_Y 58
static const Key keyboard[] = {
    { 4, 30, 40, 18, "F1", "F1", "Y=", 0 }, { 48, 30, 40, 18, "F2", "F2", "WINDOW", 0 },
    { 92, 30, 40, 18, "F3", "F3", "GRAPH", 0 }, { 136, 30, 40, 18, "F4", "F4", "TblSet", 0 },
    { 180, 30, 40, 18, "F5", "F5", "TABLE", 0 },
    { PAD_X - 11, PAD_Y - 25, 22, 18, "", "UP", NULL, K_ARROW }, { PAD_X - 11, PAD_Y + 7, 22, 18, "", "DOWN", NULL, K_ARROW },
    { PAD_X - 25, PAD_Y - 9, 18, 18, "", "LEFT", NULL, K_ARROW }, { PAD_X + 7, PAD_Y - 9, 18, 18, "", "RIGHT", NULL, K_ARROW },
    { 4, 58, 34, 18, "2nd", "2ND", NULL, K_2ND }, { 41, 58, 26, 18, "◆", "DIAMOND", NULL, K_DIAMOND },
    { 70, 58, 40, 18, "alpha", "ALPHA", "A-LOCK", K_ALPHA }, { 113, 58, 38, 18, "APPS", "APPS", NULL, 0 },
    { 154, 58, 38, 18, "MODE", "MODE", NULL, 0 }, { 195, 58, 40, 18, "CATLG", "CATALOG", NULL, 0 },
    { 4, 86, 42, 18, "shift", "SHIFT", NULL, 0 }, { 49, 86, 36, 18, "ESC", "ESC", "QUIT", 0 },
    { 88, 86, 42, 18, "HOME", "HOME", NULL, 0 }, { 133, 86, 46, 18, "CLEAR", "CLEAR", NULL, 0 },
    { 182, 86, 36, 18, "DEL", "DEL", "INS", 0 }, { 221, 86, 36, 18, "STO", "STO", "RCL", 0 },
    { 260, 86, 56, 18, "ON", "ON", "OFF", 0 },
    { 4, 114, 36, 18, "X", "X", NULL, 0 }, { 43, 114, 36, 18, "Y", "Y", NULL, 0 }, { 82, 114, 36, 18, "Z", "Z", NULL, 0 },
    { 121, 114, 36, 18, "T", "T", NULL, 0 }, { 160, 114, 36, 18, "^", "^", NULL, 0 },
    { 4, 134, 36, 18, "=", "=", NULL, 0 }, { 43, 134, 36, 18, "(", "(", NULL, 0 }, { 82, 134, 36, 18, ")", ")", NULL, 0 },
    { 121, 134, 36, 18, ",", ",", NULL, 0 }, { 160, 134, 36, 18, "÷", "/", NULL, 0 },
    { 4, 154, 36, 18, "|", "|", NULL, 0 }, { 43, 154, 36, 18, "EE", "EE", NULL, 0 }, { 82, 154, 36, 18, "SIN", "SIN", NULL, 0 },
    { 121, 154, 36, 18, "COS", "COS", NULL, 0 }, { 160, 154, 36, 18, "TAN", "TAN", NULL, 0 },
    { 4, 174, 36, 18, "LN", "LN", NULL, 0 }, { 43, 174, 36, 18, "θ", "THETA", NULL, 0 },
    { 82, 174, 114, 18, "SPACE", "SPACE", NULL, 0 }, { 4, 194, 192, 18, "ENTER", "ENTER", NULL, 0 },
    { 200, 114, 27, 18, "7", "7", NULL, 0 }, { 229, 114, 27, 18, "8", "8", NULL, 0 }, { 258, 114, 27, 18, "9", "9", NULL, 0 },
    { 287, 114, 29, 18, "×", "*", NULL, 0 },
    { 200, 134, 27, 18, "4", "4", NULL, 0 }, { 229, 134, 27, 18, "5", "5", NULL, 0 }, { 258, 134, 27, 18, "6", "6", NULL, 0 },
    { 287, 134, 29, 18, "-", "-", NULL, 0 },
    { 200, 154, 27, 18, "1", "1", NULL, 0 }, { 229, 154, 27, 18, "2", "2", NULL, 0 }, { 258, 154, 27, 18, "3", "3", NULL, 0 },
    { 287, 154, 29, 18, "+", "+", NULL, 0 },
    { 200, 174, 27, 18, "0", "0", NULL, 0 }, { 229, 174, 27, 18, ".", ".", NULL, 0 }, { 258, 174, 27, 18, "(-)", "(-)", "ANS", 0 },
    { 287, 174, 29, 38, "ENT", "ENTER", NULL, 0 },
};
#define NKEYS ((int)(sizeof keyboard / sizeof *keyboard))
static int touched_key = -1;

static void draw_keyboard(void)
{
    int i;
    circle(PAD_X, PAD_Y, 29, C_BORDER);
    circle(PAD_X, PAD_Y, 28, RGB(36, 39, 47));
    circle(PAD_X, PAD_Y, 9, C_SURF2);
    for (i = 0; i < NKEYS; i++) {
        const Key *k = &keyboard[i];
        int pressed = i == touched_key;
        if (k->style == K_ARROW) {
            int cx = k->x + k->w / 2, cy = k->y + k->h / 2, t;
            u16 c = pressed ? C_ACCENT2 : C_TXT;
            for (t = 0; t < 5; t++) {
                if (!strcmp(k->key, "UP")) fill(cx - t, cy - 2 + t, 2 * t + 1, 1, c);
                else if (!strcmp(k->key, "DOWN")) fill(cx - t, cy + 2 - t, 2 * t + 1, 1, c);
                else if (!strcmp(k->key, "LEFT")) fill(cx - 2 + t, cy - t, 1, 2 * t + 1, c);
                else fill(cx + 2 - t, cy - t, 1, 2 * t + 1, c);
            }
            continue;
        }
        {
            u16 top = RGB(80, 84, 94), bot = RGB(58, 61, 70), ink = C_TXT;
            if (k->style == K_2ND) { top = RGB(255, 214, 90); bot = RGB(232, 179, 32); ink = C_INK; }
            if (k->style == K_ALPHA) { top = RGB(150, 196, 255); bot = RGB(94, 158, 240); ink = C_INK; }
            if (k->style == K_DIAMOND) { top = RGB(126, 212, 140); bot = RGB(79, 174, 92); ink = C_INK; }
            if (pressed) { top = C_ACCENT2; bot = C_ACCENT; ink = C_TXT; }
            round_rect(k->x, k->y + 1, k->w, k->h, 5, RGB(14, 15, 18));        /* shadow */
            round_grad(k->x, k->y, k->w, k->h, 5, top, bot);
            text_c(&font_bold, k->x, k->y + (k->h - font_bold.line) / 2 + 1, k->w, k->label, ink);
        }
        if (k->sub) text_c(&font_small, k->x, k->y + k->h, k->w, k->sub,
                           k->style == K_ALPHA ? C_ALPHA : k->y == 30 ? C_MUTED : C_2ND);
    }
}

/* ================= tabs, panels ================= */
static const char *tabs[] = { "Clavier", "Commandes", "Fichiers", "Options" };
static int tab;
enum { P_NONE, P_PAIR, P_LOG, P_BUG, P_ANNOT, P_VERIFY, P_STUDIO, P_EFX, P_SPR, P_HUB, P_SCN };   /* P_EFX: the Effects Studio (studio_efx.inc),
                                                                            P_SPR the Sprite Studio, P_HUB the Studios chooser (studio_spr.inc),
                                                                            P_SCN the Scene Studio (studio_scn.inc) */
static int panel;
static void studio_draw_bottom(void);         /* the FFT map Studio (studio_3ds.inc) */
static void studio_dictated(const char *t);
static int rep_active(void);
static void rep_dictated(const char *t);
static void studio_open(void);
static void studio_open_menu(void);
static void efx_open(void);                     /* the FFT Effects Studio (studio_efx.inc) */
static void efx_draw_bottom(void);
static void spr_draw_bottom(void);              /* the FFT Sprite Studio and the Studios chooser (studio_spr.inc) */
static void hub_draw_bottom(void);
static void hub_enter(void);
static void scn_open(void);                     /* the FFT Scene Studio (studio_scn.inc) */
static void scn_open_id(const char *id);
static void scn_draw_bottom(void);

#define MAXF 64
static char files[MAXF][96];
static int nfiles, fsel = -1, fscroll;

static void scan_files(void)
{
    const char *dirs[] = { "states", "builds" };
    int d;
    nfiles = 0;
    for (d = 0; d < 2; d++) {
        char path[128];
        DIR *dir;
        struct dirent *e;
        snprintf(path, sizeof path, "%s/%s", ROOT, dirs[d]);
        if (!(dir = opendir(path))) continue;
        while ((e = readdir(dir)) && nfiles < MAXF) {
            if (e->d_name[0] == '.') continue;
            if (d == 1 && !strstr(e->d_name, ".89") && !strstr(e->d_name, ".9x") && !strstr(e->d_name, ".t3s")) {
                char sub[200];
                DIR *sd;
                struct dirent *f;
                snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
                if (!(sd = opendir(sub))) continue;
                while ((f = readdir(sd)) && nfiles < MAXF)
                    if (f->d_name[0] != '.') snprintf(files[nfiles++], sizeof files[0], "builds/%s/%s", e->d_name, f->d_name);
                closedir(sd);
                continue;
            }
            snprintf(files[nfiles++], sizeof files[0], "%s/%s", dirs[d], e->d_name);
        }
        closedir(dir);
    }
}

/* settings: categories on the left, controls on the right (the mockup's Paramètres) */
typedef struct { const char *label, *key; int count; const char *const *names; int dflt; } Opt;
static const char *lang_names[] = { "Auto", "Français", "English" };
static const char *lang_keys[] = { "auto", "fr", "en" };
static const char *tl_names[] = { "30 s", "60 s", "120 s" };
static const int tl_secs[] = { 30, 60, 120 };
static const Opt opt_display[] = {
    { "Échelle", "scale", 3, scale_names, 1 }, { "Filtre d'affichage", "filter", 3, filter_names, 2 },
    { "Couleurs", "palette", 4, palette_names, 0 }, { "Rémanence LCD", "ghost", 2, NULL, 0 },
    { "Afficher FPS / vitesse", "show_fps", 2, NULL, 1 },
};
static const Opt opt_bugs[] = {
    { "Langue de la dictée", "bug_lang_i", 3, lang_names, 1 }, { "Joindre les states", "bug_states", 2, NULL, 1 },
    { "Durée max de la timeline", "timeline_i", 3, tl_names, 1 },
};
static const Opt opt_system[] = {
    { "Reprise au lancement", "resume", 2, NULL, 1 }, { "Protection HW (reboot)", "hw_protect", 2, NULL, 1 },
};
static const char *vol_names[] = { "Muet", "25 %", "50 %", "75 %", "100 %" };
static const Opt opt_sound[] = {
    { "Musique de FFT", "vol_music", 5, vol_names, 4 }, { "Bruitages de FFT", "vol_sfx", 5, vol_names, 4 },
};
static const char *cats[] = { "Affichage", "Appairage", "Bugs", "Système", "Son" };
#define NCATS 5
static int cat;
static const Opt *cat_opts(int c, int *n)
{
    if (c == 0) { *n = 5; return opt_display; }
    if (c == 2) { *n = 3; return opt_bugs; }
    if (c == 3) { *n = 2; return opt_system; }
    if (c == 4) { *n = 2; return opt_sound; }
    *n = 0; return NULL;
}

typedef struct { const char *label; int icon; } Cmd;
static const Cmd commands[] = {
    { "Sauver (rapide)", I_SAVE }, { "Charger (rapide)", I_LOAD }, { "Capture d'écran", I_CAMERA },
    { "Signaler un bug", I_BUG }, { "Correctifs", I_CHECK }, { "Pause / reprendre", I_PAUSE },
    { "Vitesse ×1 ×2 ×4", I_SPEED }, { "Reset calculatrice", I_RESET }, { "HOME + CLEAR", I_HOME }, { "Journal", I_LOG },
    { "Quitter", I_POWER }, { "Studios", I_FILE },
};
#define NCMDS 12
#define CMD_PITCH 27                                /* seven rows of two fit above the status bar (14 commands) */

/* ================= bug reporter state ================= */
static Bug bug;
enum { REC_NONE, REC_NAME, REC_DESC, REC_NOTE, REC_STUDIO, REC_REPORT };   /* REC_REPORT: studio_rep.inc */
static int recording, prev_speed = 1;
static u8 *micbuf;
static const u32 micbuf_size = 0x30000;
static u32 mic_datasize, mic_pos;
static u8 *rec;
static u32 rec_len;
static char bug_status[96];
static int bug_status_err;                  /* the status line in red: a failure the user must see */
#define REC_MAX (16364u * 2u * 60u)

/* bug-fix verification (verify.h): the set read from the SD with each screenshot at the LCD's size
   (detail) and a 64x40 reduction (list); vsel = the bug shown in detail, -1 = the list */
#define MAXV 48
#define TH_W 160
#define TH_H 100
#define TL_W 64
#define TL_H 40
static VerifyItem vitems[MAXV];
static u16 *vthumb[MAXV], *vthumb_s[MAXV];
static int nv, vsel = -1, vscroll, vtodo, verdict_count, v_prev_speed = 1;
static char vlast[40], vnote[400];

/* annotation: strokes of points; a clear-all is a stroke too, so undo brings the drawing back */
typedef struct { int start, count, clear; } Stroke;
#define MAXPTS 6000
#define MAXSTROKES 300
static short pts[MAXPTS][2];
static Stroke strokes[MAXSTROKES];
static int npts, nstrokes, nshown, drawing;
static int saved_npts, saved_nstrokes, saved_nshown;

/* background work, one slot per kind so that none waits for another: a dictation (30 s at most,
   its text kept only for the report it was made for), the send of a report (light: JSON,
   pictures, input logs), the resend of what is still pending (light reports, then the states,
   one file per request); with the PC away the resend backs off to 5 min */
enum { JOB_NONE, JOB_TRANSCRIBE, JOB_SEND, JOB_RETRY, JOB_KINDS };
typedef struct { Thread th; volatile int done; int kind, status; } Job;
static Job jobs[JOB_KINDS];
#define BUSY(k) (jobs[k].kind != JOB_NONE)
static u64 retry_wait = 60000;
static int dict_field;
static u8 *dict_wav;
static u32 dict_wav_len;
static char dict_text[1024], dict_bug[40], send_dir[400];
static u64 dict_t0;                         /* when the audio left: the journal gives each dictation's time */
static int pending_count, heavy_count;
static volatile int bulk_yield;              /* set while a dictation or a send runs: the states wait */
static volatile int quitting;                /* every background request stops at once */
/* Envoyer: the report is written to the SD (6 MB of states, the PNGs) and its light part posted
   by the send job, not the UI thread (it froze 2-3 s); the panel shows the phase meanwhile */
static Bug send_bug;
static volatile int send_phase;              /* 0 idle, 1 writing to the SD, 2 posting to the PC */
static size_t send_bytes;
static char send_err[120];
static void bug_close(void);
static void verify_resave_note(void);

static const char *gateway(void) { return config_get("gateway", ""); }

static void wav_header(u8 *h, u32 data_len, u32 rate)
{
    u32 v;
    memcpy(h, "RIFF", 4); v = 36 + data_len; memcpy(h + 4, &v, 4); memcpy(h + 8, "WAVEfmt ", 8);
    v = 16; memcpy(h + 16, &v, 4); h[20] = 1; h[21] = 0; h[22] = 1; h[23] = 0;
    memcpy(h + 24, &rate, 4); v = rate * 2; memcpy(h + 28, &v, 4); h[32] = 2; h[33] = 0; h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4); memcpy(h + 40, &data_len, 4);
}

static void json_text(const char *json, char *out, size_t n)
{
    const char *p = strstr(json, "\"text\"");
    size_t i = 0;
    if (n) out[0] = 0;
    if (!p || !(p = strchr(p + 6, '"'))) return;
    for (p++; *p && *p != '"' && i + 4 < n; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n' || *p == 't') out[i++] = ' ';
            else if (*p == 'u') {
                char hx[5] = { p[1], p[2], p[3], p[4], 0 };
                unsigned u = (unsigned)strtoul(hx, NULL, 16);
                p += 4;
                if (u < 0x80) out[i++] = (char)u;
                else if (u < 0x800) { out[i++] = (char)(0xC0 | u >> 6); out[i++] = (char)(0x80 | (u & 63)); }
                else { out[i++] = (char)(0xE0 | u >> 12); out[i++] = (char)(0x80 | (u >> 6 & 63)); out[i++] = (char)(0x80 | (u & 63)); }
            } else out[i++] = *p;
        } else out[i++] = *p;
    }
    out[i] = 0;
}

static u8 *slurp(const char *path, u32 *n)
{
    FILE *f = fopen(path, "rb");
    u8 *b;
    long l;
    *n = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)l + 1);
    if (b) *n = (u32)fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}

/* POST one SD report, every attachment as a part named by its file; "sent" marks the PC's yes */
static int send_report_dir(const char *dir)
{
    static const char *names[] = { "screenshot.png", "screenshot-raw.png", "pre-inputs.log", "inputs.log",
                                   NULL, NULL, NULL };      /* the states follow one by one (send_state) */
    char path[460], url[200], reply[256], ctype[96];
    const char *bnd = "ti3dsBoundary7f3a91c2";
    u8 *parts[8] = { 0 }, *body;
    u32 lens[8] = { 0 }, total = 0;
    size_t at = 0, cap;
    unsigned i;
    int st;
    FILE *f;
    snprintf(path, sizeof path, "%s/report.json", dir);
    if (!(parts[7] = slurp(path, &lens[7]))) return 0;
    for (i = 0; i < 7; i++) {
        if (!names[i]) continue;
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        parts[i] = slurp(path, &lens[i]);
        total += lens[i];
    }
    cap = total + lens[7] + 2048;
    if (!(body = malloc(cap))) { for (i = 0; i < 8; i++) free(parts[i]); return 0; }
    at += (size_t)snprintf((char *)body + at, cap - at, "--%s\r\nContent-Disposition: form-data; name=\"metadata\"\r\n"
                           "Content-Type: application/json; charset=utf-8\r\n\r\n", bnd);
    memcpy(body + at, parts[7], lens[7]); at += lens[7];
    for (i = 0; i < 7; i++) {
        if (!parts[i]) continue;
        at += (size_t)snprintf((char *)body + at, cap - at, "\r\n--%s\r\nContent-Disposition: form-data; name=\"%s\"; "
                               "filename=\"%s\"\r\nContent-Type: application/octet-stream\r\n\r\n", bnd, names[i], names[i]);
        memcpy(body + at, parts[i], lens[i]); at += lens[i];
    }
    at += (size_t)snprintf((char *)body + at, cap - at, "\r\n--%s--\r\n", bnd);
    snprintf(url, sizeof url, "%s/v1/bug-reports", gateway());
    snprintf(ctype, sizeof ctype, "multipart/form-data; boundary=%s", bnd);
    send_bytes = at;
    st = http_request_ex("POST", url, config_get("token", ""), ctype, body, at, reply, sizeof reply, 30, &quitting);
    for (i = 0; i < 8; i++) free(parts[i]);
    free(body);
    if (st == 200 || st == 201) {
        snprintf(path, sizeof path, "%s/sent", dir);
        if ((f = fopen(path, "w"))) { fputs("ok\n", f); fclose(f); }
    }
    return st;
}

static const char *heavy_names[] = { "state.t3s", "pre.t3s", "start.t3s" };

/* reports not sent at all; states still to upload for the sent ones */
static void count_pending(void)
{
    char path[260];
    DIR *d = opendir(ROOT "/bug-reports");
    struct dirent *e;
    struct stat st;
    unsigned i;
    pending_count = heavy_count = 0;
    verdict_count = verify_unsent();
    if (!d) return;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, ROOT "/bug-reports/%s/sent", e->d_name);
        if (stat(path, &st)) { pending_count++; continue; }
        for (i = 0; i < 3; i++) {
            char mark[300];
            snprintf(path, sizeof path, ROOT "/bug-reports/%s/%s", e->d_name, heavy_names[i]);
            snprintf(mark, sizeof mark, ROOT "/bug-reports/%s/sent-%s", e->d_name, heavy_names[i]);
            if (!stat(path, &st) && stat(mark, &st)) heavy_count++;
        }
    }
    closedir(d);
}

/* PUT one state of a report already sent; "sent-<name>" marks the PC's yes */
static int send_state(const char *dir, const char *id, const char *name)
{
    char path[460], url[300], reply[128];
    u32 n;
    u8 *data;
    int st;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(data = slurp(path, &n))) return 0;
    snprintf(url, sizeof url, "%s/v1/bug-reports/%s/%s", gateway(), id, name);
    st = http_request_ex("PUT", url, config_get("token", ""), "application/octet-stream", data, n, reply, sizeof reply,
                         120, &bulk_yield);
    free(data);
    if (st == 200 || st == 201) {
        snprintf(path, sizeof path, "%s/sent-%s", dir, name);
        if ((f = fopen(path, "w"))) { fputs("ok\n", f); fclose(f); }
    }
    return st;
}

/* the tester's verdicts on the verification set, each to the gateway (POST /v1/verify/<id>, the
   verdict.txt lines); "verdict-sent" marks the PC's yes (a 404, no such report there, too) */
static int send_verdicts(void)
{
    DIR *d = opendir(ROOT "/verify");
    struct dirent *e;
    struct stat st;
    int status = 0;
    if (!d) return 0;
    while ((e = readdir(d)) && !quitting) {
        char path[300], mark[300], url[300], r[128];
        u8 *data;
        u32 n;
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, ROOT "/verify/%s/verdict.txt", e->d_name);
        snprintf(mark, sizeof mark, ROOT "/verify/%s/verdict-sent", e->d_name);
        if (stat(path, &st) || !stat(mark, &st) || !(data = slurp(path, &n))) continue;
        snprintf(url, sizeof url, "%s/v1/verify/%s", gateway(), e->d_name);
        status = http_request_ex("POST", url, config_get("token", ""), "text/plain; charset=utf-8", data, n, r, sizeof r, 10, &quitting);
        free(data);
        if (status == 404 && !strstr(r, "no such report")) break;     /* an older gateway: later */
        if (status == 200 || status == 201 || status == 404) {
            FILE *f = fopen(mark, "w");
            if (f) { fprintf(f, "%d\n", status); fclose(f); }
            session_log("verify %s: verdict sent to the PC (%d)", e->d_name, status);
            if (status == 404) status = 200;
        } else break;
    }
    closedir(d);
    return status;
}

static int resend(void)
{
    DIR *d;
    struct dirent *e;
    struct stat st;
    char url[200], r[64];
    int status = 0, pass;
    unsigned i;
    snprintf(url, sizeof url, "%s/health", gateway());      /* the PC first: 2 s, not minutes */
    if (http_request_ex("GET", url, config_get("token", ""), NULL, NULL, 0, r, sizeof r, 2, &quitting) != 200) return -1;
    if (verdict_count && (status = send_verdicts()) != 200 && status != 201 && status) return status;
    for (pass = 0; pass < 2; pass++) {                    /* light reports first, then the states */
        if (!(d = opendir(ROOT "/bug-reports"))) return 0;
        while ((e = readdir(d))) {
            char dir[200], mark[260];
            if (e->d_name[0] == '.') continue;
            snprintf(dir, sizeof dir, ROOT "/bug-reports/%s", e->d_name);
            snprintf(mark, sizeof mark, "%s/sent", dir);
            if (quitting) break;
            if (pass == 0) { if (stat(mark, &st)) status = send_report_dir(dir); continue; }
            if (stat(mark, &st)) continue;
            for (i = 0; i < 3; i++) {
                char path[300];
                snprintf(path, sizeof path, "%s/%s", dir, heavy_names[i]);
                snprintf(mark, sizeof mark, "%s/sent-%s", dir, heavy_names[i]);
                if (bulk_yield) { closedir(d); return 0; }   /* a dictation or a send first */
                if (!stat(path, &st) && stat(mark, &st)) {
                    status = send_state(dir, e->d_name, heavy_names[i]);
                    if (status != 200 && status != 201) { closedir(d); return status; }
                }
            }
        }
        closedir(d);
    }
    return status;
}

static void worker(void *arg)
{
    Job *j = arg;
    if (j->kind == JOB_TRANSCRIBE) {
        char url[200];
        int li = config_get_int("bug_lang_i", 1);   /* French by default: auto-detection cost ~7 s */
        snprintf(url, sizeof url, "%s/v1/transcriptions?language=%s", gateway(), lang_keys[li >= 0 && li < 3 ? li : 1]);
        j->status = http_request_ex("POST", url, config_get("token", ""), "audio/wav", dict_wav, dict_wav_len,
                                    dict_text, sizeof dict_text, 30, &quitting);
    } else if (j->kind == JOB_SEND) {
        int bad = bug_write(&send_bug, send_dir, sizeof send_dir, send_err, sizeof send_err);
        bug_free(&send_bug);
        if (bad) j->status = -2;
        else if (!gateway()[0]) j->status = -3;
        else { send_phase = 2; j->status = send_report_dir(send_dir); }
    }
    else if (j->kind == JOB_RETRY) j->status = resend();
    /* recounted here, never by the main loop: ~90 reports are hundreds of SD accesses, and the
       picture stood still ~10 s every 5 min while the PC was off (2026-12-28). PC away: as before */
    if (j->kind == JOB_SEND || (j->kind == JOB_RETRY && j->status >= 0)) count_pending();
    j->done = 1;
}

static int job_start(int kind)
{
    s32 prio = 0x30;
    Job *j = &jobs[kind];
    if (BUSY(kind)) return -1;
    j->kind = kind; j->done = 0; j->status = 0;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (kind != JOB_RETRY) bulk_yield = 1;
    /* dictation and send above the UI thread (below it, transfers ran at 60 KB/s); the background
       resend of the 3 MB states below it, so that it never makes the game stutter */
    if (!(j->th = threadCreate(worker, j, 32 * 1024, kind == JOB_RETRY ? prio + 1 : prio - 1, -2, false))) { j->kind = JOB_NONE; return -1; }
    return 0;
}

static void job_poll(void)
{
    char t[700];
    int k;
    for (k = 1; k < JOB_KINDS; k++) {
        Job *j = &jobs[k];
        if (!BUSY(k) || !j->done) continue;
        threadJoin(j->th, U64_MAX);
        threadFree(j->th);
        if (k == JOB_TRANSCRIBE) {
            int here = dict_field == REC_STUDIO ? panel == P_STUDIO : dict_field == REC_REPORT ? rep_active()
                     : dict_field == REC_NOTE ? panel == P_VERIFY && vsel >= 0 && !strcmp(dict_bug, vitems[vsel].id)
                                              : (panel == P_BUG || panel == P_ANNOT) && !strcmp(dict_bug, bug.id);
            if (!here) session_log("bug dictation dropped: its report was closed");
            else if (j->status == 200) {
                json_text(dict_text, t, sizeof t);
                if (!t[0]) snprintf(bug_status, sizeof bug_status, "Rien de reconnu, réessaie");
                else if (dict_field == REC_STUDIO) studio_dictated(t);
                else if (dict_field == REC_REPORT) rep_dictated(t);
                else {
                    char *f = dict_field == REC_NAME ? bug.title : dict_field == REC_NOTE ? vnote : bug.desc;
                    size_t cap = dict_field == REC_NAME ? sizeof bug.title : dict_field == REC_NOTE ? sizeof vnote : sizeof bug.desc;
                    if (dict_field == REC_NAME || !f[0]) snprintf(f, cap, "%s", t);
                    else { strncat(f, " ", cap - strlen(f) - 1); strncat(f, t, cap - strlen(f) - 1); }
                    snprintf(bug_status, sizeof bug_status, "Dictée ajoutée");
                    bug_status_err = 0;
                    if (dict_field == REC_NOTE) verify_resave_note();
                }
                session_log("bug dictation: %d chars in %.1f s", (int)strlen(t), (osGetTime() - dict_t0) / 1000.0);
            } else {
                snprintf(bug_status, sizeof bug_status, j->status ? "Transcription échouée (PC : erreur %d). Tape le texte."
                         : "Transcription échouée en 30 s (PC injoignable ou lent). Tape le texte.", j->status);
                bug_status_err = 1;
                session_log("bug dictation failed: %d after %.1f s", j->status, (osGetTime() - dict_t0) / 1000.0);
            }
            free(dict_wav); dict_wav = NULL;
        } else if (k == JOB_SEND) {
            char m[96];
            send_phase = 0;
            bug_close();
            if (j->status == -2) snprintf(m, sizeof m, "%s", send_err);
            else if (j->status == -3) snprintf(m, sizeof m, "Bug écrit sur SD (PC non appairé)");
            else if (j->status == 200 || j->status == 201)
                snprintf(m, sizeof m, "Bug envoyé au PC (%u Ko, les states suivent)", (unsigned)(send_bytes + 1023) / 1024);
            else snprintf(m, sizeof m, j->status ? "Bug refusé par le PC (%d), gardé sur SD" : "PC injoignable : bug gardé sur SD, renvoi auto", j->status);
            say(m);
            session_log("bug send: %s (%d, %u bytes)", j->status == 200 || j->status == 201 ? "sent" : "kept", j->status, (unsigned)send_bytes);
            *bug_kick() = 1;                                /* its states follow in the resend */
        } else if (k == JOB_RETRY) {
            if (j->status == 200 || j->status == 201) { session_log("pending bug reports resent"); retry_wait = 60000; }
            else if (j->status < 0) retry_wait = retry_wait * 2 > 300000 ? 300000 : retry_wait * 2;   /* PC away: up to 5 min */
        }
        j->kind = JOB_NONE;
        if (!BUSY(JOB_TRANSCRIBE) && !BUSY(JOB_SEND)) {
            if (bulk_yield && heavy_count) *bug_kick() = 1;   /* the states resume */
            bulk_yield = 0;
        }
        bot_dirty = 1;
    }
}

/* whose dictation it is: the open report, or the bug shown in the verification menu */
static const char *rec_owner(void) { return panel == P_VERIFY && vsel >= 0 ? vitems[vsel].id : bug.id; }

static void mic_start(int field)
{
    if (recording) return;
    if (BUSY(JOB_TRANSCRIBE)) { snprintf(bug_status, sizeof bug_status, "Dictée précédente en cours (30 s max)"); return; }
    if (!micbuf) micbuf = memalign(0x1000, micbuf_size);
    if (!micbuf || micInit(micbuf, micbuf_size)) { snprintf(bug_status, sizeof bug_status, "Micro indisponible"); return; }
    mic_datasize = micGetSampleDataSize();
    if (MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED, MICU_SAMPLE_RATE_16360, 0, mic_datasize, true)) {
        micExit(); snprintf(bug_status, sizeof bug_status, "Micro indisponible"); return;
    }
    if (!rec) rec = malloc(REC_MAX);
    rec_len = 0; mic_pos = 0;
    recording = field;
    snprintf(bug_status, sizeof bug_status, "Enregistrement… touche l'écran pour arrêter");
    bot_dirty = 1;
}

static void mic_poll(void)
{
    u32 off;
    if (!recording) return;
    off = micGetLastSampleOffset();
    while (mic_pos != off && rec_len + 2 <= REC_MAX) {
        u32 end = off > mic_pos ? off : mic_datasize, n = end - mic_pos;
        if (rec_len + n > REC_MAX) n = REC_MAX - rec_len;
        memcpy(rec + rec_len, micbuf + mic_pos, n);
        rec_len += n;
        mic_pos = (mic_pos + n) % mic_datasize;
    }
    if (rec_len >= REC_MAX) snprintf(bug_status, sizeof bug_status, "60 s atteintes : touche pour arrêter");
}

static void mic_stop(void)
{
    char path[200];
    FILE *f;
    if (!recording) return;
    mic_poll();
    MICU_StopSampling();
    micExit();
    dict_field = recording;
    recording = REC_NONE;
    if (rec_len < 16364) { snprintf(bug_status, sizeof bug_status, "Audio trop court"); return; }
    dict_wav_len = 44 + rec_len;
    dict_wav = malloc(dict_wav_len);
    wav_header(dict_wav, rec_len, 16364);
    memcpy(dict_wav + 44, rec, rec_len);
    mkdir(ROOT "/bug-reports", 0777); mkdir(ROOT "/bug-reports/.drafts", 0777);
    snprintf(path, sizeof path, ROOT "/bug-reports/.drafts/%s-%s.wav", rec_owner(),
             dict_field == REC_NAME ? "name" : dict_field == REC_NOTE ? "note" : "desc");
    if ((f = fopen(path, "wb"))) { fwrite(dict_wav, 1, dict_wav_len, f); fclose(f); }
    if (!gateway()[0]) { snprintf(bug_status, sizeof bug_status, "Pas de PC appairé : audio gardé sur SD"); free(dict_wav); dict_wav = NULL; return; }
    snprintf(dict_bug, sizeof dict_bug, "%s", rec_owner());
    dict_t0 = osGetTime();
    snprintf(bug_status, sizeof bug_status, "Transcription sur le PC…");
    bug_status_err = 0;
    if (job_start(JOB_TRANSCRIBE)) { snprintf(bug_status, sizeof bug_status, "Transcription impossible"); free(dict_wav); dict_wav = NULL; }
}

static void timeline_max_from_settings(void)
{
    char v[8];
    int ti = config_get_int("timeline_i", 1);
    snprintf(v, sizeof v, "%d", tl_secs[ti >= 0 && ti < 3 ? ti : 1]);
    config_set("timeline_max", v);
}

static void bug_open(int mode)
{
    if (panel == P_BUG || panel == P_ANNOT || !emu_booted()) return;
    timeline_max_from_settings();
    bug_capture(&bug, mode);                  /* the game as it is, before any overlay */
    npts = nstrokes = nshown = drawing = 0;
    snprintf(bug_status, sizeof bug_status, "%s", gateway()[0] ? "Émulation en pause" : "PC non appairé : rapport gardé sur SD");
    bug_status_err = 0;
    if (mode == BUG_TIMELINE)
        snprintf(bug_status, sizeof bug_status, "Timeline : %.1f s enregistrées%s", bug.frames / 60.0, bug.broken ? " (rejeu impossible)" : "");
    prev_speed = session_speed() ? session_speed() : 1;
    session_set_speed(0);
    panel = P_BUG;
    session_log("bug report opened (%s): %s", mode == BUG_TIMELINE ? "timeline" : "snapshot", bug.title);
    bot_dirty = 1;
}

static void bug_close(void)
{
    if (recording) { MICU_StopSampling(); micExit(); recording = REC_NONE; }
    bug_free(&bug);
    session_set_speed(prev_speed);
    panel = P_NONE;
    bot_dirty = 1;
}

/* the timeline: record from now (the panel closes, the game runs, REC on the top screen) */
static void timeline_start(void)
{
    timeline_max_from_settings();
    bug_free(&bug);
    panel = P_NONE;
    session_set_speed(prev_speed);
    session_rec_start();
    say("Timeline : stick gauche haut pour arrêter");
}

static void edit_field(char *field, size_t cap, const char *hint, int multiline)
{
    SwkbdState sw;
    char buf[700];
    swkbdInit(&sw, SWKBD_TYPE_NORMAL, 2, (int)cap - 1);
    swkbdSetInitialText(&sw, field);
    swkbdSetHintText(&sw, hint);
    if (multiline) swkbdSetFeatures(&sw, SWKBD_MULTILINE);
    if (swkbdInputText(&sw, buf, cap < sizeof buf ? cap : sizeof buf) == SWKBD_BUTTON_CONFIRM)
        snprintf(field, cap, "%s", buf);
    bot_dirty = 1;
}

static void bug_submit(void)
{
    char err[120];
    if (BUSY(JOB_TRANSCRIBE) && !strcmp(dict_bug, bug.id)) {        /* its text is on its way */
        snprintf(bug_status, sizeof bug_status, "Dictée en cours : envoi possible dans quelques secondes");
        bot_dirty = 1; return;
    }
    (void)err;
    if (send_phase || BUSY(JOB_SEND)) return;             /* already on its way */
    send_bug = bug;                                       /* the job owns the states and the drawing now */
    bug.annot = NULL; bug.state = NULL; bug.pre = NULL; bug.inputs = NULL; bug.journal = NULL;
    send_phase = 1;
    if (job_start(JOB_SEND)) {                            /* no thread: give everything back */
        send_phase = 0;
        bug.annot = send_bug.annot; bug.state = send_bug.state; bug.pre = send_bug.pre; bug.inputs = send_bug.inputs; bug.journal = send_bug.journal;
        memset(&send_bug, 0, sizeof send_bug);
        snprintf(bug_status, sizeof bug_status, "Envoi impossible, réessaie"); bug_status_err = 1;
    }
    bot_dirty = 1;
}

/* annotation mask from the visible strokes (those after the last clear) */
static void annot_rebuild(void)
{
    int s, first = 0, i, r;
    if (!bug.annot) bug.annot = calloc(BUG_W * BUG_H, 1);
    memset(bug.annot, 0, BUG_W * BUG_H);
    for (s = 0; s < nshown; s++) if (strokes[s].clear) first = s + 1;
    for (s = first; s < nshown; s++) {
        const Stroke *k = &strokes[s];
        for (i = 0; i < k->count; i++) {
            int a = k->start + (i ? i - 1 : 0), b = k->start + i;
            int x0 = pts[a][0], y0 = pts[a][1], x1 = pts[b][0], y1 = pts[b][1], n, t;
            n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
            for (t = 0; t <= n; t++) {
                int x = x0 + (n ? (x1 - x0) * t / n : 0), y = y0 + (n ? (y1 - y0) * t / n : 0);
                for (r = 0; r < 9; r++) {
                    int px = x + r % 3 - 1, py = y + r / 3 - 1;
                    if (px >= 0 && px < BUG_W && py >= 0 && py < BUG_H) bug.annot[py * BUG_W + px] = 1;
                }
            }
        }
    }
}

static int annot_any(void)
{
    int i;
    if (!bug.annot) return 0;
    for (i = 0; i < BUG_W * BUG_H; i++) if (bug.annot[i]) return 1;
    return 0;
}

/* ================= panels drawing ================= */
static void header(const char *title, u16 color)
{
    fill(0, 0, BOT_W, 26, C_SURF);
    fill(0, 26, BOT_W, 1, C_BORDER);
    circle(14, 13, 5, color);
    text(&font_title, 26, 3, title, C_TXT);
}

static void button(int x, int y, int w, int h, const char *label, int style)
{
    round_rect(x, y + 1, w, h, 8, RGB(12, 13, 16));
    if (style == 1) round_grad(x, y, w, h, 8, C_ACCENT2, C_ACCENT);
    else if (style == 2) round_grad(x, y, w, h, 8, RGB(240, 96, 100), C_DANGER);
    else if (style == 3) round_grad(x, y, w, h, 8, RGB(98, 212, 114), C_OK);
    else { round_rect(x, y, w, h, 8, C_BORDER); round_grad(x + 1, y + 1, w - 2, h - 2, 7, C_SURF2, RGB(36, 39, 47)); }
    text_c(&font_bold, x, y + (h - font_bold.line) / 2 + 1, w, label, C_TXT);
}

static void toggle(int x, int y, int on)
{
    round_rect(x, y, 36, 20, 10, on ? C_ACCENT : RGB(70, 74, 84));
    circle(on ? x + 26 : x + 10, y + 10, 8, C_TXT);
}

static void dropdown(int x, int y, int w, const char *value)
{
    int i;
    round_border(x, y, w, 22, 6, C_SURF2, C_BORDER);
    text(&font_body, x + 8, y + 3, value, C_TXT);
    for (i = 0; i < 4; i++) fill(x + w - 16 + i, y + 9 + i, 7 - 2 * i, 1, C_MUTED);
}

static void preview(int x, int y, int w, int h)
{
    int i, j;
    round_rect(x - 2, y - 2, w + 4, h + 4, 4, C_BORDER);
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            int sx = i * BUG_W / w, sy = j * BUG_H / h;
            if (bug.annot && bug.annot[sy * BUG_W + sx]) { pset(x + i, y + j, C_PEN); continue; }
            pset(x + i, y + j, bug.shot ? pal[255 - bug.lv[(sy / 2) * EMU_LCD_W + sx / 2] * 255 / (bug.levels ? bug.levels : 1)]
                                        : RGB(60, 62, 70));
        }
}

static void draw_bug_panel(void)
{
    char t[80];
    header(bug.mode == BUG_TIMELINE ? "Signaler un bug · timeline" : "Signaler un bug", C_DANGER);
    round_border(4, 31, 312, 22, 11, C_SURF, C_BORDER);
    round_rect(6, 33, 153, 18, 9, bug.mode == BUG_SNAPSHOT ? C_ACCENT : C_SURF);
    round_rect(161, 33, 153, 18, 9, bug.mode == BUG_TIMELINE ? C_ACCENT : C_SURF);
    text_c(&font_bold, 6, 34, 153, "Capture", C_TXT);
    if (bug.mode == BUG_TIMELINE) snprintf(t, sizeof t, "Timeline · %.1f s", bug.frames / 60.0);
    else snprintf(t, sizeof t, "● Timeline");
    text_c(&font_bold, 161, 34, 153, t, bug.mode == BUG_TIMELINE ? C_TXT : C_MUTED);
    text(&font_small, 6, 56, "NOM DU BUG", C_MUTED);
    round_border(4, 67, 186, 24, 6, C_SURF2, recording == REC_NAME ? C_DANGER : C_BORDER);
    text_wrap(&font_body, 10, 71, 150, 1, bug.title, C_TXT);
    circle(176, 79, 9, recording == REC_NAME ? C_DANGER : C_ACCENT);
    icon(I_MIC, 168, 71, C_TXT, recording == REC_NAME ? C_DANGER : C_ACCENT);
    round_border(4, 97, 18, 18, 4, bug.shot ? C_ACCENT : C_SURF2, bug.shot ? C_ACCENT : C_BORDER);
    if (bug.shot) text(&font_bold, 7, 98, "✓", C_TXT);
    text(&font_body, 28, 98, "Joindre screenshot", C_TXT);
    preview(198, 62, 116, 72);
    button(198, 140, 116, 22, bug.annot ? "✎ Annotée" : "✎ Annoter", 0);
    text(&font_small, 6, 120, "DESCRIPTION", C_MUTED);
    round_border(4, 131, 186, 58, 6, C_SURF2, recording == REC_DESC ? C_DANGER : C_BORDER);
    if (bug.desc[0]) text_wrap(&font_body, 10, 134, 150, 3, bug.desc, C_TXT);
    else text(&font_body, 10, 134, "Toucher pour écrire…", C_MUTED);
    circle(176, 174, 9, recording == REC_DESC ? C_DANGER : C_ACCENT);
    icon(I_MIC, 168, 166, C_TXT, recording == REC_DESC ? C_DANGER : C_ACCENT);
    if (BUSY(JOB_TRANSCRIBE) && !strcmp(dict_bug, bug.id))       /* the dictation's seconds, live */
        snprintf(bug_status, sizeof bug_status, "Transcription sur le PC… %d s / 30", (int)((osGetTime() - dict_t0) / 1000));
    text_wrap(&font_small, 198, 168, 118, 2, bug_status, recording || bug_status_err ? C_DANGER : C_WARN);
    if (send_phase) {                                     /* what Envoyer is doing, with a spinner */
        int i2, lit = (int)(osGetTime() / 90) % 8;
        static const signed char sx[8] = { 0, 4, 6, 4, 0, -4, -6, -4 }, sy[8] = { -6, -4, 0, 4, 6, 4, 0, -4 };
        button(4, 196, 152, 28, send_phase == 1 ? "    Écriture SD…" : "    Envoi au PC…", 1);
        for (i2 = 0; i2 < 8; i2++)
            circle(30 + sx[i2], 210 + sy[i2], i2 == lit ? 2.2f : 1.4f, i2 == lit ? C_TXT : RGB(150, 190, 240));
        snprintf(bug_status, sizeof bug_status, send_phase == 1 ? "Écriture du rapport sur la carte SD…" : "Envoi au PC (rapport léger, ~70 Ko)…");
        bug_status_err = 0;
    } else button(4, 196, 152, 28, "Envoyer", 1);
    button(164, 196, 152, 28, "Annuler", 0);
}

static void draw_annot(void)
{
    int x, y;
    for (y = 0; y < BUG_H; y++)
        for (x = 0; x < BUG_W; x++)
            pset(x, y, bug.annot && bug.annot[y * BUG_W + x] ? C_PEN
                       : pal[255 - bug.lv[(y / 2) * EMU_LCD_W + x / 2] * 255 / (bug.levels ? bug.levels : 1)]);
    fill(0, BUG_H, BOT_W, SCR_H - BUG_H, C_SURF);
    fill(0, BUG_H, BOT_W, 1, C_BORDER);
    round_rect(3, 208, 25, 25, 6, C_PEN);                 /* the one tool: the red pen */
    text_c(&font_title, 3, 211, 25, "✎", C_TXT);
    button(32, 206, 34, 28, "↶", 0);
    button(70, 206, 34, 28, "↷", 0);
    button(108, 206, 62, 28, "Effacer", 0);
    button(174, 206, 70, 28, "Annuler", 0);
    button(248, 206, 68, 28, "OK", 1);
}

static void draw_pair_panel(void)
{
    char line[96];
    int paired = config_get("token", "")[0] != 0, i;
    header("Appairage avec le PC", C_ACCENT);
    round_border(4, 32, 312, 46, 8, C_SURF, C_BORDER);
    text(&font_small, 12, 36, "CONSOLE", C_MUTED);
    snprintf(line, sizeof line, "%s : %d", inet_ntoa(*(struct in_addr *)&ip), http_port());
    text(&font_bold, 12, 50, line, C_TXT);
    if (paired) { snprintf(line, sizeof line, "● Appairée : %s", config_get("pc_name", "PC")); text_r(&font_body, 308, 50, line, C_OK); }
    else text_r(&font_body, 308, 50, "● Pas encore appairée", C_WARN);
    if (session_pair_code()[0]) {
        const char *c = session_pair_code();
        text_c(&font_small, 0, 86, BOT_W, "CODE D'APPAIRAGE", C_MUTED);
        for (i = 0; c[i]; i++) {
            char d[2] = { c[i], 0 };
            int x = 160 - 92 + i * 46 + 4;
            round_border(x, 98, 38, 48, 8, C_SURF2, C_ACCENT);
            text_c(&font_huge, x, 102, 38, d, C_TXT);
        }
        text_c(&font_small, 0, 154, BOT_W, "SUR LE PC", C_MUTED);
        snprintf(line, sizeof line, "ti-3ds pair %s %s", inet_ntoa(*(struct in_addr *)&ip), c);
        round_rect(20, 166, 280, 22, 6, RGB(16, 18, 22));
        text_c(&font_bold, 20, 169, 280, line, C_ACCENT2);
    } else {
        snprintf(line, sizeof line, "Passerelle : %s", config_get("gateway", "—"));
        text_wrap(&font_body, 12, 96, 296, 2, line, C_MUTED);
    }
    button(4, 200, 100, 28, "Nouveau code", 0);
    button(110, 200, 100, 28, "Oublier le PC", 0);
    button(216, 200, 100, 28, "Fermer", 1);
}

static void draw_log_panel(void)
{
    static char buf[8192];
    char *p, *nl;
    int y = 32;
    header("Journal", C_MUTED);
    session_log_text(buf, sizeof buf, 13);
    for (p = buf; *p && y < 184; p = nl + 1, y += 12) {
        char line[120];
        nl = strchr(p, '\n');
        if (!nl) nl = p + strlen(p);
        snprintf(line, sizeof line, "%.*s", (int)(nl - p), p);
        text_wrap(&font_small, 6, y, 308, 1, line, C_TXT);
        if (!*nl) break;
    }
    text(&font_small, 6, 190, "sdmc:/ti89/ti3ds.log", C_MUTED);
    button(216, 200, 100, 28, "Fermer", 1);
}

/* the verification menu: a list (thumbnail, the bug's words, its verdict), then one bug in detail
   (screenshot at the LCD's size, description, the fix, a note, load / OK / KO) */
static int pill(int right, int y, const char *verdict)
{
    const char *t = !verdict[0] ? "À TESTER" : !strcmp(verdict, "ok") ? "OK" : "KO";
    int w = text_w(&font_small, t) + 12;
    round_rect(right - w, y, w, 15, 7, !verdict[0] ? C_WARN : !strcmp(verdict, "ok") ? C_OK : C_DANGER);
    text(&font_small, right - w + 6, y + 1, t, verdict[0] ? C_TXT : C_INK);
    return w;
}

static void thumb(int x, int y, int w, int h, const u16 *px)
{
    int i, j;
    if (!px) { fill(x, y, w, h, RGB(60, 62, 70)); text_c(&font_small, x, y + h / 2 - 7, w, "pas de capture", C_MUTED); return; }
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) pset(x + i, y + j, px[j * w + i]);
}

static void draw_verify_panel(void)
{
    char t[160];
    int i;
    if (vsel < 0 || vsel >= nv) {
        header("Vérifier les correctifs", C_OK);
        snprintf(t, sizeof t, "%d / %d", nv - vtodo, nv);
        if (nv) text(&font_small, 34 + text_w(&font_title, "Vérifier les correctifs"), 9, t, C_MUTED);
        button(262, 3, 54, 20, "Fermer", 0);
        if (!nv) { text_wrap(&font_body, 12, 40, 296, 4, "Aucun correctif à vérifier. Sur le PC : ti-3ds bugs verify-push ID…", C_MUTED); return; }
        for (i = 0; i < 4 && vscroll + i < nv; i++) {
            const VerifyItem *v = &vitems[vscroll + i];
            int y = 30 + i * 47, pw;
            round_border(4, y, 284, 44, 8, C_SURF, C_BORDER);
            thumb(8, y + 2, TL_W, TL_H, vthumb_s[vscroll + i]);
            pw = pill(282, y + 4, v->verdict);
            text_wrap(&font_bold, 78, y + 3, 282 - pw - 84, 1, v->desc[0] ? v->desc : v->title, C_TXT);
            snprintf(t, sizeof t, "%s%s%s", v->title, v->severity[0] ? " · " : "", v->severity);
            text_wrap(&font_small, 78, y + 25, 204, 1, t, C_MUTED);
        }
        button(292, 30, 24, 90, "▲", 0);
        button(292, 124, 24, 90, "▼", 0);
        return;
    }
    {
        const VerifyItem *v = &vitems[vsel];
        int rec = recording == REC_NOTE, busy = BUSY(JOB_TRANSCRIBE) && !strcmp(dict_bug, v->id);
        snprintf(t, sizeof t, "Correctif %d / %d", vsel + 1, nv);
        header(t, C_OK);
        button(208, 3, 52, 20, "Liste", 0);
        button(264, 3, 52, 20, "Fermer", 0);
        round_rect(4, 30, TH_W + 4, TH_H + 4, 4, C_BORDER);
        thumb(6, 32, TH_W, TH_H, vthumb[vsel]);
        pill(316, 31, v->verdict);
        text(&font_small, 174, 33, "BUG", C_MUTED);
        text_wrap(&font_small, 174, 49, 142, 6, v->desc[0] ? v->desc : v->title, C_TXT);
        snprintf(t, sizeof t, "Corrigé : %s", v->fix[0] ? v->fix : "(pas de note)");
        text_wrap(&font_small, 6, 137, 308, 2, t, C_MUTED);
        round_border(4, 165, 312, 24, 6, C_SURF2, rec ? C_DANGER : C_BORDER);
        if (busy) snprintf(bug_status, sizeof bug_status, "Transcription sur le PC… %d s / 30", (int)((osGetTime() - dict_t0) / 1000));
        if (rec || busy || bug_status[0]) text_wrap(&font_small, 10, 170, 268, 1, bug_status, rec || bug_status_err ? C_DANGER : C_WARN);
        else if (vnote[0]) text_wrap(&font_body, 10, 168, 268, 1, vnote, C_TXT);
        else text(&font_body, 10, 168, "Note (optionnelle), puis OK ou KO", C_MUTED);
        circle(302, 177, 9, rec ? C_DANGER : C_ACCENT);
        icon(I_MIC, 294, 169, C_TXT, rec ? C_DANGER : C_ACCENT);
        button(4, 193, 118, 26, "▶ Charger", 1);
        button(126, 193, 58, 26, "OK ✓", !strcmp(v->verdict, "ok") ? 3 : 0);
        button(188, 193, 58, 26, "KO ✕", !strcmp(v->verdict, "ko") ? 2 : 0);
        button(250, 193, 32, 26, "◀", 0);
        button(284, 193, 32, 26, "▶", 0);
    }
}

static void draw_tabs(void)
{
    int i;
    round_border(4, 4, 312, 22, 11, C_SURF, C_BORDER);
    for (i = 0; i < 4; i++) {
        if (i == tab) round_grad(6 + i * 77, 6, 77, 18, 9, C_ACCENT2, C_ACCENT);
        text_c(&font_bold, 6 + i * 77, 7, 77, tabs[i], i == tab ? C_TXT : C_MUTED);
    }
}

static void draw_bottom(void)
{
    int i;
    char line[120];
    fill(0, 0, BOT_W, SCR_H, C_BG);
    if (panel == P_ANNOT) { draw_annot(); return; }
    if (panel == P_BUG) draw_bug_panel();
    else if (panel == P_PAIR) draw_pair_panel();
    else if (panel == P_LOG) draw_log_panel();
    else if (panel == P_VERIFY) draw_verify_panel();
    else if (panel == P_STUDIO) { studio_draw_bottom(); return; }
    else if (panel == P_EFX) { efx_draw_bottom(); return; }
    else if (panel == P_SPR) { spr_draw_bottom(); return; }
    else if (panel == P_HUB) { hub_draw_bottom(); return; }
    else if (panel == P_SCN) { scn_draw_bottom(); return; }
    else {
        draw_tabs();
        if (tab == 0) draw_keyboard();
        else if (tab == 1) {
            for (i = 0; i < NCMDS; i++) {
                int x = 4 + (i % 2) * 158, y = 31 + (i / 2) * CMD_PITCH;
                u16 ic = i == 3 ? C_DANGER : i == 4 ? C_OK : i == 10 ? C_MUTED : C_ACCENT2;
                round_border(x, y, 154, 25, 8, C_SURF, C_BORDER);
                round_rect(x + 5, y + 2, 21, 21, 6, C_SURF2);
                icon(commands[i].icon, x + 8, y + 4, ic, C_SURF2);
                text(&font_bold, x + 34, y + 3, commands[i].label, C_TXT);
                if (i == 4 && vtodo) {                 /* fixes waiting for the tester */
                    char n[8];
                    snprintf(n, sizeof n, "%d", vtodo);
                    round_rect(x + 154 - 8 - text_w(&font_small, n) - 10, y + 5, text_w(&font_small, n) + 10, 15, 7, C_WARN);
                    text(&font_small, x + 154 - 8 - text_w(&font_small, n) - 5, y + 6, n, C_INK);
                }
            }
        } else if (tab == 2) {
            text(&font_small, 8, 31, "PARCOURIR LA CARTE SD", C_MUTED);
            round_border(4, 43, 312, 148, 8, C_SURF, C_BORDER);
            text(&font_body, 12, 46, "sdmc:/ti89/", C_MUTED);
            for (i = 0; i < 7 && fscroll + i < nfiles; i++) {
                int k = fscroll + i, y = 64 + i * 18;
                const char *name = strrchr(files[k], '/') ? strrchr(files[k], '/') + 1 : files[k];
                if (k == fsel) round_grad(8, y - 1, 304, 18, 5, C_ACCENT2, C_ACCENT);
                icon(strstr(files[k], ".t3s") ? I_STATE : I_FILE, 12, y, k == fsel ? C_TXT : C_ACCENT2, k == fsel ? C_ACCENT : C_SURF);
                text(&font_body, 34, y, name, C_TXT);
                snprintf(line, sizeof line, "%.*s", (int)(strrchr(files[k], '/') - files[k]), files[k]);
                text_r(&font_small, 306, y + 3, line, k == fsel ? C_TXT : C_MUTED);
            }
            if (!nfiles) text(&font_body, 12, 70, "Vide : pousse un build (ti-3ds push)", C_MUTED);
            button(4, 196, 96, 24, "Charger", 1);
            button(104, 196, 104, 24, "Envoyer archivé", 0);
            button(212, 196, 46, 24, "Suppr.", 2);
            button(262, 196, 26, 24, "▲", 0);
            button(290, 196, 26, 24, "▼", 0);
        } else {
            int n, y;
            const Opt *o = cat_opts(cat, &n);
            round_border(4, 31, 92, 186, 8, C_SURF, C_BORDER);
            for (i = 0; i < NCATS; i++) {
                if (i == cat) round_grad(7, 34 + i * 26, 86, 22, 6, C_ACCENT2, C_ACCENT);
                text(&font_bold, 14, 37 + i * 26, cats[i], i == cat ? C_TXT : C_MUTED);
            }
            if (cat == 1) {
                int paired = config_get("token", "")[0] != 0;
                text(&font_small, 104, 33, "PC APPAIRÉ", C_MUTED);
                text(&font_bold, 104, 44, paired ? config_get("pc_name", "PC") : "Aucun", paired ? C_OK : C_WARN);
                text(&font_small, 104, 64, "PASSERELLE (RAPPORTS, DICTÉE)", C_MUTED);
                text_wrap(&font_body, 104, 75, 210, 2, paired ? config_get("gateway", "—") : "—", C_TXT);
                text(&font_small, 104, 110, "CONSOLE", C_MUTED);
                snprintf(line, sizeof line, "%s : %d", inet_ntoa(*(struct in_addr *)&ip), http_port());
                text(&font_body, 104, 121, line, C_TXT);
                button(104, 150, 210, 26, "Appairer un PC", 1);
                button(104, 182, 210, 26, "Oublier ce PC", 0);
            } else
                for (i = 0, y = 34; i < n; i++, y += 36) {
                    int v = config_get_int(o[i].key, o[i].dflt);
                    if (v < 0 || v >= o[i].count) v = o[i].dflt;
                    if (o[i].names) {
                        text(&font_small, 104, y, o[i].label, C_MUTED);
                        dropdown(104, y + 11, 210, o[i].names[v]);
                    } else {
                        text(&font_body, 104, y + 6, o[i].label, C_TXT);
                        toggle(278, y + 4, v);
                    }
                }
            if (cat == 4 && audio_problem()) text_wrap(&font_body, 104, 112, 210, 5, audio_problem(), C_WARN);
        }
    }
    /* status bar */
    fill(0, 222, BOT_W, 18, C_SURF);
    fill(0, 222, BOT_W, 1, C_BORDER);
    if (session_recording() && panel == P_NONE) {
        unsigned s = (unsigned)(session_rec_frames() / 60);
        circle(10, 231, 4, C_DANGER);
        snprintf(line, sizeof line, "REC %u:%02u · stick haut pour arrêter", s / 60, s % 60);
        text(&font_bold, 20, 224, line, C_DANGER);
        return;
    }
    if (toast_frames > 0) { text(&font_bold, 8, 224, toast, C_TXT); return; }
    circle(10, 231, 4, config_get("token", "")[0] ? C_OK : C_MUTED);
    if (!emu_booted()) snprintf(line, sizeof line, "Pas d'image ROM dans %s/", ROOT);
    else snprintf(line, sizeof line, "%s : %d", inet_ntoa(*(struct in_addr *)&ip), http_port());
    text(&font_body, 20, 224, line, C_TXT);
    if (emu_booted()) {
        char wait[32] = "";                            /* reports waiting for the PC, kept short */
        if (pending_count) snprintf(wait, sizeof wait, "↑%d · ", pending_count);
        if (vtodo) snprintf(wait + strlen(wait), sizeof wait - strlen(wait), "✓%d · ", vtodo);
        snprintf(line, sizeof line, "%s%.0f fps · %.0f %%%s", wait, host_fps, speed_pct, session_speed() ? "" : " · pause");
        text_r(&font_body, 314, 224, line, C_MUTED);
    }
}

/* ================= actions ================= */
static void set_int(const char *key, int v)
{
    char s[8];
    snprintf(s, sizeof s, "%d", v);
    config_set(key, s);
    if (!strcmp(key, "bug_lang_i")) config_set("bug_lang", lang_keys[v]);
    config_save();
    top_dirty = bot_dirty = 1;
}
static void cycle(const char *key, int n, int dflt) { set_int(key, (config_get_int(key, dflt) + 1) % n); }

/* circle pad right: anti-aliasing off (sharp pixels) / back on with the smoothing chosen in Options
   (aa_filter, sharp-bilinear by default) */
static void toggle_aa(void)
{
    char m[64];
    int f = config_get_int("filter", 2);
    if (f) { set_int("aa_filter", f); set_int("filter", 0); say("Anti-crénelage : off"); return; }
    f = config_get_int("aa_filter", 2);
    set_int("filter", f >= 1 && f <= 2 ? f : 2);
    snprintf(m, sizeof m, "Anti-crénelage : on (%s)", filter_names[config_get_int("filter", 2)]);
    say(m);
}

static void shot(void)
{
    char name[64], msg[96];
    if (!emu_booted()) return;
    if (session_shot(name, sizeof name)) say("Capture impossible");
    else { snprintf(msg, sizeof msg, "Capture shots/%s", name); say(msg); session_log("screenshot %s", name); }
}

static void quick_save(void)
{
    char err[120];
    if (!emu_booted()) return;
    if (session_state_save("quick", err, sizeof err)) say(err); else say("State « quick » sauvé");
}

static void boot_image(void)
{
    char img[200];
    const char *c = config_get("image", "TI89Titanium_OS.img");
    snprintf(img, sizeof img, "%s/%s", ROOT, c);
    emu_set_hw_protect(config_get_int("hw_protect", 1));
    if (emu_boot(img)) { say("Image ROM introuvable"); session_log("no image %s", img); return; }
    session_note_jump("a reset");
    session_log("booted %s (%s)", c, emu_calc_name());
    if (config_get_int("resume", 1)) {
        char err[120];
        if (!session_state_load("last", err, sizeof err)) say("Reprise du state « last »");
    }
}

static void pair_open(void)
{
    char code[8];
    session_random_hex(code, 4, 1);
    session_set_pair_code(code);
    panel = P_PAIR;
    config_set("pair_prompted", "1"); config_save();
    session_log("pairing open");
    bot_dirty = 1;
}

static void unpair(void)
{
    config_set("token", ""); config_set("gateway", ""); config_set("pc_name", ""); config_save();
    session_log("unpaired from the console");
    say("PC oublié");
}

/* ---- the bug-fix verification menu (verify.h) ---- */
static void verify_rescan(void)
{
    char keep[40];
    int i, x, y;
    snprintf(keep, sizeof keep, "%s", vsel >= 0 && vsel < nv ? vitems[vsel].id : "");
    for (i = 0; i < nv; i++) { free(vthumb[i]); free(vthumb_s[i]); vthumb[i] = vthumb_s[i] = NULL; }
    nv = verify_scan(vitems, MAXV);
    vtodo = 0; vsel = -1;
    for (i = 0; i < nv; i++) {
        char path[200];
        u32 n;
        u8 *b;
        if (!vitems[i].verdict[0]) vtodo++;
        if (keep[0] && !strcmp(keep, vitems[i].id)) vsel = i;
        snprintf(path, sizeof path, ROOT "/verify/%s/thumb.bin", vitems[i].id);
        b = slurp(path, &n);
        if (b && n == 8 + TH_W * TH_H * 2 && !memcmp(b, "T3TH", 4) && (b[4] | b[5] << 8) == TH_W && (b[6] | b[7] << 8) == TH_H
            && (vthumb[i] = malloc(TH_W * TH_H * 2)) && (vthumb_s[i] = malloc(TL_W * TL_H * 2))) {
            memcpy(vthumb[i], b + 8, TH_W * TH_H * 2);      /* RGB565 little-endian, as the framebuffer */
            for (y = 0; y < TL_H; y++)                       /* the list's 64x40: a box average */
                for (x = 0; x < TL_W; x++) {
                    int x0 = x * TH_W / TL_W, x1 = (x + 1) * TH_W / TL_W, y0 = y * TH_H / TL_H, y1 = (y + 1) * TH_H / TL_H;
                    int r = 0, g = 0, bl = 0, k = 0, u, w;
                    for (w = y0; w < y1; w++) for (u = x0; u < x1; u++, k++) {
                        u16 c = vthumb[i][w * TH_W + u];
                        r += c >> 11; g += (c >> 5) & 63; bl += c & 31;
                    }
                    vthumb_s[i][y * TL_W + x] = (u16)((r / k) << 11 | (g / k) << 5 | (bl / k));
                }
        }
        free(b);
    }
    if (vscroll > nv - 4) vscroll = nv > 4 ? nv - 4 : 0;
    bot_dirty = 1;
}

static void verify_detail(int i)
{
    vsel = i;
    snprintf(vlast, sizeof vlast, "%s", vitems[i].id);
    snprintf(vnote, sizeof vnote, "%s", vitems[i].note);
    bug_status[0] = 0; bug_status_err = 0;
    if (vscroll > i) vscroll = i;
    if (vscroll + 4 <= i) vscroll = i - 3;
    bot_dirty = 1;
}

/* Commandes > Vérifier correctifs: back on the bug looked at last, the game paused meanwhile */
static void verify_open(void)
{
    int i;
    if (panel || !emu_booted()) return;
    vsel = -1;
    verify_rescan();
    for (i = 0; i < nv; i++) if (vlast[0] && !strcmp(vlast, vitems[i].id)) verify_detail(i);
    bug_status[0] = 0; bug_status_err = 0;
    v_prev_speed = session_speed() ? session_speed() : 1;
    session_set_speed(0);
    panel = P_VERIFY;
    session_log("verification menu opened (%d bugs, %d to test)", nv, vtodo);
    bot_dirty = 1;
}

static void verify_close(void)
{
    if (recording) { MICU_StopSampling(); micExit(); recording = REC_NONE; }
    session_set_speed(v_prev_speed);
    panel = P_NONE;
    bot_dirty = 1;
}

static void verify_load_sel(void)
{
    char err[160];
    if (vsel < 0) return;
    if (verify_load(vitems[vsel].id, err, sizeof err)) { snprintf(bug_status, sizeof bug_status, "%s", err); bug_status_err = 1; return; }
    v_prev_speed = 1;                                   /* the game runs from there */
    verify_close();
    say("Teste, puis Commandes > Correctifs : OK / KO");
}

static void verify_mark(const char *verdict)
{
    const char *id = vitems[vsel].id;
    if (BUSY(JOB_TRANSCRIBE) && !strcmp(dict_bug, id)) {
        snprintf(bug_status, sizeof bug_status, "Dictée en cours : verdict possible dans quelques secondes"); bug_status_err = 0; return;
    }
    if (verify_set(id, verdict, vnote)) { snprintf(bug_status, sizeof bug_status, "Verdict non écrit sur la SD"); bug_status_err = 1; return; }
    *bug_kick() = 1;                                    /* to the PC with the pending reports */
    verify_rescan();
    count_pending();
    {   /* the toast, not the note field: the note stays visible */
        char m[64];
        snprintf(m, sizeof m, gateway()[0] ? "Verdict %s enregistré, envoi au PC" : "Verdict %s gardé sur SD (PC non appairé)",
                 !strcmp(verdict, "ok") ? "OK" : "KO");
        say(m);
    }
    bug_status[0] = 0; bug_status_err = 0;
}

/* a note typed or dictated after the verdict goes with it */
static void verify_resave_note(void)
{
    if (vsel >= 0 && vitems[vsel].verdict[0] && strcmp(vnote, vitems[vsel].note)) verify_mark(vitems[vsel].verdict);
}

/* api_host_verify: a set pushed by the PC (open: show it), or a verdict given through the API */
static void verify_changed(int open)
{
    char m[64];
    verify_rescan();
    count_pending();
    if (open && panel == P_NONE && nv) { vlast[0] = 0; verify_open(); }
    if (open) { snprintf(m, sizeof m, "Correctifs à vérifier : %d", vtodo); say(m); }
}

static void command(int i)
{
    char err[120];
    switch (i) {
    case 0: quick_save(); break;
    case 1: if (session_state_load("quick", err, sizeof err)) say(err); else say("State « quick » chargé"); break;
    case 2: shot(); break;
    case 3: bug_open(BUG_SNAPSHOT); break;
    case 4: verify_open(); break;
    case 5: session_set_speed(session_speed() ? 0 : 1); say(session_speed() ? "Reprise" : "Pause"); break;
    case 6: session_set_speed(session_speed() >= 4 || !session_speed() ? 1 : session_speed() * 2);
            snprintf(err, sizeof err, "Vitesse ×%d", session_speed()); say(err); break;
    case 7: boot_image(); say("Reset"); break;
    case 8: session_keys("HOME CLEAR CLEAR"); break;
    case 9: panel = P_LOG; bot_dirty = 1; break;
    case 10: quit = 1; break;
    case 11: hub_enter(); break;                        /* Cartes, Effets, Sprites, Scènes, À faire (studio_spr.inc) */
    }
}

static void file_action(int which)
{
    char path[200], err[160];
    if (fsel < 0 || fsel >= nfiles) return;
    snprintf(path, sizeof path, "%s/%s", ROOT, files[fsel]);
    if (which == 2) { remove(path); scan_files(); fsel = -1; say("Supprimé"); return; }
    if (strstr(files[fsel], ".t3s")) {
        if (t3s_load_file(path, err, sizeof err)) say(err);
        else { session_note_state(files[fsel]); say("State chargé"); session_log("state loaded: %s", files[fsel]); }
        return;
    }
    {
        static u8 *buf;
        u32 n;
        free(buf);
        if (!(buf = slurp(path, &n))) { say("Lecture impossible"); return; }
        session_note_jump("a link transfer");
        say("Envoi…");
        if (link_send(buf, n, which == 1 ? LINK_ARCHIVE_YES : LINK_ARCHIVE_KEEP, 1)) say(link_error());
        else { say("Envoyé"); session_log("sent %s from the SD", files[fsel]); }
    }
}

static int hit(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }

static void touch_annot(int x, int y, int down_edge)
{
    if (y < BUG_H) {
        if (!down_edge && !drawing) return;                 /* the touch that opened the panel, or slid off a button */
        if (down_edge) {                                    /* a new stroke drops the redo tail */
            int start = nshown ? strokes[nshown - 1].start + strokes[nshown - 1].count : 0;
            if (nshown >= MAXSTROKES || start >= MAXPTS) return;
            nstrokes = nshown; npts = start;
            strokes[nstrokes].start = npts; strokes[nstrokes].count = 0; strokes[nstrokes].clear = 0;
            nshown = ++nstrokes; drawing = 1;
        }
        if (npts < MAXPTS) {
            Stroke *k = &strokes[nstrokes - 1];
            if (!k->count || abs(pts[npts - 1][0] - x) + abs(pts[npts - 1][1] - y) >= 2) {
                pts[npts][0] = (short)x; pts[npts][1] = (short)y; npts++; k->count++;
                annot_rebuild();
            }
        }
    } else if (down_edge) {
        drawing = 0;
        if (hit(x, y, 32, 206, 34, 28)) { if (nshown) nshown--; annot_rebuild(); }
        else if (hit(x, y, 70, 206, 34, 28)) { if (nshown < nstrokes) nshown++; annot_rebuild(); }
        else if (hit(x, y, 108, 206, 62, 28) && nshown < MAXSTROKES) {
            int start = nshown ? strokes[nshown - 1].start + strokes[nshown - 1].count : 0;
            nstrokes = nshown; npts = start;
            strokes[nstrokes].start = npts; strokes[nstrokes].count = 0; strokes[nstrokes].clear = 1;
            nshown = ++nstrokes;
            annot_rebuild();
        } else if (hit(x, y, 174, 206, 70, 28)) {           /* cancel: back to the drawing at entry */
            npts = saved_npts; nstrokes = saved_nstrokes; nshown = saved_nshown;
            annot_rebuild();
            if (!annot_any()) { free(bug.annot); bug.annot = NULL; }
            panel = P_BUG;
        } else if (hit(x, y, 248, 206, 68, 28)) {
            annot_rebuild();
            if (!annot_any()) { free(bug.annot); bug.annot = NULL; }
            bug.shot = 1;
            session_log("screenshot annotated (%d strokes)", nshown);
            panel = P_BUG;
        }
    }
    bot_dirty = 1;
}

static void touch_verify(int x, int y)
{
    int k;
    if (recording) { mic_stop(); return; }
    if (vsel < 0) {
        if (hit(x, y, 262, 3, 54, 20)) verify_close();
        else if (hit(x, y, 292, 30, 24, 90)) { if (vscroll > 0) vscroll--; }
        else if (hit(x, y, 292, 124, 24, 90)) { if (vscroll + 4 < nv) vscroll++; }
        else if (x < 288 && y >= 30 && y < 30 + 4 * 47 && (y - 30) % 47 < 44 && (k = vscroll + (y - 30) / 47) < nv) verify_detail(k);
        return;
    }
    if (hit(x, y, 208, 3, 52, 20)) { vsel = -1; vlast[0] = 0; bug_status[0] = 0; }
    else if (hit(x, y, 264, 3, 52, 20)) verify_close();
    else if (hit(x, y, 284, 165, 32, 24)) mic_start(REC_NOTE);
    else if (hit(x, y, 4, 165, 280, 24)) { edit_field(vnote, sizeof vnote, "Ce que tu as constaté (optionnel)", 0); verify_resave_note(); }
    else if (hit(x, y, 4, 193, 118, 26)) verify_load_sel();
    else if (hit(x, y, 126, 193, 58, 26)) verify_mark("ok");
    else if (hit(x, y, 188, 193, 58, 26)) verify_mark("ko");
    else if (hit(x, y, 250, 193, 32, 26)) verify_detail((vsel + nv - 1) % nv);
    else if (hit(x, y, 284, 193, 32, 26)) verify_detail((vsel + 1) % nv);
}

/* the Studio's effect film (fxfilm.c, user 2026-12-16: "via l'émulateur qu'on a déjà codé sur
   3DS"): the Effets page asks it (studio_fx.inc st_fxl_ask, under emu_lock), the emulation thread
   makes it in place of the calculator -- saved first, put back after -- as fast as the core goes */
enum { FL_IDLE, FL_ASKED, FL_RUN, FL_DONE, FL_FAILED };
static struct {
    int state, rot, frames, pct, cancel;
    char plan[96], key[400], water[300], weather[300], err[96];
    FxFilm *film;
    u64 t0, ms, emulated;
} fl;
static FxPlan *fl_plan;
static FxJob *fl_job;
static u8 *fl_user, *fl_ready;                        /* the user's machine while filming; the map's battle */
static size_t fl_user_n;
static u32 fl_ready_n;
static char fl_ready_path[200];
static unsigned fl_ready_gen;                        /* its writes when it was read: the PC may send a newer one */

static void fl_end(int state, const char *why)
{
    char err[96];
    if (fl_job) { fxfilm_abort(fl_job); fl_job = NULL; }
    if (fl_plan) { fxfilm_plan_free(fl_plan); fl_plan = NULL; }
    if (fl_user) {                                   /* the user's calculator back */
        if (t3s_load(fl_user, fl_user_n, err, sizeof err)) session_log("fxfilm: the calculator not restored: %s", err);
        free(fl_user); fl_user = NULL;
        session_note_jump("the Studio's effect film");
    }
    if (why) snprintf(fl.err, sizeof fl.err, "%s", why);
    fl.ms = osGetTime() - fl.t0;
    fl.state = state;
}

/* the emulation thread, emu_lock held: 1 while a film takes the calculator */
static int fl_service(void)
{
    char err[96], path[200];
    unsigned gen;
    if (fl.state == FL_ASKED) {
        fl.t0 = osGetTime(); fl.err[0] = 0; fl.pct = 0;
        if (!emu_booted()) { fl_end(FL_FAILED, "no calculator"); return 0; }
        snprintf(path, sizeof path, ROOT "/%s", fl.plan);
        if (!(fl_plan = fxfilm_plan_load(path, err, sizeof err))) { fl_end(FL_FAILED, err); return 0; }
        snprintf(path, sizeof path, ROOT "/%s", fxfilm_plan_state(fl_plan));
        gen = api_fs_gen(fxfilm_plan_state(fl_plan));
        if (strcmp(path, fl_ready_path) || gen != fl_ready_gen) {   /* the map's battle, kept for its next choice */
            free(fl_ready); fl_ready_path[0] = 0;
            if (!(fl_ready = slurp(path, &fl_ready_n))) { fl_end(FL_FAILED, "no battle state"); return 0; }
            snprintf(fl_ready_path, sizeof fl_ready_path, "%s", path);
            fl_ready_gen = gen;
        }
        if (!(fl_user_n = t3s_save(&fl_user))) { fl_end(FL_FAILED, "the calculator not saved"); return 0; }
        if (t3s_load(fl_ready, fl_ready_n, err, sizeof err)) { fl_end(FL_FAILED, err); return 1; }
        if (!(fl_job = fxfilm_start(fl_plan, fl.rot, fl.water, fl.weather, fl.frames, err, sizeof err))) {
            fl_end(FL_FAILED, err); return 1;
        }
        fl.state = FL_RUN;
        return 1;
    }
    if (fl.state != FL_RUN) return 0;
    if (fl.cancel) { fl.cancel = 0; fl_end(FL_FAILED, "cancelled"); return 1; }
    {
        int r = fxfilm_step(fl_job, 2);
        fl.pct = fxfilm_progress(fl_job);
        if (!r) return 1;
        if (r < 0) { fl_end(FL_FAILED, fxfilm_error(fl_job)); return 1; }
        fl.emulated = fxfilm_emulated(fl_job);
        fl.film = fxfilm_take(fl_job); fl_job = NULL;
        fl_end(FL_DONE, NULL);
        session_log("fxfilm: %s in %llu ms, %llu emulated frames", fl.key, (unsigned long long)fl.ms,
                    (unsigned long long)fl.emulated);
    }
    return 1;
}

#include "studio_3ds.inc"
#include "studio_rep.inc"
#include "studio_efx.inc"
#include "studio_spr.inc"
#include "studio_scn.inc"

static void touch_panel(int x, int y, int down_edge)
{
    if (panel == P_ANNOT) { touch_annot(x, y, down_edge); return; }
    if (panel == P_STUDIO) { studio_touch(x, y, down_edge); return; }
    if (panel == P_EFX) { efx_touch(x, y, down_edge); return; }
    if (panel == P_SPR) { spr_touch(x, y, down_edge); return; }
    if (panel == P_HUB) { hub_touch(x, y, down_edge); return; }
    if (panel == P_SCN) { scn_touch(x, y, down_edge); return; }
    if (!down_edge) return;
    if (panel == P_VERIFY) touch_verify(x, y);
    else if (panel == P_BUG) {
        if (send_phase) return;                       /* writing / sending: the panel waits */
        if (recording) { mic_stop(); bot_dirty = 1; return; }
        if (hit(x, y, 161, 31, 155, 22) && bug.mode == BUG_SNAPSHOT) { timeline_start(); return; }
        if (hit(x, y, 4, 67, 160, 24)) edit_field(bug.title, sizeof bug.title, "Nom du bug", 0);
        else if (hit(x, y, 165, 67, 25, 24)) mic_start(REC_NAME);
        else if (hit(x, y, 4, 95, 186, 22)) bug.shot = !bug.shot;
        else if (hit(x, y, 196, 60, 120, 104)) {
            saved_npts = npts; saved_nstrokes = nstrokes; saved_nshown = nshown;
            if (!bug.annot) annot_rebuild();
            panel = P_ANNOT;
        } else if (hit(x, y, 4, 131, 160, 58)) edit_field(bug.desc, sizeof bug.desc, "Ce qui se passe, comment le refaire", 1);
        else if (hit(x, y, 165, 160, 25, 29)) mic_start(REC_DESC);
        else if (hit(x, y, 4, 196, 152, 28)) bug_submit();
        else if (hit(x, y, 164, 196, 152, 28)) { session_log("bug report cancelled"); bug_close(); }
    } else if (panel == P_PAIR) {
        if (hit(x, y, 4, 200, 100, 28)) pair_open();
        else if (hit(x, y, 110, 200, 100, 28)) unpair();
        else if (hit(x, y, 216, 200, 100, 28)) { session_set_pair_code(""); panel = P_NONE; }
    } else if (panel == P_LOG) {
        if (hit(x, y, 216, 200, 100, 28)) panel = P_NONE;
    }
    bot_dirty = 1;
}

static void touch(int x, int y, int down_edge)
{
    int i;
    if (panel) { touch_panel(x, y, down_edge); return; }
    if (y < 28) {
        if (down_edge) { tab = (x - 6) / 77; if (tab < 0) tab = 0; if (tab > 3) tab = 3; if (tab == 2) scan_files(); bot_dirty = 1; }
        return;
    }
    if (tab == 0) {
        if (touched_key >= 0) return;
        for (i = 0; i < NKEYS; i++) {
            const Key *k = &keyboard[i];
            if (hit(x, y, k->x, k->y, k->w, k->h)) { touched_key = i; bot_dirty = 1; break; }
        }
        return;
    }
    if (!down_edge) return;
    if (tab == 1) {
        i = (y - 31) / CMD_PITCH * 2 + (x >= 160);
        if (y >= 31 && i >= 0 && i < NCMDS) command(i);
    } else if (tab == 2) {
        if (y >= 196 && y < 220) {
            if (x < 102) file_action(0);
            else if (x < 210) file_action(1);
            else if (x < 260) file_action(2);
            else if (x < 289) { if (fscroll > 0) fscroll--; }
            else if (fscroll + 7 < nfiles) fscroll++;
        } else if (y >= 63 && y < 63 + 7 * 18) {
            int k = fscroll + (y - 63) / 18;
            if (k < nfiles) fsel = k;
        }
    } else if (tab == 3) {
        int n;
        const Opt *o = cat_opts(cat, &n);
        if (x < 98) { i = (y - 34) / 26; if (y >= 34 && i >= 0 && i < NCATS) cat = i; }
        else if (cat == 1) {
            if (hit(x, y, 104, 150, 210, 26)) pair_open();
            else if (hit(x, y, 104, 182, 210, 26)) unpair();
        } else {
            i = (y - 34) / 36;
            if (y >= 34 && i >= 0 && i < n) cycle(o[i].key, o[i].count, o[i].dflt);
        }
    }
    bot_dirty = 1;
}

/* ================= pad -> TI keys ================= */
typedef struct { u32 bit; const char *cfg, *dflt; } Map;
static const Map pad[] = {
    { KEY_A, "map_a", "2ND" }, { KEY_B, "map_b", "SHIFT" }, { KEY_X, "map_x", "DIAMOND" }, { KEY_Y, "map_y", "ALPHA" },
    { KEY_L, "map_l", "F1" }, { KEY_ZL, "map_zl", "F2" }, { KEY_ZR, "map_zr", "F4" }, { KEY_R, "map_r", "F5" },
    { KEY_START, "map_start", "CATALOG" }, { KEY_SELECT, "map_select", "MODE" },
    { KEY_DUP, NULL, "UP" }, { KEY_DDOWN, NULL, "DOWN" }, { KEY_DLEFT, NULL, "LEFT" }, { KEY_DRIGHT, NULL, "RIGHT" },   /* D-pad only: the circle pad holds the shortcuts */
};
static int held_now[128];

static void host_info(char *out, size_t n)
{
    u8 bat = 0;
    PTMU_GetBatteryLevel(&bat);
    snprintf(out, n, "\"host\": \"3ds\", \"fps\": %.1f, \"speed_pct\": %.0f, \"emu_ms\": %.1f, \"cpu_x\": %.2f, "
             "\"emu_core\": %d, \"ip\": \"%s\", \"battery\": %d, \"bugs_pending\": %d, \"panel\": %d, \"emulator_build\": \"%s\", "
             "\"verify_todo\": %d, \"verdicts_pending\": %d",
             host_fps, speed_pct, emu_ms, cpu_x, emu_core, inet_ntoa(*(struct in_addr *)&ip), bat, pending_count, panel, TI3DS_GIT,
             vtodo, verdict_count);
    { size_t k = strlen(out); if (k + 4 < n) { strcpy(out + k, ", "); audio_status(out + k + 2, n - k - 2); } }
}

/* the 68000 runs on its own core (core 2 on the New 3DS), paced on the clock. Between two frames
   it applies the held keys, then publishes the LCD: inputs still land between frames (replays
   stay exact). The main loop (screens, panels) never waits for a frame: it takes emu_lock only
   for one-off actions (shortcuts, taps, panels) and API requests. The API stays on the main
   thread: on the real console readdir() returned nothing from the core-2 thread (Azahar listed) */

static void emu_main(void *arg)
{
    u64 t0 = osGetTime(), done = 0;
    u8 applied[128] = { 0 };
    int i;
    (void)arg;
    while (emu_run) {
        u64 now = osGetTime(), due = (now - t0) * 60 / 1000, a = 0, t = 0;
        uint64_t f0 = 0, f1 = 0;
        int ran = 0;
        if (due > done + 12 || due + 1 < done) { t0 = now; done = 0; due = 0; }   /* a stall: no spiral */
        LightLock_Lock(&emu_lock);
        if (fl.state == FL_ASKED || fl.state == FL_RUN) {   /* a film: unpaced, the keys and the LCD left */
            fl_service();
            LightLock_Unlock(&emu_lock);
            svcSleepThread(200000);                     /* 0.2 ms: the main loop gets the lock */
            t0 = osGetTime(); done = 0;
            continue;
        }
        if (emu_booted())
            for (i = 0; i < 128; i++)
                if (held_shared[i] != applied[i]) { applied[i] = held_shared[i]; session_hold(i, applied[i]); }
        if (due >= done) {
            f0 = session_frames(); a = svcGetSystemTick();
            session_frame();                            /* paused: still runs the input queue */
            t = svcGetSystemTick() - a; f1 = session_frames();
            LightLock_Lock(&snap_lock);
            if (emu_booted()) emu_lcd(lcd_snap, &snap_levels);
            else { memset(lcd_snap, 0, sizeof lcd_snap); snap_levels = 1; }
            snap_seq++; emu_ticks += t; emu_calls++; emu_frames_in_sec += (int)(f1 - f0);
            LightLock_Unlock(&snap_lock);
            done++; ran = 1;
        }
        LightLock_Unlock(&emu_lock);
        if (!ran) svcSleepThread(1000000LL);           /* ahead: 1 ms naps */
    }
}

/* the same loop timed with the New 3DS boost off then on: ~3 at 804 MHz (L2 cache too), 1 without it */
static u64 spin(void)
{
    volatile u32 i;
    u64 t = svcGetSystemTick();
    for (i = 0; i < 2000000; i++) {}
    return svcGetSystemTick() - t;
}

int main(void)
{
    u32 *socbuf;
    u64 t_last = osGetTime(), t_retry = 0;
    int frames_in_sec = 0, was_rec = 0, locked;
    u64 seen_seq = 0;
    Thread emu_thread = NULL;
    {
        u64 slow;
        osSetSpeedupEnable(false); slow = spin();
        osSetSpeedupEnable(true); cpu_x = (float)slow / (float)spin();
    }
    gfxInitDefault();
    gfxSetScreenFormat(GFX_TOP, GSP_RGB565_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    ptmuInit();
    mkdir(ROOT, 0777);
    session_init(ROOT "/TI89Titanium_OS.img");
    session_set_root(ROOT);
    session_log("ti3ds %s started", TI3DS_GIT);
    api_host_info = host_info;
    api_host_verify = verify_changed;
    api_host_studio = spr_api;                  /* the Sprite Studio and the chooser, then studio_api */
    boot_image();
    scan_files();
    verify_rescan();
    count_pending();
    if (!config_get("token", "")[0] && !config_get_int("pair_prompted", 0)) pair_open();   /* first launch */
    LightLock_Init(&emu_lock); LightLock_Init(&snap_lock);
    emu_run = 1;
    {
        s32 prio = 0x30;
        bool n3ds = false;
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        APT_CheckNew3DS(&n3ds);
        if (n3ds && (emu_thread = threadCreate(emu_main, NULL, 64 * 1024, prio - 1, 2, false))) emu_core = 2;
        else {
            APT_SetAppCpuTimeLimit(80);
            if ((emu_thread = threadCreate(emu_main, NULL, 64 * 1024, prio - 1, 1, false))) emu_core = 1;
            else if ((emu_thread = threadCreate(emu_main, NULL, 64 * 1024, prio + 1, -2, false))) emu_core = 0;
        }
        session_log("emulation thread on core %d", emu_core);
        au_journal = config_get_int("journal", 1);
        audio_start(ROOT "/audio", prio - 4);
    }
    /* the API last, just before the loop (after the boot, the SD scan and the emulation thread): a request arriving while the image loads killed
       Azahar about one start in three (no guest exception logged); it still starts without an
       image, for ti-3ds image */
    socbuf = memalign(0x1000, 0x100000);
    if (!socbuf || socInit(socbuf, 0x100000)) { say("Wi-Fi : socInit a échoué"); toast_frames = 600; }
    else {
        ip = (u32)gethostid();
        if (http_start_thread(config_get_int("port", 8089))) { char m[80]; snprintf(m, sizeof m, "HTTP : %s", http_error()); say(m); toast_frames = 600; }
        else session_log("API on %s:%d", inet_ntoa(*(struct in_addr *)&ip), http_port());
    }
    while (aptMainLoop() && !quit) {
        u32 down, held, i;
        touchPosition tp;
        u16 *fb;
        audio_set(config_get_int("vol_music", 4), config_get_int("vol_sfx", 4),
                  recording || fl.state == FL_ASKED || fl.state == FL_RUN, !session_speed());
        hidScanInput();
        down = hidKeysDown(); held = hidKeysHeld();
        if (panel == P_STUDIO) {                   /* the Studio owns the buttons, the circle pad too */
            studio_keys(down, held);
            down &= ~(u32)(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
        } else if (panel == P_EFX) {               /* the Effects Studio too */
            efx_keys(down, held);
            down &= ~(u32)(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
            efx_tick();
        } else if (panel == P_SPR) {               /* the Sprite Studio too */
            spr_keys(down, held);
            down &= ~(u32)(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
            spr_tick();
        } else if (panel == P_HUB) {
            hub_keys(down);
            down &= ~(u32)(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
        } else if (panel == P_SCN) {               /* the Scene Studio too */
            scn_keys(down, held);
            down &= ~(u32)(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
            if (panel == P_SCN) scn_tick();
        }
        /* the calculator only for one-off actions: never wait for a frame on the plain path */
        locked = (down & (KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT | KEY_TOUCH)) || panel
                 || session_rec_autostopped();
        if (locked) LightLock_Lock(&emu_lock);
        /* circle pad: bug report (or stop the timeline), screenshot, scale, anti-aliasing on/off */
        if (down & KEY_CPAD_UP) {
            if (panel == P_BUG) { if (!send_phase) { session_log("bug report cancelled"); bug_close(); } }   /* up again: close */
            else if (session_recording()) bug_open(BUG_TIMELINE);
            else bug_open(BUG_SNAPSHOT);
        }
        if ((down & KEY_B) && panel == P_BUG && !recording && !send_phase) { session_log("bug report cancelled"); bug_close(); }
        else if ((down & KEY_B) && panel == P_VERIFY && !recording) {
            if (vsel >= 0) { vsel = -1; vlast[0] = 0; bug_status[0] = 0; bot_dirty = 1; } else verify_close();
        }
        if (down & KEY_CPAD_DOWN) shot();
        if (down & KEY_CPAD_LEFT) { cycle("scale", 3, 1); say(scale_names[config_get_int("scale", 1)]); }
        if (down & KEY_CPAD_RIGHT) toggle_aa();
        if (session_rec_autostopped() && panel == P_NONE) bug_open(BUG_TIMELINE);   /* timeline_max reached */
        /* pad and touch keyboard -> held TI keys (not while a panel owns the screen) */
        memset(held_now, 0, sizeof held_now);
        if (!panel)
            for (i = 0; i < sizeof pad / sizeof *pad; i++)
                if (held & pad[i].bit) {
                    int k = emu_key_by_name(pad[i].cfg ? config_get(pad[i].cfg, pad[i].dflt) : pad[i].dflt);
                    if (k >= 0 && k < 128) held_now[k] = 1;
                }
        if (held & KEY_TOUCH) {
            hidTouchRead(&tp);
            touch(tp.px, tp.py, (down & KEY_TOUCH) != 0);
            if (!panel && touched_key >= 0) {
                int k = emu_key_by_name(keyboard[touched_key].key);
                if (k >= 0 && k < 128) held_now[k] = 1;
            }
        } else {
            if (touched_key >= 0) { touched_key = -1; bot_dirty = 1; }
            drawing = 0;
        }
        if (locked) LightLock_Unlock(&emu_lock);
        for (i = 0; i < 128; i++) held_shared[i] = (u8)held_now[i];   /* applied by the emulation thread */
        if (http_pending()) { LightLock_Lock(&emu_lock); http_service(); LightLock_Unlock(&emu_lock); }
        mic_poll();
        job_poll();
        if (!BUSY(JOB_RETRY) && gateway()[0] && (*bug_kick() || ((pending_count || heavy_count || verdict_count) && osGetTime() - t_retry > retry_wait))) {
            t_retry = osGetTime(); *bug_kick() = 0;
            job_start(JOB_RETRY);                       /* reports made by the API, or still pending */
        }
        LightLock_Lock(&snap_lock);
        if (snap_seq != seen_seq) { memcpy(lcd_view, lcd_snap, sizeof lcd_view); view_levels = snap_levels; seen_seq = snap_seq; top_dirty = 1; }
        LightLock_Unlock(&snap_lock);
        if (session_recording() != was_rec) { was_rec = session_recording(); bot_dirty = 1; }
        if (was_rec && session_frames() % 30 == 0) bot_dirty = 1;
        if (recording && session_frames() % 15 == 0) bot_dirty = 1;
        if (top_dirty) { render_top(); top_dirty = 0; }
        if (toast_frames > 0 && --toast_frames == 0) bot_dirty = 1;
        if (panel == P_LOG && frames_in_sec % 30 == 0) bot_dirty = 1;
        if ((panel == P_BUG || panel == P_VERIFY || panel == P_STUDIO) && BUSY(JOB_TRANSCRIBE) && frames_in_sec % 30 == 0) bot_dirty = 1;
        if (panel == P_BUG && send_phase && frames_in_sec % 4 == 0) bot_dirty = 1;   /* the spinner turns */
        if (bot_dirty) { target(bot_img, BOT_W); draw_bottom(); bot_dirty = 0; }
        fb = (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
        if (panel == P_STUDIO) {
            if (st_dirty_top) { studio_draw_top(); st_dirty_top = 0; }
            memcpy(fb, studio_top, sizeof studio_top);
        } else if (panel == P_EFX) {
            if (efx_dirty_top) { efx_draw_top(); efx_dirty_top = 0; }
            memcpy(fb, studio_top, sizeof studio_top);
        } else if (panel == P_SPR) {
            if (spr_dirty_top) { spr_draw_top(); spr_dirty_top = 0; }
            memcpy(fb, studio_top, sizeof studio_top);
        } else if (panel == P_SCN) {
            if (scn_dirty_top) { scn_draw_top(); scn_dirty_top = 0; }
            memcpy(fb, studio_top, sizeof studio_top);
        } else memcpy(fb, top_img, sizeof top_img);
        if (session_recording() && !session_rec_autostopped()) rec_badge(fb);
        else if (panel == P_BUG || panel == P_ANNOT) pause_banner(fb, "Pause · rapport de bug en cours (B : annuler)");
        else if (panel == P_VERIFY) pause_banner(fb, "Pause · vérification des correctifs (B : fermer)");
        memcpy(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), bot_img, sizeof bot_img);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
        frames_in_sec++;
        if (osGetTime() - t_last >= 1000) {
            u64 now = osGetTime();
            host_fps = frames_in_sec * 1000.0f / (float)(now - t_last);
            LightLock_Lock(&snap_lock);
            speed_pct = emu_frames_in_sec * 100000.0f / 60.0f / (float)(now - t_last);
            emu_ms = emu_calls ? (float)emu_ticks * 1000.0f / SYSCLOCK_ARM11 / (float)emu_calls : 0;
            emu_ticks = emu_calls = 0; emu_frames_in_sec = 0;
            LightLock_Unlock(&snap_lock);
            frames_in_sec = 0; t_last = now;
            if (config_get_int("show_fps", 1) && !panel) bot_dirty = 1;
        }
    }
    /* every step in the SD journal: the real console hung on "Vous allez quitter le logiciel"
       (Azahar quit cleanly); the last line written says where */
    session_log("exit: main loop left (%s)", quit ? "Quitter" : "HOME / close");
    emu_run = 0;
    if (emu_thread) {
        int r = (int)threadJoin(emu_thread, 3000000000ULL);
        session_log("exit: emulation thread %s", r ? "still running" : "joined");
        if (!r) threadFree(emu_thread);
    }
    if (emu_booted() && config_get_int("resume", 1)) { char err[80]; session_state_save("last", err, sizeof err); }
    {   /* threads blocked in a socket can make socExit() hang: stop the microphone, cut the
           connections, give each worker 2 s, then the network */
        int k;
        if (recording) { MICU_StopSampling(); micExit(); recording = REC_NONE; session_log("exit: microphone off"); }
        quitting = 1; bulk_yield = 1;             /* every request and the resend stop at once */
        http_abort_all();
        for (k = 1; k < JOB_KINDS; k++)
            if (BUSY(k)) {
                int r = (int)threadJoin(jobs[k].th, 2000000000ULL);
                session_log("exit: job %d %s", k, r ? "still running" : "joined");
                if (!r) { threadFree(jobs[k].th); jobs[k].kind = JOB_NONE; }
            }
    }
    audio_stop();
    session_log("exit: API %s", http_stop() ? "stopped" : "thread still running");
    socExit();
    session_log("exit: network closed");
    osSetSpeedupEnable(false);                    /* the console back to its own clock */
    ptmuExit();
    gfxExit();
    session_log("exit: done, back to the system");
    return 0;
}
