// What the encounter's units have beyond their UnitDef (tools/unit_draws.py block(), behind
// UNIT_REWARDS, PARTY bit 16): made once the party stands and the guests are back from the save.
// A guest the save knows keeps his own abilities; the orders and the immortality are the battle's.
// One of a list: a count, then (chances of 256 added up, code); 0 drawn for an empty one too
static const u8 *extra_draw(const u8 *p,u8 *code)
{
    u8 n=*p++,r;
    *code=0;if(!n)return p;
    r=(u8)(rand15()>>7);
    for(;n;n--,p+=2)if(r<p[0]||n==1){*code=p[1];break;}
    return p+2*n;
}
static u8 party_top(void),party_level(u8 top);     // field_battle.inc
static void unit_extra(void)
{
    const u8 *b=UNIT_EXTRAS,*row=b,*p;u8 i,k,code;
    memset(W->ai_orders,0,sizeof W->ai_orders);
    for(i=0;i<NUNIT;i++)if(unit_monster(&st.unit[i]))st.unit[i].defend=0;   // (drawn for people only)
    if(!(CD(PARTY)&16))return;
    // The levels of the enemies an event takes away before the battle: the spoils still count them
    // (battle_unit_load_entd_units). They wait in reward_base for reward_prepare.inc.
    p=b+NUNIT*UNIT_EXTRA;st.reward_base=p[1];
    for(i=p[0];i;i--)st.reward_base+=party_level(party_top());
    for(i=0;i<NUNIT;i++,row+=UNIT_EXTRA){
        Unit *u=&st.unit[i];
        const u8 *lists=b;
        if(ROAD_BATTLE){                 // a drawn unit's are its record's (field_battle.inc), its lists behind the block's
            const u8 *head=FIELD_HEAD,*q=FIELD_POOL(head);
            if(i>=FIELD_SLOTS)break;
            if(!u->hp||unit_monster(u))continue;
            for(k=head[1];k&&(q[1]!=u->job||q[8]!=u->x||q[9]!=u->z);k--)q+=FIELD_RECORD;
            if(!k)continue;
            row=q+sizeof(UnitDef)+2;lists=b+((NUNIT*UNIT_EXTRA+4)&~1)-2;
        }
        if(row[0]&UX_IMMORTAL)u->status_flags|=STATUS_IMMORTAL;
        if(row[0]&UX_FOCUS)W->ai_orders[i]=(u8)((row[1]+1)|(row[0]&UX_FIRST?AI_ORDER_FIRST:0));
        if(W->guest_key[i]&&battle_save.view&&save_guest_find(battle_save.view,W->guest_key[i])<GUEST_MAX)continue;
        if(row[2]){st.support[i]=(u16)(0x1C5+row[2]);u->defend=st.support[i]==CD(DEFEND_ID);}
        if(row[3])st.movement[i]=row[3];
        if(!row[4])continue;
        p=lists+((u16)row[4]<<1);
        k=*p++;                          // the secondary command, and what its job learned
        if(k){
            const u8 *c=p+(u16)(((u32)k*rand15()>>15)<<1);u16 jp=(u16)(100+50*c[1]+((100UL*rand15())>>15));
            p+=(u16)k<<1;
            if(c[0]){
                u->set2=c[0];
                for(k=0;k<SET_N;k++){
                    AbId ab=SET_ABILITY(c[0],k);
                    if(HAS_ABILITY(ab)&&((100UL*rand15())>>15)<abilities[ab].rate&&jp>=AB_JP(&abilities[ab])){
                        jp-=AB_JP(&abilities[ab]);u->learned2|=(LearnBits)(1U<<k);
                    }
                }
            }
        }
        k=*p;p=extra_draw(p,&code);if(k)st.reaction[i]=code?(u16)(0x1A5+code):cj_innate_reaction(common,u->job);
        k=*p;p=extra_draw(p,&code);if(k){st.support[i]=code?(u16)(0x1C5+code):0;u->defend=st.support[i]==CD(DEFEND_ID);}
        k=*p;p=extra_draw(p,&code);if(k)st.movement[i]=code;
    }
}
