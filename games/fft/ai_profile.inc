// What the AI knows of each unit for a whole plan (battle_ai_init_unit_abilities,
// battle_ai_set_ability_considerations).
static void ai_profile(u8 i)
{
    static const u8 blow[5]={0,16,0,0,0x30};      // Confusion, Sleep, Charm
    const Unit *u=&st.unit[i];AiUnit *p=&W->ai_unit[i];
    u8 set[5],b,k,two,n=0,all=0,help=0,spells=0,silent=0,evade=0;
    memset(p,0,sizeof *p);p->low=255;
    if(!unit_monster(u)){n=evade=all=1;}          // (its Attack)
    for(two=0;two<2;two++){
        u8 s=two?u->set2:u->set;LearnBits have=two?u->learned2:u->learned;
        if(s)for(k=0;k<SET_N;k++)if(have&((LearnBits)1<<k)){
            AbId ab=SET_ABILITY(s,k);const u8 *f;u8 cost;
            if(!ab||ab>=512||abilities[ab].kind==255)continue;
            f=cj_primary(common,ab)+4;cost=skill_cost(i,ab);
            n++;silent+=f[1]&1;evade+=(f[1]>>1)&1;
            if(cost){spells++;if(cost<p->low)p->low=cost;if(cost>p->high)p->high=cost;}
            if(!ai_usable(i,ab))continue;
            if(f[0]&2)all++;
            if(f[0]&1){all++;help++;if(f[0]&0x80)p->heals=1;}
        }
    }
    if(n){p->silence=(u8)(silent*4)/n;p->mp=(u8)(spells*4)/n;p->evade=(u8)(evade*4)/n;}
    if(all)p->help=(u8)(((u16)help<<7)/all);
    for(b=0;b<5;b++)set[b]=core_status_current(&u->statuses,b);
    p->now=status_sum(i,set);
    for(b=0;b<5;b++)set[b]&=(u8)~blow[b];
    p->wake=status_sum(i,set)-p->now;
}
static void ai_profiles(void){u8 i;for(i=0;i<NUNIT;i++)ai_profile(i);}
