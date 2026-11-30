// Punch Art and the stat breaks: formulas 0x25..0x28, 0x2b, 0x31..0x35.
//
// It lives in the COMPANION image with the rest of the damage maths, and it took
// `magic_xa`, `magic_third` and `magic_element_value` with it -- they had no
// other resident caller, and `magic_xa` alone is 470 bytes. The resident keeps a
// thunk; `skill_amount` is its only caller.
static u16 punch_strike(u8 a,u8 t,AbId ab,u16 r)
{
    const Unit *ua=&st.unit[a],*ut=&st.unit[t];const Ability *b=&abilities[ab];
    s16 xa=ua->pa,ya=(s16)((u16)(ua->pa+b->y)>>1);u16 k;
    // Steal Exp 0x28 (CORE_STEAL_EXP): the hit percent, Speed through the physical stages +
    // zodiac(X) (X in the record's element byte), the Repeating Fist sum with a multiplier of 1.
    // Stat breaks 0x2b (CORE_BREAKS): PA and Y (element byte) the same way. Both apply Martial
    // Arts bare-handed only.
    if((u8)(b->formula-0x26)<=2)xa=ua->sp;
    // Equipment breaks 0x25: Y + the attacker's WP, which the caller passes as r (X = 0: a
    // multiplier of 1 below; Steal Exp and stat breaks pass 0).
    if(b->formula<0x31)ya=b->element+r;
    if(b->formula>=0x31)xa=magic_xa(a,t,b->element,1,b->formula);
    else{
        if(st.support[a]==SUPPORT_ATTACK_UP)xa=magic_third(xa<<2);
        if(st.support[a]==SUPPORT_MARTIAL_ARTS&&hand_weapon(ua,0)==255)xa+=xa>>1;
        xa=unit_status_xa(ut,xa);
        if(core_status_current(&ut->statuses,2)&6)xa+=xa>>1;
        xa=zodiac_xa(ua,ut,xa);
    }
    if(r&0x8000)xa+=(s16)(muls16((s16)(r&0x7fff),xa)>>15);
    if(b->formula==0x31)k=(u16)(xa*ya);
    else{
        k=(u16)(xa+zodiac_xa(ua,ut,ya));
        if(!(r&0x8000))k*=(u16)((muls16((s16)r,cj_range(common,ab)[9])>>15)+1);
    }
    if(b->formula==0x31&&b->element){s16 n=magic_element_value(t,b->element,(s16)k);return n>999?999:(u16)n;}
    return k>999?999:k;
}
