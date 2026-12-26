#include "objective_bank.h"
// Ordinary elimination plus explicitly authored settled HP-script goals.
#include "map_cue.inc"
static u8 battle_outcome(void)
{
    u8 i,foes=0,blue=0,gone;const Unit *u;const u8 *goal=W->goal;u16 bit=1,lost=0;
    for(i=0,u=st.unit;i<NUNIT;i++,u++,bit<<=1){
        // a goal's losses: KO, permanently removed, or the target under its share of HP
        if(!u->hp||DC_OBJ(u->dc)||
            (goal&&(GO_TARGET(goal)&bit)&&core_objective_hp(GO_HP(goal),u->hp,u->max_hp)))lost|=bit;
        if(u->hp&&unit_on_field(u)&&
            !(core_status_current(&u->statuses,0)&0x60)&&
            !(core_status_current(&u->statuses,1)&0xc5)){
            if(unit_home_team(u)==TEAM_ENEMY)foes++;else blue++;
        }
    }
    // Preserve the current campaign's mandatory-Ramza permanent-loss contract.
    gone=DC_OBJ(st.unit[U_RAMZA].dc);
    if(goal){
        // the protected unit's last words come before the defeat (map_cue.inc, mapbeats.inc map_resume)
        if(lost&GO_PROTECT(goal)&&blue&&!gone&&map_cue(255))return END_NONE;
        return core_objective_result(GO_TARGET(goal),GO_PROTECT(goal),lost,0,
            gone,!blue?END_DEFEAT:foes?END_NONE:END_VICTORY);
    }
    if(gone||!blue)return END_DEFEAT;
    return foes?END_NONE:END_VICTORY;
}
