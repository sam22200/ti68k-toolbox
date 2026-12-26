/* ti3ds session: input queue, frame stepping, pictures, configuration and named states. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <time.h>
#include "emu.h"
#include "link.h"
#include "monitor.h"
#include "audio.h"
#include "cycles.h"
#include "png.h"
#include "state.h"
#include "session.h"

int ti68k_kbd_push_chars(const char *chars);

static char root[256] = "ti3ds-data", image[256], last_state[64];
static int speed = 1;
static uint64_t frames;

/* ---- input queue ---- */
enum { EV_DOWN, EV_UP, EV_WAIT, EV_TEXT, EV_TEXT_WAIT };
typedef struct { int kind, arg; char *text; } Ev;
#define QMAX 4096
static Ev q[QMAX];
static int qhead, qtail;

static void push(int kind, int arg, const char *text)
{
    int next = (qtail + 1) % QMAX;
    if (next == qhead) return;                          /* full: drop */
    q[qtail].kind = kind; q[qtail].arg = arg; q[qtail].text = text ? strdup(text) : NULL;
    qtail = next;
}

/* ---- input recording (pre-roll and timeline): every input applied, by emulated frame ---- */
typedef struct { uint8_t *st; size_t len; uint64_t frame; } Cp;
static Cp cp_old, cp_new, rec_cp;
static char *pre_log, *rec_log;
static size_t pre_len, pre_cap, rec_len, rec_cap;
static int rec_on, rec_broken, rec_auto;
static uint8_t *auto_st; static size_t auto_len; static char *auto_inputs; static int auto_broken;
#define CP_EVERY (60 * 10)

static void append(char **b, size_t *len, size_t *cap, const char *line)
{
    size_t n = strlen(line);
    if (*len + n + 1 > *cap) { *cap = (*len + n + 1) * 2 + 4096; *b = realloc(*b, *cap); }
    memcpy(*b + *len, line, n + 1); *len += n;
}

static void ev(const char *kind, const char *arg)
{
    char line[300];
    if (cp_new.st) {
        snprintf(line, sizeof line, "%llu %s %s\n", (unsigned long long)frames, kind, arg);
        append(&pre_log, &pre_len, &pre_cap, line);
    }
    if (rec_on) {
        snprintf(line, sizeof line, "%llu %s %s\n", (unsigned long long)(frames - rec_cp.frame), kind, arg);
        append(&rec_log, &rec_len, &rec_cap, line);
    }
}

static void key_apply(int key, int down)
{
    char a[24];
    emu_key(key, down);
    snprintf(a, sizeof a, "%d %d", key, down);
    ev("K", a);
}

static int chars_push(const char *text)
{
    if (!ti68k_kbd_push_chars(text)) return 0;
    ev("T", text);
    return 1;
}

static void cp_take(Cp *c)
{
    free(c->st);
    c->len = t3s_save(&c->st);
    c->frame = frames;
}

/* a state load, a link transfer or a reset: the inputs alone no longer explain what follows */
void session_note_jump(const char *why)
{
    audio_reload();
    free(cp_old.st); cp_old.st = NULL;
    free(cp_new.st); cp_new.st = NULL;
    pre_len = 0; if (pre_log) pre_log[0] = 0;
    if (rec_on) { rec_broken = 1; session_log("timeline: %s breaks the replay", why); }
}

static void cp_tick(void)
{
    if (!emu_booted() || session_queue_busy() || link_busy()) return;
    if (!cp_new.st) { cp_take(&cp_new); return; }
    if (frames - cp_new.frame < CP_EVERY) return;
    {   /* rotate: keep the inputs since the older checkpoint */
        Cp t = cp_old; cp_old = cp_new; cp_new = t;
        cp_take(&cp_new);
        if (pre_log) {
            char *p = pre_log;
            while (*p && strtoull(p, NULL, 10) < cp_old.frame) { char *nl = strchr(p, '\n'); if (!nl) break; p = nl + 1; }
            pre_len -= (size_t)(p - pre_log);
            memmove(pre_log, p, pre_len + 1);
        }
    }
}

static uint32_t ram_hash(void)
{
    uint32_t h = 2166136261u, k;
    for (k = 0; k < emu_ram_size(); k++) h = (h ^ emu_ram()[k]) * 16777619u;
    return h;
}

