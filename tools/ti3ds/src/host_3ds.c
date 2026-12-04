/* ti3ds 3DS host: the TI-89 Titanium LCD on the top screen, a touch keyboard and the menus on
   the bottom one, the pad mapped to TI keys, the C-stick to emulator shortcuts, and the HTTP
   control API on the Wi-Fi (http.c / api.c, the same as the PC host). */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <dirent.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include "emu.h"
#include "link.h"
#include "state.h"
#include "session.h"
#include "http.h"

#define ROOT "sdmc:/ti89"
#define TOP_W 400
#define BOT_W 320
#define SCR_H 240
#define RGB(r, g, b) ((u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

extern void (*api_host_info)(char *out, size_t n);
static u16 top_img[TOP_W * SCR_H], bot_img[BOT_W * SCR_H];   /* framebuffer layout (rotated) */
static int top_dirty = 1, bot_dirty = 1;
static char toast[64];
static int toast_frames;
static float host_fps = 60, speed_pct = 100;
static u32 ip;
static int quit;

static void say(const char *msg) { snprintf(toast, sizeof toast, "%s", msg); toast_frames = 120; bot_dirty = 1; }

/* ---------------- top screen: the LCD, scaled and filtered ---------------- */
static const char *scale_names[] = { "x2", "x2.4", "plein" };
static const char *filter_names[] = { "net", "lissé", "sharp" };
static const char *palette_names[] = { "LCD", "gris", "contraste" };
static int lut_x0[TOP_W], lut_wx[TOP_W], lut_y0[SCR_H], lut_wy[SCR_H];
static int out_x, out_y, out_w, out_h, lut_key = -1;
static u16 pal[256];
static uint8_t inten[EMU_LCD_W * EMU_LCD_H], lcd_lv[EMU_LCD_W * EMU_LCD_H];

/* source coordinate of output pixel i (fixed point 8 bits) for out pixels over in, with an
   optional integer prescale (sharp bilinear = bilinear over a k-times nearest upscaled image) */
