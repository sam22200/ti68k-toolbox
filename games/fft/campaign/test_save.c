// The campaign save (save.inc): a chest's item joins the inventory, the party keeps what it drew.
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>

// A KO is temporary until the countdown becomes a crystal/chest. Exercise both the
// first party creation and subsequent victories, including an undeployed roster member.
static void check_ko_party(void)
{
    static const u8 death[] = { 3, 2, 1, 0, DC_CRYSTAL, DC_CHEST, DC_GONE };
    u8 k, i, recruit = 0;
    for (k = 0; k < sizeof death; k++) {
        Save first, back;
        Unit before;
        u8 slot = 0, lost = DC_OBJ(death[k]);
        remove("ffsave.sav");
        sw_init(61);
        for (i = 0; i < NUNIT; i++) if (st.unit[i].team == TEAM_PLAYER && i != U_RAMZA) { recruit = i; break; }
        assert(i < NUNIT);
        before = st.unit[recruit];
        for (i = 0; i < recruit; i++) if (st.unit[i].team == TEAM_PLAYER) slot++;
        st.unit[recruit].hp = 0; st.unit[recruit].dc = death[k];
        save_campaign(); assert(rt_load(SAVE_NAME, &back, sizeof back));
        assert(back.n == 5 - lost);
        if (!lost) {
            for (i = 0; i < 5; i++)
                assert(((u32)back.unit[slot].raw[i][0] << 16 | (u16)back.unit[slot].raw[i][1] << 8 |
                        back.unit[slot].raw[i][2]) == before.raw[i]);
            party_load();
            assert(st.unit[recruit].hp == before.max_hp && st.unit[recruit].mp == before.max_mp);
            assert(st.unit[recruit].dc == 3 && !st.unit[recruit].status);
        }

        // A loaded party uses slot identities; compaction must retain the other units
        // and the member who was not deployed, with all their learned abilities/JP.
        remove("ffsave.sav");
        sw_init(61); save_campaign(); assert(rt_load(SAVE_NAME, &first, sizeof first));
        first.unit[first.n] = first.unit[first.n - 1]; first.unit[first.n++].name = 254;
        assert(save_profile_set(&first,8,1));assert(save_profile_set(&first,9,2));
        assert(rt_save(SAVE_NAME, &first, sizeof first));
        party_load();
        slot = st.unit[recruit].slot;
        st.unit[recruit].hp = 0; st.unit[recruit].dc = death[k];
        save_campaign(); assert(rt_load(SAVE_NAME, &back, sizeof back));
        assert(back.n == first.n - lost);
        assert(!memcmp(back.profiles,first.profiles,sizeof back.profiles));
        for (i = 0; i < back.n; i++)
            assert(!memcmp(&back.unit[i], &first.unit[i + (lost && i >= slot)], sizeof back.unit[i]));
        if (!lost) {
            party_load();
            assert(st.unit[recruit].hp == before.max_hp && st.unit[recruit].dc == 3);
        }
    }
}

static void check_hp_roundtrip(void)
{
    u8 original;
    for (original = 0; original < 2; original++) {
        Unit *r;
        u16 hp = original ? 52 : 51;
        remove("ffsave.sav");
        sw_init(16); r = &st.unit[U_RAMZA];
        assert(r->raw[0] == 508530UL && r->max_hp == 51); // the native victory fixture's seed
        if (original) r->raw[0] = 0x07E86DUL;            // original Gariland oracle.h, same equipment
        unit_stats(r); assert(r->max_hp == hp);
        save_campaign();
        memset(r->raw, 0, sizeof r->raw); r->max_hp = r->hp = 0;
        party_load(); assert(r->max_hp == hp && r->hp == hp);
    }
}

