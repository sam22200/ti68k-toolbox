// The companion image (MOD_COMPANION, campaign/COMPANION.md): the rules of non-canonical jobs,
// monsters and bosses, shared by every chapter. One entry, special(a, t, ab, query), reached
// from the resident and from every zone image through ModCtx. On the TI it runs from its own
// heap block (fft.c: special); on the PC it is compiled into the program.
#define CMP_WINDOW 249                  // the cached window's blit, in both images of the block
#if MOD_PART(MOD_COMPANION)
// Only rules the battle core lacks; it never copies the core's arithmetic: it calls the
// resident through ModCtx (campaign/COMPANION.md).
static u16 __attribute__((unused)) companion_query(u8 a,u8 t,AbId ab,u8 query)
{
    if(query==COMPANION_PROBE)return (u16)(((u16)a<<12)^((u16)t<<8)^ab);
    return 0;
}
#endif
#if MOD_CORE && !defined(FFT_MODULES)
static u16 __attribute__((unused)) special(u8 a,u8 t,AbId ab,u8 query){return companion_query(a,t,ab,query);}
#endif
#if !MOD_CORE && MOD_PART(MOD_COMPANION)
#include "window_blit.inc"
#ifdef FFT_CHAPTER
// THE DAMAGE MATHS LIVE HERE NOW (fft.c says why). `module.h` maps these five
// names to context members for every image; this one owns them instead, so they
// are unmapped before their own definitions. Every other module still reaches
// them through the context, which now points at the resident thunks.
#undef skill_kind
#undef magic_amount
#undef magic_heal
#undef magic_target
#undef magic_hit
#include "status_spell.h"      /* magic_status_value: its own copy, it is small */
#include "magic_stages.inc"
#include "magic_math.inc"
#include "reaction_live.h"
#include "magic_evasion.inc"
#undef weapon_amount
#include "weapon_amount.inc"
#undef punch_strike
#include "punch_strike.inc"
#endif
u16 mod_entry(u8 op,u8 a)
{
    (void)a;
#ifdef FFT_CHAPTER
    if(op==240)return skill_kind(M.cast_actor,M.cast_ref,M.cast_ability);
    if(op==241)return magic_amount(M.cast_actor,M.cast_ref,M.cast_ability);
    if(op==242)return magic_heal(M.cast_actor,M.cast_ref,M.cast_ability,a);
    if(op==243)return magic_hit(M.cast_actor,M.cast_ref,M.cast_ability,a);
    if(op==244)return magic_target(M.cast_ref);
    if(op==245)return punch_strike(M.cast_actor,M.cast_ref,M.cast_ability,M.math_r);
    if(op==247)return weapon_amount(M.cast_actor,M.cast_ref,(u8)(M.cast_ability>>8),a&32,M.math_r,a&31,(u8)M.cast_ability,M.math_base);
#endif
    if(op==CMP_WINDOW){window_blit(M.cast_ref);return window_note();}
    return companion_query(M.cast_actor,M.cast_ref,M.cast_ability,op);
}
#endif
// THE WIDE MONSTER BODIES ARE THEIR OWN IMAGE (MOD_BODY), the companion block's
// second peer, measured 2026-12-02. They were op 253 above, and the renderer is
// 3,400 bytes of pixel work that the maths never touch: together they held the
// block at 12,816, apart it is the larger of 9,440 and 3,884. The 3,376 bytes
// that frees are what the battle was short of.
//
// WHY IT STILL NEEDS THE BLOCK AND NOT THE ZONE. It draws a unit, so it is
// asked from the frame loop -- and during a wash the zone holds MOD_FX. The
// block is the only place a renderer reached every frame can live.
//
// WHAT THE SWAP COSTS. `comp_bind` reinstalls only when the block holds the
// other image. A story battle of Chapter I has no monster at all, so op 253 is
// never asked and the maths stay installed from the first blow to the last. A
// field encounter that does have one pays one install per transition, and the
// AI's arithmetic runs while the picture stands still -- the frames that draw a
// body and the frames that count damage are not the same frames.
#if !MOD_CORE && MOD_PART(MOD_BODY)
#include "window_blit.inc"
static u8 draw_monster_ko(s16 sx,s16 sy,u8 rot,u8 i,u8 depth);   // monster_ko.inc, further down
#ifdef FFT_CHEER
static u8 draw_unit_cheer(s16 sx,s16 sy,u8 i,u8 plain,const Cover *c);   // cheer.inc, further down
#endif
u16 mod_entry(u8 op,u8 a)
{
#ifdef FFT_CHEER
    if(op==251)return draw_unit_cheer(M.body_x,M.body_y,a,M.body_rot,M.body_cover);
#endif
    if(op==250)return monster_body_start(a);
    if(op==CMP_WINDOW){window_blit(M.cast_ref);return window_note();}
    if(op==252)return draw_monster_ko(M.body_x,M.body_y,M.body_rot,a,M.body_cover?M.body_cover->depth:255);
    return draw_monster_body(M.body_x,M.body_y,M.body_rot,a,M.body_cover);
}
#endif
#if !MOD_CORE && MOD_PART(MOD_SAVE_READER)
#include "campaign/save.h"
#ifdef FFT_CHAPTER
#undef knockback
#include "knockback.inc"
#endif
u16 mod_entry(u8 op,u8 a)
{
    (void)a;
#ifdef FFT_CHAPTER
    if(op==246){knockback(M.cast_actor,M.cast_ref);return 0;}
#endif
    return op==254?save_load(M.save_out):0;
}
#endif
