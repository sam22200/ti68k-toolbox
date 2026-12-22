/* test.c: the ring stack's lattice on the PC against the decoder's (effect_mesh.py
 * through the battle camera, x 0.55), every point of every frame of every actor
 * of the effects pack.py was given. Build: make test (needs x/rs_data.h). */
#include <stdio.h>
#include <stdlib.h>
#include "ringstack.h"
#include "x/rs_data.h"
#include "x/rs_ref.h"

int main(void)
{
    int e, fails = 0;
    for (e = 0; e < RS_EFFECTS; e++) {
        const RsEffect *E = &rs_effects[e];
        const short *ref = rs_refs[e];
        long at = 0, pts = 0, off1 = 0;
        int worst = 0, a;
        for (a = 0; a < E->actors; a++) {
            const RsActor *A = &E->a[a];
            RsState s = { 0, 0, 0 };
            RsLattice L;
            unsigned short step;
            for (step = 0; step < A->to - A->frm; step++) {
                int i, k;
                rs_lattice(A, E->curves, &s, step, &L);
                for (i = 0; i < 9; i++)
                    for (k = 0; k < 8; k++) {
                        int dx = abs(L.x[i][k] - ref[at]), dy = abs(L.y[i][k] - ref[at + 1]);
                        int d = dx > dy ? dx : dy;
                        if (d > worst) worst = d;
                        if (d > 16) off1++;
                        at += 2; pts++;
                    }
            }
        }
        if (at != rs_ref_n[e]) { printf("E%03d: %ld values, the reference has %ld\n", E->id, at, rs_ref_n[e]); fails++; }
        printf("E%03d  %6ld points  worst %.2f px  over 1 px: %ld\n", E->id, pts, worst / 16.0, off1);
        if (off1) fails++;
    }
    printf(fails ? "ringstack test: FAILED\n" : "ringstack test: every point within 1 px of the decoder\n");
    return fails != 0;
}
