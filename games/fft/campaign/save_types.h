#ifndef FFT_SAVE_TYPES_H
#define FFT_SAVE_TYPES_H
// Serialized save layout only; no file calls before module context bindings.
#include "../../../runtime/core/rt.h"
#include <string.h>
#define SAVE_MAGIC "FSV9"
#define SAVE_V8_BYTES 4024U
#define SAVE_V7_BYTES 3992U
#define SAVE_V6_BYTES 3918U
#define SAVE_V5_BYTES 3204U
#define SAVE_V4_BYTES 3202U
#define SAVE_V3_BYTES 3138U
#define SAVE_DISCOVERY_BYTES 64U
#define SAVE_PREF_CYCLE_LIVE 1               // prefs: [F2]/[F4] skip KO units (battle Settings)
#define SAVE_PREF_MOVE 6                     // prefs: the Move's style, (style + 1) % 3: 0 = dots
#define SAVE_PREF_DESIGN 0x38                // prefs: the surface effects' Design (fft.h SCENERY_DESIGN >> 2)
#define SAVE_PREF_HIDDEN 0x40              // prefs: the Move's hidden dots whole (fft.h SCENERY_HIDDEN_WHOLE)
#define SAVE_PREF_CAM_STILL 0x80           // prefs: the camera still, not dynamic (fft.h SCENERY_CAM_STILL)
#define SAVE_RAW_NO_MOVE 0x80             // guest_raw's top bit (prefs is full): the Camera row's "actions
                                         // only" (fft.h CAM_NO_MOVE); guest_raw's own
                                         // bits are the GUEST_MAX low ones
#define SAVE_RAW_WEATHER 0x70             // guest_raw: the weather's strength, 0..4, the last event or battle
                                         // left (script variable 0x23), which a random battle starts from
#define SAVE_RES_FACE_HAND 1             // guest_reserved: Settings' Facing "by hand" (fft.h FACE_BY_HAND); its
                                         // other bits must be zero
// every bit of prefs the Settings write: one left out makes save_world_valid refuse the save
// (CAM_STILL was, until 2027-01-01: a battle won with "Camera: still" lost the campaign)
#define SAVE_PREF_MASK (SAVE_PREF_CYCLE_LIVE|SAVE_PREF_MOVE|SAVE_PREF_DESIGN|SAVE_PREF_HIDDEN|SAVE_PREF_CAM_STILL)
#define SAVE_FLAGS 4                    // byte offset of the story flags (fftstory reads them)
#define FLAG_N 256                      // story flags: bit k of flags[k >> 3]
#define PARTY_MAX 16                    // FFT's roster
#define GUEST_MAX 4                     // separate source formation slots16..19
#include "world_types.h"
#define SAVE_V2_BYTES 3110U
#define SAVE_FLOW_OFFSET 3114U
#define CAREER_N 20                     // FFT's generic jobs, Squire 0x4A .. Mime 0x5D: a unit's
                                        // JP and abilities per job (a special job: the Squire's)
