/* The GLib subset TiEmu's core uses (shim/glib.h), on plain libc. */
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <strings.h>
#include "glib.h"

GList *g_list_append(GList *l, gpointer data)
{
    GList *n = calloc(1, sizeof *n), *t = l;
    n->data = data;
    if (!l) return n;
    while (t->next) t = t->next;
    t->next = n; n->prev = t;
    return l;
}

GList *g_list_delete_link(GList *l, GList *link)
{
    if (!link) return l;
    if (link->prev) link->prev->next = link->next; else l = link->next;
    if (link->next) link->next->prev = link->prev;
    free(link);
    return l;
}

GList *g_list_remove(GList *l, gconstpointer data)
{
    GList *t;
    for (t = l; t; t = t->next)
        if (t->data == data) return g_list_delete_link(l, t);
    return l;
}

GList *g_list_nth(GList *l, guint n)
{
    while (l && n--) l = l->next;
    return l;
}

GList *g_list_find_custom(GList *l, gconstpointer data, GCompareFunc f)
{
    for (; l; l = l->next)
        if (!f(l->data, data)) return l;
    return NULL;
}

guint g_list_length(GList *l)
{
    guint n = 0;
    for (; l; l = l->next) n++;
    return n;
}

void g_list_free(GList *l)
{
    while (l) { GList *n = l->next; free(l); l = n; }
}

struct _GDir { DIR *d; };

GDir *g_dir_open(const gchar *path, guint flags, GError **error)
{
    DIR *d = opendir(path);
    GDir *g;
    (void)flags; if (error) *error = NULL;
    if (!d) return NULL;
    g = malloc(sizeof *g); g->d = d;
    return g;
}

const gchar *g_dir_read_name(GDir *dir)
{
    struct dirent *e;
    while ((e = readdir(dir->d)))
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) return e->d_name;
    return NULL;
}

void g_dir_close(GDir *dir) { closedir(dir->d); free(dir); }

gpointer g_malloc(gsize n) { return n ? malloc(n) : NULL; }
gpointer g_malloc0(gsize n) { return n ? calloc(1, n) : NULL; }
void g_free(gpointer p) { free(p); }
gchar *g_strdup(const gchar *s) { return s ? strdup(s) : NULL; }

gchar *g_strconcat(const gchar *s, ...)
{
    va_list ap; size_t n = 0; const char *p; char *r;
    va_start(ap, s); for (p = s; p; p = va_arg(ap, const char *)) n += strlen(p); va_end(ap);
    r = malloc(n + 1); *r = 0;
    va_start(ap, s); for (p = s; p; p = va_arg(ap, const char *)) strcat(r, p); va_end(ap);
    return r;
}

gchar *g_strdup_printf(const gchar *fmt, ...)
{
    va_list ap; int n; char *r;
    va_start(ap, fmt); n = vsnprintf(NULL, 0, fmt, ap); va_end(ap);
    r = malloc(n + 1);
    va_start(ap, fmt); vsnprintf(r, n + 1, fmt, ap); va_end(ap);
    return r;
}

const gchar *g_basename(const gchar *path)
{
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}

gchar *g_path_get_basename(const gchar *path) { return g_strdup(g_basename(path)); }
const gchar *g_get_tmp_dir(void) { return "/tmp"; }

GList *g_list_sort(GList *l, GCompareFunc f)
{
    GList *a, *b;                                 /* insertion sort of the data pointers */
    for (a = l; a; a = a->next)
        for (b = a->next; b; b = b->next)
            if (f(b->data, a->data) < 0) { gpointer t = a->data; a->data = b->data; b->data = t; }
    return l;
}

gchar **g_strsplit(const gchar *s, const gchar *delim, gint max)
{
    size_t dl = strlen(delim), n = 1, i = 0;
    const char *p, *q;
    char **v;
    for (p = s; (q = strstr(p, delim)) && (max < 1 || (gint)n < max); p = q + dl) n++;
    v = calloc(n + 1, sizeof *v);
    for (p = s; i + 1 < n && (q = strstr(p, delim)); p = q + dl) v[i++] = strndup(p, (size_t)(q - p));
    v[i] = strdup(p);
    return v;
}

void g_strfreev(gchar **v)
{
    gchar **p;
    if (!v) return;
    for (p = v; *p; p++) free(*p);
    free(v);
}

gint g_ascii_strcasecmp(const gchar *a, const gchar *b) { return strcasecmp(a, b); }
