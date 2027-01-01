#include "movement_access.inc"
// Native SCREENS input policy. Return before the resident performs a loading action.
#define view_w(r) ((r)&1?MAP_H:MAP_W)
#define view_h(r) ((r)&1?MAP_W:MAP_H)
static void move_cursor(s16 du, s16 dv)
{
    s16 u, v, x, z;
#ifdef FFT_SOURCE_CAMERA
    s16 swap=du;du=dv;dv=swap;
#endif
    view_of(st.rot, st.cx, st.cz, &u, &v);
    u += du; v += dv;
    if ((u16)u >= view_w(st.rot) || (u16)v >= view_h(st.rot)) return;
    world_of(st.rot, u, v, &x, &z);
    {
        u16 cell=node_at(x,z,node_layer(CURSOR_CELL));
        if(cell>=MAP_N)cell=node_at(x,z,0);
        if(cell<MAP_N)cursor_place((u8)cell);
    }
}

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

static void to_menu(void){st.mode=M_MENU;cursor_place(UNIT_CELL(&st.unit[st.act]));}

static void auto_control(u8 choice)
{
    u8 i;
    if (!choice) {
        st.auto_units=0; st.ai_all=0;
        if (st.unit[st.act].team!=TEAM_PLAYER || !st.ai) return;
#ifdef FFT_CHAPTER
        if(st.unit[st.act].status_flags&STATUS_NO_CONTROL)return;
#endif
    } else if (choice==2) {
        for (i=0;i<NUNIT;i++) if (st.unit[i].team==TEAM_PLAYER) st.auto_units|=(u16)(1U<<i);
    } else st.auto_units|=(u16)(1U<<st.act);
#ifdef FFT_CHAPTER
    if(choice){
        u8 *o=W->ai_orders;
        for(i=0;i<NUNIT;i++)if(st.unit[i].team==TEAM_PLAYER&&(choice==2||i==st.act))
            o[i]=choice<3?0:choice==5?AI_ORDER_SAVE:choice==6?AI_ORDER_FLEE
                :(u8)(unit_at_cell(CURSOR_CELL)|(choice==(AUTO_PICK|4)?AI_ORDER_ALLY:AI_ORDER_FIRST));
    }
#endif
    st.ai=choice ? AI_THINK:AI_OFF; st.ai_t=0;
    W->ai_k=W->frz=W->frz_n=W->hold=0; W->frz_h=0;
    if (choice) st.mode=M_BROWSE;
    else if (st.mode!=M_WALK && st.mode!=M_ACT && st.mode!=M_PICK) to_menu();
    hl_seq++;
}

static u8 menu_keys(void)
{
    Unit *u = &st.unit[st.act];
    st.menu=choice_move(st.menu,MN_N,rt_keys&~rt_prev);
    if (input_pressed(K_A | K_ENTER)) {
        if (st.menu == MN_MOVE && !st.moved
#ifdef FFT_CHAPTER
            && unit_can_move(u)
#endif
        ) {
            st.mode = M_TARGET; st.sel = st.act;
            return 1;
        } else if (st.menu == MN_ACT && !st.acted
#ifdef FFT_CHAPTER
            && unit_can_act(u)
#endif
        ) {
            st.mode = M_ACTS; st.sub = 0;
        } else if (st.menu == MN_WAIT) {
            st.mode = M_FACE; st.wface = u->face;
        } else if (st.menu == MN_STATUS) {
            st.mode = M_STATUS; W->status_i = 0; st.page = 0; st.sel = st.act; st.back = M_MENU;
            st.status_col = st.status_row = st.status_info = 0;
        } else if (st.menu == MN_AUTO) {
            st.mode=M_AUTO; st.sub=1;
        }
    } else if (input_pressed(K_ESC | K_B)) {
        if (st.moved && !st.acted && !st.pick_t && !movement_is_teleport(st.act)) {   // the move undone (not after a pick-up)
#ifdef FFT_CHAPTER
            unit_place(u,st.move_cell);u->face=st.mface;
#else
            u->x = st.mx; u->z = st.mz; u->face = st.mface;
#endif
            st.moved = 0; st.menu = MN_MOVE;
            to_menu();
        } else st.mode = M_BROWSE;                 // looking around
    }
    return 0;
}

// Act's list (Attack, the unit's skill set) and the abilities it knows (an item without any
// left greyed); [shift] goes back a level
static u8 acts_keys(void)
{
    u8 n = 0;
#ifdef FFT_CHAPTER
    if(!unit_can_act(&st.unit[st.act])){to_menu();return 0;}
#endif
    if (st.mode == M_ACTS) {
        // Attack, the job's own command, the Secondary when the unit carries one, Defend
        u8 two = ACTS_TWO(st.act), base = (u8)(2 + two);
        u8 m=(u8)(base+st.unit[st.act].defend+cj_support(common,st.unit[st.act].job,st.support[st.act],480));
        st.sub=choice_move(st.sub,m,rt_keys&~rt_prev);
        if (input_pressed(K_A | K_ENTER)) {
            if (!st.sub) {st.abil=NO_ABIL;return 2;}
            else if(st.sub==base+st.unit[st.act].defend)return 4;
            else if (st.sub == base) { st.acted = 1; return 3; }
            else {
                st.skill2 = (u8)(st.sub == 2);
                if (known_cmd(st.act, 0) != NO_ABIL) { st.mode = M_SKILLS; st.skill = 0; }
            }
        } else if (input_pressed(K_ESC | K_B)) st.mode = M_MENU;
        return 0;
    }
    n=(u8)known_cmd(st.act,255);
    st.skill=choice_move(st.skill,n,rt_keys&~rt_prev);
    if (input_pressed(K_A | K_ENTER)) {
        AbId ab = known_cmd(st.act, st.skill);
        if (can_use(st.act, ab)) {st.abil=ab;return 2;}
    } else if (input_pressed(K_ESC | K_B)) st.mode = M_ACTS;
    return 0;
}

#undef view_w
#undef view_h

static u8 ai_shown(void)
{
    u8 c=st.ai==AI_MOVE?st.ai_o:st.ai_tgt,x=TILE_X[c],z=TILE_Z[c];
    if (st.cx != x || st.cz != z || CURSOR_CELL!=c) {
        if (++st.ai_t >= AI_GLIDE) {
            st.ai_t = 0;
            s16 nextx=st.cx,nextz=st.cz;u16 cell;
            if (nextx != x) nextx+=nextx<x?1:-1;
            else if(nextz!=z)nextz+=nextz<z?1:-1;
            cell=node_at(nextx,nextz,node_layer(CURSOR_CELL));
            if(cell>=MAP_N)cell=node_at(nextx,nextz,0);
            if(cell<MAP_N)cursor_place((u8)cell);
            if(nextx==x&&nextz==z)cursor_place(c);
        }
        return 0;
    }
    if (!W->hud_ok) return 0;                   // the time shown counts once the HUD is drawn
    return ++st.ai_t >= (st.ai == AI_MOVE ? AI_SHOW : st.ai_ab == NO_ABIL ? AI_PREVIEW : AI_PREVIEW + AI_NAME);
}
#include "modal_input.inc"