static void check_gil_roundtrip(void)
{
    Save s;u8 enemy;
    remove("ffsave.sav");sw_init(61);
    assert(qlong(battle_save.money)==2000);save_campaign();
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2000);
    for(enemy=0;enemy<NUNIT;enemy++)if(st.unit[enemy].team==TEAM_ENEMY)break;
    assert(enemy<NUNIT);
    // Until victory, both gains and losses exist only in the battle allocation.
    steal_gil_commit(U_RAMZA,enemy,600);
    assert(qlong(battle_save.money)==2600);
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2000);
    save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2600);
    save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2600);
    sw_init(61);assert(qlong(battle_save.money)==2600);
    steal_gil_commit(enemy,U_RAMZA,600);save_campaign();
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2000);
    steal_gil_commit(enemy,U_RAMZA,9801);save_campaign();
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==0);
    qput(s.money,99999998UL);assert(rt_save(SAVE_NAME,&s,sizeof s));sw_init(61);
    steal_gil_commit(U_RAMZA,enemy,600);save_campaign();
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==99999999UL);
    // First campaign save after a scripted battle uses the same starting funds.
    remove("ffsave.sav");sw_init(61);steal_gil_commit(U_RAMZA,enemy,600);save_campaign();
    assert(rt_load(SAVE_NAME,&s,sizeof s)&&qlong(s.money)==2600);
    remove("ffsave.sav");
}

static void check_permanent_stats(void)
{
    static const s8 changes[]={-70,-8,-7,-4,-3,0,3,4,7,8,30};
    static const u8 expected[]={53,68,69,69,70,70,70,71,71,72,77};
    u8 i,j;Save a,b;Unit *u;
    for(i=0;i<sizeof changes;i++){
        remove("ffsave.sav");sw_init(61);save_campaign();party_load();
        u=&st.unit[U_RAMZA];u->brave=70;u->faith=30;
        W->permanent_base[U_RAMZA][0]=70;W->permanent_base[U_RAMZA][1]=30;
        u->brave=(u8)(70+changes[i]);u->faith=(u8)(30-changes[i]/2);
        u->raw[0]-=123; // future raw-stat changes must survive an existing-party save
        save_campaign();assert(rt_load(SAVE_NAME,&a,sizeof a));
        assert(a.unit[u->slot].brave==expected[i]);
        assert(a.unit[u->slot].faith==30+(-changes[i]/2)/4);
        assert(a.unit[u->slot].raw[0][0]==(u8)(u->raw[0]>>16));
        assert(a.unit[u->slot].raw[0][1]==(u8)(u->raw[0]>>8));
        assert(a.unit[u->slot].raw[0][2]==(u8)u->raw[0]);
        save_campaign();assert(rt_load(SAVE_NAME,&b,sizeof b));
        assert(!memcmp(&a.unit,&b.unit,sizeof a.unit));
        party_load();assert(u->brave==expected[i]&&u->faith==a.unit[u->slot].faith);
    }
    // First creation and a subsequently undeployed member use their own bases.
    remove("ffsave.sav");sw_init(61);u=&st.unit[U_RAMZA];
    j=W->permanent_base[U_RAMZA][0];u->brave=(u8)(j+4);
    save_campaign();assert(rt_load(SAVE_NAME,&a,sizeof a)&&a.unit[0].brave==j+1);
    remove("ffsave.sav");
}

// Brave/Faith after a victory (brave_faith.h): on the settled values, Brave 6..15 and Faith
// 85..94 warn, Brave < 6 (else Faith >= 95) leaves the roster with its equipment; Ramza,
// guests, units joining now and lost ones are exempt. Both save paths: the first party
// creation and a party loaded from the save.
static const char *const bf_lines[BF_KINDS][3][4]={   // EVENT/REQUIRE.OUT, man / woman / monster
    {{"I'm...I'm afraid.","I saw blood again.","Can I sit","I....I saw him"},
     {"Curse a person","I'm...scared...","Is fighting with","Why don't people"},
     {"(I survived","(Wars among","(Human eyes","(I...don't like"}},
    {{"As long as I live","Is God the only","Lord, please forgive","But St. Ajora"},
     {"A world without","I feel atrocious","I can't trust people","Changing the world"},
     {"(The god humans","(I'm a monster.","(My...creator?","(I'm a monster."}},
    {{"I...can't hold","I don't want to murder","It's time I pull","I've had it."},
     {"I can't...my legs","Whatever the reason","I'm sorry...I...I","Please! Don't come"},
     {"(Yeah, I'm a monster","(I beg you","(I don't want to deal","(Call me chicken"}},
    {{"Believers will be saved","If one finds the Lord","Fate is telling me","I'd rather go with"},
     {"I want to pray","I'm leaving you","I can't waste","I can't stand seeing"},
     {"(Naturally, we get","(Humans think","(Must obey","(Naturally, we get"}}};
