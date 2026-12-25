/* ti3ds control API, the same on the PC host and the 3DS (tools/ti3ds/README.md lists it).
   Reads never change the calculator; writes answer once done (a fast send: once in the VAT). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include "emu.h"
#include "link.h"
#include "state.h"
#include "session.h"
#include "monitor.h"
#include "cycles.h"
#include "profile.h"
#include "http.h"
#include "bug.h"
#include "verify.h"
#include "fxfilm.h"
#include "audio.h"

#define TI3DS_VERSION "1.0"
void (*api_host_info)(char *out, size_t n);   /* host extras for /status: fps, battery... */
void (*api_host_verify)(int open);            /* the verification set changed (open: show the menu) */
int (*api_host_studio)(const char *act, const char *query, char *out, size_t n);   /* the FFT map Studio (3DS) */

int query_get(const char *query, const char *key, char *out, size_t n)
{
    size_t kl = strlen(key);
    const char *p = query;
    while (p && *p) {
        if (!strncmp(p, key, kl) && p[kl] == '=') {
            size_t i = 0;
            p += kl + 1;
            while (*p && *p != '&' && i + 1 < n) {
                if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
                    char h[3] = { p[1], p[2], 0 }; out[i++] = (char)strtol(h, NULL, 16); p += 3;
                } else { out[i++] = *p == '+' ? ' ' : *p; p++; }
            }
            out[i] = 0;
            return 1;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    if (n) out[0] = 0;
    return 0;
}

static void text(HttpResp *r, int status, const char *fmt, ...)
{
    va_list ap;
    char *b = malloc(4096);
    va_start(ap, fmt);
    r->len = (size_t)vsnprintf(b, 4096, fmt, ap);
    va_end(ap);
    if (r->len >= 4096) r->len = 4095;
    r->status = status; r->body = (uint8_t *)b; r->owned = 1;
}
#define OK(...) text(resp, 200, __VA_ARGS__)
#define FAIL(st, msg) text(resp, st, "{\"ok\": false, \"error\": \"%s\"}", msg)

/* POST /fxfilm?rot=&water=&weather=&frames= with a plan (fxfilm.c) as the body, the machine
   holding its state (block=1: the effects block alone): the film, "FXF1" u16 w, h, n (little-endian), the frames, the coverage
   (fxfilm.h), then "emu" u32 emulated frames, idle cycles skipped (millions), then "rch"
   i16 x0, y0, x1, y1: what the battle's camera reaches of the view */
static void do_fxfilm(const HttpReq *req, HttpResp *resp)
{
    extern unsigned long long ti3ds_idle_cycles;
    char v[64], water[512], weather[512], err[160];
    FxPlan *p = fxfilm_plan_parse((const char *)req->body, req->body_len, err, sizeof err);
    FxJob *j;
    FxFilm *f;
    uint64_t em;
    unsigned long long idle0 = ti3ds_idle_cycles;
    size_t fs, cs;
    int r;
    if (!p) { FAIL(400, err); return; }
    query_get(req->query, "water", water, sizeof water);
    query_get(req->query, "weather", weather, sizeof weather);
    if (query_get(req->query, "block", v, sizeof v)) {       /* the block alone (a test) */
        static uint8_t blk[16384];
        size_t n = fxfilm_block(p, water, weather, blk, sizeof blk, err, sizeof err);
        fxfilm_plan_free(p);
        if (!n) { FAIL(400, err); return; }
        resp->body = malloc(n); memcpy(resp->body, blk, n);
        resp->len = n; resp->owned = 1; resp->type = "application/octet-stream";
        return;
    }
    j = fxfilm_start(p, query_get(req->query, "rot", v, sizeof v) ? atoi(v) : 0, water, weather,
                     query_get(req->query, "frames", v, sizeof v) ? atoi(v) : 60, err, sizeof err);
    if (!j) { fxfilm_plan_free(p); FAIL(400, err); return; }
    while (!(r = fxfilm_step(j, 1 << 20))) {}
    if (r < 0) { snprintf(err, sizeof err, "%s", fxfilm_error(j)); fxfilm_abort(j); fxfilm_plan_free(p); FAIL(500, err); return; }
    em = fxfilm_emulated(j);
    f = fxfilm_take(j);
    fs = (size_t)f->n * f->w * f->h / 4; cs = ((size_t)f->w * f->h + 7) / 8;
    resp->body = malloc(10 + fs + cs + 24);
    memcpy(resp->body, "FXF1", 4);
    resp->body[4] = (uint8_t)f->w; resp->body[5] = (uint8_t)(f->w >> 8);
    resp->body[6] = (uint8_t)f->h; resp->body[7] = (uint8_t)(f->h >> 8);
    resp->body[8] = (uint8_t)f->n; resp->body[9] = (uint8_t)(f->n >> 8);
    memcpy(resp->body + 10, f->fr, fs); memcpy(resp->body + 10 + fs, f->cov, cs);
    {
        uint32_t e = (uint32_t)em, idle = (uint32_t)((ti3ds_idle_cycles - idle0) / 1000000ull);
        uint8_t *t = resp->body + 10 + fs + cs;
        memcpy(t, "emu", 4);
        memcpy(t + 4, &e, 4); memcpy(t + 8, &idle, 4);
        {
            int16_t r[4] = { (int16_t)f->rx0, (int16_t)f->ry0, (int16_t)f->rx1, (int16_t)f->ry1 };
            memcpy(t + 12, "rch", 4); memcpy(t + 16, r, 8);
        }
    }
    resp->len = 10 + fs + cs + 24; resp->owned = 1; resp->type = "application/octet-stream";
    fxfilm_free(f); fxfilm_plan_free(p);
}

static void json_escape(char *out, size_t n, const char *s)
{
    size_t i = 0;
    for (; *s && i + 2 < n; s++) {
        if (*s == '"' || *s == '\\') out[i++] = '\\';
        out[i++] = (unsigned char)*s < 32 ? ' ' : *s;
    }
    out[i] = 0;
}

/* a path under the data folder, no "..", no absolute path */
static int fs_path(const char *rel, char *out, size_t n)
{
    if (strstr(rel, "..") || rel[0] == '/') return -1;
    snprintf(out, n, "%s/%s", session_root(), rel);
    return 0;
}

static void mkdirs(const char *path)
{
    char tmp[512], *p;
    snprintf(tmp, sizeof tmp, "%s", path);
    for (p = tmp + 1; *p; p++)
        if (*p == '/') { *p = 0; mkdir(tmp, 0777); *p = '/'; }
}

static uint8_t *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    long l;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)l + 1);
    *n = fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}

