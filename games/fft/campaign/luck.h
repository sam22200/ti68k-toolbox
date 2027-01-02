#ifndef FFT_LUCK_H
#define FFT_LUCK_H
// Where chance comes from. A program's own clock (rt_ticks) starts at 0 with it and loads take the
// same time each run, so a battle or a campaign drawn from it alone repeats. AMS's own clock
// (FiftyMsecTick, 20 a second, auto-int 5, which our programs leave alone) counts through every
// program: it holds how long the player stayed on the title, in the talks, on the map.
// 0 on the PC and under ti-cycles: their runs are fixed.
static u16 luck_clock(void)
{
#if defined(__m68k__) && !defined(RT_CYCLES)
    const volatile u32 *ms=(*(const volatile u32 *const **)0xC8)[0x4FC];
    return (u16)((u16)*ms*40503U);
#else
    return 0;
#endif
}
#endif
