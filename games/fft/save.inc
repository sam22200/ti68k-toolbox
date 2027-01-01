// The campaign save (campaign/save.h) written after a victory: the chapter's story flag
// (descriptor WON), and when its player's units are the campaign's party (PARTY), those still
// with it (not a crystal or a chest), the bag and the chests' items. FFT's ids throughout (a
// unit's job, equipment, skill set and action bits already are; BAG_ITEM and RSM_POS map the
// remaining chapter records): the save is every chapter's. A unit keeps
// what it was drawn with (battle_units): its job's JP and abilities, a generic one's Squire JP
// and abilities when it is another job, the reactions and supports it learned (Equip Change:
// always), the support it fights with.
// Mandalia's answer (map_cue.inc st.cue bit 0), story flag 24: Algus was saved first. The Fort's battle
// has a line for each.
#define SAVE_ANSWER save.flags[2]
#include "campaign/save.h"
// The battle does not keep the save in its RAM: it reads the archived file in place
// (battle_save.view, a heap copy only when the archive cannot be read) and keeps only what it
// changes, in the State block's BattleBag (funds.inc). A victory loads the save again into its
// own block (battle_save.victory): rt_save retains its source until native teardown, so that
// block lives until the program exits (final_release), never in Work, scene or cache memory.

#if MOD_PART(MOD_PARTY)
#include "field_battle.inc"
#define save (*battle_save.view)
// The save the battle reads, again (party_load too, as save_load did): in place, else a copy;
// and the bag it changes, from it.
static void save_view_load(void)
{
    BattleBag *b=&battle_save;
#ifdef FFT_MODULE
    const Save *v=b->view==b->copy?RT_NULL:b->view;   // the resident's lookup (save_view_find)
#else
    const Save *v=(const Save *)rt_save_view(SAVE_NAME,sizeof(Save));
#endif
    if(b->copy){free(b->copy);b->copy=RT_NULL;}
    // the archive holds what a program wrote (rt_save): its size and magic are the check; an
    // older format, a RAM variable or no save at all take a copy, as before
    if(!v||memcmp(v->magic,SAVE_MAGIC,4)){
        Save *c=malloc(sizeof(Save));
        v=RT_NULL;
        if(c){if(!save_load(c))save_init(c);b->copy=c;v=c;}
    }
    b->view=v;b->live=v!=RT_NULL;
    if(!v){memset(b,0,(u16)((u8 *)&b->live-(u8 *)b));return;}
    memcpy(b->inv,v->inv,256);memcpy(b->money,v->money,4);
    memcpy(b->discovered,v->discovered,SAVE_DISCOVERY_BYTES);
    memset(b->share,0,(u16)((u8 *)&b->live-(u8 *)b->share));   // no JP share, no poached item yet
}
static void funds_load(void)
{
    save_view_load();
    if(!battle_save.view)return;
#ifdef FFT_CHAPTER
    st.scenery=(u8)((st.scenery&~(SCENERY_CYCLE_LIVE|SCENERY_HIDDEN_WHOLE|SCENERY_CAM_STILL))|(save.prefs&SAVE_PREF_CYCLE_LIVE?SCENERY_CYCLE_LIVE:0)
        |(save.prefs&SAVE_PREF_HIDDEN?SCENERY_HIDDEN_WHOLE:0)|(save.prefs&SAVE_PREF_CAM_STILL?SCENERY_CAM_STILL:0));
    st.dbg=(u8)((st.dbg&~CAM_NO_MOVE)|(save.guest_raw&SAVE_RAW_NO_MOVE?CAM_NO_MOVE:0));
    {u8 s=(u8)((save.prefs&SAVE_PREF_MOVE)>>1);st.reach_contour=s==1 ? 0 : s==2 ? 1 : REACH_DOTS;}
    // the surface effects' draw (surface.inc surf_begin, Settings): Weather, Scroll, Design
    st.fx_opt=WORLD_FX_OPT_VALID(save.world.fx_opt) ? save.world.fx_opt : 0;
    st.scenery=(u8)((st.scenery&~SCENERY_DESIGN)|(save.prefs&SAVE_PREF_DESIGN)<<2);
#endif
}
#undef save
#endif