static void bf_set(u8 i,u8 brave0,u8 brave,u8 faith0,u8 faith)
{
    W->permanent_base[i][0]=brave0;st.unit[i].brave=brave;
    W->permanent_base[i][1]=faith0;st.unit[i].faith=faith;
}
// result_keys, the battle's last picture (LAST_PAGE) played to its end.
static u8 results(void){u8 on;do on=result_keys();while(on&&st.reward_page==LAST_PAGE);return on;}
static void check_brave_faith(void)
{
    static const u8 verdicts[][3]={{5,50,1<<BF_LEAVE_BRAVE},{6,50,1<<BF_WARN_BRAVE},
        {15,84,1<<BF_WARN_BRAVE},{16,85,1<<BF_WARN_FAITH},{16,94,1<<BF_WARN_FAITH},
        {16,95,1<<BF_LEAVE_FAITH},{5,95,1<<BF_LEAVE_BRAVE},{10,90,(1<<BF_WARN_BRAVE)|(1<<BF_WARN_FAITH)},
        {3,90,(1<<BF_WARN_FAITH)|(1<<BF_LEAVE_BRAVE)},{6,95,(1<<BF_WARN_BRAVE)|(1<<BF_LEAVE_FAITH)},
        {50,50,0},{0,100,1<<BF_LEAVE_BRAVE}};
    u8 k,i,path,p[4],n,kind;
    for(k=0;k<sizeof verdicts/sizeof *verdicts;k++)assert(bf_verdict(verdicts[k][0],verdicts[k][1])==verdicts[k][2]);
    for(path=0;path<2;path++) {
        Save base,s,again;
        // the inventory and roster the same battle saves with nobody leaving
        remove("ffsave.sav");sw_init(61);if(path){save_campaign();party_load();}
        save_campaign();assert(rt_load(SAVE_NAME,&base,sizeof base)&&base.n==5);
        remove("ffsave.sav");sw_init(61);if(path){save_campaign();party_load();assert(st.party_in);}
        for(n=0,i=0;i<NUNIT;i++)if(unit_party_member(&st.unit[i])&&i!=U_RAMZA)p[n++]=i;
        assert(n==4);
        bf_set(U_RAMZA,3,3,99,99);                    // exempt: stays, settled as it is
        bf_set(p[0],5,5,50,50);                       // leaves for Brave
        bf_set(p[1],6,6,95,95);                       // warned for Brave, leaves for Faith
        bf_set(p[2],15,15,85,85);                     // warned twice
        bf_set(p[3],8,0,90,99);                       // settled first: Brave 6, Faith 92, warned twice
        for(k=0;k<2;k++){u8 e,worn=0;for(e=0;e<EQ_N;e++)worn|=st.unit[p[k]].eq[e]!=0xFF;assert(worn);}  // the leavers wear something
        // exemptions: Ramza, a guest, a unit joining now, a lost one
        assert(!bf_unit(U_RAMZA));
        W->guest_key[p[0]]=1;assert(!bf_unit(p[0]));W->guest_key[p[0]]=0;
        st.unit[p[0]].allegiance|=ALLEGIANCE_INVITED;assert(!bf_unit(p[0]));st.unit[p[0]].allegiance&=(u8)~ALLEGIANCE_INVITED;
        {u8 dc=st.unit[p[0]].dc;st.unit[p[0]].dc=DC_CRYSTAL;assert(!bf_unit(p[0]));st.unit[p[0]].dc=dc;}
        // the notices: warnings unit by unit, then departures, in the source's lines (ffmg,
        // which a campaign battle loads with its flow bank)
        if(!flow_ui)flow_ui=rt_file("ffmg",RT_NULL);
        assert(flow_ui);
        {static const u8 who[]={1,2,2,3,3,0,1},what[]={BF_WARN_BRAVE,BF_WARN_BRAVE,BF_WARN_FAITH,
            BF_WARN_BRAVE,BF_WARN_FAITH,BF_LEAVE_BRAVE,BF_LEAVE_FAITH};
         for(k=0;k<7;k++){
             const char *line;u8 j=k,at=bf_next(&j);
             kind=(u8)(at>>5);at&=31;
             assert(at==p[who[k]]&&kind==what[k]);
             line=bf_text(at,kind);
             assert(!strncmp(line,bf_lines[kind][st.unit[at].female][at&3],strlen(bf_lines[kind][st.unit[at].female][at&3])));
         }
         k=7;assert(bf_next(&k)==255&&bf_pages()==7);}
        {u8 job=st.unit[p[2]].job;st.unit[p[2]].job=94;      // a monster speaks the monster lines
         assert(!strncmp(bf_text(p[2],BF_WARN_FAITH),bf_lines[BF_WARN_FAITH][2][p[2]&3],5));st.unit[p[2]].job=job;}
        // the notice pages are 3..9; closing the last marks the leavers gone, for the save
        st.reward_page=3;assert(results());st.reward_page=10;assert(!results());
        save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s));
        assert(s.n==3&&s.unit[0].type==2&&s.unit[0].brave==3&&s.unit[0].faith==99);
        for(k=1;k<3;k++)assert(s.unit[k].name==st.unit[p[k+1]].name&&s.unit[k].job==st.unit[p[k+1]].job);
        assert(s.unit[1].brave==15&&s.unit[1].faith==85&&s.unit[2].brave==6&&s.unit[2].faith==92);
        for(k=3;k<PARTY_MAX;k++)assert(!s.unit[k].job);
        assert(!memcmp(s.inv,base.inv,sizeof s.inv));  // their equipment went with them
        // the leavers are gone (bf_send_away), the others' verdicts hold after the settlement:
        // their four warnings again, and a repeated exit changes nothing
        assert(st.unit[p[0]].dc==DC_GONE&&st.unit[p[1]].dc==DC_GONE&&bf_pages()==4);
        save_campaign();assert(rt_load(SAVE_NAME,&again,sizeof again)&&!memcmp(&s,&again,sizeof s));
    }
    remove("ffsave.sav");
}

