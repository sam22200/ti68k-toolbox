// an ability the unit can use now: the enemies' items of their level, the party's in the bag
static u8 ai_usable(u8 a, AbId ab)
{
    const Unit *u = &st.unit[a];
#ifdef FFT_CHAPTER
    if (ab>=NABIL || abilities[ab].kind==255 || !unit_can_act(u) || skill_blocked(a,ab)) return 0;
    if (ab<0x170 && !(cj_primary(common,ab)[7]&128)) return 0;   // Invitation, Negotiate, Scream: never the AI's
#endif
#ifdef FFT_CHAPTER
    if(ab>=512){
        AbId other;if(!throw_available(a,ab))return 0;
        // Strict damage dominance within one element; cheaper/lower id wins ties.
        for(other=512;other<NABIL;other++)if(other!=ab&&abilities[other].element==abilities[ab].element&&
            (abilities[other].y>abilities[ab].y||(abilities[other].y==abilities[ab].y&&other<ab))&&throw_available(a,other))return 0;
        return 1;
    }
    if(abilities[ab].kind==AB_THROW_SELECTOR)return 0;
#endif
    if (!(abilities[ab].flags & AF_ITEM)) return 1;
    return
#ifdef FFT_CHAPTER
        unit_home_team(u)==TEAM_ENEMY
#else
        u->team==TEAM_ENEMY
#endif
        ? abilities[ab].lv<=u->level : st.bag[abilities[ab].bag]!=0;
}