#if MOD_PART(MOD_SAVE)
#define save (*battle_save.victory)  // the victory's own block (save_campaign)
#if !MOD_CORE
#include "reward_value.h"
#include "reaction_policy_runtime.inc"
#include "magic_commit.inc"
#include "batch_commit.inc"
#endif
#include "job_share.inc"
#include "campaign/start_jp.h"
#include "brave_faith.h"                 // permanent_stat; the Brave/Faith departures

static void be16(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static void learn(u8 *bits, u8 p) { bits[p >> 3] |= (u8)(0x80 >> (p & 7)); }

#if MOD_CORE
#include "reward_prepare.inc"
#endif

// One more of an item for the bag; at 99 owned (worn included), a quarter of its price.
static void bag_gain(u8 item)
{
    u32 m;
    if(save_owned_count(&save,item)<99){save.inv[item]++;return;}
    if(!flow_bank)return;
    m=qlong(save.money)+(qword(qpart(flow_bank,Q_PRICES)+2*item)>>2);
    qput(save.money,m>99999999UL?99999999UL:m);
}

static void save_rewards(void)
{
    u32 money=qlong(save.money)+st.reward_base+st.reward_bonus;
    u8 i;
    if(money>99999999UL)money=99999999UL;
    qput(save.money,money);
    for(i=0;i<st.reward_n;i++)bag_gain(st.reward_items[i]);
    save.flow=4;save.deploy_n=0;
    memset(save.deploy_battle,0,sizeof save.deploy_battle);
}

static void save_permanent_stats(SaveUnit *s,Unit *u,u8 who,u8 slot)
{
    u8 k;
    s->brave=permanent_stat(W->permanent_base[who][0],u->brave);
    s->faith=permanent_stat(W->permanent_base[who][1],u->faith);
    // A second settlement cannot reapply the same Brave/Faith change.
    W->permanent_base[who][0]=u->brave=s->brave;
    W->permanent_base[who][1]=u->faith=s->faith;
    save_raw_set(&save,slot,(u->raw[0]&RAW_CURRENT)!=0);
    for(k=0;k<5;k++){
        s->raw[k][0]=(u8)(u->raw[k]>>16);s->raw[k][1]=(u8)(u->raw[k]>>8);s->raw[k][2]=(u8)u->raw[k];
    }
}

static void save_unit_progress(SaveUnit *s,Unit *u,u8 i,u8 slot)
{
    u8 c,k;
    c = (u8)(s->job - 0x4A);
    if (c >= CAREER_N) c = 0;
    s->level = u->level; s->exp = u->exp;
    save_permanent_stats(s,u,i,slot);
    for(k=0;k<EQ_N;k++)s->eq[k]=u->eq[k]==255?0:u->eq[k];
    be16(s->jp[c], u->jp); be16(s->tjp[c], u->tjp);
}

// the party the battle took from the save (party_load): the records keep every job's JP and
// abilities; the battle changes a unit's level, EXP and its job's JP; the units lost (a crystal
// or a chest) leave the party
static void party_update(void)
{
    Unit *u = st.unit;
    u8 i, k, n = 0, lost[32];
    memset(lost, 0, sizeof lost);
    for (i = 0; i < NUNIT; i++, u++) {
        // a member's slot, or a recruit's: RECRUIT_FOR | the slot of the member dismissed for it
        // (255 and the guests' fall past the party's sixteen, harmless)
        u8 slot=u->slot,*l=&lost[slot&31];
        if(!unit_party_member(u)){
            if(u->allegiance&ALLEGIANCE_INVITED)*l=1;
            continue;
        }
        if(slot>=save.n||DC_OBJ(u->dc)) {
            // a crystal, taken or not, leaves its gear to the party; a chest and a deserter
            // (bf_send_away: still on the field) nothing
            if(slot<save.n&&(u->dc==DC_CRYSTAL||(u->dc==DC_GONE&&u->x==0xFF)))
                for(k=0;k<EQ_N;k++)if(u->eq[k]!=0xFF&&u->eq[k])bag_gain(u->eq[k]);
            *l=1;
        }
        else {save_unit_progress(&save.unit[slot],u,i,slot);share_apply(&save.unit[slot],i);}
    }
    for (k = 0; k < save.n; k++) {
        if(lost[k]){world_party_clear_slot(&save.world,k);lost[k]=255;continue;}
        lost[k]=n;
        save_raw_set(&save,n,save_raw_current(&save,k));
        save_generic_set(&save,n,save_generic(&save,k));
        world_party_move_slot(&save.world,n,k);
        if (n != k) memcpy(&save.unit[n], &save.unit[k], sizeof save.unit[0]);
        n++;
    }
    for(i=0;i<NUNIT;i++)if(st.unit[i].slot<save.n)st.unit[i].slot=lost[st.unit[i].slot];
    for (k = n; k < save.n; k++){memset(&save.unit[k],0,sizeof save.unit[0]);save_raw_set(&save,k,0);world_party_clear_slot(&save.world,k);}
    {u8 j,v;for(j=0;j<save.missions.dispatches.n;j++)for(v=0;v<save.missions.dispatches.job[j].n;v++)
        save.missions.dispatches.job[j].unit[v]=lost[save.missions.dispatches.job[j].unit[v]];}
    if(save.missions.report.ready){
        PropositionReport *r=&save.missions.report;
        for(k=0;k<r->n;k++)r->unit[k]=lost[r->unit[k]];
        r->speaker=lost[r->speaker];
    }
    for(k=n;k<PARTY_MAX;k++)save_generic_set(&save,k,0);
    save.n = n;
}

static void save_new_unit(SaveUnit *s,Unit *u,u8 i,u8 slot)
{
    const u8 *rsm=cdesc+CD(RSM_POS);u8 c,k;
    memset(s,0,sizeof *s);
    world_party_clear_slot(&save.world,slot);
    s->job = u->job;
    c = (u8)(s->job - 0x4A);           // its career row (another job: the Squire's)
    if (c >= CAREER_N) c = 0;
    s->gfx = UNIT_NAMED(u->gfx)?u->gfx:255;   // (a generic's follows his job: job_bodies)
    s->type = unit_monster(u)?3:(u8)(i == U_RAMZA && u->team == TEAM_PLAYER ? 2 : u->female); s->name = u->name;
    s->level = u->level; s->exp = u->exp; save_permanent_stats(s,u,i,slot);
    if(slot<PARTY_MAX)save_generic_set(&save,slot,s->type<2&&s->gfx==255&&s->job>=74&&s->job<=93);
    s->zodiac = u->zodiac;
    be16(s->reaction,st.reaction[i]);
    if(st.movement[i])be16(s->movement,(u16)(485+st.movement[i]));
    for (k = 0; k < EQ_N; k++) s->eq[k] = u->eq[k] == 0xFF ? 0 : u->eq[k];
    be16(s->jp[c], u->jp); be16(s->tjp[c], u->tjp);
    save_start_jp(s);
    for (k = 0; k < SET_N; k++) if (u->learned & (1U << k)) learn(s->learned[c], k);
    if(st.support[i])be16(s->support,st.support[i]);
    if ((i == U_RAMZA&&u->team==TEAM_PLAYER)||unit_monster(u)) return;
    be16(s->support,st.support[i]?st.support[i]:(u->defend ? CD(DEFEND_ID) : W->guest_key[i]?0:CD(EQUIP_CHANGE_ID)));
    if (c) {                           // another job: the Squire's drawn too
        be16(s->jp[0], u->sq_jp); be16(s->tjp[0], u->sq_tjp);
        for (k = 0; k < SET_N; k++)
            if (u->sq_learned & (1U << k)) learn(s->learned[0], k);
    }
    for (k = 0; k < NRSM_PRE; k++) if (u->rsm & (1 << k)) learn(s->learned[0], rsm[k]);
    if (u->rsm & 0x80) learn(s->learned[0], rsm[NRSM_PRE]);
    if(!W->guest_key[i])learn(s->learned[1], (u8)CD(EQUIP_CHANGE_POS));
    if(u->set2)for(c=0;c<CAREER_N;c++)if(job_sets[0x4A+c]==u->set2) {   // the Secondary command he was drawn with
        s->secondary=u->set2;
        for(k=0;k<SET_N;k++)if(u->learned2&(1U<<k))learn(s->learned[c],k);
    }
}
static void guests_update(void)
{
    u8 i;
    for(i=0;i<NUNIT;i++)if(W->guest_key[i]){
        Unit *u=&st.unit[i];u8 g=save_guest_find(&save,W->guest_key[i]);
        if(g==255){
            for(g=0;g<GUEST_MAX&&save_guest_id(&save,g);g++);
            if(g==GUEST_MAX)continue; // cold binding rejects this before a battle starts
            be16(save.guest_id[g],W->guest_key[i]);
            save_new_unit(&save.guest[g],u,i,(u8)(PARTY_MAX+g));
        }else save_unit_progress(&save.guest[g],u,i,(u8)(PARTY_MAX+g));
        share_apply(&save.guest[g],i);
        u->slot=(u8)(PARTY_MAX+g);
    }
}

static void save_party(void)
{
    Unit *u = st.unit;
    u8 i, k;
    if (st.party_in) party_update();
    else {save.n=0;memset(save.unit,0,sizeof save.unit);memset(save.raw_current,0,sizeof save.raw_current);
          for(k=0;k<PARTY_MAX;k++)world_party_clear_slot(&save.world,k);}
    for (i = 0; i < NUNIT; i++, u++) {
        SaveUnit *s;
        if(!unit_party_member(u)||DC_OBJ(u->dc)||save.n==PARTY_MAX)continue;
        if(st.party_in&&(u->slot<RECRUIT_FOR||!(u->allegiance&ALLEGIANCE_INVITED)))continue;
        if(st.party_in)u->slot=save.n;
        s = &save.unit[save.n++];
        world_party_clear_slot(&save.world,(u8)(save.n-1));
        save_new_unit(s,u,i,(u8)(save.n-1));
        share_apply(s,i);
    }
    for (k = 0; k < BAG_MAX; k++) save.inv[0xF0 + k] = st.bag[k];
    for (k = 0; k < st.nfound + st.nstolen; k++)    // chests and steals
        bag_gain(items[k < st.nfound ? st.found[k] : st.stolen[k - st.nfound]].id);
}

static void save_campaign(void)
{
    u8 w = (u8)CD(WON);
    u8 already;
    BattleBag *b=&battle_save;
    u8 i;
    if (!b->victory) b->victory=malloc(sizeof(Save));   // kept until exit (final_release)
    if (!b->victory) return;           // no room: the save stays as it was
    if (!save_load(&save)) {
        save_init(&save);
    }
#ifdef FFT_CHAPTER
    save.world.fx_opt=st.fx_opt;
    save.prefs=(u8)((save.prefs&~(SAVE_PREF_CYCLE_LIVE|SAVE_PREF_MOVE|SAVE_PREF_DESIGN|SAVE_PREF_HIDDEN|SAVE_PREF_CAM_STILL))|(st.scenery&SCENERY_CYCLE_LIVE?SAVE_PREF_CYCLE_LIVE:0)
        |(st.scenery&SCENERY_HIDDEN_WHOLE?SAVE_PREF_HIDDEN:0)|(st.scenery&SCENERY_CAM_STILL?SAVE_PREF_CAM_STILL:0)
        |(u8)((st.scenery&SCENERY_DESIGN)>>2)
        |(u8)(((st.reach_contour+1)%3)<<1));
    save.guest_raw=(u8)((save.guest_raw&~(SAVE_RAW_NO_MOVE|SAVE_RAW_WEATHER))|(st.dbg&CAM_NO_MOVE?SAVE_RAW_NO_MOVE:0)
        |(st.weather>4?st.weather-3:st.weather)<<4);
#endif
    if (b->live) {                     // the battle's live balance, bag and stock
        memcpy(save.money,b->money,4);memcpy(save.inv,b->inv,256);
        memcpy(save.discovered,b->discovered,SAVE_DISCOVERY_BYTES);
    }
    for(i=0;i<b->npoached;i++){u8 *n=&save.poach[b->poached[i]];if(*n<255)++*n;}
    already=w?(u8)(save.flags[(w-1)>>3]>>((w-1)&7)&1):0;
    if (w--) save.flags[w >> 3] |= (u8)(1 << (w & 7));
    if (st.cue & 1) SAVE_ANSWER |= 128;
    if (CD(LOCATION)) save.loc = (u8)CD(LOCATION);      // the battle's place on the world map
    guests_update();
    if (CD(PARTY) & 1 || st.party_in) save_party();
    if(flow_bank&&st.reward_ready&&!already&&(CD(PARTY)&1||st.party_in))save_rewards();
    // the bag is what was written now, as when it was the save itself: a repeated exit
    // starts from the rewards, finds and steals already counted
    memcpy(b->money,save.money,4);memcpy(b->inv,save.inv,256);
    memcpy(b->discovered,save.discovered,SAVE_DISCOVERY_BYTES);
    b->live=1;
    if(rt_save(SAVE_NAME, &save, sizeof save)){
        u8 k;
        // Commit the live receipt too: a repeated exit must neither add finds/
        // steals twice nor overwrite newly awarded bag items with pre-result counts.
        for(k=0;k<BAG_MAX;k++)st.bag[k]=save.inv[0xF0+k];
        st.nfound=st.nstolen=0;
        memset(b->share,0,(u16)((u8 *)&b->live-(u8 *)b->share));   // (the shares and the poached items too)
    }
}

#undef save
#endif
#if MOD_PART(MOD_PARTY)
#define save (*battle_save.view)
// The player's units from the campaign save (descriptor PARTY bit 2; the test door 70): the
// chapter's player units are the deployment slots, Ramza's for the save's Ramza, the others in
// order for the rest of the party (FFT's roster order; a deployment choice is not modelled);
// slots past the party leave the battle. Skill sets and all 16 action bits retain their
// source positions, including unavailable actions; the bag comes from the inventory.
static u8 party_next(u8 n, u8 ramza)          // the save's next unit (from n) that is / is not Ramza
{
    while (n < save.n && ((save.unit[n].type == 2) != ramza || save_egg(&save,n) || prop_away(&save.missions.dispatches,n))) n++;
    return n;
}

static void saved_unit_load(u8 i,const SaveUnit *s,u8 slot)
{
    Unit *u=&st.unit[i];u8 c,k;u->slot=slot;
    u->job = s->job; u->female = s->type == 1; u->name = s->name;
    u->gfx = UNIT_NAMED(s->gfx)?s->gfx:255;    // (a generic's: job_bodies, whatever an older save kept)
    u->level = u->lv0 = s->level; u->exp = s->exp; u->brave = s->brave; u->faith = s->faith;
    W->permanent_base[i][0]=u->brave;W->permanent_base[i][1]=u->faith;
    u->zodiac = s->zodiac;
    for (k = 0; k < 5; k++) u->raw[k] = (u32)s->raw[k][0] << 16 | (u16)s->raw[k][1] << 8 | s->raw[k][2];
    if(save_raw_current(&save,slot))u->raw[0]|=RAW_CURRENT;
    for (k = 0; k < EQ_N; k++) u->eq[k] = s->eq[k] ? s->eq[k] : 0xFF;
    {u16 id=(u16)(s->movement[0]<<8|s->movement[1]);
     st.movement[i]=(u16)(id-486)<24U?(u8)(id-485):0;}
    unit_stats(u);
    c = (u8)(s->job - 0x4A);
    if (c >= CAREER_N) c = 0;
    u->jp = (u16)(s->jp[c][0] << 8 | s->jp[c][1]); u->tjp = (u16)(s->tjp[c][0] << 8 | s->tjp[c][1]);
    u->set = job_sets[s->job];
    u->learned = 0;
    for (k = 0; k < SET_N; k++)
        if (s->learned[c][k >> 3] & (0x80 >> (k & 7))) u->learned |= (LearnBits)(1U << k);
    // The Secondary command: the set of another job the unit has taken. What it has learned of
    // it is kept under that job's own career row, so the set names the career to read.
    u->set2 = 0; u->learned2 = 0;
    {
        u8 want = s->secondary, c2;
        if (want && want != u->set) {
            for (c2 = CAREER_N; --c2 && job_sets[0x4A + c2] != want;);   // 0: the Squire's, Ramza's own Guts too
            u->set2 = want;
            for (k = 0; k < SET_N; k++)
                if (s->learned[c2][k >> 3] & (0x80 >> (k & 7))) u->learned2 |= (LearnBits)(1U << k);
        }
    }
    u->defend = (u16)(s->support[0] << 8 | s->support[1]) == CD(DEFEND_ID);
    st.reaction[i]=(u16)(s->reaction[0]<<8|s->reaction[1]);
    if(!st.reaction[i])st.reaction[i]=cj_innate_reaction(common,u->job); // a monster's Counter
    st.support[i]=(u16)(s->support[0]<<8|s->support[1]);
    unit_status_seed(u,0); u->kos = 0; u->gexp = u->gjp = 0; u->dc = 3; u->ct = 0;
    u->war_trophy=u->money_modifier=0;
}
static void guests_restore(void)
{
    u8 i;
    if(!battle_save.view)return;
    for(i=0;i<NUNIT;i++)if(W->guest_key[i]){
        u8 g=save_guest_find(&save,W->guest_key[i]);
        if(g<GUEST_MAX)saved_unit_load(i,&save.guest[g],(u8)(PARTY_MAX+g));
    }
}

static void party_load(void)
{
    u8 i, k, r, o;
    u8 deployed=0,used=0;
    save_view_load();
    if (!battle_save.view || !save.n) return;
    const u8 *stage=stage_row();
    if(stage&&qword(save.deploy_battle)==QS_DOOR(stage)&&save.deploy_n&&save.deploy_n<=5) {
        u16 mask=0;u8 valid=1,has_ramza=0;
        for(i=0;i<save.deploy_n;i++) {
            const u8 *p=save.deploy[i];u8 j,legal=0;
            if(p[0]>=save.n||save_egg(&save,p[0])||prop_away(&save.missions.dispatches,p[0])||(mask&(1U<<p[0]))){valid=0;break;}
            mask|=(u16)(1U<<p[0]);
            for(j=0;j<50;j++){const u8 *c=QS_DEPLOY(flow_bank,stage);if(j>=25){if(!(c[3]&QD_TWO))break;c+=QD_BYTES-75;}c+=4+3*j;if(c[0]&&c[1]==p[1]&&c[2]==p[2])legal=1;}
            for(j=0;j<i;j++)if(save.deploy[j][1]==p[1]&&save.deploy[j][2]==p[2])legal=0;
            if(!legal||p[3]>=4){valid=0;break;}
            if(save.unit[p[0]].type==2)has_ramza=1;
        }
        deployed=valid&&has_ramza;
    }
    st.party_in = 1;
    if (SAVE_ANSWER & 128) st.cue = 1;          // (map_cue.inc: the lines that remember it)
    r = party_next(0, 1); o = party_next(0, 0);
    for (i = 0; i < NUNIT; i++) {
        Unit *u = &st.unit[i];
        const SaveUnit *s;
        u8 n;
        const u8 *place=RT_NULL;
        // An enemy or a guest is in no party slot: 0, its cleared value, is the first member's.
        // A recruit gets a new one (save_party), a guest its own (guest_load, after this).
        if (u->team != TEAM_PLAYER) { u->slot = 0xFF; continue; }
        if(deployed) {
            u8 j;n=255;
            for(j=0;j<save.deploy_n;j++)if(!(used&(1U<<j))&&((save.unit[save.deploy[j][0]].type==2)==(i==U_RAMZA))) {
                place=save.deploy[j];n=place[0];used|=(u8)(1U<<j);break;
            }
        } else if (i == U_RAMZA) n = r;
        else { n = o; o = party_next((u8)(o + 1), 0); }
        if (n >= save.n) { u->hp = 0; u->dc = DC_GONE; u->x = 0xFF; u->slot = 0xFF; memset(st.affinity[i],0,5);continue; }
        s = &save.unit[n]; u->slot = n;
        if(place){unit_place(u,(u8)(place[2]*MAP_W+place[1]));u->face=place[3];}
        saved_unit_load(i,s,n);
    }
    for (k = 0; k < BAG_MAX; k++) st.bag[k] = save.inv[0xF0 + k];
    monster_refresh();
}
#undef save
#endif
#if !MOD_CORE && MOD_PART(MOD_PARTY)
#include "loot.inc"
#endif

#if MOD_PART(MOD_PARTY)
// Ordinary starts already load PARTY for unit generation, funds and saved party.
// Keep these cold operations together; no allocator or CT/renderer callback here.
static u8 scenario_prepare(u8 n)
{
    u8 i;
#if !MOD_CORE
    memset(&st,0,sizeof st);
#ifdef FFT_CONFIG
    st.pzoom=st.psolid=1;
#endif
    st.want=st.prot=st.ai_view=255;
#endif
#ifndef FFT_MODULE                             // (modules: scenario_load.inc scen_party)
    const UnitDef *source=unit_defs;UnitDef defs[UNIT_CAPACITY];const u8 *who[FIELD_MAX];
    if(ROAD_BATTLE){save_view_load();field_draw(defs,who);unit_defs=defs;}
    else if(CD(PARTY)&16){save_view_load();party_levels(defs);unit_defs=defs;}
#endif
    battle_units();
#ifndef FFT_MODULE
    unit_defs=source;if(ROAD_BATTLE)field_done(who);
#endif
    for(i=0;i<NBAG;i++)st.bag[BAG_SLOT(i)]=bag_init[i];
    funds_load();
    if(CD(PARTY)&2||n==70||STAGED)party_load();
    if(STAGED){opening_story=QS_BEATS(flow_bank,stage_row());pgfx=rt_file("ffcp",RT_NULL);}
    st.ai_all=n==16;
    if(STAGED&&!n){
        st.act=st.sel=U_RAMZA;cursor_place(UNIT_CELL(&st.unit[U_RAMZA]));st.mode=M_BROWSE;return 1;
    }
    return 0;
}
// Cold scripted-start preparation. PARTY already owns funds and fixed_units;
// the resident retains allocation, actor-cache reset and subsequent clock calls.
static void opening_setup(u8 letter)
{
    u8 i;char name[6];
    funds_load();st.want=st.prot=st.ai_view=255;
    name[0]='f';name[1]='f';name[2]=(char)letter;name[3]='s';name[4]='t';name[5]=0;
    opening_story=resource_file(name,RT_NULL);pgfx=rt_file("ffcp",RT_NULL);
    if(opening_story)opening_story+=2;
    fixed_units();for(i=0;i<NBAG;i++)st.bag[BAG_SLOT(i)]=bag_init[i];
    W->dialog_key=0xFFFF;W->bg_ok=W->hold=W->frz=W->status_i=0;
    W->pan_ok[0]=W->pan_ok[1]=0;W->win_k[0]=0;
    W->pan_k[0][0]=W->pan_k[1][0]=W->fc_key=0;scene_rot=vbuf_rot=0xFF;
    st.rot=2;st.act=st.sel=U_RAMZA;cursor_place(UNIT_CELL(&st.unit[0]));st.mode=M_BROWSE;
}
#endif
#if !MOD_CORE
#include "scenario_finish.inc"
u16 mod_entry(u8 op, u8 a)
{
    (void)a;
#if MOD_PART(MOD_SAVE)
    if(op==7)return batch_commit(M.cast_batch_out);
    if(op==8)return batch_commit(&W->cast)&2;
    if (op == 0) save_campaign();
#else
    if(op==16)return monster_body_valid(M.art_bank,M.art_size);
    if (op == 15) guests_restore();
    else if (op == 1) party_load();
    else if (op == 2) battle_units();
    else if (op == 6) pick_up(st.formula.actor,a);
    else if (op == 7) banner_setup(a);
    else if (op == 9) unit_stats(M.stats_unit);
    else if (op == 11) funds_load();
    else if (op == 12) opening_setup(a);
    else if (op == 14) scenario_finish(a);
    else if (op == 13) return scenario_prepare(a);
    else fixed_units();
#endif
    return 0;
}
#endif
