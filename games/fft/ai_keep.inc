// A turn that comes while the unit prepares a Charge or a spell (battle_ai_evaluate_charging_movement):
// kept as long as it is still worth something where it falls, before any other action is looked for.
// A Charge stays where it stands, a caster may walk. AI_PREP's, with the profiles.
static void ai_keep(u8 a)
{
    const Unit *u=&st.unit[a];u8 kind=st.pending[a].state,ref=st.pending[a].tile,f,i,same;
    AbId ab=st.pending[a].ability;u16 mask=0;s8 worth_it=0;
    W->ai_memo&=(u8)~AI_MEMO_KEPT;
    if((kind!=DEFER_CHARGING&&kind!=DEFER_CAST_TILE&&kind!=DEFER_CAST_UNIT)||st.acted||!can_use(a,ab)||
       (core_status_current(&u->statuses,2)&12)||(core_status_current(&u->statuses,1)&16))return;  // (Chicken, Berserk, Confusion)
    f=kind==DEFER_CHARGING?2:cj_primary(common,ab)[4];
    if(kind!=DEFER_CHARGING&&(abilities[ab].flags&AF_AREA)){
        mask=W->ab_done;if((s16)mask<0)return;               // (ai_kept_area, asked by the caller)
    }else if(kind==DEFER_CAST_UNIT)mask=(u16)1<<ref;
    else if(ref<MAP_N&&(i=unit_at_cell(ref))!=0)mask=(u16)1<<(i-1);
    for(i=0;i<NUNIT;i++,mask>>=1)if(mask&1){
        const Unit *t=&st.unit[i];
        same=(t->team==TEAM_ENEMY)==(u->team==TEAM_ENEMY);
        if(!t->hp!=(abilities[ab].kind==AB_REVIVE)||unit_petrified(t))continue;
        // whoever acts before it falls is elsewhere by then, unless it follows him
        if(!same&&kind!=DEFER_CAST_UNIT&&ai_ticks(t)<=st.pending[a].ticks&&!(core_status_current(&t->statuses,4)&8))continue;
        if(abilities[ab].kind==AB_HEAL&&t->hp==t->max_hp)continue;
        worth_it+=f&(same?1:2)?1:-1;
    }
    if(worth_it>0)W->ai_memo|=AI_MEMO_KEPT;
}
