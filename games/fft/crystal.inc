// A crystal taken (battle_unit_generate_crystal_or_treasure, battle_unit_learn_from_crystal): a
// unit the player commands chooses between full HP and MP and what the dead unit knew; any other
// only gets the HP and MP. What is offered, career by career: the abilities, reactions, supports
// and movements the dead unit had learned and the taker has not, each if it passes its own learn
// rate, in the jobs the taker has unlocked; the Squire's only between two of the same identity.
// Between humans only. MOD_MASTERY's, which has the saved careers: a taker without one (Gariland's
// first party) gets the HP and MP. The choice is asked by M_QUIT's window with st.back = M_PICK
// (modal_input.inc); what is learned waits in the bag for the victory (job_share.inc).
static const SaveUnit *unit_record(u8 i);
static u8 crystal_identity(const Unit *u){return UNIT_NAMED(u->gfx)?u->gfx:(u8)(0x80+(u->female!=0));}
// The unit's bits in career c, the source's order (0x80 the first).
static void crystal_known(u8 i,const SaveUnit *r,u8 c,u8 *b)
{
    const Unit *u=&st.unit[i];
    u8 own=(u8)(u->job-0x4A),k,n;
    b[0]=b[1]=b[2]=0;
    if(own>=JM_CAREERS)own=0;
    if(r)for(k=0;k<3;k++)b[k]=r->learned[c][k];
    for(k=0;k<battle_save.ncrystal;k++) {
        const u8 *p=battle_save.crystal[k];
        if(p[0]==i&&p[1]==c)for(n=0;n<3;n++)b[n]|=p[2+n];
    }
    if(r)return;
    for(k=0;k<SET_N;k++) {
        u16 m=(u16)(1U<<k);
        if((c==own&&u->learned&m)||(!c&&u->sq_learned&m)||(c&&u->set2==job_sets[0x4A+c]&&u->learned2&m))
            b[k>>3]|=(u8)(0x80>>(k&7));
    }
    // the reaction, support and movement it wears are among those it had learned
    for(k=SET_N;k<JM_NONE;k++) {
        u16 a=jm_ability(JM_JOB(c),k);
        if(a&&(a==st.reaction[i]||a==st.support[i]||(st.movement[i]&&a==(u16)(485+st.movement[i]))))
            b[k>>3]|=(u8)(0x80>>(k&7));
    }
}
static u8 crystal_offers(u8 who,u8 obj)
{
    const SaveUnit *r=unit_record(who),*d=unit_record(obj);
    const Unit *u=&st.unit[who],*o=&st.unit[obj];
    u8 c,k,got=0,mine[3],his[3];
    if(!r||st.ai||unit_monster(u)||unit_monster(o)||unit_home_team(u)==TEAM_ENEMY)return 0;
    for(c=0;c<JM_CAREERS&&battle_save.ncrystal+got<CRYSTAL_N;c++) {
        u8 *p=battle_save.crystal[battle_save.ncrystal+got],any=0;
        const u8 *j=JM_JOB(jm_record(r,c));
        if(c?!jm_unlocked(r,c,RT_NULL):crystal_identity(u)!=crystal_identity(o))continue;
        crystal_known(who,r,c,mine);crystal_known(obj,d,c,his);
        p[0]=who;p[1]=c;p[2]=p[3]=p[4]=0;
        for(k=0;k<JM_NONE;k++) {
            u8 m=(u8)(0x80>>(k&7)),n=(u8)(k>>3);
            u16 a;
            if(!(his[n]&m)||mine[n]&m||!(a=jm_ability(j,k)))continue;
            if((u8)((u32)rand15()*100>>15)<cj_primary(common,a)[2]){p[2+n]|=m;any=1;}
        }
        got+=any;
    }
    return got;
}
static void crystal_take(u8 obj)
{
    u8 who=st.formula.actor;
    Unit *u=&st.unit[who],*o=&st.unit[obj];
    st.abil=NO_ABIL;                   // a loot message supersedes any movement-benefit resource label
    battle_save.offered=crystal_offers(who,obj);
    o->dc=DC_GONE;o->x=0xFF;st.pick_t=0;
    if(battle_save.offered){st.mode=M_QUIT;st.back=M_PICK;st.quit=0;return;}
    u->hp=u->max_hp;u->mp=u->max_mp;st.pick=0xFF;st.mode=M_PICK;
}