// A recruit is asked for after the notices (recruit.h, recruit_ui.inc): Join puts it in the
// party, Refuse leaves it out, a full party takes it for a member dismissed; the save holds
// what was answered.
static u8 rc_key(u32 pressed){rt_prev=0;rt_keys=pressed;return results();}
static void check_recruits(void)
{
    u8 path,answer,i,a,b,n;
    for(path=0;path<2;path++)for(answer=0;answer<4;answer++) {
        Save s;u8 want;
        remove("ffsave.sav");sw_init(61);if(path){save_campaign();party_load();assert(st.party_in);}
        if(!flow_ui)flow_ui=rt_file("ffmg",RT_NULL);
        for(n=0,i=0;i<NUNIT;i++)n+=unit_party_member(&st.unit[i])&&!W->guest_key[i];
        for(a=0;st.unit[a].team!=TEAM_ENEMY;a++);
        for(b=(u8)(a+1);st.unit[b].team!=TEAM_ENEMY;b++);
        unit_allegiance(&st.unit[a],TEAM_PLAYER,1);unit_allegiance(&st.unit[b],TEAM_PLAYER,1);
        if(path)assert(st.unit[a].slot==255&&st.unit[b].slot==255);        // 0 was Ramza's
        assert(recruit_unit(a)&&recruit_unit(b)&&recruit_next(0)==a&&recruit_next(1)==b&&recruit_next(2)==255);
        st.reward_page=2;st.reward_scroll=3;assert(rc_key(K_ENTER)&&st.reward_page==3&&!st.reward_scroll);
        if(answer&1){assert(rc_key(K_DOWN)&&st.reward_scroll==1);}       // the first refused
        assert(rc_key(K_ENTER)&&!st.reward_scroll&&recruit_unit(b));
        assert(recruit_unit(a)==!(answer&1));
        if(answer&2)assert(rc_key(K_ESC)&&st.reward_scroll==1);          // the second refused
        assert(!rc_key(K_ENTER));
        want=(u8)(n+!(answer&1)+!(answer&2));
        save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s));assert(s.n==want);
        for(i=0;i<want;i++)assert(s.unit[i].job);
    }
    // fifteen in the party and two recruits: one place, and Join on the second opens the members
    {Save s;
     remove("ffsave.sav");sw_init(61);save_campaign();assert(save_load(&s));
     for(i=s.n;i<15;i++)s.unit[i]=s.unit[1];
     s.n=15;assert(rt_save(SAVE_NAME,&s,sizeof s));party_load();
     for(a=0;st.unit[a].team!=TEAM_ENEMY;a++);
     for(b=(u8)(a+1);st.unit[b].team!=TEAM_ENEMY;b++);
     unit_allegiance(&st.unit[a],TEAM_PLAYER,1);unit_allegiance(&st.unit[b],TEAM_PLAYER,1);
     assert(recruit_room(0)&&!recruit_room(1));
     for(i=0;i<NUNIT&&st.unit[i].slot!=1;i++);
     assert(i<NUNIT);n=st.unit[i].dc;st.unit[i].dc=DC_CRYSTAL;assert(recruit_room(1)&&!recruit_room(2));st.unit[i].dc=n;
     st.reward_page=3;st.reward_scroll=0;assert(rc_key(K_ENTER)&&st.reward_page==4);
     assert(rc_key(K_ENTER)&&st.reward_page==4&&recruit_unit(b)&&st.reward_scroll==(RECRUIT_PICK|1));
     assert(rc_key(K_ESC)&&!st.reward_scroll&&recruit_unit(b));         // back to the question
     assert(rc_key(K_DOWN)&&!rc_key(K_ENTER)&&!recruit_unit(b));
     save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&s.n==16);}
    remove("ffsave.sav");
}

