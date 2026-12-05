/* ti3ds bug-fix verification set (verify.h): read on both hosts, verdicts written to the data
   folder first; the 3DS host sends them to the PC's gateway (POST /v1/verify/<id>) with its
   pending bug reports, and `ti-3ds bugs verify-pull` reads them from here too. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include "state.h"
#include "session.h"
#include "verify.h"

static int valid_id(const char *id)
{
    size_t i, n = strlen(id);
    if (!n || n >= sizeof ((VerifyItem *)0)->id) return 0;
    for (i = 0; i < n; i++)
        if (!(id[i] == '-' || id[i] == '_' || (id[i] >= '0' && id[i] <= '9') || ((id[i] | 32) >= 'a' && (id[i] | 32) <= 'z'))) return 0;
    return 1;
}

static void path_of(char *out, size_t n, const char *id, const char *name)
{
    snprintf(out, n, "%s/verify/%s/%s", session_root(), id, name);
}

/* key=value lines into the fields that exist */
static void read_kv(const char *path, VerifyItem *v)
{
    char line[1024];
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '='), *e;
        if (!eq) continue;
        *eq++ = 0;
        if ((e = strpbrk(eq, "\r\n"))) *e = 0;
#define KV(k, field) else if (!strcmp(line, k)) snprintf(v->field, sizeof v->field, "%s", eq)
        if (!strcmp(line, "order")) v->order = atol(eq);
        KV("title", title); KV("desc", desc); KV("fix", fix); KV("severity", severity); KV("build", build);
        KV("verdict", verdict); KV("note", note); KV("at", at);
#undef KV
    }
    fclose(f);
}

static int by_order(const void *a, const void *b)
{
    const VerifyItem *x = a, *y = b;
    return x->order != y->order ? (x->order < y->order ? -1 : 1) : strcmp(x->id, y->id);
}

int verify_scan(VerifyItem *items, int max)
{
    char dir[400], path[500];
    DIR *d;
    struct dirent *e;
    struct stat st;
    int n = 0;
    snprintf(dir, sizeof dir, "%s/verify", session_root());
    if (!(d = opendir(dir))) return 0;
    while ((e = readdir(d)) && n < max) {
        VerifyItem *v = &items[n];
        if (e->d_name[0] == '.' || !valid_id(e->d_name)) continue;
        path_of(path, sizeof path, e->d_name, "info.txt");
        if (stat(path, &st)) continue;
        memset(v, 0, sizeof *v);
        snprintf(v->id, sizeof v->id, "%s", e->d_name);
        read_kv(path, v);
        path_of(path, sizeof path, e->d_name, "verdict.txt");
        read_kv(path, v);
        if (strcmp(v->verdict, "ok") && strcmp(v->verdict, "ko")) v->verdict[0] = 0;
        path_of(path, sizeof path, e->d_name, "verdict-sent");
        v->sent = v->verdict[0] && !stat(path, &st);
        n++;
    }
    closedir(d);
    qsort(items, (size_t)n, sizeof *items, by_order);
    return n;
}

int verify_load(const char *id, char *err, size_t n)
{
    char path[500], rel[120];
    FILE *f;
    unsigned char head[10];
    size_t got = 0;
    if (!valid_id(id)) { snprintf(err, n, "bad id"); return -1; }
    path_of(path, sizeof path, id, "state.t3s");
    if ((f = fopen(path, "rb"))) { got = fread(head, 1, sizeof head, f); fclose(f); }
    if (t3s_load_file(path, err, n)) { session_log("verify %s: %s", id, err); return -1; }
    snprintf(rel, sizeof rel, "verify/%s/state.t3s", id);
    session_note_state(rel);
    if (got == sizeof head && !memcmp(head, "T3SD", 4)) {   /* its build: new bug reports' deltas use it */
        char base[300];
        size_t nl = (size_t)(head[8] | head[9] << 8);
        if ((f = fopen(path, "rb")) && nl < sizeof base && !fseek(f, 10, SEEK_SET) && fread(base, 1, nl, f) == nl) {
            base[nl] = 0;
            config_set("base_state", base);
        }
        if (f) fclose(f);
    }
    session_log("verify %s: state loaded", id);
    return 0;
}

int verify_set(const char *id, const char *verdict, const char *note)
{
    VerifyItem v;
    char path[500], tmp[520], clean[400], when[24];
    time_t now = time(NULL);
    struct stat st;
    size_t i;
    FILE *f;
    if (!valid_id(id) || (strcmp(verdict, "ok") && strcmp(verdict, "ko"))) return -1;
    path_of(path, sizeof path, id, "info.txt");
    if (stat(path, &st)) return -1;
    memset(&v, 0, sizeof v);
    read_kv(path, &v);
    snprintf(clean, sizeof clean, "%s", note ? note : "");
    for (i = 0; clean[i]; i++) if (clean[i] == '\n' || clean[i] == '\r') clean[i] = ' ';
    strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", localtime(&now));
    path_of(path, sizeof path, id, "verdict.txt");
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "w"))) return -1;
    fprintf(f, "verdict=%s\nnote=%s\nat=%s\nbuild=%s\n", verdict, clean, when, v.build);
    if (fclose(f)) { remove(tmp); return -1; }
    remove(path);
    if (rename(tmp, path)) return -1;
    path_of(path, sizeof path, id, "verdict-sent");
    remove(path);
    session_log("verify %s: %s%s%s", id, verdict, clean[0] ? ", " : "", clean);
    return 0;
}

int verify_unsent(void)
{
    static VerifyItem items[64];
    int n = verify_scan(items, 64), i, k = 0;
    for (i = 0; i < n; i++) k += items[i].verdict[0] && !items[i].sent;
    return k;
}

static size_t esc(char *out, size_t n, const char *s)
{
    size_t i = 0;
    for (; *s && i + 3 < n; s++) {
        if (*s == '"' || *s == '\\') out[i++] = '\\';
        out[i++] = (unsigned char)*s < 32 ? ' ' : *s;
    }
    out[i] = 0;
    return i;
}

size_t verify_json(char *out, size_t n)
{
    static VerifyItem items[64];
    int cnt = verify_scan(items, 64), i;
    size_t at = (size_t)snprintf(out, n, "{\"ok\": true, \"items\": [");
    for (i = 0; i < cnt && at + 2200 < n; i++) {
        char t[130], d[1400], no[800];
        const VerifyItem *v = &items[i];
        esc(t, sizeof t, v->title); esc(d, sizeof d, v->desc); esc(no, sizeof no, v->note);
        at += (size_t)snprintf(out + at, n - at, "%s{\"id\": \"%s\", \"order\": %ld, \"title\": \"%s\", \"desc\": \"%s\", "
                               "\"build\": \"%s\", \"verdict\": \"%s\", \"note\": \"%s\", \"at\": \"%s\", \"sent\": %s}",
                               i ? ", " : "", v->id, v->order, t, d, v->build, v->verdict, no, v->at, v->sent ? "true" : "false");
    }
    at += (size_t)snprintf(out + at, n - at, "]}");
    return at;
}
