// A staged battle's row, and a field's random battle: who stands there, at which level.
// Included by save.inc (PARTY, which only reads the row) and scenario_load.inc: the draw is the
// cold load's (MOD_SCENARIO), which costs a battle no RAM -- in PARTY it grew every battle's zone.
#define save (*battle_save.view)
// The staged battle's row (flow.h Q_STAGED): a story's, by its place and flag; a field's, by the
// door its party was deployed for, else its first.
static const u8 *stage_row(void)
{
    const u8 *row=RT_NULL;
    if(!STAGED)return row;
    if(ROAD_BATTLE&&battle_save.view)row=qstaged(flow_bank,qword(save.deploy_battle),0,0);
    return row&&row[2]==(u8)CD(LOCATION)&&!row[3]?row:qstaged(flow_bank,0,(u8)CD(LOCATION),(u8)CD(WON));
}
// A level of the party's (ENTD level 254, battle_unit_calculate_level): the highest of the
// roster's, guests included, less an eighth of it, up to that highest itself.
static u8 party_top(void)
{
    u8 i,top=1;
    if(battle_save.view)for(i=0;i<PARTY_MAX+GUEST_MAX;i++) {
        const SaveUnit *s=i<PARTY_MAX?&save.unit[i]:&save.guest[i-PARTY_MAX];
        if((i<PARTY_MAX?i<save.n&&!save_egg(&save,i):s->job)&&s->level>top)top=s->level;
    }
    return top;
}
static u8 party_level(u8 top)
{
    u8 part=(u8)(top>>3),k=(u8)(top-part+(((u32)(part+1)*rand15())>>15));
    return k>99?99:k;
}
#if MOD_CORE || MOD_PART(MOD_SCENARIO)
// A story battle's units at that level (unit_extra.inc's flag), a third candidate for their gear
// one time in three.
static void party_levels(UnitDef *defs)
{
    const u8 *row=UNIT_EXTRAS;u8 i,top=party_top();
    memcpy(defs,unit_defs,NUNIT*sizeof *defs);
    for(i=0;i<NUNIT;i++,row+=UNIT_EXTRA)if(row[0]&UX_PARTY_LEVEL)defs[i].level=party_level(top);
    for(i=row[2],row+=3;i;i--,row+=2)if((3UL*rand15())>>15==0){
        u8 *eq=defs[row[0]>>3].eq[row[0]&7];
        eq[0]=row[1];eq[1]=0xFF;
    }
}
#endif
// The descriptor's units with the FIELD_SLOTS first ones drawn (tools/story_encounter.py field()):
// behind the NUNIT records, the count of formations and 0, per formation FIELD_SLOTS pairs of
// bytes, a pair a tile: the first that is present stands on it (0 nobody, else its record + 1; bit
// 7: present one time in two); then the records, each with its trophy and money. The formation is
// the road's. Their level is the party's.
static void field_draw(UnitDef *defs,const u8 **who)          // who: each tile's record, RT_NULL: nobody
{
    const u8 *pairs=(const u8 *)&unit_defs[NUNIT],*row=stage_row(),*pool=pairs+2+pairs[0]*(2*FIELD_SLOTS);
    u8 form=row?(u8)(QS_DOOR(row)%100-1):0,i,k,top=party_top();
    memcpy(defs,unit_defs,NUNIT*sizeof *defs);
    pairs+=2+(form<pairs[0]?form:0)*(2*FIELD_SLOTS);
    for(i=0;i<FIELD_SLOTS;i++,pairs+=2) {
        who[i]=RT_NULL;
        for(k=0;k<2&&!who[i];k++)if(pairs[k]&&!(pairs[k]&0x80&&rand15()>>14))
            who[i]=pool+((pairs[k]&0x7F)-1)*FIELD_RECORD;
        if(!who[i])continue;
        memcpy(&defs[i],who[i],sizeof *defs);
        defs[i].level=party_level(top);
    }
}
// Once the units are made: a tile left empty is a unit gone before the battle, as an unused party
// slot, and its level pays nothing (lv0, reward_prepare.inc); the others' trophy and money.
static void field_done(const u8 *const *who)
{
    u8 i;
    for(i=0;i<FIELD_SLOTS;i++) {
        Unit *u=&st.unit[i];const u8 *reward=who[i]+sizeof(UnitDef);
        if(!who[i]){u->hp=u->lv0=0;u->dc=DC_GONE;u->x=u->slot=0xFF;memset(st.affinity[i],0,5);}
        else{u->war_trophy=reward[0];u->money_modifier=reward[1];}
    }
}
#undef save
