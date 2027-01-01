// What a unit is worth to FFT's AI (battle_ai_simulate_action_and_score): its HP of 128, its statuses'
// weights, its MP. Shared by candidate ranking and the cold plans.
#ifndef FFT_AI_WORTH_H
#define FFT_AI_WORTH_H
#ifdef FFT_CHAPTER
// The weights of g_battle_ai_status_priority_weights, by status (worth(): Critical, KO), of a unit
// whose statuses are the 5 bytes of set.
static s16 __attribute__((noinline,unused)) status_sum(u8 t,const u8 *set)
{
    static const u8 weight[40]={0,0,0,39,0,0,0,0, 116,231,64,64,90,116,0,0, 7,12,51,38,39,26,52,0,
                                26,25,25,25,19,39,90,64, 6,7,64,39,39,64,25,103};
    static const u8 good[5]={0,0,0x70,0x79,0x82};
    const AiUnit *p=&W->ai_unit[t];
    u8 b,m,mad=(set[1]&0x14)||(set[4]&0x20),held=(set[3]&6)||(set[4]&0x1C);const u8 *w=weight;
    s16 sum=0;
    for(b=0;b<5;b++,w=weight+(u8)(b<<3)){
        u8 s=set[b];
        for(m=128;m&&s;m>>=1,w++){
            s16 v=*w;
            if(!(s&m))continue;
            s&=(u8)~m;
            if(good[b]&m){if(!mad)sum+=v;continue;}      // (confused, charmed: nothing helps the unit)
            if(b==1){
                if(m==32)v=(s16)(v*p->evade)>>2;         // Darkness, by its evadeable abilities
                else if(m==8)v=(s16)(v*p->silence)>>2;   // Silence, by its spells
            }
            if(b==1?m&0x14:b==4&&m==0x20){if(held)v>>=1;}            // Confusion, Blood Suck, Charm
            else if(mad&&(b==3?m&6:b==4&&m&0x1C))continue;           // Slow, Stop, Sleep, Don't Move, Don't Act
            sum-=v;
        }
    }
    return sum;
}
// u's statuses changed: what it gains. Nothing added that it has, nothing removed that it has not.
static s16 __attribute__((unused)) status_change(u8 t,const u8 *add,const u8 *remove)
{
    u8 set[5],b;
    for(b=0;b<5;b++)set[b]=(u8)((core_status_current(&st.unit[t].statuses,b)&~remove[b])|add[b]);
    return status_sum(t,set)-W->ai_unit[t].now;
}
static s16 __attribute__((noinline,unused)) mp_worth(u8 t,u16 mp)
{
    const AiUnit *p=&W->ai_unit[t];u16 max=st.unit[t].max_mp,v;
    if(!max||!p->mp)return 0;
    v=(u16)((u16)(mp<<6)/max);if(mp<p->low)v>>=1;
    return (s16)((u16)(v*p->mp)>>2);
}
#endif
static s16 __attribute__((noinline,unused)) worth(u8 t, u16 hp, u8 status)
{
    const Unit *u = &st.unit[t];
    s16 s;
    if (!hp) return -192;
    s = divs32_16((long)hp << 7, (short)u->max_hp);
    if ((u16)(hp * 5) <= u->max_hp) s -= 32;
#ifdef FFT_CHAPTER
    (void)status;
    s+=W->ai_unit[t].now;
    if(hp<u->hp)s+=W->ai_unit[t].wake;           // struck: awake, its senses back
#else
    if (status & ST_POISON) s -= 26;
    if (status & ST_DARK) s -= 64;
#endif
    return s;
}

#endif
