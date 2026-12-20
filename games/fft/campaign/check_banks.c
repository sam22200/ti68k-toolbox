// Exact old binding contract after cold loads across both archive ranges.
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef _main
#define _main bank_runtime_main
#define game_render bank_no_render
#include "../../../runtime/platform-ti68k/rt_ti.c"
#undef game_render
void bank_no_render(void){}
#undef _main
#define _main __main
#undef off
#else
#include <stdio.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#endif
#include "gariland.c"
static u16 checks,failures;static u32 digest=17;
static void check(u16 got,u16 want,u16 line)
{
    checks++;digest=(digest<<1|digest>>31)^got;
    if(got!=want){failures++;
#ifdef __m68k__
        BENCH_VALUE(line);
#else
        printf("line%u: %u expected%u\n",line,got,want);
#endif
    }
}
#define CHECK(a,b) check((u16)(a),(u16)(b),__LINE__)
#ifdef FFT_MODULES
static ModCtx expected;
static void expected_context(void)
{
    // The contract is module_defaults.inc (the resident callbacks) plus the map, State
    // and asset pointers mod_install refreshes. A hand copy of the template here fell
    // behind it (status_header, the attack/punch callbacks) and stopped compiling.
    ModCtx *c=&expected;memcpy(c,&mod_defaults,sizeof *c);
    c->map_w=map_w;c->map_h=map_h;c->map_n=map_n;c->unit_count=encounter_units;
    c->sc_h=sc_h;c->sc_top=sc_top;c->sc_bytes=sc_bytes;c->sc_plane=sc_plane;
    c->state=&st;c->w=W;c->abilities=abilities;c->map_tiles=map_tiles;
    c->contour_gfx=contour_gfx;c->cdesc=cdesc;c->items=items;c->cgfx=cgfx;
    c->jobs=jobs;c->unit_defs=unit_defs;c->common=common;c->charge_ticks=charge_ticks;
    c->igfx=igfx;c->flow_bank=flow_bank;c->flow_ui=flow_ui;
}
static void bindings(void)
{
    u8 id,pass;u32 seed=rng32;u16 size;const u8 *bank;
    u8 actual_w=map_w,actual_h=map_h,actual_units=encounter_units;
    u16 actual_n=map_n;s16 actual_sc_h=sc_h,actual_sc_top=sc_top;
    CHECK(sizeof mod_images,4*MOD_COUNT);CHECK(sizeof expected,434);  // ModCtx grew from 384, then 400
    for(pass=0;pass<2;pass++){
        if(pass){map_w=1;map_h=1;map_n=1;encounter_units=13;sc_h=200;sc_top=1;}
        expected_context();
        for(id=0;id<MOD_SAVE_READER;id++){   // zone images; the companion has its own block
            ModCtx *c;
            if(id==MOD_COMPANION)continue;
            ZB(61);mod_call(id,255,0);ZE(61);c=mod_context(id);
            CHECK(mod_id,id+1);
            CHECK(memcmp(c,&expected,sizeof expected)==0,1);
            CHECK(rng32==seed,1);
            c->cast_ability=0x123;c->cast_actor=12;c->cast_ref=255;
            ZB(62);mod_call(id,255,0);ZE(62);CHECK(c->cast_ability,0x123);
        }
    }
    // Both directories are resolved into one stable cache in original ID order.
    bank=rt_file("ffbm",&size);CHECK(MOD_BANK0_COUNT>0&&MOD_BANK0_COUNT<MOD_COUNT,1);
    CHECK(mod_images[0]==bank+RD16(bank,7),1);
    bank=rt_file("ffbn",&size);CHECK(mod_images[MOD_BANK0_COUNT]==bank+RD16(bank,7),1);
    bank=rt_file("ffbo",&size);CHECK(mod_images[MOD_BANK1_END]==bank+RD16(bank,7),1);
    bank=rt_file("ffbp",&size);CHECK(mod_images[MOD_BANK2_END]==bank+RD16(bank,7),1);
    bank=rt_file("ffbq",&size);CHECK(mod_images[MOD_BANK3_END]==bank+RD16(bank,7),1);
    CHECK(mod_images[MOD_COUNT-1]==bank+RD16(bank,7+MOD_COUNT-1-MOD_BANK3_END),1);
    // The1x1 context above is not a playable map. Restore real dimensions before
    // an injection door, which now checks on-field team survival correctly.
    map_w=actual_w;map_h=actual_h;map_n=actual_n;encounter_units=actual_units;
    sc_h=actual_sc_h;sc_top=actual_sc_top;mod_id=0;
    // A same-chapter retry may leave SAVE warm with obsolete inputs/bindings.
    // Loading must force a fresh context before asking the cold validator.
    game_scenario(61);
    for(pass=0;pass<3;pass++) {
        ModCtx *c;
        mod_call(MOD_SAVE,255,0);c=mod_context(MOD_SAVE);
        c->cdesc=RT_NULL;c->w=RT_NULL;c->desc_size=c->interface_size=65535;
        CHECK(chapter_load(1),1);CHECK(chapter_now,2);CHECK(W!=RT_NULL,1);
        mod_call(MOD_SAVE,255,0);c=mod_context(MOD_SAVE);
        CHECK(c->cdesc==cdesc,1);CHECK(c->w==W,1);
        c->desc_size=0;c->interface_size=0;
        ZB(63);CHECK(mod_call(MOD_SAVE,4,0),0);ZE(63);
    }
    // The companion: its own heap block, reserved at battle start (the envelope), called
    // without a zone swap; the first call rebinds it to the battle's Work/map.
    {u16 i;u8 zone_id;ModCtx *c;u16 *block=comp_block;
     CHECK(comp_block!=RT_NULL,1);mod_call(MOD_STATUS,255,0);zone_id=mod_id;
     ZB(58);CHECK(special(3,10,0x123,COMPANION_PROBE),(3<<12^10<<8^0x123));ZE(58);
     CHECK(comp_block!=RT_NULL,1);CHECK(mod_id,zone_id);c=comp_bind(MOD_COMPANION);CHECK(c!=RT_NULL,1);CHECK(c->sig,MOD_SIG);  // comp_context() became comp_bind(id) in ba7a2a2CHECK(c->w==W,1);
     for(i=0;i<100;i++){ZB(59);CHECK(special((u8)i,(u8)(i>>1),i,COMPANION_PROBE),((i<<12)^((i>>1)<<8)^i)&0xFFFF);ZE(59);}
     CHECK(mod_call(MOD_STATUS,255,0),0);CHECK(mod_id,zone_id);       // the zone image stayed
     CHECK(comp_block==block,1);                                       // never reallocated
     companion_free();CHECK(comp_block==RT_NULL,1);CHECK(special(1,2,3,COMPANION_PROBE),0);
     CHECK(companion_reserve(),1);CHECK(special(1,2,3,COMPANION_PROBE),(1<<12^2<<8^3));}
    // Restore real unit state and test the next launch's reset path.
    game_scenario(61);CHECK(mod_ready(),1);CHECK(mod_id,0);
}
#endif
#ifndef __m68k__
int main(void){puts("Native loader binding fixture; parser semantics have a separate portable checker.");return 0;}
#else
void _main(void){bank_runtime_main();BENCH_VALUE(W!=RT_NULL);if(W)bindings();BENCH_VALUE(digest);BENCH_VALUE(failures);BENCH_VALUE(checks);}
#endif
