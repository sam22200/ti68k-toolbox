// Cold result capture, before presentation hides the enemies.
static void prepare_rewards(void)
{
    u8 i;u16 levels=(u16)st.reward_base,modifiers=0;   // (the enemies an event removed: unit_extra.inc)
    if(st.reward_ready||!flow_bank)return;
    st.reward_n=0;st.reward_base=st.reward_bonus=0;
    // Result fields are captured before presentation hides enemies. A KO body, a crystal or a
    // chest still pays, taken or not: the original leaves out only a unit that never came onto
    // the field (battle_unit_find_war_trophies_and_bonus_money; a taken crystal is DISABLED).
    // A poached one pays nothing: nature_runtime.inc has cleared its fields.
    for(i=0;i<NUNIT;i++) {
        const Unit *u=&st.unit[i];
        if(unit_original_enemy(u))levels+=u->lv0;
        if(u->x>=MAP_W&&u->dc!=DC_GONE)continue;
        modifiers+=u->money_modifier;
        if(u->war_trophy&&st.reward_n<NUNIT)st.reward_items[st.reward_n++]=u->war_trophy;
    }
    st.reward_base=(u32)levels*100;st.reward_bonus=(u32)modifiers*100;
    st.reward_ready=1;st.reward_page=0;
}

