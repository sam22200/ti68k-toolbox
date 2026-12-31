#ifndef FFT_MAP_CUE_INC
#define FFT_MAP_CUE_INC
// The conditions of a staged battle's sequences (mapbeats.inc, tools/story_encounter.py), read
// by the beats and by the turn order, which starts the ones played during the battle.
// MAP_SCRIPT: the watched unit's slot + 1, the count, 8 bytes a sequence; a sequence's fourth
// byte: rot | answer << 2 (1 the first, 2 the second) | watched << 4 (1 standing, 2 KO) | MS_FALLS | MS_TURNS (after; before: MS_SKY); a cue's
// last word: the slots (bits) that must stand too, its speakers (WHO_SLOTS); its top four bits, the cues
// played before it: the one before (0x8000), then the second, third and fourth back. A cue's fifth byte
// (MS_LOOK): the slot whose turn it waits for, in its top three bits the most HP the unit the camera
// opens on has left, in quarters (4 any).
// st.cue: bit 0 the choice's answer (Mandalia's is kept by the save: SAVE_ANSWER), bit 1 + k the k-th
// cue was played; a cue for the second answer shares the bit of the one before it, for the first.
enum { MS_AFTER = 1, MS_FADE = 2, MS_PLACED = 4, MS_CAMERA = 8, MS_FACE = 16,
       MS_CHOICE = 32,                  // it ends on a choice: its last beat is the two answers
       MS_CUE = 64,                     // played during the battle, then the battle goes on
       MS_LOOK = 128 };                 // the camera on a unit: its slot where MS_CAMERA has camx
#define MAP_SCRIPT (cdesc+CD(MAP_SCRIPT))
#define HAS_MAP_SCRIPT CD(MAP_SCRIPT)
#define CUE_NEW 255                     // st.open_beat: the turn order named the stage, not begun
#define WHO_SLOTS 0xFFF
#define MS_DOWN(s) ((s)[3]&32)
#define MS_SKY 128                      // in that byte, before the battle: down from the sky first (mapcold.inc)
#define SKY_SEQ(s) ((s)[3] & MS_SKY && !((s)[2] & MS_AFTER))
#define SKY_ART(s) ((s)[4] == 1)        // ...past what its view stores: tools/sky_art.py's sprite follows the script
#define MS_TURNS 128                    // in that byte: everyone standing turns to the unit the camera is on
#define TURNS_AT 24                     // from that step of a line on, a unit a step (the fade in is over)
#define MS_FALLS 64                     // in that byte: the beaten speaker has the first line on one knee, then lies there
static u8 map_down(u8 watched)          // the watched unit (its slot + 1, 0 none) is KO
{return (u8)(watched&&!st.unit[watched-1].hp);}
static u8 map_said(const u8 *s)         // the answer it is for was given (or it is for any)
{return (u8)!(s[3]&(st.cue&1?4:8));}
static u8 map_ok(const u8 *s,u8 down)
{return (u8)(map_said(s)&&!(s[3]&(down?16:32)));}
#if !defined(FFT_MODULES) || (!MOD_CORE && MOD_PART(MOD_ORDER))
// Whether a cue is due as the unit who starts its turn, set up to play before it; who 255: only
// asks for the watched unit's KO cue, which a defeat waits for (incapacity.inc). A cue waits
// for its unit's own turn, or for the watched one's KO.
static u8 map_cue(u8 who)
{
    const u8 *s=MAP_SCRIPT;u8 n,b=1;
    u16 w=(u16)(st.cue<<4);             // bit 4: this cue was played, bits 3 to 0: the one to four before it
    if(!HAS_MAP_SCRIPT)return 0;
    for(n=s[1],s+=2;n;n--,s+=8)if(s[2]&MS_CUE){
        u8 want=s[4];
        const Unit *u=&st.unit[s[5]];   // whose HP: the one the camera opens on
        if(!(s[3]&8)){b<<=1;w>>=1;}
        if(!(w&16)&&!(s[6]>>4&~w)&&(MS_DOWN(s)?map_down(MAP_SCRIPT[0]):who==(want&15))&&map_said(s)&&
           (u16)(4*u->hp)<=(u16)((want>>5)*u->max_hp)){
            u16 m;u=st.unit;
            for(m=RD16(s,3)&WHO_SLOTS;m&&(!(m&1)||u->hp);m>>=1)u++;   // every speaker stands
            if(!m){
                if(who!=255){st.cue|=b;st.open_stage=s[0];st.open_beat=CUE_NEW;}
                return 1;
            }
        }
    }
    return 0;
}
#endif
#endif
