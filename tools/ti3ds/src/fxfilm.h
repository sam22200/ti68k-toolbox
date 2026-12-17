/* The FFT map Studio's effect preview, filmed by the emulator itself (user 2026-12-16: the
   3DS's own TI engine, no PC round trip per choice): map N's battle made ready by the PC
   (games/fft/studio/fxprev.py: a state and a plan, studio/fxprev/NNN/), this choice of surface
   effects written into the archived descriptor, the battle frozen on its KO-to-loot pause
   (no HUD, no cursor, the camera held on a hidden unit), then the view's 160x100 windows
   filmed one after the other, a picture a game frame, laid into one whole-view film.
   Shared by the 3DS (the Effets page, in the emulation thread) and the PC host (/fxfilm). */
#ifndef TI3DS_FXFILM_H
#define TI3DS_FXFILM_H
#include <stddef.h>
#include <stdint.h>

typedef struct FxPlan FxPlan;
typedef struct FxJob FxJob;
typedef struct {
    int w, h, n;              /* the view's size (w a multiple of 4), its frames */
    uint8_t *fr;              /* n frames of w * h / 4 bytes: 2 bits a pixel, MSB first, 0 white */
    uint8_t *cov;             /* w * h bits, MSB first: 1 the engine's pixel (a window, no Studio unit) */
    int rx0, ry0, rx1, ry1;   /* what the battle's camera reaches of the view (the rest: greyed) */
} FxFilm;

FxPlan *fxfilm_plan_load(const char *path, char *err, size_t n);
FxPlan *fxfilm_plan_parse(const char *text, size_t len, char *err, size_t n);
void fxfilm_plan_free(FxPlan *p);
const char *fxfilm_plan_key(const FxPlan *p);          /* the route the state was made for */
const char *fxfilm_plan_state(const FxPlan *p);        /* its state, relative to the data folder */
int fxfilm_plan_view(const FxPlan *p, int rot, int *w, int *h);   /* 0: the map does not keep it */

/* the effects block of a choice: water "1,24d,base" ('base': the map's glints wanted), weather
   "38:low,52b" (a spot effect: the plan's cells). Its size, 0 on an unknown id (err). */
size_t fxfilm_block(const FxPlan *p, const char *water, const char *weather, uint8_t *out, size_t cap,
                    char *err, size_t n);

/* a film of `frames` pictures a window on view rot; the machine must hold the plan's state
   (loaded once: a film leaves it ready for the next). step: up to `budget` emulated frames,
   1 done, 0 more to do, -1 failed (fxfilm_error). */
FxJob *fxfilm_start(const FxPlan *p, int rot, const char *water, const char *weather, int frames,
                    char *err, size_t n);
int fxfilm_step(FxJob *j, int budget);
int fxfilm_progress(const FxJob *j);                   /* 0..100 */
const char *fxfilm_error(const FxJob *j);
uint64_t fxfilm_emulated(const FxJob *j);              /* emulated frames so far */
FxFilm *fxfilm_take(FxJob *j);                         /* the film (the job freed); NULL if not done */
void fxfilm_abort(FxJob *j);
void fxfilm_free(FxFilm *f);
#endif
