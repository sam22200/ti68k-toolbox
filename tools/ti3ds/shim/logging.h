#ifndef TI3DS_LOGGING_H
#define TI3DS_LOGGING_H
#include "glib.h"
#include "intl.h"
void tiemu_debug(const gchar *format, ...);
void tiemu_info(const gchar *format, ...);
void tiemu_message(const gchar *format, ...);
void tiemu_warning(const gchar *format, ...);
void tiemu_critical(const gchar *format, ...);
void tiemu_error(const gchar *format, ...);
#endif
