#ifndef FFT_DIRECT_SKILL_H
#define FFT_DIRECT_SKILL_H
// Original battle_target_calculate_map_for_action, for every unit at preview and at strike:
// an action outside the weapon and cast paths resolves its recipient on the direct
// trajectory (battle_target_validate_weapon_target) when its ability is flagged
// direct-targeting (flags_4 0x20: Throw Stone) or when it is an item thrown two panels or
// more (ITEM_INVENTORY). The recipient is the first body on the line, nobody when terrain
// stops it. The AI plans the same lines with ai_clear. Direct casts (every usable
// direct-targeting magic formula is AF_CAST) keep cast_targets' copy.
// 1: direct-targeting, 2: an item (direct only two panels or more away), 0: neither.
static u8 skill_direct_kind(AbId ab)
{
    const u8 *r;u8 f;
    if(ab>=512)return 0;                         // the weapon's Attack, throws
    f=abilities[ab].flags;
    if(f&(AF_CAST|AF_CHARGE))return 0;          // casts; Charge is a weapon order
    if(f&AF_ITEM)return 2;
    r=cj_range(common,ab);return r&&(r[6]&32);
}
static u8 skill_direct(u8 a,u8 t,AbId ab)
{
    const u8 *u=&st.unit[0].x,*v;u8 k=skill_direct_kind(ab),ex,ez;
    if(k!=2)return k;
    v=u+muls16(t,sizeof(Unit));u+=muls16(a,sizeof(Unit));  // cold: one MULS, not the long stride
    ex=u[0]-v[0];ez=u[1]-v[1];                  // two panels or more: |ex|+|ez|>=2
    return (u8)(ex+1)>2||(u8)(ez+1)>2||(ex&&ez);
}
#endif
