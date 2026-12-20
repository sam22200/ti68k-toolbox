// Which step of mod_ready() fails, reported one value at a time. The TI legs of
// three checks die because the module images are never installed, and
// mod_ready() is where that happens: it wants the five banks in the VAT, the
// execution zone from the heap, and module_shards_valid() to accept the set.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef _main
#define _main modready_runtime_main
#define game_render modready_no_render
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef game_render
void modready_no_render(void){}
#undef _main
#define _main __main
#undef off
#else
#include <stdio.h>
#endif
#include "../../../runtime/platform-sw/rt_sw.h"
#include "gariland.c"
#ifdef __m68k__
#include "../../../tools/m68kbench/bench.h"
static void steps(void)
{
    static const char names[MOD_BANKS][5]={"ffbm","ffbn","ffbo","ffbp","ffbq"};
    static const u8 ends[MOD_BANKS]=MOD_BANK_ENDS;
    const u8 *p[MOD_BANKS];u16 n[MOD_BANKS];u8 k;
    for(k=0;k<MOD_BANKS;k++){n[k]=0;p[k]=rt_file(names[k],&n[k]);}
    BENCH_VALUE(W!=RT_NULL);
    BENCH_VALUE(p[0]!=RT_NULL);BENCH_VALUE(n[0]);
    for(k=1;k<MOD_BANKS;k++)BENCH_VALUE(p[k]!=RT_NULL);
    BENCH_VALUE(module_shards_valid(p,n,ends,MOD_BANKS,sizeof(ModCtx),MOD_SIG,MOD_ZONE,
                                    MOD_COMPANION));
    BENCH_VALUE(mod_ready());
    BENCH_VALUE(mod_images[0]!=RT_NULL);
    BENCH_VALUE(sizeof(ModCtx));
}
#endif
#ifndef __m68k__
int main(void){printf("mod_ready probe: TI only\n");return 0;}
#else
void _main(void){modready_runtime_main();steps();}
#endif
