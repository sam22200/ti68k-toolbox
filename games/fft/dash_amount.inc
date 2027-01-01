// Shared formula37 amount: caller owns its random multiplier and knockback.
static u16 dash_amount(u8 a,u8 t,u16 k)
{
    u16 d=weapon_amount(a,t,255,0,0,12,(u8)k,16384);   // (bare hands: Martial Arts counts)
    return d>999?999:d;
}
