#include "movement_rules.h"
#ifdef FFT_CHAPTER
#include "step_profile.h"
// the walk's step profiles, made once for the path (step_profile.h)
static void path_profile(void)
{
    u8 i;
    for (i = 0; i + 1 < st.path_n; i++) W->path_step[i] = step_profile(i);
}
// The cost the spread gave the link id->next of this kind (tactical_search.inc, both queues);
// 255 when id has no such link.
static u8 path_link_cost(u8 id,u8 next,u8 leap)
{
    static const u8 costs[3][4]={{1,2,1,2},{1,3,2,3},{2,3,2,3}};
    const u8 *e=EDGE_ROW(id),*end=e+W->en[id];
    u8 out=W->nav.out,mask=out&CORE_NAV_FLOAT?221:255,wet=W->hw[id]&mask&2,kind;
    for(;e<end;e+=2)if(e[0]==next&&(e[1]&1)==leap)break;
    if(e>=end)return 255;
    kind=e[1]&mask;
    if(out&CORE_NAV_CUSTOM)return (u8)(1+((W->hw[next]>>4)&3)+(kind&1));
    if(out&CORE_NAV_WIDE)return (u8)((kind&32)?3+((kind&1)?1+((kind>>3)&3):0):
                                    costs[wet?((out&CORE_NAV_OUT)?2:1):0][kind&3]+((kind>>3)&3));
    return costs[wet?((out&CORE_NAV_OUT)?2:1):0][kind&3];
}
// FFT traces a path back from its target trying the adjacent tiles first, a horizontal jump
// only when none fits (battle_move_build_path_to_tile): a one-gap leap over a tile it can walk
// at the same cost -- an ally on flat ground -- is walked through (the leap was taken, so no
// enemy stands there; st.reach hides occupied tiles, so the links' own costs are compared).
// The middle tile, or 255.
static u8 path_walk_via(u8 a,u8 c)
{
    const u8 *e=EDGE_ROW(a),*end=e+W->en[a];
    u8 b,ab,bc;
    for(;e<end;e+=2)if(e[0]==c&&(e[1]&1))break;
    if(e>=end||(e[1]&4))return 255;
    b=W->via[a][e[1]>>6];
    if((ab=path_link_cost(a,b,0))==255||(bc=path_link_cost(b,c,0))==255)return 255;
    return ab+bc<=path_link_cost(a,c,1)?b:255;
}
#endif
u8 make_path_cell(u8 who,u8 c)
{
    u8 s,n,i,kept;
    if(who>=NUNIT||c>=MAP_N){st.path_n=0;return 0;}
#ifdef FFT_CHAPTER
    // the active unit only: [diamond] shows another unit's reach, never to walk it (config.inc)
    if(who!=st.act||!unit_can_move(&st.unit[who])){st.path_n=0;W->from_who=0;return 0;}
#endif
    s=UNIT_CELL(&st.unit[who]);kept=W->from_who==who+1;
#ifdef FFT_CHAPTER
    if(W->move_kind>=2){
        if(!kept)bfs(who,bfs_from);
        if(st.reach[c]==255||c==s||unit_at_cell(c)||map_tiles[c].walk==2||(W->hw[c]&64)){st.path_n=0;return 0;}
        st.path[0]=s;st.path[1]=c;st.path_n=2;W->from_who=0;
        if(W->move_kind==2&&!(move_config.flags[1]&4)){   // Teleport 2 never fails
            s16 dx=(s16)TILE_X[c]-TILE_X[s],dz=(s16)TILE_Z[c]-TILE_Z[s];
            u8 chance=core_teleport_chance((u8)((dx<0?-dx:dx)+(dz<0?-dz:dz)),st.unit[who].move);
            if((u16)(muls16((s16)rand15(),100)>>15)<100-chance)st.path[1]=s;
        }
        W->path_step[0] = st.path[1] == s ? 0 : 2 << 6;   // Fly, Teleport: a direct move
        return 2;
    }
#endif
    W->from_who = 0;
    if (!kept) bfs(who, bfs_from);
    n=(u8)core_nav_path(MAP_N,s,c,st.reach,bfs_from,order,PATH_MAX);
    if(!n){st.path_n=0;return 0;}
#ifdef FFT_CHAPTER
    for (i = 0, s = 0; i < n; i++) {           // s: steps written; room kept for the rest
        u8 b = i && s + n - i < PATH_MAX ? path_walk_via(st.path[s - 1], order[i]) : 255;
        if (b != 255) st.path[s++] = b;
        st.path[s++] = order[i];
    }
    n = s;
#else
    for (i = 0;i<n;i++) {
        c=order[i];
        st.path[i][0]=TILE_X[c];st.path[i][1]=TILE_Z[c];
    }
#endif
    st.path_n = n;                                                 // path[0] = the start
#ifdef FFT_CHAPTER
    path_profile();
#endif
    if (!kept) { compute_reach(who); W->from_who = 0; }
    else hl_seq++;
    return st.path_n;
}
