// THE BATTLE-START DRAW, C AGAINST PYTHON (campaign/check_fxpick.py): surface_pick.inc on the
// real maps' SURF_FX blocks, one line per case "weather scroll seed original moment" read from
// stdin, printed as "w rain night fx:zone:at ...", compared with studio/fxpick.py's pick by the script.
// argv[1]: the block; argv[2]: the carried catalogue numbers, comma-separated ("" all);
// argv[3]: the RAM rule's model (fxpick.ram_text; absent or "": no rule).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16;
#include "../surface_ids.h"
#define SURF_MAX 8
static u8 carried[SURF_COUNT], all = 1;
#define SURF_CARRIED(fx) (all || carried[fx])
#include "../surface_pick.inc"
#include "check_fxram.h"
int main(int argc, char **argv)
{
    static u8 b[65536]; FILE *f = fopen(argv[1], "rb"); unsigned w, sc, seed, orig, mo;
    if (!fread(b, 1, sizeof b, f)) return 1;
    fclose(f);
    const SurfPickRam *ram = ram_read(argc > 3 ? argv[3] : 0);
    if (argc > 2 && argv[2][0]) { char *p = argv[2]; all = 0; while (*p) { carried[strtoul(p, &p, 10)] = 1; if (*p) p++; } }
    while (scanf("%u %u %u %u %u", &w, &sc, &seed, &orig, &mo) == 5) {
        SurfPick o; u8 i;
        surf_pick(b, (u8)w, (u8)sc, (u16)seed, (u8)orig, (u8)mo, &o, ram);
        printf("%u %u %u", o.w, o.rain, o.night);
        for (i = 0; i < o.n; i++) printf(" %u:%u:%u", o.fx[i], o.zone[i], o.at[i]);
        printf("\n");
    }
    return 0;
}
