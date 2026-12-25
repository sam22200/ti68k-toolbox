/* ti3ds bug reports, one format for both modes, written to <root>/bug-reports/<id>/:
     report.json            mode "snapshot" | "timeline", title, description, context, attachments
     screenshot.png         what the report shows (annotated in red when drawn on), 320x200 greys
     screenshot-raw.png     the capture without annotation, when annotated
     pre.t3s, pre-inputs.log    snapshot: the 10-20 s before, as checkpoint + inputs (replayable;
                            the gateway replays them to state.t3s, the machine at the bug)
     state.t3s              snapshot: sent only when the pre-roll cannot replay
   States are T3SD deltas against the pushed build when one is known (state.h, ~260 KB).
     start.t3s, inputs.log      timeline: the recording, as start state + inputs (replayable)
   A replay (ti3ds-pc --load start.t3s --replay inputs.log) must end on the recorded RAM hash. */
#ifndef TI3DS_BUG_H
#define TI3DS_BUG_H
#include <stddef.h>
#include <stdint.h>
#include "emu.h"

enum { BUG_SNAPSHOT, BUG_TIMELINE };
#define BUG_W 320
#define BUG_H 200

typedef struct {
    char id[20], title[64], desc[700];
    int mode, shot, levels, broken;
    uint8_t lv[EMU_LCD_W * EMU_LCD_H];     /* the game when the report opened, before any overlay */
    uint8_t *annot;                        /* BUG_W x BUG_H mask of red pen pixels, or NULL */
    uint8_t *state; size_t state_len;      /* snapshot: now; timeline: the start */
    uint8_t *pre; size_t pre_len;          /* snapshot: the pre-roll checkpoint */
    char *inputs;                          /* timeline inputs, or the pre-roll's */
    char *journal;                         /* the last events (monitor_journal), in report.json */
    uint64_t frames;
} Bug;

void bug_capture(Bug *b, int mode);        /* screen, id, automatic title, states and inputs */
void bug_free(Bug *b);
int bug_write(Bug *b, char *dir, size_t n, char *err, size_t errlen);   /* SD first; 0 = ok */
uint8_t *bug_render(const Bug *b, int annotated, int *channels);         /* BUG_W x BUG_H pixels */
volatile int *bug_kick(void);              /* set when a report waits to be sent (hosts poll it) */
#endif
