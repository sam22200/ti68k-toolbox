/* The part of GLib that TiEmu's core uses, implemented in src/glib.c (no GLib on the 3DS). */
#ifndef TI3DS_GLIB_H
#define TI3DS_GLIB_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>

typedef char gchar;
typedef int gint;
typedef unsigned int guint;
typedef int gboolean;
typedef void *gpointer;
typedef const void *gconstpointer;
typedef long glong;
typedef unsigned long gulong;
typedef size_t gsize;
typedef uint8_t guint8;
typedef uint16_t guint16;
typedef uint32_t guint32;
typedef int16_t gint16;
typedef int32_t gint32;
typedef double gdouble;
typedef float gfloat;
typedef int (*GCompareFunc)(gconstpointer a, gconstpointer b);
typedef gboolean (*GSourceFunc)(gpointer data);

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define GINT_TO_POINTER(i) ((gpointer)(intptr_t)(i))
#define GPOINTER_TO_INT(p) ((gint)(intptr_t)(p))
#define G_BEGIN_DECLS
#define G_END_DECLS
#define G_CONST_RETURN const
#define G_LOCK_DEFINE(n) int n##__lock
#define G_LOCK_EXTERN(n) extern int n##__lock
#define G_LOCK(n) ((void)0)
#define G_UNLOCK(n) ((void)0)
typedef struct _GNode GNode;
#define G_DIR_SEPARATOR '/'
#define G_DIR_SEPARATOR_S "/"

typedef struct _GList GList;
struct _GList { gpointer data; GList *next, *prev; };
#define g_list_next(l) ((l) ? (l)->next : NULL)
GList *g_list_append(GList *l, gpointer data);
GList *g_list_remove(GList *l, gconstpointer data);
GList *g_list_delete_link(GList *l, GList *link);
GList *g_list_nth(GList *l, guint n);
GList *g_list_find_custom(GList *l, gconstpointer data, GCompareFunc f);
guint g_list_length(GList *l);
GList *g_list_sort(GList *l, GCompareFunc f);
gchar **g_strsplit(const gchar *s, const gchar *delim, gint max);
void g_strfreev(gchar **v);
gint g_ascii_strcasecmp(const gchar *a, const gchar *b);
#define GUINT16_FROM_BE(v) ((guint16)((((guint16)(v)) >> 8) | (((guint16)(v)) << 8)))
#define GUINT16_TO_BE(v) GUINT16_FROM_BE(v)
#define GUINT32_FROM_BE(v) __builtin_bswap32((guint32)(v))
#define GUINT32_TO_BE(v) GUINT32_FROM_BE(v)
void g_list_free(GList *l);

typedef struct { int domain, code; char *message; } GError;
typedef struct _GDir GDir;
GDir *g_dir_open(const gchar *path, guint flags, GError **error);
const gchar *g_dir_read_name(GDir *dir);
void g_dir_close(GDir *dir);

gpointer g_malloc(gsize n);
gpointer g_malloc0(gsize n);
void g_free(gpointer p);
gchar *g_strdup(const gchar *s);
gchar *g_strconcat(const gchar *s, ...);
gchar *g_strdup_printf(const gchar *fmt, ...);
const gchar *g_basename(const gchar *path);
gchar *g_path_get_basename(const gchar *path);
const gchar *g_get_tmp_dir(void);
#endif
