// One physical blow's amount. On the calculator it runs in the companion image with the rest of
// the damage maths (companion.inc, op 247); the resident keeps a thunk.
// awake: 1 the blow before woke the target, 2 a healing weapon (the signs twice), 4 raw PA (the
// sword skills: PA x (WP + charge)), 8 (with 4) no weapon power: XA x charge, 16 Speed for PA.
static u16 weapon_amount(u8 a,u8 t,u8 weapon,u8 crit,u16 r,u8 awake,u8 charge,u16 base_roll)
{
    const Unit *ua=&st.unit[a],*ut=&st.unit[t];
    const Item *w=weapon!=255?&items[weapon]:RT_NULL;
    u8 jump=charge==255;
    s16 xa,ya;
#ifdef FFT_CHAPTER
    // Holy/Dark Sword (awake bit 2): raw PA whatever the sword (source store_pa_and_weapon_power).
    xa=jump||(awake&4)?(awake&16?ua->sp:ua->pa):weapon_plain_gun(weapon)?w->wp:
        weapon_base_xa(weapon==255?0:cj_equipment_item(common,weapon)[0],ua,base_roll&32767);
#else
    xa=w&&w->knife&&!jump?(ua->pa+ua->sp)>>1:ua->pa;
#endif
    u16 d;
    if(jump){if((u8)(weapon-99)<8)xa+=xa>>1;}else{if(awake&2)xa=zodiac_xa(ua,ut,xa);if(!(awake&4))xa+=charge;if(base_roll&32768)xa=(s16)(muls16(xa,5)>>2);}
#ifdef FFT_CHAPTER
    // Source support stage, before Berserk/Frog and target status/zodiac.
    if(!jump){
        if(!(awake&4)&&core_two_hands(common,ua->job,st.support[a],ua->eq,weapon))xa<<=1;
        if(unit_support(a,SUPPORT_ATTACK_UP))xa=(s16)(muls16(xa<<2,21846)>>16);
        if(weapon==255&&unit_support(a,SUPPORT_MARTIAL_ARTS))xa+=xa>>1;
    }
    if(core_status_current(&ua->statuses,2)&8)xa+=xa>>1;
    if(UNIT_FROG(ua))xa=1;
    if(unit_support(t,SUPPORT_DEFENSE_UP))xa=(s16)(muls16(xa<<1,21846)>>16);
    xa=unit_protect_xa(ut,xa);
    if((core_status_current(&ut->statuses,0)&8)||
       ((core_status_current(&ut->statuses,4)&0x10)&&(!(awake&1)||(ut->statuses.innate[4]&0x10))))xa+=xa>>1;
    if(core_status_current(&ut->statuses,2)&6)xa+=xa>>1;   // Chicken or Frog
#endif
    xa=zodiac_xa(ua,ut,xa);
    if (crit) xa += (s16)(muls16((s16)r,xa)>>15);
    ya = awake & 8 ? 0 : w ? w->wp : (s16)((u16)(ua->pa * ua->brave) / 100);
    if (awake & 4) ya += charge;            // Holy Sword: PA x (WP + Y)
    if (ya < 1) ya = 1;
    d = (u16)(xa * ya);
    return d;
}