/* inputs.log for a replay from a checkpoint taken at frame `from`, events relative to it */
static char *inputs_file(const char *events, uint64_t from, int relative)
{
    size_t len = 0, cap = 0;
    char *out = NULL, line[400];
    const char *p = events ? events : "";
    /* `datasheet`: the cycle counts the run used (cycles.c); a replay must use the same */
    snprintf(line, sizeof line, "# ti3ds inputs 1\n# frames %llu\n# end_ram %08x\n# end_lcd %08x\n# datasheet %d\n",
             (unsigned long long)(frames - from), ram_hash(), emu_lcd_hash(), ti3ds_datasheet);
    append(&out, &len, &cap, line);
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t n = nl ? (size_t)(nl - p) : strlen(p);
        char *rest;
        unsigned long long f = strtoull(p, &rest, 10);
        if (!relative) f -= from;
        snprintf(line, sizeof line, "%llu%.*s\n", f, (int)(n - (size_t)(rest - p)), rest);
        append(&out, &len, &cap, line);
        p += n + (nl ? 1 : 0);
    }
    return out;
}

int session_preroll(uint8_t **state, size_t *len, char **inputs)
{
    Cp *c = cp_old.st ? &cp_old : &cp_new;
    if (!c->st) return -1;
    *state = malloc(c->len); memcpy(*state, c->st, c->len); *len = c->len;
    *inputs = inputs_file(pre_log, c->frame, 0);
    return 0;
}

void session_rec_start(void)
{
    if (rec_auto) { free(auto_st); free(auto_inputs); auto_st = NULL; auto_inputs = NULL; rec_auto = 0; }
    cp_take(&rec_cp);
    rec_len = 0; if (rec_log) rec_log[0] = 0;
    rec_on = 1; rec_broken = 0;
    session_log("timeline recording started");
}

int session_recording(void) { return rec_on || rec_auto; }
uint64_t session_rec_frames(void) { return rec_on ? frames - rec_cp.frame : 0; }

int session_rec_autostopped(void) { return rec_auto; }

int session_rec_stop(uint8_t **state, size_t *len, char **inputs, int *broken)
{
    if (rec_auto) {                                    /* stopped by timeline_max: the kept result */
        *state = auto_st; *len = auto_len; *inputs = auto_inputs; *broken = auto_broken;
        auto_st = NULL; auto_inputs = NULL; rec_auto = 0;
        return 0;
    }
    if (!rec_on) return -1;
    rec_on = 0;
    *state = rec_cp.st; *len = rec_cp.len; rec_cp.st = NULL;
    *inputs = inputs_file(rec_log, rec_cp.frame, 1);
    *broken = rec_broken;
    session_log("timeline recording stopped: %llu frames%s", (unsigned long long)(frames - rec_cp.frame), rec_broken ? " (broken)" : "");
    return 0;
}

static void tap(int key) { push(EV_DOWN, key, NULL); push(EV_WAIT, 3, NULL); push(EV_UP, key, NULL); push(EV_WAIT, 3, NULL); }

void session_type(const char *text) { push(EV_TEXT, 0, text); push(EV_TEXT_WAIT, 0, NULL); push(EV_WAIT, 2, NULL); }

void session_keys(const char *tokens)
{
    char buf[256];
    const char *p = tokens;
    while (*p) {
        size_t n = 0;
        int key;
        while (*p == ' ' || *p == '\n' || *p == '\t') p++;
        if (!*p) break;
        if (*p == '"' || *p == '\'') {                 /* quoted text */
            char quote = *p++;
            while (*p && *p != quote && n < sizeof buf - 1) buf[n++] = *p++;
            if (*p) p++;
            buf[n] = 0; session_type(buf);
            continue;
        }
        while (*p && *p != ' ' && *p != '\n' && *p != '\t' && n < sizeof buf - 1) buf[n++] = *p++;
        buf[n] = 0;
        key = emu_key_by_name(buf);
        if (key >= 0) {                                /* key names are written in capitals */
            int lower = 0;
            for (size_t i = 0; i < n; i++) if (islower((unsigned char)buf[i])) lower = 1;
            if (!lower) { tap(key); continue; }
        }
        if (!strncmp(buf, "wait:", 5)) { push(EV_WAIT, atoi(buf + 5), NULL); continue; }
        session_type(buf);
    }
}

