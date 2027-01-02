// Native opening adapter for the common tactical engine: the beats played on the battle map
// (gate, banter) and the battle. The title and chapel before it, the abduction and the chapter
// card after it are the scene player's (campaign/scene.c).
#define OPENING_BEATS RD16(opening_story, 0)   // the beats bank's count
typedef char OpeningDiskLayout[(sizeof(UnitDef)==28 && sizeof(Item)==30 && sizeof(Job)==14 && sizeof(Ability)==12)?1:-1];
#if MOD_CORE
static const u8 *opening_story, *pgfx;   // pgfx: the speakers' portraits (ffcp)
#ifndef FFT_MODULES
static void opening_battle(u8 direct);
#endif
static void opening_setup(u8 letter);
#endif
#if MOD_PART(MOD_BEATS)                   // with modules: the beats module (fft.h)
#if !MOD_CORE && defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define walk_seq CONTOUR_REF_walk_seq
#endif
static void opening_actor(u8 gfx,u8 slot,s16 x,s16 y,u8 face,u16 logical);
#include "../map_cue.inc"
static const u8 *opening_beat(void);
static const u8 *map_seq(u8 stage);
#include "../beats.inc"
#include "../mapbeats.inc"
#if !MOD_CORE
u16 mod_entry(u8 op, u8 a)
{
    if (op == 0) return map_step();
    if (op == 1) { map_render(); return map_prompt(); }
    map_start_step(a);
    return 0;
}
#endif
#endif
#if !MOD_CORE && MOD_PART(MOD_STAGE)
#include "../mapcold.inc"
#include "../fx_charge.inc"             // no beat's: the room was here
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
    if (op) charge_draw(); else f2f_due();
    return 0;
}
#endif
#if MOD_CORE
#ifndef FFT_MODULES
static void map_start(u8 after)
{
    map_start_step(after);
    if(st.open_stage==OPEN_BEGIN)opening_battle(0);
}
static u8 map_update(void)
{
    u8 active=map_step();
    if(st.open_stage==OPEN_BEGIN)opening_battle(0);
    return active;
}
#endif

#ifndef FFT_MODULES
#include "opening_launch.inc"
#endif


#endif
