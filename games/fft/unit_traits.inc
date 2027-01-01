#ifndef FFT_UNIT_TRAITS_INC
#define FFT_UNIT_TRAITS_INC
// The states a unit never loses and those it never takes, from its job and its equipment: a
// Skeleton or a Ghoul is Undead, a monster immune to Blood Suck, a ribbon to most of them
// (main_unit_update_stats_statuses_and_equipment, main_status_update_unit_flags_and_ct). `start`
// at a battle's loading: the states it begins with too; 0 when its equipment changed: what was
// inflicted stays.
static void unit_traits(Unit *u,u8 start)
{
    u8 t[15],f[3],i;
    cj_traits(common,u->job,u->eq,t);
    for(i=0;i<NUNIT;i++)if(u==&st.unit[i]){
        cj_movement(common,u->job,st.movement[i],f);
        if(f[2]&8)t[2]|=64;                 // the Float movement ability
        break;
    }
    if(u->gfx==UG_ALGUS&&u->team==TEAM_ENEMY)t[6]|=64; // Fort Zeakden: a Knight on the disc, never invited
    for(i=0;i<5;i++){
        u->statuses.innate[i]=t[i];
        u->statuses.immune[i]=t[5+i]&(u8)~t[i];
        if(start)u->statuses.inflicted[i]|=t[10+i]&(u8)~t[i];
    }
    unit_status_refresh(u);
}
#if !defined(FFT_MODULE) || MOD_PART(MOD_SCENARIO)
// Every unit's, once the encounter, the party and the guests are loaded: in the battle's cold
// load (scenario_load.inc), since in PARTY it grew every battle's module zone by 522 bytes.
static void battle_traits(void)
{
    u8 i;
    for(i=0;i<NUNIT;i++)unit_traits(&st.unit[i],1);
}
#endif
#endif