/* ti-play scripts: "<frame> <keys...>" lines, A = [2nd], B = [shift] */
void session_script(const char *lines)
{
    int prev = 0, held[16], nheld = 0, i;
    const char *p = lines;
    while (*p) {
        char line[256], *tok, *save;
        size_t n = 0;
        int f;
        while (*p && *p != '\n' && n < sizeof line - 1) line[n++] = *p++;
        if (*p == '\n') p++;
        line[n] = 0;
        tok = strtok_r(line, " \t\r", &save);
        if (!tok || *tok == '#') continue;
        f = atoi(tok);
        if (f > prev) push(EV_WAIT, f - prev, NULL);
        prev = f;
        for (i = 0; i < nheld; i++) push(EV_UP, held[i], NULL);
        nheld = 0;
        while ((tok = strtok_r(NULL, " \t\r", &save)) && nheld < 16) {
            int k = !strcmp(tok, "A") ? emu_key_by_name("2ND") : !strcmp(tok, "B") ? emu_key_by_name("SHIFT")
                  : emu_key_by_name(tok);
            if (k >= 0) { push(EV_DOWN, k, NULL); held[nheld++] = k; }
        }
    }
    for (i = 0; i < nheld; i++) push(EV_UP, held[i], NULL);
}

int session_queue_busy(void) { return qhead != qtail; }

static void run_queue(void)
{
    while (qhead != qtail) {
        Ev *e = &q[qhead];
        switch (e->kind) {
        case EV_DOWN: key_apply(e->arg, 1); break;
        case EV_UP: key_apply(e->arg, 0); break;
        case EV_WAIT: if (e->arg-- > 0) return; break;
        case EV_TEXT: if (!chars_push(e->text)) return; break;
        case EV_TEXT_WAIT: if (!chars_push("")) return; break;   /* buffer still busy */
        }
        free(e->text); e->text = NULL;
        qhead = (qhead + 1) % QMAX;
    }
}

void session_run_queue(void)
{
    int guard = 60 * 120, i;
    while (session_queue_busy() && guard--) { run_queue(); emu_frame(); frames++; cp_tick(); }
    for (i = 0; i < 6; i++) session_frame();
}

void session_hold(int tikey, int down) { key_apply(tikey, down); }

static void rec_limit(void)
{
    if (!rec_on || frames - rec_cp.frame < (uint64_t)config_get_int("timeline_max", 60) * 60) return;
    session_rec_stop(&auto_st, &auto_len, &auto_inputs, &auto_broken);
    rec_auto = 1;
    session_log("timeline stopped at its %d s limit", config_get_int("timeline_max", 60));
}

static void run_frame(void)
{
    uint32_t c = emu_cycles_per_frame(), q = c / 4;
    int i;
    if (!monitor_heap_fine()) { emu_frame(); return; }
    for (i = 0; i < 3; i++) { emu_run_cycles(q); monitor_heap_slice(); }
    emu_run_cycles(c - 3 * q);
}

void session_frame(void)
{
    int i;
    if (!emu_booted()) return;
    run_queue();
    if (!monitor_armed()) monitor_arm();
    for (i = 0; i < speed || (link_busy() && i < 1); i++) { run_frame(); frames++; monitor_frame(frames); audio_frame(frames); rec_limit(); }
    cp_tick();
}

int session_speed(void) { return speed; }
void session_set_speed(int x) { speed = x < 0 ? 0 : x; }
uint64_t session_frames(void) { return frames; }

/* ---- pictures ---- */
size_t session_png(uint8_t **out, int scale)
{
    static uint8_t lcd[EMU_LCD_W * EMU_LCD_H];
    uint8_t *pix;
    int levels, x, y, sx, sy, w, h;
    size_t n;
    if (scale < 1) scale = 1;
    if (scale > 4) scale = 4;
    w = EMU_LCD_W * scale; h = EMU_LCD_H * scale;
    emu_lcd(lcd, &levels);
    pix = malloc((size_t)w * h);
    for (y = 0; y < EMU_LCD_H; y++)
        for (x = 0; x < EMU_LCD_W; x++) {
            uint8_t v = (uint8_t)(255 - lcd[y * EMU_LCD_W + x] * 255 / levels);
            for (sy = 0; sy < scale; sy++)
                for (sx = 0; sx < scale; sx++) pix[(y * scale + sy) * w + x * scale + sx] = v;
        }
    n = png_encode(pix, w, h, 1, out);
    free(pix);
    return n;
}

