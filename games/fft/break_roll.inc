#ifndef FFT_BREAK_ROLL_INC
#define FFT_BREAK_ROLL_INC
// Steals and breaks (formulas 0x25-0x28, 0x2B, 0x2C): physical evasion, then the percent roll
// (none at 100), then the effect. The first strike (command_effect.inc) and a break's second
// with Two Swords (strike_runtime.inc).
static void break_roll(u8 a,u8 t,AbId ab)
{
    const Ability *b=&abilities[ab];u16 c;
    st.hit=magic_hit(a,t,ab,1);if(!st.hit)return;
    c=b->formula<=0x26?equip_break_percent(a,t,ab):charge_query(a,t,ab,0,0);
    if(c<100&&(u16)((u32)rand15()*100>>15)>=c){st.hit=0;return;}
    if(b->formula==0x2b)st.dmg=b->y;                            // the stat loss (commit)
    else if(b->formula==0x2c)st.dmg=(u16)((u16)(st.unit[t].max_mp*b->element+99)/100);   // Magic Break: the MP lost
    else if(b->formula<=0x26){st.hit=!unit_support(t,SUPPORT_MAINTENANCE);st.dmg=equip_break_slot(&st.unit[t],ab);}
#if MOD_CORE || !MOD_PART(MOD_RESPONSE)                         // (no second strike steals)
    else{st.dmg=skill_amount(a,t,ab,0);st.hit=st.dmg!=0;}
#endif
}
#endif
