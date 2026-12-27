/* games/fft/studio/test_lookkit.py's C side: src/lookkit.h on the PC, every case of a
   manifest compared with the PC's own picture.
     K kit expect nlooks            a kit file and the pictures expected (GREYS bytes, window)
     L style contrast brightness shadow colour rim outline matter crisp light seams features noff [pal step]... nel [name treatment]... volumes fold relight relight_view
                                    nviews [r relight view]... under thresholds unify blocks trees edge
     W mode tone t expect           the water's frame t over the kit's first expected picture
   Prints the looks that differ; exit 1 when one does. */
#include <stdio.h>
#include "../src/lookkit.h"

static unsigned char *slurp(const char *path, unsigned *n)
{
    FILE *f = fopen(path, "rb");
    long len;
    unsigned char *b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(len ? len : 1);
    if (b && fread(b, 1, len, f) != (size_t)len) { free(b); b = NULL; }
    fclose(f);
    *n = (unsigned)len;
    return b;
}

int main(int argc, char **argv)
{
    static const unsigned char greys[4] = { 255, 170, 85, 0 };
    char line[512], kp[256], ep[256];
    FILE *m = argc > 1 ? fopen(argv[1], "r") : NULL;
    LookKit k;
    unsigned char *exp = NULL, *out = NULL;
    unsigned en = 0, kn, looks = 0, bad = 0, li = 0, nwire = 0;
    int have = 0;
    if (!m) { fprintf(stderr, "usage: lookkit_test MANIFEST\n"); return 2; }
    memset(&k, 0, sizeof k);
    while (fgets(line, sizeof line, m)) {
        if (line[0] == 'K') {
            unsigned char *b;
            const char *why;
            int nl;
            if (have) { lookkit_free(&k); free(exp); free(out); }
            int rot = -1;
            if (sscanf(line, "K %255s %255s %d %d", kp, ep, &nl, &rot) < 3 || !(b = slurp(kp, &kn))) { fprintf(stderr, "bad %s", line); return 2; }
            if ((why = lookkit_parse(b, kn, &k))) { fprintf(stderr, "%s: %s\n", kp, why); return 2; }
            k.rot = rot;                          /* the view it draws: a look's per-view lighting */
            free(b);
            exp = slurp(ep, &en);
            out = malloc((size_t)k.W * k.rows);
            have = 1; li = 0;
        } else if (line[0] == 'W' && have) {      /* lookkit_water over the first look's picture */
            char wp[256];
            int mode, tone, t, x, y, g, diff = 0;
            unsigned wn;
            unsigned char *w;
            if (sscanf(line, "W %d %d %d %255s", &mode, &tone, &t, wp) != 4 || !(w = slurp(wp, &wn))) { fprintf(stderr, "bad %s", line); return 2; }
            for (y = 0; y < k.rows; y++)
                for (x = 0; x < k.W; x++) {
                    for (g = 0; g < 3 && greys[g] != exp[y * k.W + x]; g++) ;
                    diff += greys[lookkit_water(&k, g, x, y, t, mode, tone)] != w[y * k.W + x];
                }
            looks++;
            if (diff) { bad++; printf("C %s water %d/%d/%d: %d px differ\n", kp, mode, tone, t, diff); }
            free(w);
        } else if (line[0] == 'L' && have) {
            LookParams p;
            char *s = line + 2, *e;
            int j, x, y, diff = 0;
            memset(&p, 0, sizeof p);
            p.style = (int)strtol(s, &e, 10); s = e;
            p.contrast = strtod(s, &e); s = e;
            p.brightness = strtod(s, &e); s = e;
            p.shadow = strtod(s, &e); s = e;
            p.colour = strtod(s, &e); s = e;
            p.rim = (int)strtol(s, &e, 10); s = e;
            p.outline = (int)strtol(s, &e, 10); s = e;
            p.matter = strtod(s, &e); s = e;
            p.crisp = strtod(s, &e); s = e;
            p.light = strtod(s, &e); s = e;
            p.seams = (int)strtol(s, &e, 10); s = e;
            p.features = (int)strtol(s, &e, 10); s = e;
            p.noff = (int)strtol(s, &e, 10); s = e;
            for (j = 0; j < p.noff; j++) { p.offp[j] = (int)strtol(s, &e, 10); s = e; p.offs[j] = (int)strtol(s, &e, 10); s = e; }
            p.nel = (int)strtol(s, &e, 10); s = e;
            for (j = 0; j < p.nel; j++) {             /* " P3 2": a name, its treatment */
                while (*s == ' ') s++;
                p.elk[j] = (int)(strchr("PFC", *s) - "PFC");
                p.eln[j] = s[1] == ' ' ? 0 : (int)strtol(s + 1, &e, 10);   /* "P 3": every door */
                s = s[1] == ' ' ? s + 1 : e;
                p.elt[j] = (int)strtol(s, &e, 10); s = e;
            }
            p.volumes = (int)strtol(s, &e, 10); s = e;
            p.fold = (int)strtol(s, &e, 10); s = e;
            p.relight = strtod(s, &e); s = e;
            p.relight_view = (int)strtol(s, &e, 10); s = e;
            {                                     /* a view's own lighting: n, then r relight view */
                int nv = (int)strtol(s, &e, 10), r;
                s = e;
                for (j = 0; j < nv; j++) {
                    r = (int)strtol(s, &e, 10); s = e;
                    p.vrelight[r] = strtod(s, &e); s = e;
                    p.vview[r] = (int)strtol(s, &e, 10); s = e;
                    p.vset[r] = 1;
                }
            }
            p.under = (int)strtol(s, &e, 10); s = e;   /* the underside's grey */
            p.thresholds = (int)strtol(s, &e, 10); s = e;   /* 1: the thresholds without the underside */
            p.unify = strtod(s, &e); s = e;                  /* the rules of 2026-12-22 */
            p.blocks = (int)strtol(s, &e, 10); s = e;
            p.trees = (int)strtol(s, &e, 10); s = e;
            p.edge = (int)strtol(s, &e, 10); s = e;
            {   /* the console's snapshot line (look.from_wire reads it back) */
                char w[512];
                printf("WIRE %u %s\n", nwire++, lookkit_wire(&p, w, sizeof w) ? "-" : w);
            }
            looks++;
            if (lookkit_render(&k, &p, out) || !exp || en < (li + 1) * (unsigned)k.W * k.rows) diff = -1;
            else
                for (y = 0; y < k.rows; y++)
                    for (x = 0; x < k.W; x++)
                        diff += greys[lookkit_pixel(&k, out, x, y)] != exp[(size_t)li * k.W * k.rows + y * k.W + x];
            if (diff) { bad++; printf("C %s look %u: %d px differ\n", kp, li, diff); }
            li++;
        }
    }
    printf("lookkit C: %u looks, %u differ\n", looks, bad);
    return bad != 0;
}