static void subdir(char *path, size_t n, const char *dir)
{
    snprintf(path, n, "%s/%s", root, dir);
    mkdir(root, 0777);
    mkdir(path, 0777);
}

int session_shot(char *name, size_t n)
{
    char dir[300], path[400];
    uint8_t *png;
    size_t len;
    int k = config_get_int("shot_counter", 0);
    FILE *f;
    subdir(dir, sizeof dir, "shots");
    snprintf(name, n, "shot-%05d.png", k);
    snprintf(path, sizeof path, "%s/%s", dir, name);
    len = session_png(&png, config_get_int("shot_scale", 1));
    f = fopen(path, "wb");
    if (f) { fwrite(png, 1, len, f); fclose(f); }
    free(png);
    {
        char v[16]; snprintf(v, sizeof v, "%d", k + 1);
        config_set("shot_counter", v); config_save();
    }
    return f ? 0 : -1;
}

/* ---- configuration ---- */
#define CMAX 96
static char ckey[CMAX][32], cval[CMAX][96];
static int ncfg;

const char *config_get(const char *key, const char *dflt)
{
    int i;
    for (i = 0; i < ncfg; i++) if (!strcmp(ckey[i], key)) return cval[i];
    return dflt;
}

int config_get_int(const char *key, int dflt)
{
    const char *v = config_get(key, NULL);
    return v ? atoi(v) : dflt;
}

void config_set(const char *key, const char *value)
{
    int i;
    for (i = 0; i < ncfg; i++) if (!strcmp(ckey[i], key)) break;
    if (i == ncfg) { if (ncfg == CMAX) return; ncfg++; }
    snprintf(ckey[i], sizeof ckey[i], "%s", key);
    snprintf(cval[i], sizeof cval[i], "%s", value);
}

void config_save(void)
{
    char path[300];
    FILE *f;
    int i;
    mkdir(root, 0777);
    snprintf(path, sizeof path, "%s/ti3ds.cfg", root);
    if (!(f = fopen(path, "w"))) return;
    for (i = 0; i < ncfg; i++) fprintf(f, "%s=%s\n", ckey[i], cval[i]);
    fclose(f);
}

static void config_load(void)
{
    char path[300], line[160];
    FILE *f;
    ncfg = 0;
    snprintf(path, sizeof path, "%s/ti3ds.cfg", root);
    if (!(f = fopen(path, "r"))) return;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '='), *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        if (!eq || line[0] == '#') continue;
        *eq = 0; config_set(line, eq + 1);
    }
    fclose(f);
}

size_t config_json(char *out, size_t n)
{
    size_t at = 0;
    int i;
    at += (size_t)snprintf(out + at, n - at, "{");
    for (i = 0; i < ncfg && at < n; i++)
        at += (size_t)snprintf(out + at, n - at, "%s\"%s\": \"%s\"", i ? ", " : "", ckey[i], cval[i]);
    if (at < n) at += (size_t)snprintf(out + at, n - at, "}");
    return at;
}

/* ---- named states ---- */
static int valid_name(const char *s)
{
    if (!*s || strlen(s) > 48) return 0;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_' && *s != '.') return 0;
    return 1;
}

int session_state_save(const char *name, char *err, size_t n)
{
    char dir[300], path[400];
    if (!valid_name(name)) { snprintf(err, n, "bad state name"); return -1; }
    subdir(dir, sizeof dir, "states");
    snprintf(path, sizeof path, "%s/%s.t3s", dir, name);
    if (t3s_save_file(path)) { snprintf(err, n, "cannot write %s", path); session_log("state save %s: error", name); return -1; }
    snprintf(last_state, sizeof last_state, "%s", name);
    session_log("state saved: %s", name);
    return 0;
}

int session_state_load(const char *name, char *err, size_t n)
{
    char path[400];
    if (!valid_name(name)) { snprintf(err, n, "bad state name"); return -1; }
    snprintf(path, sizeof path, "%s/states/%s.t3s", root, name);
    if (t3s_load_file(path, err, n)) { session_log("state load %s: %s", name, err); return -1; }
    session_note_jump("a state load");
    snprintf(last_state, sizeof last_state, "%s", name);
    session_log("state loaded: %s", name);
    return 0;
}