typedef struct {
    u8 job, gfx, type, name;            // FFT job id; the battle's sprite (units.h UG_*, 0xFF: none
                                        // for its job); generation table (0 male, 1 female, 2
                                        // Ramza, 3 source monster); generic name index
    u8 level, exp, brave, faith, zodiac;
    u8 secondary;                       // the secondary skill set: FFT id, 0 none
    u8 raw[5][3];                       // FFT's raw stats HP MP SP PA MA (24 bits)
    u8 eq[5];                           // head/body/accessory/right/left item; left weapon or shield, 0 none
    u8 reaction[2], support[2], movement[2];   // the abilities equipped: FFT ids, 0 none
    u8 jp[CAREER_N][2], tjp[CAREER_N][2];   // per job: JP left, earned in all (its job level)
    u8 learned[CAREER_N][3];            // per job, FFT's bits: 0x800000 >> its list's k-th (the 16
                                        // actions, then the 6 reactions, supports, movements)
} SaveUnit;
#include "proposition_types.h"
typedef struct {
    u8 magic[4];
    u8 flags[FLAG_N / 8];               // story progress: a chapter's flag set by its victory
    u8 n, loc;                          // units in the party; the map location (FFT id + 1, 0 none)
    u8 inv[256];                        // items owned (bag and spare equipment), per FFT item id
    SaveUnit unit[PARTY_MAX];
    u8 money[4];                       // big-endian gil, source cap99,999,999
    u8 flow;                           // Academy1, deployment2, Gariland title3, complete4
    u8 deploy_n, deploy_battle[2];
    u8 deploy[5][4];                   // roster slot, world x/z, native facing
    u8 discovered[SAVE_DISCOVERY_BYTES]; //128 source maps, four once-only item locations each
    u8 raw_current[2];                  // party-slot bitmap: current raw stats instead of level-one seeds
    u8 guest_id[GUEST_MAX][2];          // stable authored source identities; zero is an empty slot
    u8 guest_raw, guest_reserved;       // current-raw bitmap (+ SAVE_RAW_NO_MOVE, SAVE_RAW_WEATHER); SAVE_RES_*
    SaveUnit guest[GUEST_MAX];
    WorldParty world;                   // append-only FSV7; old guest/prefix offsets stay
    u8 world_rng[4],prefs;               // BE nonzero xorshift32 state; SAVE_PREF_* (was a zero pad)
    u8 profiles[32];                    // FSV8:64 source Brave Story profile nibbles
    PropositionState missions;         // FSV9: pending reports and collection dates
    u8 poach[256];                     // Fur Shop stock, separate from the bag, cap255
    u8 generic_identity[2];            // source generic human identity, roster slots0..15
} Save;
static u8 save_generic(const Save *s,u8 slot)
{return slot<PARTY_MAX&&(s->generic_identity[slot>>3]&(1U<<(slot&7)))!=0;}
static void save_generic_set(Save *s,u8 slot,u8 value)
{
    u8 bit;if(slot>=PARTY_MAX)return;bit=(u8)(1U<<(slot&7));
    if(value)s->generic_identity[slot>>3]|=bit;else s->generic_identity[slot>>3]&=(u8)~bit;
}
// Legacy FSV2..8 only knew the pilot's four generic models and Office-generated
// humans. Named Ramza/Delita and monsters are excluded by their models/types.
// New authored fixed identities must call save_generic_source explicitly.
static void save_generic_legacy(Save *s)
{
    u8 i;s->generic_identity[0]=s->generic_identity[1]=0;
    for(i=0;i<s->n;i++) {
        const SaveUnit *u=&s->unit[i];
        save_generic_set(s,i,u->type<2&&u->job>=74&&u->job<=93&&((u->gfx>=2&&u->gfx<=5)||u->gfx==255));
    }
}
static void save_generic_source(Save *s,u8 slot,u8 identity)
{save_generic_set(s,slot,slot<s->n&&s->unit[slot].type<2&&identity>=0x4a);}
static u8 save_profile(const Save *s,u8 id)
{ return id<64?(u8)(s->profiles[id>>1]>>((id&1)*4)&15):0; }
static u8 save_profile_set(Save *s,u8 id,u8 value)
{
    u8 shift,old;
    if(id>=64||value>15)return 0;
    old=save_profile(s,id);if(old>=12||old==value)return 0;
    shift=(u8)((id&1)*4);
    s->profiles[id>>1]=(u8)((s->profiles[id>>1]&~(15U<<shift))|((u16)value<<shift));
    return 1;
}
static u8 save_egg(const Save *s,u8 slot)
{return slot<WB_SLOTS&&s->world.egg[slot]!=0;}
static u8 save_raw_current(const Save *s,u8 slot)
{return slot<PARTY_MAX?(s->raw_current[slot>>3]&((u8)1<<(slot&7)))!=0:
    slot<PARTY_MAX+GUEST_MAX&&(s->guest_raw&((u8)1<<(slot-PARTY_MAX)))!=0;}
static void save_raw_set(Save *s,u8 slot,u8 current)
{
    u8 bit,*p;
    if(slot>=PARTY_MAX+GUEST_MAX)return;
    if(slot<PARTY_MAX){p=&s->raw_current[slot>>3];bit=(u8)1<<(slot&7);}
    else{p=&s->guest_raw;bit=(u8)1<<(slot-PARTY_MAX);}
    if(current)*p|=bit;else *p&=(u8)~bit;
}
#endif
