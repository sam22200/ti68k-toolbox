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
// A still body's frame: a pose of the walk has five a facing, the others one (units.h).
static u16 __attribute__((noinline)) still_frame(u8 gfx,u8 pose,u8 dir)
{
    if(dir&1)pose+=pose<P_HIT?5:1;
    if(dir&2)pose+=22;
    return (u16)(gfx*44+pose);
}
// Only map beats call this: it lives in BEATS, not in the resident core.
// after the battle, the chapter's own state (the charges waiting) put back
static void opening_after(void)
{
    memset(st.pending,0,sizeof st.pending);
    if(flow_bank) {
        const u8 *r=qpart(flow_bank,Q_REWARDS)+(STAGED?25:0);
        s16 x=r[1]==255?st.unit[U_RAMZA].x:r[1],z=r[2]==255?st.unit[U_RAMZA].z:r[2];
        if(HAS_MAP_SCRIPT&&MAP_SCRIPT[0]){x=st.unit[MAP_SCRIPT[0]-1].x;z=st.unit[MAP_SCRIPT[0]-1].z;}
        u8 i,saved=W->actor_budget;
        const u8 *q=map_seq(st.open_stage);
        u16 told=opening_beat()[1]>>4?RD16(q,3):0;   // the speakers' slots (mapcold.inc)
        st.scene_hide=0;W->actor_budget=255;
        for(i=0;i<NUNIT;i++) {
            Unit *u=&st.unit[i];u8 dir;
            if(u->team==TEAM_ENEMY){
                if(!(told>>i&1)){st.scene_hide|=(u16)(1U<<i);continue;}
                if(!u->hp&&!(q[3]&MS_FALLS))u->hp=1;    // Wiegraf has his word, even struck down at one blow
            }
            if(u->hp&&!(q&&q[3]&MS_TURNS)) {        // (MS_TURNS: they turn once the picture is back)
                s16 dx=x-u->x,dz=z-u->z;
                if(abs(dx)>abs(dz))u->face=dx>0?0:1;
                else if(dz)u->face=dz>0?2:3;
            }
            if(u->x>=MAP_W||unit_monster(u))continue;    // (a monster has no human frame)
            dir=unit_direction(st.rot,i);
            actor_frame(still_frame(u->gfx,u->hp?2:P_KO,dir),i);
        }
        // The script and surviving battle actors share the LRU frame bank, but
        // not their roles. Warm both while entering the scene, before fade-in.
        if(opening_story) {
            const u8 *b=opening_story+RD16(opening_story+2,st.open_beat),*a=b+4;
            for(i=0;i<(b[1]&15);i++,a+=8)actor_frame(RD16(a+6,0),a[0]>>4);
        }
        W->actor_budget=saved;
    }
}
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
    if (op == 2) charge_draw(); else if (op) map_prompt_draw(); else f2f_due();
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
