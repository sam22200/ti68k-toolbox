// EVERY DRAW THE ENGINE CAN MAKE ON A MAP (campaign/fx_worst.py): surface_pick.inc on a battle's
// SURF_FX block, for every weather option (0 auto, 1..8), scroll option (0..2), moment option
// (0..2) and seed (1..65535: Design "a new draw" takes the clock's), the scenario's weather
// byte fixed. Prints each distinct set once, "count rain w night | fx fx ... | design wopt
// scroll mopt", the last part the first case the Settings can make (a fixed Design's seed,
// argv[3]: "design:seed,..."), "-" when only a new draw reaches it.
// argv[1]: the block; argv[2]: the scenario's weather byte; argv[4]: the RAM rule's model
// (fxpick.ram_text, the battle's measured hole; "": none, the draw as before the rule);
// argv[5]: one weather option only (fx_worst.py runs the nine at once).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16;
#include "../surface_ids.h"
#define SURF_MAX 8
#define SURF_CARRIED(fx) 1
#include "../surface_pick.inc"
#include "check_fxram.h"

#define NSET 32768
#define NHASH 65536
static int slot[NHASH];          // index + 1 of the set in that hash slot, 0 empty
static struct { u8 n, rain, w, night, fx[SURF_MAX]; unsigned count; int design, wopt, scroll, mopt; } set[NSET];
static unsigned nset;

int main(int argc, char **argv)
{
    static u8 b[65536];
    static int design_of[65536];
    FILE *f = fopen(argv[1], "rb");
    unsigned orig = (unsigned)atoi(argv[2]), seed, w, sc, mo, i, k;
    const SurfPickRam *ram = ram_read(argc > 4 ? argv[4] : 0);
    if (!f || !fread(b, 1, sizeof b, f)) return 1;
    fclose(f);
    if (argc > 3) {                      // the fixed Designs' seeds
        char *p = argv[3];
        while (*p) { int d = (int)strtoul(p, &p, 10); unsigned s = (unsigned)strtoul(p + 1, &p, 10); design_of[s] = d; if (*p) p++; }
    }
    unsigned w0 = 0, w1 = 8;
    if (argc > 5) w0 = w1 = (unsigned)atoi(argv[5]);
    for (w = w0; w <= w1; w++)
        for (sc = 0; sc < 3; sc++)
            for (mo = 0; mo < 3; mo++)
                for (seed = 1; seed < 65536; seed++) {
                    SurfPick o;
                    surf_pick(b, (u8)w, (u8)sc, (u16)seed, (u8)orig, (u8)mo, &o, ram);
                    unsigned h = 2166136261u ^ o.n ^ (unsigned)o.rain << 8 ^ (unsigned)o.w << 16 ^ (unsigned)o.night << 24;
                    for (i = 0; i < o.n; i++) h = (h ^ o.fx[i]) * 16777619u;
                    for (h &= NHASH - 1; slot[h]; h = (h + 1) & (NHASH - 1)) {
                        k = (unsigned)slot[h] - 1;
                        if (set[k].n == o.n && set[k].rain == o.rain && set[k].w == o.w && set[k].night == o.night
                            && !memcmp(set[k].fx, o.fx, o.n)) break;
                    }
                    if (!slot[h]) {
                        k = nset;
                        if (nset == NSET) { fprintf(stderr, "more than %d sets\n", NSET); return 2; }
                        set[k].n = o.n; set[k].rain = o.rain; set[k].w = o.w; set[k].night = o.night;
                        memcpy(set[k].fx, o.fx, o.n); set[k].design = 0; nset++; slot[h] = (int)nset;
                    }
                    set[k].count++;
                    if (!set[k].design && design_of[seed]) {
                        set[k].design = design_of[seed]; set[k].wopt = (int)w; set[k].scroll = (int)sc; set[k].mopt = (int)mo;
                    }
                }
    for (k = 0; k < nset; k++) {
        printf("%u %u %u %u |", set[k].count, set[k].rain, set[k].w, set[k].night);
        for (i = 0; i < set[k].n; i++) printf(" %u", set[k].fx[i]);
        if (set[k].design) printf(" | %d %d %d %d\n", set[k].design, set[k].wopt, set[k].scroll, set[k].mopt);
        else printf(" | -\n");
    }
    return 0;
}