// A full party and two recruits: each takes the place of a member dismissed, one who fought
// and one who did not. Ramza, an egg and a member on a proposition are never offered; the
// dismissed one's equipment is back in the bag, everyone else keeps his record.
static void check_dismissals(void)
{
    Save base,s,again;u8 i,k,a,b,fought=1,bench=9,away=8,egg=7,want[256];
    remove("ffsave.sav");sw_init(61);save_campaign();assert(save_load(&base));
    if(!flow_ui)flow_ui=rt_file("ffmg",RT_NULL);
    for(i=base.n;i<PARTY_MAX;i++){base.unit[i]=base.unit[2];base.unit[i].exp=i;base.unit[i].level=(u8)(20+i);}
    base.n=PARTY_MAX;base.world.egg[egg]=0x21;base.unit[egg].type=3;base.unit[egg].job=94;save_generic_set(&base,egg,0);
    base.missions.dispatches.n=1;
    {PropositionJob *j=&base.missions.dispatches.job[0];
     j->flags=PROP_SENT|PROP_RETURNED;j->id=30;j->days=j->elapsed=9;j->location=6;j->n=1;
     j->unit[0]=away;j->unit[1]=j->unit[2]=255;
     prop_set_status(&base.missions.dispatches,30,PROP_PROGRESS|PROP_ATTEMPTED);}
    assert(rt_save(SAVE_NAME,&base,sizeof base));party_load();assert(st.party_in);
    // the bag as this battle leaves it with nobody dismissed
    save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&s.n==PARTY_MAX);memcpy(want,s.inv,256);
    assert(rt_save(SAVE_NAME,&base,sizeof base));remove("ffsave.sav");assert(rt_save(SAVE_NAME,&base,sizeof base));
    sw_init(61);party_load();
    for(a=0;st.unit[a].team!=TEAM_ENEMY;a++);
    for(b=(u8)(a+1);st.unit[b].team!=TEAM_ENEMY;b++);
    unit_allegiance(&st.unit[a],TEAM_PLAYER,1);unit_allegiance(&st.unit[b],TEAM_PLAYER,1);
    for(i=0;st.unit[i].slot!=fought;i++);              // lost to the enemy, then won back
    unit_allegiance(&st.unit[i],TEAM_ENEMY,1);assert(!recruit_dismissable(fought));
    unit_allegiance(&st.unit[i],TEAM_PLAYER,1);assert(!recruit_unit(i));
    assert(!recruit_room(0)&&!recruit_dismissable(0)&&!recruit_dismissable(egg)&&!recruit_dismissable(away));
    assert(recruit_dismissable(fought)&&recruit_dismissable(bench)&&recruit_member(255,1)==1&&recruit_member(1,-1)==15);
    st.reward_page=3;st.reward_scroll=0;
    // the first recruit: the member who fought; Quit first, then Remove
    assert(rc_key(K_ENTER)&&st.reward_scroll==(RECRUIT_PICK|1));
    assert(rc_key(K_RIGHT)&&st.reward_scroll==(RECRUIT_PICK|2)&&rc_key(K_LEFT)&&st.reward_scroll==(RECRUIT_PICK|1));
    assert(rc_key(K_ENTER)&&st.reward_scroll==(RECRUIT_ASK|1));
    assert(rc_key(K_DOWN)&&st.reward_scroll==(RECRUIT_ASK|RECRUIT_QUIT|1)&&rc_key(K_ENTER)&&st.reward_scroll==(RECRUIT_PICK|1));
    assert(recruit_unit(a)&&rc_key(K_ENTER)&&rc_key(K_ENTER)&&!recruit_unit(a)&&recruit_unit(b));
    assert(st.reward_page==3&&!st.reward_scroll&&!recruit_dismissable(fought)&&!recruit_room(0));
    // the second: 2..6, then past the egg and the one away to a member who did not fight
    assert(rc_key(K_ENTER)&&st.reward_scroll==(RECRUIT_PICK|2));
    for(i=0;i<5;i++)assert(rc_key(K_RIGHT));
    assert(st.reward_scroll==(RECRUIT_PICK|bench)&&rc_key(K_ENTER)&&!rc_key(K_ENTER));
    save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&s.n==PARTY_MAX&&save_world_valid(&s));
    for(k=0;k<5;k++){u8 id=base.unit[fought].eq[k];if(id&&want[id]<99)want[id]++;id=base.unit[bench].eq[k];if(id&&want[id]<99)want[id]++;}
    assert(!memcmp(s.inv,want,256));
    assert(s.unit[0].type==2&&s.unit[1].name==base.unit[2].name);        // the others move up
    for(i=10;i<PARTY_MAX;i++)assert(s.unit[i-2].exp==i&&s.unit[i-2].level==20+i);
    assert(s.unit[14].job==st.unit[a].job&&s.unit[14].name==st.unit[a].name);
    assert(s.unit[15].job==st.unit[b].job&&s.unit[15].name==st.unit[b].name);
    assert(s.missions.dispatches.job[0].unit[0]==away-1&&s.world.egg[egg-1]==0x21);
    save_campaign();assert(rt_load(SAVE_NAME,&again,sizeof again)&&!memcmp(&s,&again,sizeof s));   // a repeated exit
    remove("ffsave.sav");
}