static void axis(int *i0, int *w, int out, int in, int filter)
{
    int i;
    for (i = 0; i < out; i++) {
        if (filter == 0) { i0[i] = i * in / out; w[i] = 0; continue; }
        int k = filter == 2 ? (out / in > 1 ? out / in : 1) : 1;     /* prescale */
        int big = in * k;
        int pos = ((2 * i + 1) * big * 256 / out - 256) / 2;          /* prescaled coordinate * 256 */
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
    int i, wr = 0xCF, wg = 0xE0, wb = 0xCE, br = 0x22, bg = 0x2E, bb = 0x31;   /* TiEmu's LCD skin */
    if (which == 1) { wr = wg = wb = 0xF0; br = bg = bb = 0x10; }
    if (which == 2) { wr = wg = wb = 0xFF; br = bg = bb = 0x00; }
    for (i = 0; i < 256; i++)
        pal[i] = RGB(br + (wr - br) * i / 255, bg + (wg - bg) * i / 255, bb + (wb - bb) * i / 255);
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
        static int last_levels = -1, last_key = -1, last_ghost = -1, last_pal = -1;
        if (!emu_booted()) memset(lcd_lv, 0, sizeof lcd_lv), levels = 1;
        else emu_lcd(lcd_lv, &levels);
        if (levels == last_levels && key == last_key && ghost == last_ghost && last_palette == last_pal
            && !memcmp(last, lcd_lv, sizeof last) && !ghost) return;
        memcpy(last, lcd_lv, sizeof last);
        last_levels = levels; last_key = key; last_ghost = ghost; last_pal = last_palette;
    }
    for (x = 0; x < EMU_LCD_W * EMU_LCD_H; x++) {
        int v = 255 - lcd_lv[x] * 255 / levels;
        if (ghost) v = (v + prev[x]) >> 1;
        prev[x] = (uint8_t)v;
        inten[x] = (uint8_t)v;
    }
    bgc = RGB(24, 24, 28);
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

/* ---------------- bottom screen: text, keyboard, menus ---------------- */
static u8 *font;
static void px(int x, int y, u16 c) { if (x >= 0 && x < BOT_W && y >= 0 && y < SCR_H) bot_img[x * SCR_H + (SCR_H - 1 - y)] = c; }
static void fill(int x, int y, int w, int h, u16 c)
{
    int i, j;
    for (i = x; i < x + w; i++) for (j = y; j < y + h; j++) px(i, j, c);
}
static void frame_rect(int x, int y, int w, int h, u16 c)
{
    fill(x, y, w, 1, c); fill(x, y + h - 1, w, 1, c); fill(x, y, 1, h, c); fill(x + w - 1, y, 1, h, c);
}
/* UTF-8 accents to the console font's CP437 codes */
static int glyph(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    if (p[0] == 0xC3) {
        *s += 2;
        switch (p[1]) {
        case 0xA9: return 0x82; case 0xA8: return 0x8A; case 0xAA: return 0x88; case 0xA0: return 0x85;
        case 0xA7: return 0x87; case 0xB4: return 0x93; case 0xBB: return 0x96; case 0x89: return 0x90;
        default: return '?';
        }
    }
    if (p[0] == 0xE2 && p[1] == 0x86) { *s += 3; return p[2] == 0x90 ? 0x1B : p[2] == 0x91 ? 0x18 : p[2] == 0x92 ? 0x1A : 0x19; }
    if (p[0] == 0xE2 && p[1] == 0x97 && p[2] == 0x86) { *s += 3; return 0x04; }   /* ◆ */
    (*s)++;
    return p[0];
}
static int text_w(const char *s) { int n = 0; while (*s) { glyph(&s); n++; } return n * 8; }
static void text(int x, int y, const char *s, u16 c)
{
    while (*s) {
        const u8 *g = font + 8 * glyph(&s);
        int i, j;
        for (j = 0; j < 8; j++) for (i = 0; i < 8; i++) if (g[j] & (0x80 >> i)) px(x + i, y + j, c);
        x += 8;
    }
}
static void text_c(int x, int y, int w, const char *s, u16 c) { text(x + (w - text_w(s)) / 2, y, s, c); }

#define C_BG RGB(26, 28, 34)
#define C_PANEL RGB(40, 44, 54)
#define C_KEY RGB(64, 68, 80)
#define C_KEYHI RGB(96, 140, 220)
#define C_TXT RGB(235, 235, 240)
#define C_DIM RGB(150, 155, 165)
#define C_2ND RGB(230, 190, 60)
#define C_ALPHA RGB(120, 170, 240)
#define C_TAB RGB(80, 130, 220)

typedef struct { int x, y, w, h; const char *label; const char *key; u16 color; } Btn;
static const char *tabs[] = { "Clavier", "Commandes", "Fichiers", "Options" };
static int tab;

/* the TI-89 Titanium keys, by rows (D-pad and circle pad are the arrows) */
static const Btn keyboard[] = {
    { 2, 22, 38, 18, "F1", "F1", 0 }, { 42, 22, 38, 18, "F2", "F2", 0 }, { 82, 22, 38, 18, "F3", "F3", 0 },
    { 122, 22, 38, 18, "F4", "F4", 0 }, { 162, 22, 38, 18, "F5", "F5", 0 },
    { 230, 22, 28, 18, "↑", "UP", 0 }, { 200, 42, 28, 18, "←", "LEFT", 0 }, { 260, 42, 28, 18, "→", "RIGHT", 0 },
    { 230, 62, 28, 18, "↓", "DOWN", 0 }, { 290, 22, 28, 38, "ON", "ON", 0 },
    { 2, 44, 38, 18, "2nd", "2ND", 1 }, { 42, 44, 38, 18, "◆", "DIAMOND", 0 }, { 82, 44, 38, 18, "shift", "SHIFT", 0 },
    { 122, 44, 38, 18, "ESC", "ESC", 0 },
    { 2, 66, 38, 18, "alpha", "ALPHA", 2 }, { 42, 66, 38, 18, "APPS", "APPS", 0 }, { 82, 66, 38, 18, "HOME", "HOME", 0 },
    { 122, 66, 38, 18, "MODE", "MODE", 0 }, { 162, 66, 36, 18, "CATLG", "CATALOG", 0 },
    { 262, 66, 26, 18, "DEL", "DEL", 0 }, { 290, 66, 28, 18, "CLR", "CLEAR", 0 },
    { 2, 88, 38, 18, "X", "X", 0 }, { 42, 88, 38, 18, "Y", "Y", 0 }, { 82, 88, 38, 18, "Z", "Z", 0 },
    { 122, 88, 38, 18, "T", "T", 0 }, { 162, 88, 38, 18, "^", "^", 0 },
    { 2, 110, 38, 18, "=", "=", 0 }, { 42, 110, 38, 18, "(", "(", 0 }, { 82, 110, 38, 18, ")", ")", 0 },
    { 122, 110, 38, 18, ",", ",", 0 }, { 162, 110, 38, 18, "/", "/", 0 },
    { 2, 132, 38, 18, "|", "|", 0 }, { 2, 154, 38, 18, "EE", "EE", 0 }, { 2, 176, 38, 18, "STO", "STO", 0 },
    { 2, 198, 38, 18, "th", "THETA", 0 },
    { 210, 88, 34, 30, "7", "7", 0 }, { 246, 88, 34, 30, "8", "8", 0 }, { 282, 88, 34, 30, "9", "9", 0 },
    { 210, 120, 34, 30, "4", "4", 0 }, { 246, 120, 34, 30, "5", "5", 0 }, { 282, 120, 34, 30, "6", "6", 0 },
    { 210, 152, 34, 30, "1", "1", 0 }, { 246, 152, 34, 30, "2", "2", 0 }, { 282, 152, 34, 30, "3", "3", 0 },
    { 210, 184, 34, 30, "0", "0", 0 }, { 246, 184, 34, 30, ".", ".", 0 }, { 282, 184, 34, 30, "(-)", "(-)", 0 },
    { 162, 132, 44, 18, "*", "*", 0 }, { 162, 154, 44, 18, "-", "-", 0 }, { 162, 176, 44, 18, "+", "+", 0 },
    { 42, 132, 36, 18, "SIN", "SIN", 0 }, { 80, 132, 36, 18, "COS", "COS", 0 }, { 118, 132, 40, 18, "TAN", "TAN", 0 },
    { 42, 154, 56, 18, "LN", "LN", 0 }, { 100, 154, 58, 18, "SPACE", "SPACE", 0 },
    { 42, 176, 116, 18, "ESC", "ESC", 0 },
    { 42, 198, 116, 18, "ENTER", "ENTER", 0 }, { 162, 198, 44, 18, "HAND", "HAND", 0 },
};
#define NKEYS ((int)(sizeof keyboard / sizeof *keyboard))

static int touched_key = -1;          /* keyboard[] index held by the stylus */

/* files tab */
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
                /* builds/<version>/ folders: list their files */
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

typedef struct { const char *label, *key; int count; const char *const *names; } Opt;
static const char *onoff[] = { "non", "oui" };
static const Opt options[] = {
    { "Échelle", "scale", 3, scale_names }, { "Filtre (anti-crénelage)", "filter", 3, filter_names },
    { "Palette", "palette", 3, palette_names }, { "Rémanence LCD", "ghost", 2, onoff },
    { "Afficher FPS / vitesse", "show_fps", 2, onoff }, { "Reprise au lancement", "resume", 2, onoff },
    { "Protection HW (redémarrage)", "hw_protect", 2, onoff },
};
#define NOPTS ((int)(sizeof options / sizeof *options))
static int opt_default(const char *key)
{
    if (!strcmp(key, "scale")) return 1;
    if (!strcmp(key, "filter")) return 2;
    if (!strcmp(key, "show_fps") || !strcmp(key, "resume") || !strcmp(key, "hw_protect")) return 1;
    return 0;
}

static const char *commands[] = {
    "Sauver (rapide)", "Charger (rapide)", "Capture d'écran", "Pause / reprendre",
    "Vitesse x1/x2/x4", "Reset calculatrice", "HOME + CLEAR", "Quitter",
};
#define NCMDS 8

static void draw_bottom(void)
{
    int i;
    char line[96];
    fill(0, 0, BOT_W, SCR_H, C_BG);
    for (i = 0; i < 4; i++) {                                     /* tabs */
        fill(i * 80 + 1, 1, 78, 16, i == tab ? C_TAB : C_PANEL);
        text_c(i * 80 + 1, 5, 78, tabs[i], C_TXT);
    }
    if (tab == 0) {
        for (i = 0; i < NKEYS; i++) {
            const Btn *b = &keyboard[i];
            if (!b->key) continue;
            fill(b->x, b->y, b->w, b->h, i == touched_key ? C_KEYHI : C_KEY);
            text_c(b->x, b->y + (b->h - 8) / 2, b->w, b->label, b->color == 1 ? C_2ND : b->color == 2 ? C_ALPHA : C_TXT);
        }
    } else if (tab == 1) {
        for (i = 0; i < NCMDS; i++) {
            int x = 4 + (i % 2) * 158, y = 24 + (i / 2) * 44;
            fill(x, y, 154, 38, C_KEY);
            text_c(x, y + 15, 154, commands[i], C_TXT);
        }
    } else if (tab == 2) {
        text(4, 22, "states/ et builds/ (sdmc:/ti89)", C_DIM);
        for (i = 0; i < 9 && fscroll + i < nfiles; i++) {
            int k = fscroll + i;
            fill(2, 34 + i * 18, 316, 16, k == fsel ? C_KEYHI : C_PANEL);
            snprintf(line, sizeof line, "%.38s", files[k]);
            text(6, 38 + i * 18, line, C_TXT);
        }
        if (!nfiles) text(6, 40, "(vide: pousse des fichiers depuis le PC)", C_DIM);
        {
            const char *b[] = { "Charger/Env.", "Env. archivé", "Suppr.", "\x1e", "\x1f" };
            int bx[] = { 2, 112, 206, 266, 294 }, bw[] = { 108, 92, 58, 26, 24 };
            for (i = 0; i < 5; i++) { fill(bx[i], 198, bw[i], 22, C_KEY); text_c(bx[i], 205, bw[i], b[i], C_TXT); }
        }
    } else {
        for (i = 0; i < NOPTS; i++) {
            int v = config_get_int(options[i].key, opt_default(options[i].key));
            if (v < 0 || v >= options[i].count) v = 0;
            fill(2, 22 + i * 24, 316, 22, C_PANEL);
            text(8, 29 + i * 24, options[i].label, C_TXT);
            text(316 - 8 - text_w(options[i].names[v]), 29 + i * 24, options[i].names[v], C_2ND);
        }
        text(4, 196, "A=2nd B=shift X=◆ Y=alpha L=F1 ZL=F2", C_DIM);
        text(4, 206, "ZR=F4 R=F5 START=CATALOG SELECT=MODE", C_DIM);
    }
    /* status line */
    fill(0, 224, BOT_W, 16, C_PANEL);
    if (toast_frames > 0) snprintf(line, sizeof line, "%s", toast);
    else if (!emu_booted()) snprintf(line, sizeof line, "Pas d'image ROM: %s/  %s:%d", ROOT, inet_ntoa(*(struct in_addr *)&ip), http_port());
    else snprintf(line, sizeof line, "%s:%d %3.0ffps %3.0f%%%s", inet_ntoa(*(struct in_addr *)&ip), http_port(),
                  host_fps, speed_pct, session_speed() ? "" : " PAUSE");
    text(4, 228, line, C_TXT);
}

/* ---------------- actions ---------------- */
static void cycle(const char *key, int n)
{
    char v[8];
    snprintf(v, sizeof v, "%d", (config_get_int(key, opt_default(key)) + 1) % n);
    config_set(key, v); config_save();
    top_dirty = bot_dirty = 1;
}

static void shot(void)
{
    char name[64], msg[80];
    if (!emu_booted()) return;
    if (session_shot(name, sizeof name)) say("Capture impossible");
    else { snprintf(msg, sizeof msg, "Capture shots/%s", name); say(msg); }
}

static void quick_save(void)
{
    char err[120];
    if (!emu_booted()) return;
    if (session_state_save("quick", err, sizeof err)) say(err); else say("State 'quick' sauvé");
}

static void boot_image(void)
{
    char img[200];
    const char *c = config_get("image", "TI89Titanium_OS.img");
    snprintf(img, sizeof img, "%s/%s", ROOT, c);
    emu_set_hw_protect(config_get_int("hw_protect", 1));
    if (emu_boot(img)) { say("Image ROM introuvable"); return; }
    if (config_get_int("resume", 1)) {
        char err[120];
        if (!session_state_load("last", err, sizeof err)) say("Reprise du state 'last'");
    }
}

static void command(int i)
{
    char err[120];
    switch (i) {
    case 0: quick_save(); break;
    case 1: if (session_state_load("quick", err, sizeof err)) say(err); else say("State 'quick' chargé"); break;
    case 2: shot(); break;
    case 3: session_set_speed(session_speed() ? 0 : 1); say(session_speed() ? "Reprise" : "Pause"); break;
    case 4: session_set_speed(session_speed() >= 4 || !session_speed() ? 1 : session_speed() * 2);
            snprintf(err, sizeof err, "Vitesse x%d", session_speed()); say(err); break;
    case 5: boot_image(); say("Reset"); break;
    case 6: session_keys("HOME CLEAR CLEAR"); break;
    case 7: quit = 1; break;
    }
}

static void file_action(int which)
{
    char path[200], err[160];
    if (fsel < 0 || fsel >= nfiles) return;
    snprintf(path, sizeof path, "%s/%s", ROOT, files[fsel]);
    if (which == 2) { remove(path); scan_files(); fsel = -1; say("Supprimé"); return; }
    if (strstr(files[fsel], ".t3s")) {
        if (t3s_load_file(path, err, sizeof err)) say(err); else { session_note_state(files[fsel]); say("State chargé"); }
        return;
    }
    {
        FILE *f = fopen(path, "rb");
        static uint8_t *buf;
        long n;
        if (!f) { say("Lecture impossible"); return; }
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        free(buf); buf = malloc((size_t)n);
        fread(buf, 1, (size_t)n, f); fclose(f);
        say("Envoi...");
        if (link_send(buf, (size_t)n, which == 1 ? LINK_ARCHIVE_YES : LINK_ARCHIVE_KEEP, 1)) say(link_error());
        else say("Envoyé");
    }
}

static void touch(int x, int y, int down_edge)
{
    int i;
    if (y < 18) { if (down_edge) { tab = x / 80; if (tab == 2) scan_files(); bot_dirty = 1; } return; }
    if (tab == 0) {
        if (touched_key >= 0) return;
        for (i = 0; i < NKEYS; i++) {
            const Btn *b = &keyboard[i];
            if (b->key && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) { touched_key = i; bot_dirty = 1; break; }
        }
        return;
    }
    if (!down_edge) return;
    if (tab == 1) {
        i = (y - 24) / 44 * 2 + (x >= 160);
        if (y >= 24 && i >= 0 && i < NCMDS) command(i);
    } else if (tab == 2) {
        if (y >= 198 && y < 220) {
            if (x < 110) file_action(0);
            else if (x < 204) file_action(1);
            else if (x < 264) file_action(2);
            else if (x < 292) { if (fscroll > 0) fscroll--; }
            else if (fscroll + 9 < nfiles) fscroll++;
        } else if (y >= 34 && y < 34 + 9 * 18) {
            int k = fscroll + (y - 34) / 18;
            if (k < nfiles) fsel = k;
        }
    } else if (tab == 3) {
        i = (y - 22) / 24;
        if (y >= 22 && i >= 0 && i < NOPTS) cycle(options[i].key, options[i].count);
    }
    bot_dirty = 1;
}

/* ---------------- pad -> TI keys ---------------- */
typedef struct { u32 bit; const char *cfg, *dflt; } Map;
static const Map pad[] = {
    { KEY_A, "map_a", "2ND" }, { KEY_B, "map_b", "SHIFT" }, { KEY_X, "map_x", "DIAMOND" }, { KEY_Y, "map_y", "ALPHA" },
    { KEY_L, "map_l", "F1" }, { KEY_ZL, "map_zl", "F2" }, { KEY_ZR, "map_zr", "F4" }, { KEY_R, "map_r", "F5" },
    { KEY_START, "map_start", "CATALOG" }, { KEY_SELECT, "map_select", "MODE" },
    { KEY_UP, NULL, "UP" }, { KEY_DOWN, NULL, "DOWN" }, { KEY_LEFT, NULL, "LEFT" }, { KEY_RIGHT, NULL, "RIGHT" },
};
static int held_now[128], held_prev[128];

static void host_info(char *out, size_t n)
{
    u8 bat = 0;
    PTMU_GetBatteryLevel(&bat);
    snprintf(out, n, "\"host\": \"3ds\", \"fps\": %.1f, \"speed_pct\": %.0f, \"ip\": \"%s\", \"battery\": %d",
             host_fps, speed_pct, inet_ntoa(*(struct in_addr *)&ip), bat);
}

int main(void)
{
    u32 *socbuf;
    u64 t_last = osGetTime();
    int frames_in_sec = 0, emu_frames_in_sec = 0;
    osSetSpeedupEnable(true);
    gfxInitDefault();
    gfxSetScreenFormat(GFX_TOP, GSP_RGB565_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    ptmuInit();
    font = consoleGetDefault()->font.gfx;
    mkdir(ROOT, 0777);
    session_set_root(ROOT);
    session_init(ROOT "/TI89Titanium_OS.img");
    session_set_root(ROOT);
    socbuf = memalign(0x1000, 0x100000);
    if (!socbuf || socInit(socbuf, 0x100000)) { say("Wi-Fi: socInit a échoué"); toast_frames = 600; }
    else {
        ip = (u32)gethostid();
        if (http_start_thread(config_get_int("port", 8089))) { char m[80]; snprintf(m, sizeof m, "HTTP: %s", http_error()); say(m); toast_frames = 600; }
    }
    api_host_info = host_info;
    boot_image();
    scan_files();
    while (aptMainLoop() && !quit) {
        u32 down, held, i;
        touchPosition tp;
        hidScanInput();
        down = hidKeysDown(); held = hidKeysHeld();
        /* C-stick: emulator shortcuts */
        if (down & KEY_CSTICK_UP) shot();
        if (down & KEY_CSTICK_DOWN) quick_save();
        if (down & KEY_CSTICK_LEFT) { cycle("scale", 3); say(scale_names[config_get_int("scale", 1)]); }
        if (down & KEY_CSTICK_RIGHT) { cycle("filter", 3); say(filter_names[config_get_int("filter", 2)]); }
        /* pad and touch keyboard -> held TI keys, only changes reach the emulator */
        memset(held_now, 0, sizeof held_now);
        for (i = 0; i < sizeof pad / sizeof *pad; i++)
            if (held & pad[i].bit) {
                int k = emu_key_by_name(pad[i].cfg ? config_get(pad[i].cfg, pad[i].dflt) : pad[i].dflt);
                if (k >= 0 && k < 128) held_now[k] = 1;
            }
        if (held & KEY_TOUCH) {
            hidTouchRead(&tp);
            touch(tp.px, tp.py, (down & KEY_TOUCH) != 0);
            if (touched_key >= 0) {
                int k = emu_key_by_name(keyboard[touched_key].key);
                if (k >= 0 && k < 128) held_now[k] = 1;
            }
        } else if (touched_key >= 0) { touched_key = -1; bot_dirty = 1; }
        if (emu_booted())
            for (i = 0; i < 128; i++) if (held_now[i] != held_prev[i]) session_hold((int)i, held_now[i]);
        memcpy(held_prev, held_now, sizeof held_prev);

        http_service();
        if (emu_booted()) {
            uint64_t f0 = session_frames();
            session_frame();
            emu_frames_in_sec += (int)(session_frames() - f0);
            top_dirty = 1;
        }
        if (top_dirty) { render_top(); top_dirty = 0; }
        if (toast_frames > 0 && --toast_frames == 0) bot_dirty = 1;
        if (bot_dirty) { draw_bottom(); bot_dirty = 0; }
        memcpy(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), top_img, sizeof top_img);
        memcpy(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), bot_img, sizeof bot_img);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
        frames_in_sec++;
        if (osGetTime() - t_last >= 1000) {
            u64 now = osGetTime();
            host_fps = frames_in_sec * 1000.0f / (float)(now - t_last);
            speed_pct = emu_frames_in_sec * 100000.0f / 60.0f / (float)(now - t_last);
            frames_in_sec = emu_frames_in_sec = 0; t_last = now;
            if (config_get_int("show_fps", 1)) bot_dirty = 1;
        }
    }
    if (emu_booted() && config_get_int("resume", 1)) { char err[80]; session_state_save("last", err, sizeof err); }
    http_stop();
    socExit();
    ptmuExit();
    gfxExit();
    return 0;
}
