// The facing chosen at the end of a turn (M_FACE): its keys, in MOD_EQUIP_UI (op 4) when the battle
// has images, called only on a frame that pressed one. 1: the turn ends (the resident's turn_end).
#if !MOD_CORE
// a step (du, dv) in the view as a facing (world +x, -x, +z, -z), and back
static u8 face_of(s16 du, s16 dv)
{
    // Cardinal unit steps only (the four Wait keys). Jacobian of core_grid_world;
    // independent of map dimensions, with the source-camera swap kept below.
    static const u8 face[16]={0,1,2,3, 3,2,0,1, 1,0,3,2, 2,3,1,0};
    u8 direction;
#ifdef FFT_SOURCE_CAMERA
    s16 swap=du;du=dv;dv=swap;
#endif
    direction=du>0?0:du<0?1:dv>0?2:3;
    return face[((u16)st.rot<<2)+direction];
}
#endif
static u8 face_keys(u8 hold)            // hold: just opened by itself, [ENTER] does not end the turn yet
{
    Unit *u = &st.unit[st.act];
    if (input_pressed(K_UP)) u->face = face_of(0, -1);      // the arrows turn the unit, as the cursor
    if (input_pressed(K_DOWN)) u->face = face_of(0, 1);
    if (input_pressed(K_LEFT)) u->face = face_of(-1, 0);
    if (input_pressed(K_RIGHT)) u->face = face_of(1, 0);
    if (input_pressed(K_A | K_ENTER) && !hold) return 1;
    if (input_pressed(K_ESC | K_B)) { u->face = st.wface; st.mode = M_MENU; }
    return 0;
}