static void check_away_compaction(void)
{
    Save a,b;u8 actor,slot,k;
    remove("ffsave.sav");sw_init(61);save_campaign();assert(save_load(&a));
    slot=a.n;a.unit[slot]=a.unit[slot-1];a.n++;save_generic_set(&a,slot,1);
    a.missions.dispatches.n=1;
    {PropositionJob *j=&a.missions.dispatches.job[0];
     j->flags=PROP_SENT|PROP_RETURNED;j->id=30;j->days=j->elapsed=9;j->location=6;j->n=1;
     j->unit[0]=slot;j->unit[1]=j->unit[2]=255;
     prop_set_status(&a.missions.dispatches,30,PROP_PROGRESS|PROP_ATTEMPTED);}
    // A frozen report may be left pending while another battle is played.
    {PropositionReport *r=&a.missions.report;
     r->ready=1;r->id=30;r->location=6;r->n=1;r->unit[0]=r->speaker=slot;
     r->unit[1]=r->unit[2]=255;r->result=PROP_FAILURE;prop_put_word(r->jp[0],123);}
    a.poach[17]=7;assert(save_world_valid(&a));assert(rt_save(SAVE_NAME,&a,sizeof a));party_load();
    for(actor=0;actor<NUNIT;actor++)assert(st.unit[actor].slot!=slot);
    for(actor=0;actor<NUNIT;actor++)if(unit_party_member(&st.unit[actor])&&actor!=U_RAMZA&&st.unit[actor].slot<slot)break;
    assert(actor<NUNIT);st.unit[actor].hp=0;st.unit[actor].dc=DC_GONE;save_campaign();assert(save_load(&b));
    assert(b.n==a.n-1&&b.missions.dispatches.job[0].unit[0]==slot-1);
    assert(b.missions.report.unit[0]==slot-1&&b.missions.report.speaker==slot-1);
    assert(prop_word(b.missions.report.jp[0])==123&&b.poach[17]==7&&save_generic(&b,slot-1));
    assert(!memcmp(&b.unit[slot-1],&a.unit[slot],sizeof(SaveUnit)));
    for(k=b.n;k<PARTY_MAX;k++)assert(!save_generic(&b,k));
    remove("ffsave.sav");
}