const char *session_last_state(void) { return last_state; }
void session_note_state(const char *name)
{
    size_t l = strlen(name);
    snprintf(last_state, sizeof last_state, "%s", name);
    session_note_jump("a state load");
    /* a pushed build's state: the reference bug reports' states are made against (state.h, T3SD) */
    if (!strncmp(name, "builds/", 7) && l > 4 && !strcmp(name + l - 4, ".t3s")) config_set("base_state", name);
}
const char *session_root(void) { return root; }
const char *session_image(void) { return image; }
void session_set_root(const char *r) { snprintf(root, sizeof root, "%s", r); config_load(); }

void session_init(const char *image_path)
{
    const char *r = getenv("TI3DS_ROOT");
    snprintf(image, sizeof image, "%s", image_path);
    if (r) snprintf(root, sizeof root, "%s", r);
    config_load();
}

/* ---- journal ---- */
#define LOGN 200
static char logring[LOGN][128];
static int loghead, logcount;

void session_log(const char *fmt, ...)
{
    char msg[112], path[300];
    va_list ap;
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    FILE *f;
    va_start(ap, fmt); vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    snprintf(logring[loghead], sizeof logring[0], "%02d:%02d:%02d %s",
             tm ? tm->tm_hour : 0, tm ? tm->tm_min : 0, tm ? tm->tm_sec : 0, msg);
    snprintf(path, sizeof path, "%s/ti3ds.log", root);
    if ((f = fopen(path, "a"))) {
        if (ftell(f) > 256 * 1024) {                     /* keep the file bounded */
            char old[310]; fclose(f);
            snprintf(old, sizeof old, "%s.1", path); remove(old); rename(path, old);
            f = fopen(path, "a");
        }
        if (f) { fprintf(f, "%s\n", logring[loghead]); fclose(f); }
    }
    loghead = (loghead + 1) % LOGN;
    if (logcount < LOGN) logcount++;
}

size_t session_log_text(char *out, size_t n, int lines)
{
    size_t at = 0;
    int i, k = lines < logcount ? lines : logcount;
    if (n) out[0] = 0;
    for (i = k; i > 0 && at + 1 < n; i--) {
        const char *l = logring[(loghead - i + LOGN) % LOGN];
        at += (size_t)snprintf(out + at, n - at, "%s\n", l);
        if (at >= n) at = n - 1;
    }
    return at;
}

/* ---- pairing ---- */
static char pair_code[8], program[24];
void session_set_pair_code(const char *code) { snprintf(pair_code, sizeof pair_code, "%s", code); }
const char *session_pair_code(void) { return pair_code; }
const char *session_program(void) { return program; }
void session_set_program(const char *name) { snprintf(program, sizeof program, "%s", name); }

void session_random_hex(char *out, int digits, int decimal)
{
    static uint32_t x;
    int i;
    if (!x) x = (uint32_t)time(NULL) ^ (uint32_t)clock() * 2654435761u ^ (uint32_t)(uintptr_t)&x;
    for (i = 0; i < digits; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        out[i] = decimal ? (char)('0' + x % 10) : "0123456789abcdef"[x & 15];
    }
    out[digits] = 0;
}

/* bug names: <archive>_<DD-MM>_<XYZ>_<NN>; a session (XYZ, NN from 01) starts at each launch and
   whenever another archive is pushed: nothing to start or stop by hand */
static char sess_letters[4], sess_archive[40];
static int sess_count;

void session_bug_name(char *out, size_t n)
{
    const char *arch = config_get("archive", "");
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (!arch[0]) arch = program[0] ? program : "ti89";
    if (!sess_letters[0] || strcmp(arch, sess_archive)) {
        char h[8];
        int i;
        session_random_hex(h, 6, 1);
        for (i = 0; i < 3; i++) sess_letters[i] = (char)('A' + ((h[2 * i] - '0') * 10 + (h[2 * i + 1] - '0')) % 26);
        sess_letters[3] = 0;
        snprintf(sess_archive, sizeof sess_archive, "%s", arch);
        sess_count = 0;
        session_log("bug session %s for %s", sess_letters, arch);
    }
    sess_count++;
    snprintf(out, n, "%s_%02d-%02d_%s_%02d", arch, tm ? tm->tm_mday : 0, tm ? tm->tm_mon + 1 : 0,
             sess_letters, sess_count);
}