static uint8_t *send_buf;   /* stays valid while an accurate transfer runs */

static void do_send(const HttpReq *req, HttpResp *resp)
{
    char v[256], path[512], err[160];
    int archive = LINK_ARCHIVE_KEEP, fast = 1, total, done;
    size_t n = 0;
    uint64_t c0 = emu_total_cycles();
    if (link_busy()) { FAIL(409, "a transfer is running"); return; }
    if (query_get(req->query, "archive", v, sizeof v))
        archive = !strcmp(v, "yes") ? LINK_ARCHIVE_YES : !strcmp(v, "no") ? LINK_ARCHIVE_NO : LINK_ARCHIVE_KEEP;
    if (query_get(req->query, "mode", v, sizeof v) && !strcmp(v, "accurate")) fast = 0;
    free(send_buf); send_buf = NULL;
    if (query_get(req->query, "file", v, sizeof v)) {      /* a file already on the SD */
        if (fs_path(v, path, sizeof path) || !(send_buf = slurp(path, &n))) { FAIL(404, "no such file"); return; }
    } else {
        if (!req->body_len) { FAIL(400, "empty body"); return; }
        send_buf = malloc(req->body_len); memcpy(send_buf, req->body, req->body_len); n = req->body_len;
    }
    session_note_jump("a link transfer");
    if (link_send(send_buf, n, archive, fast)) {
        session_log("send failed: %s", link_error());
        json_escape(err, sizeof err, link_error());
        text(resp, 409, "{\"ok\": false, \"error\": \"%s\"}", err);
        return;
    }
    link_progress(&done, &total);
    session_log("sent %d variables (%zu bytes, %s)", total, n, fast ? "fast" : "accurate");
    OK("{\"ok\": true, \"variables\": %d, \"bytes\": %zu, \"mode\": \"%s\", \"emulated_s\": %.2f}",
       total, n, fast ? "fast" : "accurate",
       fast ? (emu_total_cycles() - c0) / (double)(emu_cycles_per_frame() * EMU_FPS) : 0.0);
}

static void do_status(HttpResp *resp)
{
    if (!emu_booted()) {
        char host[900] = "";
        if (api_host_info) api_host_info(host, sizeof host);
        OK("{\"ok\": true, \"version\": \"" TI3DS_VERSION "\", \"calc\": null, \"image\": \"missing\"%s%s}",
           host[0] ? ", " : "", host);
        return;
    }
    char host[900] = "", err[160];
    int done, total, busy = link_progress(&done, &total), levels;
    static uint8_t lcd[EMU_LCD_W * EMU_LCD_H];
    emu_lcd(lcd, &levels);
    if (api_host_info) api_host_info(host, sizeof host);
    json_escape(err, sizeof err, link_error());
    OK("{\"ok\": true, \"version\": \"" TI3DS_VERSION "\", \"calc\": \"%s\", \"frames\": %llu, "
       "\"emulated_s\": %.2f, \"speed\": %d, \"lcd_hash\": \"%08x\", \"grey_levels\": %d, "
       "\"state\": \"%s\", \"link\": {\"busy\": %d, \"sent\": %d, \"total\": %d, \"error\": \"%s\"}, "
       "\"requests\": %u, \"paired\": %s, \"pc\": \"%s\", \"program\": \"%s\"%s%s}",
       emu_calc_name(), (unsigned long long)session_frames(),
       emu_total_cycles() / (double)(emu_cycles_per_frame() * EMU_FPS), session_speed(),
       emu_lcd_hash(), levels, session_last_state(), busy, done, total, err, http_requests(),
       config_get("token", "")[0] ? "true" : "false", config_get("pc_name", ""), session_program(),
       host[0] ? ", " : "", host);
}