static void kill_knight(Unit *o)        // a Knight knowing his eight breaks, turned to a crystal
{
    u8 i=(u8)(o-st.unit);
    o->hp=0;o->dc=DC_CRYSTAL;o->x=3;o->job=0x4C;o->set=job_sets[0x4C];o->set2=o->sq_learned=0;o->learned=0xFF;
    o->gfx=255;st.reaction[i]=st.support[i]=st.movement[i]=0;
}
// A crystal: full HP and MP, or what the dead unit knew that passes its learn rate (crystal.inc).
static void check_crystals(void)
{
    Unit *u=&st.unit[U_RAMZA],*o=st.unit,*m;
    SaveUnit *r=(SaveUnit *)&battle_save.view->unit[u->slot];
    Save s;u8 k,n,gear,inv;
    while(o->team!=TEAM_ENEMY)o++;
    st.ai=AI_OFF;st.act=U_RAMZA;
    r->tjp[0][0]=0;r->tjp[0][1]=100;                        // Knight still locked: nothing but the HP
    kill_knight(o);u->hp=1;u->mp=0;pick_up(U_RAMZA,(u8)(o-st.unit));
    assert(st.mode==M_PICK&&st.pick==0xFF&&u->hp==u->max_hp&&u->mp==u->max_mp&&o->dc==DC_GONE);
    r->tjp[0][0]=2;                                         // Squire level 2 opens it
    do{kill_knight(o);u->hp=1;u->mp=0;pick_up(U_RAMZA,(u8)(o-st.unit));}while(st.mode==M_PICK);
    assert(st.mode==M_QUIT&&st.back==M_PICK&&u->hp==1&&battle_save.offered==1&&!battle_save.ncrystal);
    st.quit=1;crystal_answer();
    assert(st.mode==M_PICK&&st.pick==PICK_TAUGHT&&u->hp==1&&!u->mp&&battle_save.ncrystal==1&&!battle_save.offered);
    assert(battle_save.crystal[0][0]==U_RAMZA&&battle_save.crystal[0][1]==2&&battle_save.crystal[0][2]&&!battle_save.crystal[0][3]);
    for(k=0;k<40;k++) {                                     // never twice the same ability, and the HP are the other answer
        kill_knight(o);pick_up(U_RAMZA,(u8)(o-st.unit));
        if(st.mode!=M_QUIT)continue;
        assert(!(battle_save.crystal[1][2]&battle_save.crystal[0][2]));
        u->hp=1;st.quit=0;crystal_answer();assert(st.pick==0xFF&&u->hp==u->max_hp&&battle_save.ncrystal==1);
    }
    kill_knight(o);st.ai=AI_MOVE;u->hp=1;pick_up(U_RAMZA,(u8)(o-st.unit));st.ai=AI_OFF;   // the AI only heals
    assert(st.mode==M_PICK&&st.pick==0xFF&&u->hp==u->max_hp);
    kill_knight(o);o->job=94;pick_up(U_RAMZA,(u8)(o-st.unit));assert(st.mode==M_PICK&&st.pick==0xFF);      // people only
    // the victory writes it; and a member lost as a crystal leaves his gear, as a chest nothing
    for(m=st.unit;m->team!=TEAM_PLAYER||m==u||m->eq[EQ_WEAPON]==0xFF;m++);
    gear=m->eq[EQ_WEAPON];assert(rt_load(SAVE_NAME,&s,sizeof s));n=s.n;inv=battle_save.inv[gear];
    m->hp=0;m->dc=DC_CRYSTAL;save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s));
    assert(s.n==n-1&&s.inv[gear]==inv+1&&s.unit[0].learned[2][0]);
    for(m=st.unit;m->team!=TEAM_PLAYER||m==u||m->slot>=s.n||m->eq[EQ_WEAPON]!=gear;m++)assert(m<st.unit+NUNIT);
    m->hp=0;m->dc=DC_CHEST;save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s));assert(s.n==n-2&&s.inv[gear]==inv+1);
}

