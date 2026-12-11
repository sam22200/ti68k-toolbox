#include "monster_body.h"                 // MB_JOB0, MB_JOBS: the monster jobs
// A wide monster body keeps its shifted rows in a slot past Work (monster_body.inc), one
// per monster the encounter places, at most MB_SHIFT_N: a battle without one holds none,
// 4,992 bytes left to the battle. Few story battles have monsters; a monster that finds
// no slot (a party monster, say) is drawn on the ExtGraph path, slower but the same.
static u8 monster_shift_slots(void)
{
    u8 i,n=0;
    for(i=0;i<NUNIT&&n<MB_SHIFT_N;i++)if((u8)(unit_defs[i].job-MB_JOB0)<MB_JOBS)n++;
    return n;
}
// Cold map replacement only. Work is discarded with its previous scene; avoid
// holding two ~54KiB blocks at once. A failed replacement leaves a retryable NULL.
// The body slots are taken in the same block, before the band cache sizes itself to
// what is left (band_reserve); without room for them the battle runs with none.
static u8 scene_replace(const SceneBuffer *request,u16 colors,u8 shifts)
{
    u8 **slot=request->slot;
    if(!colors||colors>FFT_CORE_SCENE_MAX||(colors&3))return 0;
    if(*slot&&*request->capacity==colors&&*request->shifts==shifts)return 1;
    if(*slot)free(*slot);
    *slot=RT_NULL;
    for(;;){
        *slot=malloc((u32)colors+sizeof(Work)+(u32)shifts*sizeof(BodyShift));
        if(*slot||!shifts)break;
        shifts=0;
    }
    *request->capacity=*slot?colors:0;
    *request->shifts=*slot?shifts:0;
    return *slot!=RT_NULL;
}
