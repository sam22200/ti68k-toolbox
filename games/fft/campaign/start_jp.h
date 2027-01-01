#ifndef FFT_START_JP_H
#define FFT_START_JP_H
#include "save_types.h"
// The JP a human is created with (main_unit_generate_out_of_battle, main_unit_calculate_abilities):
// 100 to 199, left and earned, in each of the 20 jobs but the other sex's (Bard: men, Dancer:
// women). A job that already has its JP keeps them. Drawn from the unit's own raw stats and name:
// neither the battle's nor the world's random sequence moves, and a save written twice is the same.
static void save_start_jp(SaveUnit *s)
{
    const u8 *raw=(const u8 *)s->raw;
    u16 r=s->name;u8 c;
    if(s->type==3)return;
    for(c=0;c<sizeof s->raw;c++)r=(u16)(r*31U+raw[c]);
    for(c=0;c<CAREER_N;c++){
        u8 *t=s->tjp[c],jp;
        r=(u16)(r*25173U+13849U);
        if(t[0]|t[1]||c==(s->type==1?17:18))continue;
        jp=(u8)(100+((u16)((r>>8)*100U)>>8));
        s->jp[c][1]=t[1]=jp;
    }
}
#endif
