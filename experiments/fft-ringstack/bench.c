/* bench.c: the ring stack prototype under ti-cycles, every frame of every effect
 * pack.py was given, drawn over a grey board. Prints, per effect: its id, its
 * frames, the worst frame's cycles, the mean, and the frame of the worst; a shot
 * on demand (--arg). Not a game program: it touches no I/O port. */
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#include "../../tools/m68kbench/bench.h"
#include "ringstack.h"
#include "x/rs_data.h"

#define PLANE 0xF00

static void board(unsigned char *p)            /* light grey, a dark grey checker */
{
    unsigned short y, b;
    for (y = 0; y < 128; y++)
        for (b = 0; b < 30; b++) {
            p[y * 30 + b] = (y & 4) ? 0xF0 : 0x0F;            /* light plane */
            p[PLANE + y * 30 + b] = (y & 4) ? 0x0F : 0x00;     /* dark plane */
        }
}

static void play(const RsEffect *E, unsigned char *scr, short shot_at)
{
    RsState st[8];
    unsigned short f, a;
    unsigned long worst = 0, sum = 0, c0, c;
    short worst_f = 0;
    for (a = 0; a < E->actors && a < 8; a++) st[a].spin = 0, st[a].radius_offset = 0, st[a].radius_speed = 0;
    for (f = 0; f < E->frames; f++) {
        board(scr);
        c0 = BENCH_CYCLES;
        BENCH_BEGIN(1);
        for (a = 0; a < E->actors; a++) {
            const RsActor *A = &E->a[a];
            if (f >= A->frm && f < A->to)
                rs_draw(A, E->curves, &st[a], (unsigned short)(f - A->frm), 80, 70, scr, scr + PLANE);
        }
        BENCH_END(1);
        c = BENCH_CYCLES - c0;
        sum += c;
        if (c > worst) { worst = c; worst_f = (short)f; }
        if ((short)f == shot_at) BENCH_SHOT(scr);
    }
    BENCH_VALUE(E->id);
    BENCH_VALUE(E->frames);
    BENCH_VALUE(worst);
    BENCH_VALUE(sum / E->frames);
    BENCH_VALUE(worst_f);
}

void _main(void)
{
    unsigned char *scr = malloc(2 * PLANE);
    short e, arg = BENCH_ARG;
    if (!scr) return;
    BENCH_NAME(1, "rs_draw, every live actor of a frame");
    /* --arg E*1000+F: a shot of effect E (its index in rs_data.h) at frame F */
    for (e = 0; e < RS_EFFECTS; e++) play(&rs_effects[e], scr, arg >= 0 && arg / 1000 == e ? arg % 1000 : -1);
    free(scr);
}
