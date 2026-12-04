/* The TiLP types and calls TiEmu's core names (tilibs.h). ti3ds has its own link (src/link.c):
   the cable lines are idle and the TiLP file readers are absent (images: .img only). */
#ifndef TI3DS_TILIBS_SHIM_H
#define TI3DS_TILIBS_SHIM_H
#include "glib.h"

typedef enum { CABLE_NUL = 0, CABLE_ILP = 7 } CableModel;
typedef enum { PORT_0 = 0, PORT_1 } CablePort;
typedef enum { CALC_NONE = 0, CALC_TI89 = 7, CALC_TI89T = 8, CALC_TI92 = 9, CALC_TI92P = 10,
               CALC_V200 = 11 } CalcModel;
#define DFLT_TIMEOUT 15
#define DFLT_DELAY 10
#define DEVICE_TYPE_89 0x98
#define DEVICE_TYPE_92P 0x88

typedef struct {
    CableModel cable_model; CablePort cable_port; int cable_timeout; int cable_delay;
    CalcModel calc_model;
} DeviceOptions;
typedef struct _CableHandle CableHandle;
typedef struct _CalcHandle CalcHandle;

typedef struct _FlashContent FlashContent;
struct _FlashContent {
    int model; uint8_t device_type; uint32_t data_length; uint8_t *data_part; FlashContent *next;
};

static inline int ticables_library_init(void) { return 0; }
static inline int ticables_library_exit(void) { return 0; }
static inline int tifiles_library_init(void) { return 0; }
static inline int tifiles_library_exit(void) { return 0; }
static inline int ticalcs_library_init(void) { return 0; }
static inline int ticalcs_library_exit(void) { return 0; }
static inline int ticables_cable_get_d0(CableHandle *h) { (void)h; return 1; }
static inline int ticables_cable_get_d1(CableHandle *h) { (void)h; return 1; }
static inline int ticables_cable_set_d0(CableHandle *h, int v) { (void)h; (void)v; return 0; }
static inline int ticables_cable_set_d1(CableHandle *h, int v) { (void)h; (void)v; return 0; }
static inline int tifiles_file_is_ti(const char *f) { (void)f; return 0; }
static inline int tifiles_file_is_os(const char *f) { (void)f; return 0; }
static inline FlashContent *tifiles_content_create_flash(int m) { (void)m; return NULL; }
static inline int tifiles_file_read_flash(const char *f, FlashContent *c) { (void)f; (void)c; return -1; }
static inline int tifiles_content_delete_flash(FlashContent *c) { (void)c; return 0; }
#endif
