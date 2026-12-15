// The scenario's rain (rain.inc): on where ATTACK.OUT's weather says rain (Orbonne's opening
// battle, 2), off where it does not (Gariland, 0), read from the shipped descriptors; and the
// low byte of SOURCE_MAP, the source map the Move-Find and traps read, unchanged by it.
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif

static unsigned checks, failures;
static void check(const char *w, int ok) { checks++; if (!ok) { failures++; printf("FAIL %s\n", w); } }

int main(void)
{
    sw_init(101);
    check("Orbonne's weather is the scenario's rain (2)", (u8)(CD(SOURCE_MAP) >> 8) == 2);
    check("...so it rains at Orbonne", RAIN_ON());
    check("...and its source map is still 56", (u8)CD(SOURCE_MAP) == 56);
    sw_init(261);
    check("Gariland's weather is clear (0)", (u8)(CD(SOURCE_MAP) >> 8) == 0);
    check("...so it does not rain at Gariland", !RAIN_ON());
    check("...and its source map is still 22", (u8)CD(SOURCE_MAP) == 22);
    printf("rain failures %u checks %u\n", failures, checks);
    return failures != 0;
}