/* files the PC wrote into studio/: the Studio's ▼ (studio_3ds.inc st_spinner, user 2026-12-10) */
volatile unsigned api_studio_rx;
volatile long long api_efx_t;                                /* time() of the PC's last read or write in studio/efx/ */
/* each file's writes (PUT, DELETE), by a hash of its path: the Studio reloads only the files
   a push changed (studio_load); a collision only costs a reload */
static volatile unsigned fs_gen[64];

static unsigned fs_slot(const char *rel)
{
    unsigned h = 2166136261u;
    while (*rel) h = (h ^ (unsigned char)*rel++) * 16777619u;
    return h & 63;
}

unsigned api_fs_gen(const char *rel) { return fs_gen[fs_slot(rel)]; }

static void do_fs(const HttpReq *req, HttpResp *resp)
{
    char path[512];
    const char *rel = req->path + 4;                         /* after "/fs/" */
    struct stat st;
    if (fs_path(rel, path, sizeof path)) { FAIL(400, "bad path"); return; }
    if (!strncmp(rel, "studio/efx/", 11)) api_efx_t = (long long)time(NULL);
    if (!strcmp(req->method, "GET")) {
        char v[8];
        if (query_get(req->query, "hash", v, sizeof v)) {    /* ?hash=1: size and FNV-1a (a T3SD's base) */
            size_t n;
            uint8_t *b = slurp(path, &n);
            if (!b) { FAIL(404, "no such file"); return; }
            OK("{\"ok\": true, \"size\": %zu, \"fnv\": \"%08lx\"}", n, (unsigned long)t3s_fnv(b, n));
            free(b);
            return;
        }
        if (!stat(path, &st) && S_ISDIR(st.st_mode)) {     /* directory listing */
            DIR *d = opendir(path);
            struct dirent *e;
            char *b = malloc(65536), name[300];
            size_t at = 0;
            int first = 1;
            at += (size_t)snprintf(b, 65536, "{\"ok\": true, \"entries\": [");
            while (d && (e = readdir(d)) && at < 65000) {
                char full[800];
                if (e->d_name[0] == '.') continue;
                snprintf(full, sizeof full, "%s/%s", path, e->d_name);
                if (stat(full, &st)) continue;
                json_escape(name, sizeof name, e->d_name);
                at += (size_t)snprintf(b + at, 65536 - at, "%s{\"name\": \"%s\", \"dir\": %d, \"size\": %lld}",
                                       first ? "" : ", ", name, S_ISDIR(st.st_mode), (long long)st.st_size);
                first = 0;
            }
            if (d) closedir(d);
            at += (size_t)snprintf(b + at, 65536 - at, "]}");
            resp->body = (uint8_t *)b; resp->len = at; resp->owned = 1;
            return;
        }
        if (!(resp->body = slurp(path, &resp->len))) { FAIL(404, "no such file"); return; }
        resp->owned = 1; resp->type = "application/octet-stream";
    } else if (!strcmp(req->method, "PUT")) {
        FILE *f;
        mkdirs(path);
        if (!(f = fopen(path, "wb"))) { FAIL(500, "cannot write"); return; }
        fwrite(req->body, 1, req->body_len, f); fclose(f);
        fs_gen[fs_slot(rel)]++;
        if (!strncmp(rel, "studio/", 7)) api_studio_rx++;
        OK("{\"ok\": true, \"bytes\": %zu}", req->body_len);
    } else if (!strcmp(req->method, "DELETE")) {
        if (unlink(path) && rmdir(path)) { FAIL(404, "no such file"); return; }
        fs_gen[fs_slot(rel)]++;
        OK("{\"ok\": true}");
    } else FAIL(400, "method");
}

/* /fs/ on the network thread itself (user 2026-12-10: "nothing sent to the PC may block"; a
   push froze the Studio while the main loop wrote ~1 MB of pictures to the SD): files only,
   no calculator or UI state, no log (session_log is the main thread's) */
