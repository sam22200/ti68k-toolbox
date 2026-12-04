/* ti3ds session: what both hosts share around the emulator: timed key/text input, frame
   stepping with the link, LCD pictures, configuration, the data folder (states, shots...). */
#ifndef TI3DS_SESSION_H
#define TI3DS_SESSION_H
#include <stddef.h>
#include <stdint.h>

void session_init(const char *image_path);
const char *session_root(void);          /* data folder: PC $TI3DS_ROOT or ./ti3ds-data, 3DS sdmc:/ti89 */
void session_set_root(const char *root);
const char *session_image(void);

void session_frame(void);                /* one 60 Hz frame: queued input, emulation, link */
int session_speed(void);                 /* frames emulated per host frame: 0 paused, 1 real time */
void session_set_speed(int x);

/* input */
void session_keys(const char *tokens);   /* "HOME CLEAR fftstory() ENTER": key names tap, other words type */
void session_type(const char *text);
void session_script(const char *lines);  /* ti-play lines "<frame> <keys...>" held until the next line */
int session_queue_busy(void);
void session_run_queue(void);            /* emulate until the input queue is empty (+ a few frames) */
void session_hold(int tikey, int down);  /* a host button held (3DS pad, touch keyboard) */

/* pictures */
size_t session_png(uint8_t **out, int scale);       /* LCD in greys, scale 1..4 */
int session_shot(char *name, size_t n);             /* PNG into <root>/shots/, its file name */

/* configuration: key=value pairs persisted in <root>/ti3ds.cfg */
const char *config_get(const char *key, const char *dflt);
int config_get_int(const char *key, int dflt);
void config_set(const char *key, const char *value);
void config_save(void);
size_t config_json(char *out, size_t n);

/* named states in <root>/states/NAME.t3s */
int session_state_save(const char *name, char *err, size_t n);
int session_state_load(const char *name, char *err, size_t n);
const char *session_last_state(void);
void session_note_state(const char *name);   /* a state loaded from elsewhere (builds/...) */

uint64_t session_frames(void);

/* journal: a ring in memory (GET /log) and <root>/ti3ds.log */
void session_log(const char *fmt, ...);
size_t session_log_text(char *out, size_t n, int lines);

/* pairing with the PC: a code shown on the console while pairing is open, then a token */
void session_set_pair_code(const char *code);   /* "" closes pairing */
const char *session_pair_code(void);
void session_random_hex(char *out, int digits, int decimal);
const char *session_program(void);              /* the program last run (bug report names) */
void session_set_program(const char *name);
void session_bug_name(char *out, size_t n);

/* input recording for exact replays (same core, deterministic): a rolling pre-roll (checkpoint
   every 10 s, the inputs since the older one: 10-20 s) and explicit timeline recordings.
   inputs.log: "# frames N", "# end_ram H", then "<frame> K <tikey> <0|1>" / "<frame> T <text>" */
void session_note_jump(const char *why);       /* state load, link send, reset: replay breaks */
int session_preroll(uint8_t **state, size_t *len, char **inputs);
void session_rec_start(void);
int session_recording(void);                  /* recording, or stopped at timeline_max */
int session_rec_autostopped(void);            /* timeline_max (s, default 60) reached: waits for its report */
uint64_t session_rec_frames(void);
int session_rec_stop(uint8_t **state, size_t *len, char **inputs, int *broken);    /* <archive>_<DD-MM>_<XYZ>_<NN>, see session.c */
#endif