int main(void)
{
    u8 i,before,id;Save s;
    if(access("ffgi.bin",R_OK))assert(!chdir("data"));
    check_ko_party();
    check_hp_roundtrip();
    check_gil_roundtrip();
    check_permanent_stats();
    check_away_compaction();
    check_brave_faith();
    check_recruits();
    check_dismissals();
    remove("ffsave.sav");
    remove("ffsave.sav");
    sw_init(61);assert(sw_step(0));
    st.unit[1].hp=0;st.unit[1].dc=DC_CHEST;
    pick_up(U_RAMZA,1);id=items[st.pick].id;assert(st.nfound==1);
    st.stolen[st.nstolen++]=0xD1;               // a stolen accessory (CORE_STEAL_EQUIP): the inventory
    st.mode=M_BROWSE;
    before=0;for(i=0;i<NBAG;i++)if(cdesc[CD(BAG_ITEM)+i]==id)before=st.bag[BAG_SLOT(i)];
    save_campaign();assert(rt_load(SAVE_NAME,&s,sizeof s)&&!memcmp(s.magic,SAVE_MAGIC,4));
    assert(s.inv[items[0xD1].id]==(id==items[0xD1].id?2:1));
    assert(s.inv[id]==before+1);
    assert(!st.nfound&&!st.nstolen);
    {Save again;save_campaign();assert(rt_load(SAVE_NAME,&again,sizeof again));assert(!memcmp(&s,&again,sizeof s));}
    assert(s.flags[0]==2&&s.n==5);              // Gariland's flag; Ramza and four recruits
    assert(s.unit[0].job==0x01&&s.unit[0].type==2);
    for(i=1;i<s.n;i++){                        // every recruit: Equip Change, a support equipped
        assert(s.unit[i].learned[1][2]&(0x80>>(CD(EQUIP_CHANGE_POS)&7)));
        assert(s.unit[i].support[0]==1);
    }
    // the party from the save: Gariland's units rebuilt from what it saved are its own
    remove("ffsave.sav");
    sw_init(61);assert(sw_step(0));
    {
        Unit before[NUNIT];
        memcpy(before,st.unit,sizeof before);
        save_campaign();
        for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_PLAYER){Unit *u=&st.unit[i];
            u->job=u->level=u->brave=u->set=u->learned=u->defend=0;memset(u->raw,0,sizeof u->raw);memset(u->eq,0,sizeof u->eq);}
        party_load();assert(st.party_in);job_bodies();   // (a generic's body follows his job)
        for(i=0;i<NUNIT;i++){
            const Unit *a=&before[i],*b=&st.unit[i];
            if(a->team!=TEAM_PLAYER)continue;
            assert(a->job==b->job&&a->gfx==b->gfx&&a->level==b->level&&a->exp==b->exp&&a->brave==b->brave&&a->faith==b->faith);
            assert(a->zodiac==b->zodiac&&a->name==b->name&&a->female==b->female&&!memcmp(a->raw,b->raw,sizeof a->raw));
            assert(!memcmp(a->eq,b->eq,sizeof a->eq)&&a->max_hp==b->max_hp&&a->max_mp==b->max_mp&&a->pa==b->pa&&a->ma==b->ma);
            assert(a->sp==b->sp&&a->move==b->move&&a->jump==b->jump&&a->jp==b->jp&&a->tjp==b->tjp);
            assert(a->set==b->set&&a->learned==b->learned&&a->defend==b->defend);
        }
        // a victory with that party updates its records only: the other jobs' JP stay
        {Save s1,s2;assert(rt_load(SAVE_NAME,&s1,sizeof s1));
         st.unit[U_RAMZA].level++;save_campaign();assert(rt_load(SAVE_NAME,&s2,sizeof s2));
         assert(s2.n==s1.n&&s2.unit[0].level==s1.unit[0].level+1&&!memcmp(s2.unit[1].jp,s1.unit[1].jp,sizeof s1.unit[1].jp));}
        check_crystals();
    }
    remove("ffsave.sav");
    puts("Gariland: KO counters 3..0 survive both save paths; crystals teach their abilities;\n          crystals/chests/gone leave; undeployed records and stats survive;\n          Brave/Faith warn and send away on both save paths");
    return 0;
}
