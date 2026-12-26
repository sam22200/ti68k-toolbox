// The encounter effect's steps (encounter_fx.inc): the picture's own cos/scale and sin/scale,
// 8.8, a column or row of the screen further. From wldcore_menu_step_event_transition_level:
// 2 degrees a step; 16 steps shrinking from 0x1100 by 0x100 to 1/16, 12 growing back by 0x200.
static const s16 enc_step[28][2]={
    {256,9},{272,19},{291,31},{312,44},
    {336,59},{364,77},{397,99},{437,125},
    {487,158},{550,200},{633,256},{748,333},
    {920,449},{1206,641},{1774,1024},{3474,2171},
    {1182,683},{723,385},{526,257},{416,185},
    {345,139},{296,108},{260,84},{232,66},
    {209,52},{191,41},{175,31},{162,23}
};
