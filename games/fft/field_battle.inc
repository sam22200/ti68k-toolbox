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
// The battle's weather: the scenario's; a random battle's is the last one the story or a battle left,
// moved by one draw in ten of the season's (battle_weather_randomize_from_calendar). Its night stays
// the picture's own draw (surface_pick.inc).
static u8 calendar_weather(void)
{
    static const u8 until[4][2]={{2,19},{5,21},{7,23},{11,23}};
    static const s8 move[3][10]={{-1,-1,-1,-1,-1,-1,0,0,0,1},{-1,0,0,0,1,1,1,1,1,1},{-1,-1,-1,-1,-1,-1,-1,-1,0,1}};
    u8 k,m,d;s8 w;
    if(!ROAD_BATTLE||!battle_save.view)return (u8)(CD(SOURCE_MAP)>>8);
    m=save.world.month;d=save.world.day;w=(s8)((save.guest_raw&SAVE_RAW_WEATHER)>>4);
    for(k=0;k<4&&(m>until[k][0]||(m==until[k][0]&&d>=until[k][1]));k++);
    d=(u8)((10UL*rand15())>>15);
    w+=k&3?move[k-1][d]:d?d>1:-1;                // winter: -1, 0, then up eight times in ten
    return (u8)(w<0?0:w>4?4:w);
}
// The descriptor's units with the FIELD_SLOTS first ones drawn (tools/story_encounter.py field()):
// behind the NUNIT records, the counts of formations and of records, each formation's door % 100,
// per formation FIELD_SLOTS pairs of bytes, a pair a tile: the first that is present stands on it
// (0 nobody, else its record + 1; bit 7: present one time in two); then the records, each with its
// trophy and money and its extras (unit_extra.inc). The formation is the door's, a road having one or
// two. Their level is the party's.
// The gear of a person whose level is the party's: in each slot drawn, one of the items of the
// highest required level he may have (main_unit_calculate_random_equipment); a weapon held in two
// hands leaves the left one empty. The records' order is head, body, accessory, right, left.
static void field_gear(UnitDef *d)
{
    static const u8 from[6]={0x90,0xAC,0xD0,0x01,0x80,0x90};
    u8 k,i,n,best,lv,end,pass,pick=0;
    for(k=0;k<5;k++){
        if(d->eq[k][0]!=FIELD_GEAR_DRAWN)continue;
        d->eq[k][0]=255;
        if(k==4&&d->eq[3][0]!=255&&(cj_equipment_item(common,d->eq[3][0])[2]&1))continue;
        end=k==2?0xF0:k==4?0x90:k==3?0x80:from[k+1];
        for(best=n=pass=0;pass<2;pass++){          // the highest level, then the one drawn of its items
            if(pass){if(!n)break;pick=(u8)((u32)n*rand15()>>15);}
            for(i=from[k],n=0;i<end;i++){
                const u8 *it=cj_equipment_item(common,i);
                lv=ITEM_LEVEL(i);
                if(lv>d->level||lv<best||(it[1]&2)||!core_equipment_category(common,d->job,d->type==1,0,it[0]))continue;
                if(lv>best){best=lv;n=0;}
                if(pass&&n==pick){d->eq[k][0]=i;break;}
                n++;
            }
        }
    }
}
static void field_draw(UnitDef *defs,const u8 **who)          // who: each tile's record, RT_NULL: nobody
{
    const u8 *head=FIELD_HEAD,*pairs=FIELD_PAIRS(head),*row=stage_row(),*pool=FIELD_POOL(head);
    u8 door=row?(u8)(QS_DOOR(row)%100):0,form=head[0],i,k,top=party_top();
    memcpy(defs,unit_defs,NUNIT*sizeof *defs);
    while(--form&&head[2+form]!=door);               // (a door unknown: the first)
    pairs+=form*(2*FIELD_SLOTS);
    for(i=0;i<FIELD_SLOTS;i++,pairs+=2) {
        who[i]=RT_NULL;
        for(k=0;k<2&&!who[i];k++)if(pairs[k]&&!(pairs[k]&0x80&&rand15()>>14))
            who[i]=pool+((pairs[k]&0x7F)-1)*FIELD_RECORD;
        if(!who[i])continue;
        memcpy(&defs[i],who[i],sizeof *defs);
        defs[i].level=party_level(top);
        if(defs[i].type!=3)field_gear(&defs[i]);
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
