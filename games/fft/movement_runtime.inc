#include "movement_rules.h"
#include "movement_access.inc"
#if !defined(FFT_MODULE) || MOD_PART(MOD_MOVEMENT)
static void edges(u8 jump);
#ifdef FFT_CHAPTER
static u32 edge_signature(u8 jump);
#endif
static void edges_tables(u8 jump,u16 first,u16 last);
static void edges_rows(u8 jump,u16 first,u16 last);
#if !defined(FFT_MODULES)
// Too steep to stop on, only crossed (battle_move_set_reachable_tile_flags): a slope of four half
// heights, or of three that leaves one low corner. s: a column's bytes in the surface table.
static u8 movement_steep(const u8 *s)
{
    u8 h2=s[1]&31,low=s[2]&5;
    return h2>=4||(h2==3&&(low==1||low==4));
}
#define move_config (W->move_config)
static void movement_begin(u8 who)
{
    const Unit *u=&st.unit[who];u8 f[3],status=core_status_current(&u->statuses,2),weather=st.weather;
    u16 i,area=(u16)MAP_W*MAP_H;const u8 *costs;
    cj_movement(common,u->job,st.movement[who],f);
    core_movement_config(&move_config,f,u->jump,status);
    W->move_kind=((f[0]|f[1]|f[2])||(W->surface_flags&SURFACE_COSTS)||weather>=3)?(move_config.kind<2?(u8)(3-move_config.kind):1):0;
    W->move_who=who+1;W->move_status=status;W->move_weather=weather;W->move_code=st.movement[who];W->move_job=u->job;
    weather=weather==3||weather==6?2:weather==4||weather==7?3:1;
    if(!W->move_kind){                  // no policy: walk and water, nothing else
        for(i=0;i<MAP_N;i++)W->hw[i]=(u8)((map_tiles[i].walk==1)|(map_tiles[i].water<<1));
        return;
    }
    {
        // The cost row turned once into the bits hw wants (blocked, cost, lava
        // landing), so the tile loop reads a table instead of calling
        // core_movement_cost, and the two invariant tests leave the loop with it.
        u8 tb[64],deep=!move_config.water,shallow=!(move_config.stored&208);
        // trees and rocks (walk 2) are crossed by Fly alone; some monsters never enter water
        u8 walks=move_config.kind?1:2,dry=(move_config.flags[1]&16)&&!(move_config.flags[2]&140);
        const u8 *surf=(W->surface&&(W->surface_flags&SURFACE_TERRAIN))?W->surface+((u16)(area<<3)):RT_NULL;
        costs=cj_section(common,CJ_BATTLE)+CJ_MOVEMENT+((u16)move_config.row<<6);
        for(i=0;i<64;i++){
            u8 c=core_movement_cost(costs[i],f[1],weather);
            tb[i]=(u8)((c==255?0x38:(u8)((c-1)<<4))|(i==18&&!move_config.lava?64:0));
        }
#define MOVE_HW(TERRAIN,DEPTH) do{ \
        const Tile *t=&map_tiles[i];u8 w=DEPTH,v=tb[TERRAIN]; \
        W->hw[i]=(u8)((t->walk&&t->walk<=walks&&!(v&8)&&!(w>=4&&deep)&&!(w&&dry)?1:0)|(t->water<<1)|(v&0x30)| \
                      ((v&64)||(w==3&&shallow)||(w>=4&&deep)?64:0)); }while(0)
        if(surf){
            // The column index is three indexed bytes and a shift a tile; the
            // layer lookup leaves the loop as the pointer it dereferences.
            const CoreTilePosition *pos=W->grid&&W->grid->position?W->grid->position:RT_NULL;
            for(i=0;i<MAP_N;i++){
                u16 col=(u16)(W->grid_row[TILE_Z[i]]+TILE_X[i]);u8 up=pos?(u8)(pos[i].z_layer>>5):0;
                const u8 *s=W->surface+(col<<3)+(up?4:0);
                MOVE_HW(surf[(col<<1)+up],s[1]>>5);
                if((s[1]&31)>=3&&movement_steep(s))W->hw[i]|=64;
            }
        } else for(i=0;i<MAP_N;i++) MOVE_HW(map_tiles[i].water?17:0,map_tiles[i].water);
#undef MOVE_HW
    }
}
static void movement_prepare(u8 who)
{
    movement_begin(who);
    if(W->move_kind<2)edges(W->move_kind?move_config.jump:st.unit[who].jump);
    else W->ej=st.unit[who].jump;
    W->edge_phase=0;
}
#endif
#endif
#if MOD_CORE || MOD_PART(MOD_MOVEMENT)
// Once per immutable map binding. Retain the established ordinary-water
// adapter; dry slow surfaces and severe weather use the source cost table.
static void movement_profile(void)
{
#ifdef FFT_MODULES
    mod_call(MOD_MOVEMENT,9,0);
#else
    u16 i,area=(u16)MAP_W*MAP_H;const u8 *costs=cj_section(common,CJ_BATTLE)+CJ_MOVEMENT;
    W->surface_flags&=(u8)~SURFACE_COSTS;
    if(!W->surface||!(W->surface_flags&SURFACE_TERRAIN))return;
    for(i=0;i<MAP_N;i++)if(map_tiles[i].walk){
        u16 col=(u16)(W->grid_row[TILE_Z[i]]+TILE_X[i]);u8 up=node_layer((u8)i);
        u8 cost=costs[W->surface[(area<<3)+(col<<1)+up]];
        // dry ground dearer than 1, or a marsh: water that costs the weather's price, 1 when fair
        // (a tile too steep to stop on needs the same full table)
        if((map_tiles[i].water?!cost:cost>1&&cost!=255)||(map_tiles[i].walk==1&&movement_steep(W->surface+(col<<3)+(up?4:0)))){W->surface_flags|=SURFACE_COSTS;break;}
    }
#endif
}
#ifndef FFT_MODULES
static u8 movement_plain(u8 who)
{
    const Unit *u=&st.unit[who];const u8 *f;
    if(st.movement[who]||W->move_kind||st.weather>=3||(W->surface_flags&SURFACE_COSTS))return 0;
    f=cj_section(common,CJ_BATTLE)+CJ_MOVEMENT+384+(u16)u->job*3;
    return !(f[0]|f[1]|f[2]);
}
static u8 movement_key(u8 who)
{
    const Unit *u=&st.unit[who];
    return W->move_who==who+1&&W->move_status==core_status_current(&u->statuses,2)&&
        W->move_weather==st.weather&&W->move_code==st.movement[who]&&W->move_job==u->job;
}
static u8 movement_cached(u8 who)
{
    return !W->edge_phase&&W->ej==step_jump_cap(st.unit[who].jump)&&(movement_plain(who)||movement_key(who));
}
#endif
static u8 movement_poll(u8 who);
static void movement_ready(u8 who)
{
#ifdef FFT_MODULES
    mod_call(MOD_MOVEMENT,12,who);
#else
    if(movement_cached(who))return;
    // A graph already being rebuilt in slices for this unit (the turn menu's idle
    // frames do that after an effect forgot it, QA.md B11): finish it rather than
    // start the 2.66M-cycle build over.
    if(W->edge_phase&&movement_key(who)){while(!movement_poll(who)){}return;}
    if(movement_plain(who))edges(st.unit[who].jump);else movement_prepare(who);
#endif
}
static u8 movement_poll(u8 who)
{
#ifdef FFT_MODULES
    return (u8)mod_call(MOD_MOVEMENT,13,who);
#else
    const Unit *u=&st.unit[who];u16 end;
    // A plain unit walking with the same jump wants the very graph being built:
    // carry on under its name (the actor's slices after an effect, QA.md B11).
    if(W->edge_phase&&!movement_key(who)){
        if(!W->move_kind&&movement_plain(who)&&W->edge_jump==u->jump){
            W->move_who=who+1;W->move_status=core_status_current(&u->statuses,2);
            W->move_weather=st.weather;W->move_code=st.movement[who];W->move_job=u->job;
        }else W->edge_phase=0;
    }
    if(!W->edge_phase){
        if(movement_cached(who))return 1;
        if(!movement_plain(who))movement_begin(who);
        else{
            W->move_who=who+1;W->move_status=core_status_current(&u->statuses,2);
            W->move_weather=st.weather;W->move_code=st.movement[who];W->move_job=u->job;
        }
        if(W->move_kind>=2){W->ej=u->jump;return 1;}
        W->edge_jump=W->move_kind?move_config.jump:u->jump;
        // The graph in Work may already be this unit's: see edge_signature.
        if(edge_signature(W->edge_jump)==W->edge_sig){
            W->ej=W->move_kind?u->jump:step_jump_cap(W->edge_jump);return 1;}
        W->edge_at=0;W->edge_phase=1;
    }
    end=W->edge_at+4;if(end>MAP_N)end=MAP_N;
    if(W->edge_phase==1)edges_tables(W->edge_jump,W->edge_at,end);
    else edges_rows(W->edge_jump,W->edge_at,end);
    W->edge_at=end;
    if(end==MAP_N){
        W->edge_at=0;
        if(W->edge_phase==1)W->edge_phase=2;
        else{W->edge_phase=0;W->edge_sig=edge_signature(W->edge_jump);
             W->ej=W->move_kind?u->jump:step_jump_cap(u->jump);return 0;}
    }
    return 0;
#endif
}
#endif
#if MOD_CORE
// A direct destination map reuses existing dist/from storage and the search
// budget API. Native Fly/Teleport traverse columns without intermediate actors;
// ordinary landing occupancy/tree rules are still filtered by their callers.
static void movement_direct(u8 who,u8 origin,u8 limit,u8 *dist,u8 *from,u8 out)
{
    u16 i;u8 fly=W->move_kind==3;u8 layer=node_layer(origin);(void)who;(void)out;
    for(i=0;i<MAP_N;i++){
        s16 dx=(s16)TILE_X[i]-TILE_X[origin],dz=(s16)TILE_Z[i]-TILE_Z[origin];u8 d=(u8)((dx<0?-dx:dx)+(dz<0?-dz:dz));
        dist[i]=(node_layer((u8)i)==layer&&(W->hw[i]&1)&&(!fly||d<=limit))?d:255;
        if(from)from[i]=origin;
    }
    dist[origin]=0;if(from)from[origin]=origin;
    W->nav.done=1;W->nav.fault=0;
}
#endif
