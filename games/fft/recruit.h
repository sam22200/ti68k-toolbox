#ifndef FFT_RECRUIT_H
#define FFT_RECRUIT_H
// After a won battle FFT asks, unit by unit, whether those who changed sides for good join the
// party (EVENT/REQUIRE.OUT: require_party_save_battle_units_and_find_join_candidates.c, whose
// Invite status is ALLEGIANCE_INVITED here; the panel: require_apply_post_battle_unit_changes.c).
// It comes after the Brave/Faith notices and departures (display condition 7, after 5 and 6).
// A refused unit is marked gone (DC_GONE), which the save already leaves out (save.inc
// save_party): the save image stays as it was. A full party takes one more only for a member
// the player dismisses (require_select_party_unit_to_remove.c): the recruit then carries that
// member's save slot (RECRUIT_FOR, fft.h), and the save does the exchange (party_update).
// Requires allegiance.h, brave_faith.h.
#include "campaign/proposition_shape.h"

// The battle unit i awaits the player's answer: invited, alive on our side, in no party slot.
static u8 recruit_unit(u8 i)
{
    const Unit *u=&st.unit[i];
    return bf_kept()&&(u->allegiance&ALLEGIANCE_INVITED)&&unit_party_member(u)&&!DC_OBJ(u->dc)&&
           (!st.party_in||u->slot==255);
}
// The next one after `taken` accepted ones (in the save's own order), 255: none left.
static u8 recruit_next(u8 taken)
{
    u8 i;
    for(i=0;i<NUNIT;i++)if(recruit_unit(i)&&!taken--)return i;
    return 255;
}
// The party's battle unit i is lost to the save: fallen for good, leaving, or invited away.
static u8 recruit_lost(u8 i)
{
    const Unit *u=&st.unit[i];
    return DC_OBJ(u->dc)||!unit_party_member(u)||bf_unit(i)&BF_LEAVES;
}
// Room for one more, next to the `taken` ones, once the save has taken out this battle's
// losses, departures and members invited away (save.inc party_update). A battle played without
// a saved party has no more units than places.
static u8 recruit_room(u8 taken)
{
    const Unit *u=st.unit;
    u8 i,n;
    if(!st.party_in)return 1;
    n=battle_save.view->n;
    for(i=0;i<NUNIT;i++,u++)
        if(u->slot<battle_save.view->n&&recruit_lost(i))taken--;
    return (u8)(n+taken)<PARTY_MAX;     // (one who takes a member's place changes nothing)
}
// The saved member of `slot` may be dismissed: as the source, neither an egg nor one away on
// a proposition; Ramza never (the source lets him refuse); nor one lost or dismissed already.
static u8 recruit_dismissable(u8 slot)
{
    const Save *v=battle_save.view;
    const Unit *u=st.unit;
    u8 i;
    if(slot>=v->n||v->unit[slot].type==2||save_egg(v,slot)||prop_away(&v->missions.dispatches,slot))return 0;
    if(v->missions.report.ready) {      // a report still to be read names its workers by slot
        const PropositionReport *r=&v->missions.report;
        if(r->speaker==slot)return 0;
        for(i=0;i<r->n;i++)if(r->unit[i]==slot)return 0;
    }
    for(i=0;i<NUNIT;i++,u++)if(u->slot==(RECRUIT_FOR|slot)||(u->slot==slot&&recruit_lost(i)))return 0;
    return 1;
}
// The next such member from `slot`, going by `step` (1 or -1), 255: none.
static u8 recruit_member(u8 slot,s8 step)
{
    u8 k;
    for(k=0;k<PARTY_MAX;k++) {
        slot=(u8)((slot+step)&(PARTY_MAX-1));
        if(recruit_dismissable(slot))return slot;
    }
    return 255;
}
// Recruit i takes the place of the saved member of `slot`, whose equipment -- as this battle
// leaves it, if it fought -- goes back to the live bag (99 at most), as the source returns it.
// Here, not in the save's image: that one is as large as the zone.
static void recruit_replace(u8 i,u8 slot)
{
    const u8 *eq=battle_save.view->unit[slot].eq;
    Unit *u=st.unit;
    u8 k;
    for(k=0;k<NUNIT;k++,u++)if(u->slot==slot){
        eq=u->eq;
        u->allegiance&=(u8)~ALLEGIANCE_INVITED;    // lost and won back: no recruit of its own
    }
    for(k=0;k<EQ_N;k++)if(eq[k]&&eq[k]!=255&&battle_save.inv[eq[k]]<99)battle_save.inv[eq[k]]++;
    st.unit[i].slot=(u8)(RECRUIT_FOR|slot);
}
#endif
