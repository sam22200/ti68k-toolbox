// What a status does to a unit's worth to the AI, and whether the source finds the unit worth it
// (battle_ai_classify_ability_effect): `same` for a unit of the actor's side.
#ifndef FFT_STATUS_AI_H
#define FFT_STATUS_AI_H
#include "cleanse_rules.h"
// The statuses ab would take off t (the packed subset its forecast froze).
static s16 cleanse_ai_gain(u8 t,AbId ab,u16 packed,u8 same)
{
    static const u8 none[5]={0,0,0,0,0};
    u8 remove[5]; s16 gain;
    core_cleanse_unpack(cj_section(common,CJ_STATUS)+6*abilities[ab].y+1,packed,remove);
    gain=status_change(t,none,remove);
    return same?gain:-gain;
}
// The statuses of byte value>>8 a spell would put on t; *useful: one of them is worth putting.
static s16 __attribute__((unused)) status_ai_gain(u8 t,u16 value,u8 same,u8 *useful)
{
    const Unit *u=&st.unit[t];const AiUnit *p=&W->ai_unit[t];
    u8 b=(u8)(value>>8),m,bit,i,add[5],remove[5];s16 gain;const u8 *row;
    u8 hurt=u->hp*4<u->max_hp*3,below=u->hp*2<u->max_hp;
    *useful=0;
    m=(u8)value&(u8)~(core_status_current(&u->statuses,b)|u->statuses.immune[b]);
    if(!m)return 0;
    memset(add,0,5);memset(remove,0,5);add[b]=m;
    row=cj_status_rules(common)+((u16)b<<7);
    for(bit=128;bit;bit>>=1,row+=16)if(m&bit)for(i=0;i<5;i++)remove[i]|=row[6+i];
    gain=status_change(t,add,remove);
    if(b==1){if(!p->silence)m&=(u8)~8;if(p->evade<2)m&=(u8)~32;}
    else if(b==2){if(!below)m&=(u8)~0x20;if(same)m&=(u8)~2;if(!hurt)m&=(u8)~0x40;}      // Reraise; Frog; Float
    else if(b==3){
        if(!below)m&=(u8)~0x40;                                                        // Regen
        if(!hurt)m&=(u8)~0x31;                                                        // Protect, Shell, Wall
        if((core_status_current(&u->statuses,3)&2)||(core_status_current(&u->statuses,4)&16))m&=(u8)~0x0C;
    }else if(b==4&&!hurt)m&=(u8)~0x82;                                                // Faith, Reflect
    *useful=m!=0;
    return same?gain:-gain;
}
#endif