void api_fs(const HttpReq *req, HttpResp *resp)
{
    const char *tok = config_get("token", "");
    if (tok[0] && strcmp(tok, req->token)) { FAIL(401, "missing or wrong X-TI3DS-Token (ti-3ds pair)"); return; }
    do_fs(req, resp);
}

static void do_config(const HttpReq *req, HttpResp *resp)
{
    if (!strcmp(req->method, "PUT") || !strcmp(req->method, "POST")) {
        char *s = (char *)req->body, *line, *save;
        if (s) for (line = strtok_r(s, "\r\n&", &save); line; line = strtok_r(NULL, "\r\n&", &save)) {
            char *eq = strchr(line, '=');
            if (!eq) continue;
            *eq = 0; config_set(line, eq + 1);
        }
        config_save();
    }
    {
        char *b = malloc(8192);
        resp->len = config_json(b, 8192); resp->body = (uint8_t *)b; resp->owned = 1;
    }
}

void api_handle(const HttpReq *req, HttpResp *resp)
{
    const char *p = req->path, *m = req->method, *tok = config_get("token", "");
    char v[256], err[160] = "";
    int post = !strcmp(m, "POST");
    if (!strcmp(p, "/pair") && post) {                  /* open only while the console shows a code */
        char code[16], gw[160], name[64], t[40];
        query_get(req->query, "code", code, sizeof code);
        query_get(req->query, "gateway", gw, sizeof gw);
        query_get(req->query, "name", name, sizeof name);
        if (!session_pair_code()[0]) { FAIL(403, "pairing is not open on the console (Options > Appairer)"); return; }
        if (strcmp(code, session_pair_code())) { session_log("pairing: wrong code"); FAIL(403, "wrong pairing code"); return; }
        session_random_hex(t, 32, 0);
        config_set("token", t); config_set("gateway", gw); config_set("pc_name", name[0] ? name : "PC");
        config_save();
        session_set_pair_code("");
        session_log("paired with %s (%s)", name[0] ? name : "PC", gw);
        OK("{\"ok\": true, \"token\": \"%s\"}", t);
        return;
    }
    if (tok[0] && strcmp(tok, req->token)) { FAIL(401, "missing or wrong X-TI3DS-Token (ti-3ds pair)"); return; }
    if (strcmp(p, "/status") && strncmp(p, "/mem", 4) && strncmp(p, "/screen", 7) && strcmp(p, "/log") && strcmp(p, "/cpu"))
        session_log("%s %s%s%s", m, p, req->query[0] ? "?" : "", req->query);

    if (!emu_booted() && strcmp(p, "/status") && strcmp(p, "/config") && strcmp(p, "/reset") && strncmp(p, "/fs/", 4)
        && strcmp(p, "/log") && strcmp(p, "/unpair")) {
        FAIL(409, "no calculator image loaded: PUT it with /fs/<name>.img, set config image=<name>.img, POST /reset");
        return;
    }
    if (!strcmp(p, "/log")) {
        int n = query_get(req->query, "n", v, sizeof v) ? atoi(v) : 100;
        resp->body = malloc(32768); resp->len = session_log_text((char *)resp->body, 32768, n);
        resp->owned = 1; resp->type = "text/plain; charset=utf-8";
        return;
    }
    if (!strcmp(p, "/unpair") && post) {
        config_set("token", ""); config_set("gateway", ""); config_set("pc_name", ""); config_save();
        session_log("unpaired");
        OK("{\"ok\": true}");
        return;
    }
    /* ---- in-emulator measurement (monitor.c) ---- */
    if (!strcmp(p, "/events")) {                              /* ?since=SEQ */
        uint64_t since = query_get(req->query, "since", v, sizeof v) ? strtoull(v, NULL, 10) : 0;
        resp->body = malloc(65536); resp->len = monitor_events_json(since, (char *)resp->body, 65536);
        resp->owned = 1; resp->status = 200;
        return;
    }
    if (!strcmp(p, "/audio")) {                               /* ?since=N: the sound events (audio.c) */
        uint32_t since = query_get(req->query, "since", v, sizeof v) ? (uint32_t)strtoul(v, NULL, 10) : 0;
        resp->body = malloc(16384); resp->len = audio_json(since, (char *)resp->body, 16384);
        resp->owned = 1; resp->status = 200;
        return;
    }
    if (!strcmp(p, "/load")) {                                /* GET the stats; POST ?addr= sets the frame byte */
        char b[1024];
        if (post) {
            uint32_t a = query_get(req->query, "addr", v, sizeof v) ? (uint32_t)strtoul(v, NULL, 16) : 0;
            monitor_frame_byte(a);
        }
        monitor_load_json(b, sizeof b); OK("%s", b);
        return;
    }
    if (!strcmp(p, "/datasheet") && post) {                   /* ?on=1: MC68000 counts (cycles.c) */
        ti3ds_datasheet = query_get(req->query, "on", v, sizeof v) ? atoi(v) != 0 : 1;
        monitor_load_reset();
        OK("{\"ok\": true, \"datasheet\": %d}", ti3ds_datasheet);
        return;
    }
    if (!strcmp(p, "/profile")) {                             /* POST ?on=1 (zeroed), ?on=0, ?free=1; GET: counters */
        if (post) {
            if (query_get(req->query, "free", v, sizeof v)) profile_reset();
            else if (query_get(req->query, "on", v, sizeof v) && !atoi(v)) profile_stop();
            else if (profile_start()) { FAIL(500, "out of memory"); return; }
            OK("{\"ok\": true, \"on\": %d}", profile_on());
            return;
        }
        resp->body = (uint8_t *)profile_json(&resp->len);
        if (!resp->body) { FAIL(500, "out of memory"); return; }
        resp->owned = 1; resp->type = "application/json";
        return;
    }
    if (!strcmp(p, "/heap")) {    /* POST ?every=FRAMES&low=BYTES, ?reset=1, ?transient=BYTES&tick=HEX (monitor.c) */
        char b[512];
        if (post) {
            int every = query_get(req->query, "every", v, sizeof v) ? atoi(v) : 0;
            uint32_t low = query_get(req->query, "low", v, sizeof v) ? (uint32_t)strtoul(v, NULL, 10) : 0;
            if (query_get(req->query, "reset", v, sizeof v)) monitor_heap_reset();
            if (every || low) monitor_heap_every(every, low);
            if (query_get(req->query, "transient", v, sizeof v)) {
                char t[16] = "";
                query_get(req->query, "tick", t, sizeof t);
                monitor_heap_frame((uint32_t)strtoul(v, NULL, 10), (uint32_t)strtoul(t, NULL, 16));
            } else if (every) monitor_heap_frame(0, 0);            /* a plain walk every FRAMES */
        }
        monitor_heap_json(b, sizeof b); OK("%s", b);
        return;
    }
    if (!strcmp(p, "/watch") && post) {                       /* ?name=&addr=HEX&len=1|2|4, ?clear=1 */
        char name[32];
        int len = query_get(req->query, "len", v, sizeof v) ? atoi(v) : 1;
        uint32_t a = query_get(req->query, "addr", v, sizeof v) ? (uint32_t)strtoul(v, NULL, 16) : 0;
        if (query_get(req->query, "clear", v, sizeof v)) { monitor_watch_clear(); OK("{\"ok\": true}"); return; }
        query_get(req->query, "name", name, sizeof name);
        if (!name[0] || !a || monitor_watch_add(name, a, len)) { FAIL(400, "name, addr (hex), len; 16 at most"); return; }
        OK("{\"ok\": true, \"name\": \"%s\", \"value\": %u}", name, monitor_read(a, len));
        return;
    }
    if (!strcmp(p, "/until") && post) {
        /* run until a watched value (name=) or a RAM value (addr=HEX&len=) satisfies op
           (eq ne lt le gt ge change) against value=, or an event starting with event= appears;
           at most max= frames. One request instead of one per frame. */
        char name[32], op[8] = "eq", evp[64] = "";
        uint32_t a = 0, val = 0, cur = 0, start;
        int len = 1, max = query_get(req->query, "max", v, sizeof v) ? atoi(v) : 600, i, met = 0;
        uint64_t ev0;
        char b[256];
        if (query_get(req->query, "name", name, sizeof name) && name[0]) {
            if (monitor_watch_get(name, &a, &len)) { FAIL(400, "no such watch"); return; }
        } else if (query_get(req->query, "addr", v, sizeof v)) {
            a = (uint32_t)strtoul(v, NULL, 16);
            if (query_get(req->query, "len", v, sizeof v)) len = atoi(v);
        }
        query_get(req->query, "op", op, sizeof op);
        if (query_get(req->query, "value", v, sizeof v)) val = (uint32_t)strtoul(v, NULL, 0);
        query_get(req->query, "event", evp, sizeof evp);
        if (!a && !evp[0]) { FAIL(400, "name, addr or event"); return; }
        monitor_events_json(~0ull, b, sizeof b);              /* the next event's number, in b */
        ev0 = strtoull(strstr(b, "\"next\": ") + 8, NULL, 10);
        start = a ? monitor_read(a, len) : 0;
        for (i = 0; i < max && !met; i++) {
            int s = session_speed(); session_set_speed(1); session_frame(); session_set_speed(s);
            if (a) {
                cur = monitor_read(a, len);
                met = !strcmp(op, "eq") ? cur == val : !strcmp(op, "ne") ? cur != val : !strcmp(op, "lt") ? cur < val
                    : !strcmp(op, "le") ? cur <= val : !strcmp(op, "gt") ? cur > val : !strcmp(op, "ge") ? cur >= val
                    : !strcmp(op, "change") ? cur != start : 0;
            }
            if (!met && evp[0]) {
                static char eb[65536];
                char *t, *e;
                monitor_events_json(ev0, eb, sizeof eb);
                for (t = eb; (t = strstr(t, "\"text\": \"")); t += 9) {
                    e = t + 9;
                    if (!strncmp(e, evp, strlen(evp))) { met = 1; break; }
                }
            }
        }
        OK("{\"ok\": true, \"met\": %s, \"frames\": %d, \"value\": %u, \"total_frames\": %llu}", met ? "true" : "false",
           i, cur, (unsigned long long)session_frames());
        return;
    }
    if (!strcmp(p, "/status")) do_status(resp);
    else if (!strcmp(p, "/update") && (post || !strcmp(m, "PUT"))) {   /* a new ti3ds.3dsx, used at next launch */
#ifdef __3DS__
        const char *dst = "sdmc:/3ds/ti3ds.3dsx", *tmp = "sdmc:/3ds/ti3ds.3dsx.new";
        FILE *f;
        if (req->body_len < 32 || memcmp(req->body, "3DSX", 4)) { FAIL(400, "not a .3dsx"); return; }
        mkdir("sdmc:/3ds", 0777);
        if (!(f = fopen(tmp, "wb"))) { FAIL(500, "cannot write"); return; }
        if (fwrite(req->body, 1, req->body_len, f) != req->body_len) { fclose(f); remove(tmp); FAIL(500, "SD full?"); return; }
        fclose(f);
        remove(dst);
        if (rename(tmp, dst)) { FAIL(500, "rename"); return; }
        session_log("app updated (%zu bytes): relaunch ti3ds", req->body_len);
        OK("{\"ok\": true, \"bytes\": %zu, \"next\": \"relaunch ti3ds\"}", req->body_len);
#else
        FAIL(400, "the 3DS app only");
#endif
    } else if (!strcmp(p, "/cpu")) {
        resp->body = malloc(1024); resp->len = emu_cpu_json((char *)resp->body, 1024); resp->owned = 1;
    } else if (!strcmp(p, "/erase") && post) {          /* delete calculator variables, archived or not */
        char cmd[300];
        if (!query_get(req->query, "var", v, sizeof v) || !v[0]) { FAIL(400, "var"); return; }
        snprintf(cmd, sizeof cmd, "unarchiv %s:delvar %s", v, v);
        session_keys("HOME CLEAR CLEAR"); session_type(cmd); session_keys("ENTER");
        session_log("erase %s", v);
        OK("{\"ok\": true, \"typed\": \"%s\"}", cmd);
    }
    else if (!strcmp(p, "/mem") && !strcmp(m, "GET")) {
        uint32_t addr, len;
        query_get(req->query, "addr", v, sizeof v); addr = (uint32_t)strtoul(v, NULL, 0);
        query_get(req->query, "len", v, sizeof v); len = (uint32_t)strtoul(v, NULL, 0);
        if (!len) len = emu_ram_size() - addr;
        if (len > (8u << 20)) { FAIL(400, "len"); return; }
        resp->body = malloc(len);
        if (emu_read(addr, resp->body, len)) { free(resp->body); resp->body = NULL; FAIL(400, "range"); return; }
        resp->len = len; resp->owned = 1; resp->type = "application/octet-stream";
    } else if (!strcmp(p, "/mem") && post) {
        query_get(req->query, "addr", v, sizeof v);
        if (emu_write_ram((uint32_t)strtoul(v, NULL, 0), req->body, (uint32_t)req->body_len)) { FAIL(400, "range"); return; }
        OK("{\"ok\": true, \"bytes\": %zu}", req->body_len);
    } else if (!strcmp(p, "/screen.png") || !strcmp(p, "/screen")) {
        int scale = query_get(req->query, "scale", v, sizeof v) ? atoi(v) : 1;
        resp->len = session_png(&resp->body, scale); resp->owned = 1; resp->type = "image/png";
    } else if (!strcmp(p, "/screen.raw")) {
        int levels;
        resp->body = malloc(1 + EMU_LCD_W * EMU_LCD_H);
        emu_lcd(resp->body + 1, &levels); resp->body[0] = (uint8_t)levels;
        resp->len = 1 + EMU_LCD_W * EMU_LCD_H; resp->owned = 1; resp->type = "application/octet-stream";
    } else if (!strcmp(p, "/send") && post) do_send(req, resp);
    else if (!strcmp(p, "/state/save") && post) {
        query_get(req->query, "name", v, sizeof v);
        if (session_state_save(v, err, sizeof err)) { FAIL(400, err); return; }
        OK("{\"ok\": true, \"state\": \"%s\"}", v);
    } else if (!strcmp(p, "/state/load") && post) {
        if (req->body_len) {                                  /* an uploaded state */
            if (t3s_load(req->body, req->body_len, err, sizeof err)) { FAIL(400, err); return; }
            session_note_jump("a state load");
            session_note_state("(uploaded)");
            OK("{\"ok\": true, \"state\": \"(uploaded)\"}");
            return;
        }
        if (query_get(req->query, "file", v, sizeof v)) {      /* a .t3s anywhere under the data folder */
            char path[512];
            if (fs_path(v, path, sizeof path) || t3s_load_file(path, err, sizeof err)) { FAIL(400, err[0] ? err : "bad path"); return; }
            session_note_state(v);
            OK("{\"ok\": true, \"state\": \"%s\"}", v);
            return;
        }
        query_get(req->query, "name", v, sizeof v);
        if (session_state_load(v, err, sizeof err)) { FAIL(400, err); return; }
        OK("{\"ok\": true, \"state\": \"%s\"}", v);
    } else if (!strcmp(p, "/state/import-tiemu") && post) {
        char tmp[512];
        FILE *f;
        snprintf(tmp, sizeof tmp, "%s/.import.sav", session_root());
        mkdirs(tmp);
        if (!(f = fopen(tmp, "wb"))) { FAIL(500, "tmp"); return; }
        fwrite(req->body, 1, req->body_len, f); fclose(f);
        if (tiemu_sav_import(tmp, err, sizeof err)) { unlink(tmp); FAIL(400, err); return; }
        unlink(tmp);
        OK("{\"ok\": true}");
    } else if (!strcmp(p, "/keys") && post) { session_keys((char *)(req->body ? (char *)req->body : "")); OK("{\"ok\": true}"); }
    else if (!strcmp(p, "/type") && post) { session_type(req->body ? (char *)req->body : ""); OK("{\"ok\": true}"); }
    else if (!strcmp(p, "/script") && post) { session_script(req->body ? (char *)req->body : ""); OK("{\"ok\": true}"); }
    else if (!strcmp(p, "/run") && post) {
        char args[200], cmd[300];
        query_get(req->query, "prog", v, sizeof v);
        query_get(req->query, "args", args, sizeof args);
        if (!v[0]) { FAIL(400, "prog"); return; }
        snprintf(cmd, sizeof cmd, "%s(%s)", v, args);
        session_set_program(v);
        session_keys("HOME CLEAR CLEAR"); session_type(cmd); session_keys("ENTER");
        OK("{\"ok\": true, \"typed\": \"%s\"}", cmd);
    } else if (!strcmp(p, "/hold") && post) {
        int k;
        query_get(req->query, "key", v, sizeof v); k = emu_key_by_name(v);
        if (k < 0) { FAIL(400, "unknown key"); return; }
        query_get(req->query, "down", v, sizeof v);
        session_hold(k, atoi(v));
        OK("{\"ok\": true}");
    } else if (!strcmp(p, "/fxfilm") && post) do_fxfilm(req, resp);
    else if (!strcmp(p, "/frames") && post) {
        int n = query_get(req->query, "n", v, sizeof v) ? atoi(v) : 1, i;
        for (i = 0; i < n; i++) { int s = session_speed(); session_set_speed(1); session_frame(); session_set_speed(s); }
        OK("{\"ok\": true, \"frames\": %llu}", (unsigned long long)session_frames());
    } else if (!strcmp(p, "/wait") && post) {               /* until the input queue is played */
        session_run_queue();
        OK("{\"ok\": true, \"frames\": %llu}", (unsigned long long)session_frames());
    } else if (!strcmp(p, "/speed") && post) {
        query_get(req->query, "x", v, sizeof v); session_set_speed(atoi(v));
        OK("{\"ok\": true, \"speed\": %d}", session_speed());
    } else if (!strcmp(p, "/pause") && post) { session_set_speed(0); OK("{\"ok\": true}"); }
    else if (!strcmp(p, "/resume") && post) { session_set_speed(1); OK("{\"ok\": true}"); }
    else if (!strcmp(p, "/reset") && post) {
        char img[400];
        const char *c = config_get("image", NULL);
        if (c && c[0] != '/' && !strchr(c, ':')) snprintf(img, sizeof img, "%s/%s", session_root(), c);
        else snprintf(img, sizeof img, "%s", c ? c : session_image());
        if (emu_boot(img)) { FAIL(500, "boot failed (image?)"); return; }
        session_note_jump("a reset");
        OK("{\"ok\": true}");
    } else if (!strcmp(p, "/shot") && post) {
        char name[64];
        if (session_shot(name, sizeof name)) { FAIL(500, "cannot write the shot"); return; }
        OK("{\"ok\": true, \"file\": \"shots/%s\"}", name);
    } else if (!strcmp(p, "/bug") && post) {             /* a snapshot report, made from the PC */
        static Bug b;
        char dir[400];
        bug_capture(&b, BUG_SNAPSHOT);
        if (query_get(req->query, "title", v, sizeof v) && v[0]) snprintf(b.title, sizeof b.title, "%s", v);
        if (query_get(req->query, "desc", v, sizeof v)) snprintf(b.desc, sizeof b.desc, "%s", v);
        if (query_get(req->query, "shot", v, sizeof v)) b.shot = atoi(v);
        if (bug_write(&b, dir, sizeof dir, err, sizeof err)) { bug_free(&b); FAIL(500, err); return; }
        OK("{\"ok\": true, \"report_id\": \"%s\", \"title\": \"%s\", \"mode\": \"snapshot\"}", b.id, b.title);
        bug_free(&b);
    } else if (!strcmp(p, "/bug/timeline") && post) {    /* start / stop a timeline recording */
        query_get(req->query, "action", v, sizeof v);
        if (!strcmp(v, "start")) {
            if (session_recording()) { FAIL(409, "already recording"); return; }
            session_rec_start();
            OK("{\"ok\": true, \"recording\": true}");
        } else if (!strcmp(v, "stop")) {
            static Bug b;
            char dir[400];
            if (!session_recording()) { FAIL(409, "not recording"); return; }
            bug_capture(&b, BUG_TIMELINE);
            if (query_get(req->query, "title", v, sizeof v) && v[0]) snprintf(b.title, sizeof b.title, "%s", v);
            if (query_get(req->query, "desc", v, sizeof v)) snprintf(b.desc, sizeof b.desc, "%s", v);
            if (bug_write(&b, dir, sizeof dir, err, sizeof err)) { bug_free(&b); FAIL(500, err); return; }
            OK("{\"ok\": true, \"report_id\": \"%s\", \"title\": \"%s\", \"mode\": \"timeline\", \"frames\": %llu, \"replayable\": %s}",
               b.id, b.title, (unsigned long long)b.frames, b.broken ? "false" : "true");
            bug_free(&b);
        } else FAIL(400, "action=start|stop");
    } else if (!strcmp(p, "/bug/status")) {
        OK("{\"ok\": true, \"recording\": %s, \"frames\": %llu}", session_recording() ? "true" : "false",
           (unsigned long long)session_rec_frames());
    } else if (!strcmp(p, "/verify") && !strcmp(m, "GET")) {   /* the bug-fix verification set (verify.h) */
        resp->body = malloc(196608); resp->len = verify_json((char *)resp->body, 196608); resp->owned = 1;
    } else if (!strcmp(p, "/verify/load") && post) {
        query_get(req->query, "id", v, sizeof v);
        if (verify_load(v, err, sizeof err)) { FAIL(400, err); return; }
        OK("{\"ok\": true, \"state\": \"verify/%s/state.t3s\"}", v);
    } else if (!strcmp(p, "/verify/verdict") && post) {   /* as the menu's OK / KO buttons */
        char verdict[8], note[400];
        query_get(req->query, "id", v, sizeof v);
        query_get(req->query, "verdict", verdict, sizeof verdict);
        query_get(req->query, "note", note, sizeof note);
        if (verify_set(v, verdict, note)) { FAIL(400, "id of the set, verdict=ok|ko"); return; }
        *bug_kick() = 1;                                     /* the 3DS sends it to the gateway */
        if (api_host_verify) api_host_verify(0);
        OK("{\"ok\": true, \"id\": \"%s\", \"verdict\": \"%s\"}", v, verdict);
    } else if (!strcmp(p, "/verify/notify") && post) {    /* after a push: the 3DS rescans and opens it */
        if (api_host_verify) api_host_verify(1);
        OK("{\"ok\": true}");
    } else if (!strcmp(p, "/studio")) {                 /* the FFT map Studio mode (studio_3ds.inc) */
        char act[24], *out;
        int st;
        if (!api_host_studio) { FAIL(404, "the Studio mode is in the 3DS frontend only (Azahar or the console)"); return; }
        if (!query_get(req->query, "act", act, sizeof act)) snprintf(act, sizeof act, "state");
        if (strcmp(act, "state") && !post) { FAIL(405, "POST /studio?act=..."); return; }
        out = malloc(3800);
        st = api_host_studio(act, req->query, out, 3800);
        text(resp, st ? 400 : 200, "%s", out);
        free(out);
    } else if (!strcmp(p, "/config")) do_config(req, resp);
    else if (!strncmp(p, "/fs/", 4)) do_fs(req, resp);
    else FAIL(404, "unknown endpoint");
}
