#ifndef FFT_WEAPON_SKILL_AMOUNT_H
#define FFT_WEAPON_SKILL_AMOUNT_H
// Non-Charge sword skills and their cross splash share the same scalar.
static u16 weapon_skill_amount(u8 a,u8 t,AbId ab)
{
 return weapon_amount(a,t,hand_weapon(&st.unit[a],0),0,0,4,abilities[ab].y,16384);
}
#endif
