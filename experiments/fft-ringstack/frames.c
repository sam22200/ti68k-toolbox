/* frames.c: every frame of every effect in x/rs_data.h drawn on the PC over the
 * bench's grey board, written as raw planes (7,680 bytes a frame: light, then dark
 * at +0xF00) for sheet.py and for comparing variants pixel by pixel. */
#include <stdio.h>
#include <string.h>
#include "ringstack.h"
#include "x/rs_data.h"

static unsigned char scr[2 * 0xF00];

static void board(unsigned char *p)
{
    int y, b;
    for (y = 0; y < 128; y++)
        for (b = 0; b < 30; b++) {
            p[y * 30 + b] = (y & 4) ? 0xF0 : 0x0F;
            p[0xF00 + y * 30 + b] = (y & 4) ? 0x0F : 0x00;
        }
}

int main(int argc, char **argv)
{
    int e;
    FILE *o = argc > 1 ? fopen(argv[1], "wb") : NULL;
    if (!o) { fprintf(stderr, "usage: frames OUT.bin\n"); return 1; }
    for (e = 0; e < RS_EFFECTS; e++) {
        const RsEffect *E = &rs_effects[e];
        RsState st[8];
        int a, f;
        memset(st, 0, sizeof st);
        for (f = 0; f < E->frames; f++) {
            board(scr);
            for (a = 0; a < E->actors && a < 8; a++) {
                const RsActor *A = &E->a[a];
                if (f >= A->frm && f < A->to)
                    rs_draw(A, E->curves, &st[a], (unsigned short)(f - A->frm), 80, 70, scr, scr + 0xF00);
            }
            fwrite(scr, 1, sizeof scr, o);
        }
    }
    fclose(o);
    return 0;
}
