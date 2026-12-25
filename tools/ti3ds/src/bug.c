/* ti3ds bug reports (bug.h): capture, render, write. Shared by the 3DS UI and the API. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "bug.h"
#include "png.h"
#include "state.h"
#include "session.h"
#include "monitor.h"

#ifndef TI3DS_GIT
#define TI3DS_GIT "dev"
#endif

static volatile int kick;
volatile int *bug_kick(void) { return &kick; }

void bug_free(Bug *b)
{
    free(b->annot); free(b->state); free(b->pre); free(b->inputs); free(b->journal);
    b->annot = NULL; b->state = NULL; b->pre = NULL; b->inputs = NULL; b->journal = NULL;
}

void bug_capture(Bug *b, int mode)
{
    bug_free(b);
    emu_lcd(b->lv, &b->levels);
    b->journal = monitor_journal(60);
    session_random_hex(b->id, 16, 0);
    session_bug_name(b->title, sizeof b->title);
    b->desc[0] = 0;
    b->mode = mode;
    b->shot = 1;
    b->broken = 0;
    b->frames = 0;
    if (mode == BUG_TIMELINE) {
        if (session_rec_stop(&b->state, &b->state_len, &b->inputs, &b->broken) == 0) {
            const char *f = strstr(b->inputs ? b->inputs : "", "# frames ");
            if (f) b->frames = strtoull(f + 9, NULL, 10);
        }
    } else {
        if (config_get_int("bug_states", 1)) {
            b->state_len = t3s_save(&b->state);
            if (session_preroll(&b->pre, &b->pre_len, &b->inputs)) { b->pre = NULL; b->inputs = NULL; }
        }
    }
}

/* the report picture: the four greys, red pen strokes on top when annotated */
uint8_t *bug_render(const Bug *b, int annotated, int *channels)
{
    int x, y, rgb = annotated && b->annot;
    uint8_t *p = malloc((size_t)BUG_W * BUG_H * (rgb ? 3 : 1));
    *channels = rgb ? 3 : 1;
    for (y = 0; y < BUG_H; y++)
        for (x = 0; x < BUG_W; x++) {
            uint8_t g = (uint8_t)(255 - b->lv[(y / 2) * EMU_LCD_W + x / 2] * 255 / (b->levels ? b->levels : 1));
            if (!rgb) { p[y * BUG_W + x] = g; continue; }
            uint8_t *q = p + 3 * (y * BUG_W + x);
            if (b->annot[y * BUG_W + x]) { q[0] = 230; q[1] = 30; q[2] = 40; }
            else { q[0] = q[1] = q[2] = g; }
        }
    return p;
}

static void json_escape(char *out, size_t n, const char *s)
{
    size_t i = 0;
    for (; *s && i + 3 < n; s++) {
        if (*s == '"' || *s == '\\') { out[i++] = '\\'; out[i++] = *s; }
        else if (*s == '\n') { out[i++] = '\\'; out[i++] = 'n'; }
        else if ((unsigned char)*s >= 32) out[i++] = *s;
    }
    out[i] = 0;
}

static int put_file(const char *dir, const char *name, const void *d, size_t n)
{
    char path[400];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(f = fopen(path, "wb"))) return -1;
    if (n && fwrite(d, 1, n, f) != n) { fclose(f); return -1; }
    return fclose(f);
}

static int put_png(const char *dir, const char *name, const Bug *b, int annotated)
{
    int ch;
    uint8_t *pix = bug_render(b, annotated, &ch), *png;
    size_t n = png_encode(pix, BUG_W, BUG_H, ch, &png);
    int r = put_file(dir, name, png, n);
    free(pix); free(png);
    return r;
}

