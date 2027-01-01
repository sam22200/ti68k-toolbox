// Unit adapter: source bitmap state is authoritative; status is its four-bit cache.
#ifndef FFT_STATUS_UNIT_H
#define FFT_STATUS_UNIT_H
// The monster test reads only the job index, which both builds carry: the crystal
// rule in loot.inc needs it outside the chapter (fft.h, Unit).
static inline u8 unit_monster(const Unit *u){return (u8)(u->job-94)<48U;}
#ifdef FFT_CHAPTER
static inline u8 unit_transparent(const Unit *u){return core_status_current(&u->statuses,2)&16;}
static inline u8 unit_hidden_enemy(const Unit *a,const Unit *t)
{
    return ((a->team^t->team)&TEAM_ENEMY)&&unit_transparent(t);
}
// These are separate queries: a statue still occupies its tile and retains HP.
static inline u8 unit_petrified(const Unit *u){return core_status_current(&u->statuses,1)&0x80;}
// FFT holds a still frame under Stop and Petrify and Defending (DEFEND,
// battle_unit_set_animation_based_on_status, Stop and Petrify first): no breathing. Stop and
// Petrify hold the idle frame, standing straight (STILL_HOLD: no frame of their own, the user
// 2026-12-20), Defending its DEFEND frame (STILL_DEFEND), else 0 (fft.c unit_frame,
// check_pose_fair.c).
#define STILL_HOLD 255
static inline u8 unit_still(const Unit *u)
{
    if((core_status_current(&u->statuses,3)&2)||unit_petrified(u))return STILL_HOLD;
    return u->status&ST_DEFEND?STILL_DEFEND:0;
}
static inline u8 unit_on_field(const Unit *u)
{
    return u->x<MAP_W&&u->z<MAP_H&&UNIT_CELL(u)<MAP_N&&!DC_OBJ(u->dc);
}
// Real clock gain: Slow wins a simultaneous pair; Dead ignores both. Unlike
// the AT forecast, Slow at Speed1 may genuinely produce zero progress.
static inline u8 unit_ct_gain(const Unit *u)
{
    u8 gain=u->sp;
    if(u->hp){
        u8 rate=core_status_current(&u->statuses,3);
        if(rate&4)gain>>=1;
        else if(rate&8)gain+=gain>>1;
    }
    return gain;
}
static __attribute__((noinline)) void unit_status_refresh(Unit *u)
{
    if((u->allegiance&ALLEGIANCE_CHARM)&&!(core_status_current(&u->statuses,4)&32)){
        u->team=u->allegiance&3;u->allegiance&=(u8)~7;
    }
    u->status=core_status_compact(&u->statuses);
    u->status_flags=(u8)((u->status_flags&STATUS_CONTEXT)|core_status_controls(&u->statuses));
    if(u->allegiance&ALLEGIANCE_INVITED)u->status_flags|=STATUS_NO_CONTROL;
}
static inline u8 unit_can_move(const Unit *u){return !(u->status_flags&(STATUS_CT_FROZEN|STATUS_NO_MOVE|STATUS_AIRBORNE));}
// Two levels of water or more: no action, no reaction, no guard, unless the unit floats, rides or
// moves in or on water, or is a Frog or a Chicken (battle_unit_get_action_restriction).
#if MOD_CORE
static u8 __attribute__((noinline,unused)) unit_deep(const Unit *u)
{
    const u8 *p;u8 f[3];
    if(!W||!W->surface||u->x>=MAP_W||u->z>=MAP_H)return 0;
    p=W->surface+((u16)(W->grid_row[u->z]+u->x)<<3)+4*node_layer(UNIT_CELL(u));
    if((p[1]>>5)<2||(core_status_current(&u->statuses,2)&0x46)||(u->status_flags&STATUS_RIDER))return 0;
    cj_movement(common,u->job,st.movement[u-st.unit],f);
    return !(f[2]&200);
}
#else
#define unit_deep(u) ((u8)M.target_query(251,(u16)((const u8 *)(u)-(const u8 *)st.unit)))   // (its offset: no division)
#endif
static inline u8 unit_can_act(const Unit *u)
{return !(u->status_flags&(STATUS_CT_FROZEN|STATUS_NO_ACT|STATUS_AIRBORNE))&&!unit_deep(u);}
// Source target XA vulnerability is applied once, before zodiac compatibility.
// A support equipped or innate to the job (a Monk's Martial Arts): the source tests both alike.
static u8 __attribute__((noinline,unused)) unit_support(u8 who,u16 id)
{return cj_support(common,st.unit[who].job,st.support[who],id);}
static inline s16 unit_protect_xa(const Unit *u,s16 xa)
{
    return core_status_current(&u->statuses,3)&32?(s16)(muls16(xa<<1,21846)>>16):xa;
}
static inline s16 unit_status_xa(const Unit *u,s16 xa)
{
    xa=unit_protect_xa(u,xa);
    if((core_status_current(&u->statuses,0)&8)||(core_status_current(&u->statuses,4)&0x10))xa+=xa>>1;
    return xa;
}
static inline void unit_status_seed(Unit *u,u8 compact)
{
    compact&=15;
    memset(&u->statuses,0,sizeof u->statuses);u->status_flags=0;u->allegiance=0;
    memset(u->status_ct,0,sizeof u->status_ct);
    if(compact&ST_POISON)u->status_ct[0]=cj_status_rules(common)[(SID_POISON<<4)+3];
    core_status_compact_mask(u->statuses.inflicted,compact);u->status=compact;
}
static inline u8 status_curable(const Unit *u,u8 mask)
{
    return core_status_curable(&u->statuses)&mask;
}
// Only implemented effect families may enter the running battle.
static inline u8 unit_status_request_supported(const CoreStatusDelta *d,u8 removal_only)
{
    if(removal_only>1)return 0;
    if(removal_only&&(d->add[0]|d->add[1]|d->add[2]|d->add[3]|d->add[4]))return 0;
    // Allegiance inflictions require their owning actor; generic API permits removal only.
    return !(((d->add[0]|d->remove[0])&0xed)|((d->add[1]|d->remove[1])&7)|(d->add[1]&0x40)|
        ((d->add[2]|d->remove[2])&0x91)|((d->add[3]|d->remove[3])&1)|(d->add[4]&0x20));
}
static inline u8 unit_status_cure(Unit *u,u8 mask)
{
    u8 removed=status_curable(u,mask);
    u->statuses.inflicted[0]&=(u8)~((removed&1)<<1);
    u->statuses.inflicted[1]&=(u8)~(((removed&4)<<3)|(removed&8));
    u->statuses.inflicted[3]&=(u8)~((removed&2)<<6);
    if(removed&ST_POISON)u->status_ct[0]=0;
    u->status&=(u8)~removed;return removed;
}
// Charging/Jump/Defend/Perform are command state, not ordinary inflictions.
// Replace their mutable bits together; source innate bits remain effective.
static __attribute__((noinline)) void unit_status_action(Unit *u,u8 source_mask)
{
    u->statuses.inflicted[0]=(u8)((u->statuses.inflicted[0]&0xf0)|source_mask);
    u->status=(u8)((u->status&0xfe)|((core_status_current(&u->statuses,0)&2)>>1));
    // A command replaces only the low nibble: only its no-evasion cache can change.
    u->status_flags=(u8)((u->status_flags&~(STATUS_NO_EVADE|STATUS_AIRBORNE))|
        ((core_status_current(&u->statuses,0)&4)<<5)|
        (core_status_no_evade(&u->statuses)?STATUS_NO_EVADE:0));
}
#else
static inline void unit_status_seed(Unit *u,u8 compact){u->status=compact;}
static inline u8 status_curable(const Unit *u,u8 mask){return u->status&mask;}
#endif
#endif
