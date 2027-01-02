// Current battle camp and permanent ownership are different under Charm.
#ifndef FFT_ALLEGIANCE_H
#define FFT_ALLEGIANCE_H
enum { ALLEGIANCE_CHARM=4, ALLEGIANCE_INVITED=8, ALLEGIANCE_ENEMY=16, ALLEGIANCE_ORIGIN=32, UNIT_TRANSPARENT_ARMED=64 };
static inline u8 unit_home_team(const Unit *u)
{
    return u->allegiance&ALLEGIANCE_CHARM?u->allegiance&3:u->team;
}
static inline u8 unit_original_enemy(const Unit *u)
{
    return u->allegiance&ALLEGIANCE_ORIGIN?(u->allegiance&ALLEGIANCE_ENEMY)!=0:u->team==TEAM_ENEMY;
}
// Who shows its jobs (the Status sheet's Jobs tab): as the source's status list, a human who is
// not the enemy's (battle_menu_run_unit_editor_panel_thread: no generic monster, no team_kind 1).
static inline u8 unit_shows_jobs(const Unit *u)
{
    return (u8)(u->job-94)>=48U&&unit_home_team(u)!=TEAM_ENEMY;
}
static inline u8 unit_party_member(const Unit *u)
{
    return unit_home_team(u)==TEAM_PLAYER;
}
#endif