int bug_write(Bug *b, char *dir, size_t dn, char *err, size_t errlen)
{
    char root[300], tmp[400], title[160], desc[1400], *meta, when[32], build[80], att[300] = "";
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    int bad = 0, delta = 0;
    size_t cap = 3000 + (b->journal ? strlen(b->journal) : 0);
    if (!(meta = malloc(cap))) { snprintf(err, errlen, "no memory"); return -1; }
    snprintf(root, sizeof root, "%s/bug-reports", session_root());
    mkdir(session_root(), 0777); mkdir(root, 0777);
    snprintf(tmp, sizeof tmp, "%s/.tmp-%s", root, b->id);
    snprintf(dir, dn, "%s/%s", root, b->id);
    mkdir(tmp, 0777);
#define ATT(name) do { strncat(att, att[0] ? ", \"" name "\"" : "\"" name "\"", sizeof att - strlen(att) - 1); } while (0)
    if (b->shot) {
        bad |= put_png(tmp, "screenshot.png", b, 1);
        ATT("screenshot.png");
        if (b->annot) { bad |= put_png(tmp, "screenshot-raw.png", b, 0); ATT("screenshot-raw.png"); }
    }
    /* states as T3SD deltas against the pushed build (~260 KB, not 2.9 MB); a snapshot whose
       pre-roll replays sends no state.t3s: the gateway replays pre.t3s + pre-inputs.log to it
       (checked by the RAM hash) */
    {
        uint8_t *base = NULL;
        size_t bn = 0;
        const char *bname = config_get("base_state", "");
        if (bname[0]) {
            char bp[400];
            FILE *f;
            snprintf(bp, sizeof bp, "%s/%s", session_root(), bname);
            if ((f = fopen(bp, "rb"))) {
                long l;
                fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
                if (l > 0 && (base = malloc((size_t)l)) && fread(base, 1, (size_t)l, f) == (size_t)l) bn = (size_t)l;
                fclose(f);
            }
        }
#define PUT_STATE(name, data, len) do { uint8_t *d_ = NULL; size_t dl_ = bn ? t3s_delta(data, len, base, bn, bname, &d_) : 0; \
            bad |= dl_ ? put_file(tmp, name, d_, dl_) : put_file(tmp, name, data, len); free(d_); \
            delta |= dl_ != 0; ATT(name); } while (0)
        if (b->mode == BUG_SNAPSHOT) {
            if (b->pre && b->inputs) {
                PUT_STATE("pre.t3s", b->pre, b->pre_len);
                bad |= put_file(tmp, "pre-inputs.log", b->inputs, strlen(b->inputs)); ATT("pre-inputs.log");
            } else if (b->state) PUT_STATE("state.t3s", b->state, b->state_len);   /* no pre-roll to replay */
        } else if (b->state && b->inputs) {
            PUT_STATE("start.t3s", b->state, b->state_len);
            bad |= put_file(tmp, "inputs.log", b->inputs, strlen(b->inputs)); ATT("inputs.log");
        }
#undef PUT_STATE
        free(base);
    }
    strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", tm);
    json_escape(title, sizeof title, b->title);
    json_escape(desc, sizeof desc, b->desc);
    snprintf(build, sizeof build, "%s", session_last_state());
    if (!strncmp(build, "builds/", 7)) {
        char *s = strchr(build + 7, '/');
        if (s) *s = 0;
        memmove(build, build + 7, strlen(build + 7) + 1);
    }
    snprintf(meta, cap,
             "{\"report_id\": \"%s\", \"mode\": \"%s\", \"title\": \"%s\", \"description\": \"%s\", "
             "\"created_at\": \"%s\", \"clock\": \"console local time\", \"program\": \"%s\", \"archive\": \"%s\", "
             "\"game_build\": \"%s\", \"emulator_build\": \"ti3ds %s\", \"screenshot_attached\": %s, "
             "\"annotated\": %s, \"timeline_frames\": %llu, \"replayable\": %s, \"lcd_hash\": \"%08lx\", "
             "\"emulated_s\": %.1f, \"states\": \"%s\", \"base_state\": \"%s\", \"attachments\": [%s], \"journal\": %s}",
             b->id, b->mode == BUG_TIMELINE ? "timeline" : "snapshot", title, desc, when, session_program(),
             config_get("archive", ""), build, TI3DS_GIT, b->shot ? "true" : "false", b->annot ? "true" : "false",
             (unsigned long long)b->frames, b->inputs && !b->broken ? "true" : "false",
             (unsigned long)emu_lcd_hash(), emu_total_cycles() / (double)(emu_cycles_per_frame() * EMU_FPS),
             delta ? "delta" : "full", delta ? config_get("base_state", "") : "", att, b->journal ? b->journal : "[]");
    bad |= put_file(tmp, "report.json", meta, strlen(meta));
    free(meta);
    if (bad || rename(tmp, dir)) {
        snprintf(err, errlen, "SD: report not written (full?)");
        session_log("bug %s: SD write failed", b->id);
        return -1;
    }
    session_log("bug %s written (%s): %s", b->id, b->mode == BUG_TIMELINE ? "timeline" : "snapshot", b->title);
    kick = 1;
    return 0;
}
