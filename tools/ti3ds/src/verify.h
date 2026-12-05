/* ti3ds bug-fix verification: states the PC made on a fixed build, just before where each bug
   was, for the tester to load on the console and judge OK (fixed) or KO (still broken). One folder
   per bug report, <root>/verify/<report_id>/, written by `ti-3ds bugs verify-push`:
     info.txt      key=value lines: order, title, desc (the report's description), fix (the PC's
                   triage note), severity, build (the fixed build), pushed
     state.t3s     the state, a T3SD delta against the pushed build (state.h) or a whole T3S1
     thumb.bin     the report's screenshot at the LCD's size: "T3TH", u16 w, u16 h, RGB565 LE
     verdict.txt   the tester's: verdict=ok|ko, note, at (console clock), build
     verdict-sent  the PC's gateway took it (removed when the verdict changes) */
#ifndef TI3DS_VERIFY_H
#define TI3DS_VERIFY_H
#include <stddef.h>

typedef struct {
    char id[40], title[64], desc[700], fix[400], severity[16], build[64];
    char verdict[4], note[400], at[24];    /* verdict "" (to test), "ok", "ko" */
    long order;
    int sent;                              /* the verdict reached the PC */
} VerifyItem;

int verify_scan(VerifyItem *items, int max);       /* the set, by push order; returns the count */
int verify_load(const char *id, char *err, size_t n);                   /* its state; 0 = ok */
int verify_set(const char *id, const char *verdict, const char *note);  /* verdict.txt; 0 = ok */
int verify_unsent(void);                           /* verdicts the PC has not taken yet */
size_t verify_json(char *out, size_t n);           /* GET /verify */
#endif
