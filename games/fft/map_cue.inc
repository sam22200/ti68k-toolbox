#ifndef FFT_MAP_CUE_INC
#define FFT_MAP_CUE_INC
// The conditions of a staged battle's sequences (mapbeats.inc, tools/story_encounter.py), read
// by the beats and by the turn order, which starts the ones played during the battle.
// MAP_SCRIPT: the watched unit's slot + 1, the count, 8 bytes a sequence; a sequence's fourth
// byte: rot | answer << 2 (1 the first, 2 the second) | watched << 4 (1 standing, 2 KO) | MS_FALLS; a cue's
// last word: the slots (bits) that must stand too, its speakers. A cue's fifth byte (MS_LOOK): the slot
// whose turn it waits for, CUE_NEXT once the cue before it was played, in its top three
// bits the most HP he has left, in quarters (4 any).
// st.cue: bit 0 the choice was made, bit 1 its answer, bit 2 + k the k-th cue was played.
enum { MS_AFTER = 1, MS_FADE = 2, MS_PLACED = 4, MS_CAMERA = 8, MS_FACE = 16,
       MS_CHOICE = 32,                  // it ends on a choice: its last beat is the two answers
       MS_CUE = 64,                     // played during the battle, then the battle goes on
       MS_LOOK = 128 };                 // the camera on a unit: its slot where MS_CAMERA has camx
#define MAP_SCRIPT (cdesc+CD(MAP_SCRIPT))
#define HAS_MAP_SCRIPT CD(MAP_SCRIPT)
#define CUE_NEW 255                     // st.open_beat: the turn order named the stage, not begun
#define CUE_NEXT 16
#define MS_DOWN(s) ((s)[3]&32)
#define MS_FALLS 64                     // in that byte: the beaten speaker has the first line on one knee, then lies there
static u8 map_down(u8 watched)          // the watched unit (its slot + 1, 0 none) is KO
{return (u8)(watched&&!st.unit[watched-1].hp);}
static u8 map_said(const u8 *s)         // the answer it is for was given (or it is for any)
{return (u8)(!(s[3]&12)||(st.cue&3)==(s[3]>>1&6)-1);}
static u8 map_ok(const u8 *s,u8 down)
{return (u8)(map_said(s)&&!(s[3]&(down?16:32)));}
#if !defined(FFT_MODULES) || (!MOD_CORE && MOD_PART(MOD_ORDER))
// Whether a cue is due as the unit who starts its turn, set up to play before it; who 255: only
// asks for the watched unit's KO cue, which a defeat waits for (incapacity.inc). A cue waits
// for its unit's own turn, or for the watched one's KO.
static u8 map_cue(u8 who)
{
    const u8 *s=MAP_SCRIPT;u8 n,b=4;
    if(!STAGED||!HAS_MAP_SCRIPT)return 0;
    for(n=s[1],s+=2;n;n--,s+=8)if(s[2]&MS_CUE){
        u8 want=s[4];
        const Unit *u=&st.unit[want&15];
        if(!(st.cue&b)&&(MS_DOWN(s)?map_down(MAP_SCRIPT[0]):who==(want&15))&&map_said(s)&&
           (!(want&CUE_NEXT)||st.cue&(b>>1))&&(u16)(4*u->hp)<=(u16)((want>>5)*u->max_hp)){
            u16 m;u=st.unit;
            for(m=RD16(s,3);m&&(!(m&1)||u->hp);m>>=1)u++;   // every speaker stands
            if(!m){
                if(who!=255){st.cue|=b;st.open_stage=s[0];st.open_beat=CUE_NEW;}
                return 1;
            }
        }
        b<<=1;
    }
    return 0;
}
#endif
#endif
