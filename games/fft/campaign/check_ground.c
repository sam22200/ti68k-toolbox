// The traps and the hidden items of a shipped map, walked on in the battle itself: its own
// descriptor, terrain and views under Gariland's names (check_ground.py), the core's own table.
// argv: for each of the map's four entries, x z layer flags rare common, read from the disc.
#include "flow_battle.c"
#include "save.h"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>
#include <stdlib.h>
static u16 checks,failures;
static u8 at;
static void checked(long a,long b,int line)
{
    checks++;
    if(a!=b){failures++;printf("ground line %d entry %u: %ld expected %ld\n",line,at,a,b);}
}
#define CHECK(a,b) checked((long)(a),(long)(b),__LINE__)
static void frame(void){rt_prev=rt_keys;rt_keys=0;rt_frame++;CHECK(game_update(),1);}
static u16 cell_at(u8 x,u8 z,u8 layer)
{
    u16 c;
    for(c=0;c<MAP_N;c++)if(TILE_X[c]==x&&TILE_Z[c]==z&&node_layer(c)==layer)return c;
    return MAP_N;
}
static u8 taken(u16 c)
{
    u8 i;
    for(i=0;i<NUNIT;i++)if(i!=U_RAMZA&&unit_on_field(&st.unit[i])&&UNIT_CELL(&st.unit[i])==c)return 1;
    return 0;
}
// A battle just started (its save kept), Ramza's turn, able to find (24) or not (0): he walks
// one step onto the entry's tile, the move settles.
static Unit *visit(const u8 *e,u8 movement,u8 brave)
{
    static const s8 step[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
    Unit *u;u16 to,from;u8 k,l;
    sw_init(200);CHECK(W!=RT_NULL,1);from=MAP_N;
    st.open_stage=st.open_fade=st.banner=st.open_handoff=st.end=0;
    st.morph_mask=st.scene_hide=0;st.act=st.sel=U_RAMZA;st.ai=AI_OFF;st.mode=M_MENU;
    st.moved=st.acted=st.pick_t=0;st.want=st.prot=255;
    u=&st.unit[U_RAMZA];memset(&u->statuses,0,sizeof u->statuses);unit_status_refresh(u);
    u->hp=u->max_hp=100;u->brave=brave;st.movement[U_RAMZA]=movement;st.reaction[U_RAMZA]=0;
    to=cell_at(e[0],e[1],e[2]);CHECK(to<MAP_N,1);if(to==MAP_N)return u;
    for(k=0;k<NUNIT;k++)if(k!=U_RAMZA&&unit_on_field(&st.unit[k])&&UNIT_CELL(&st.unit[k])==to){
        u16 c=0;while(c==to||map_tiles[c].walk!=1||unit_at_cell((u8)c))c++;      // whoever stands there steps aside
        unit_place(&st.unit[k],c);
    }
    for(k=0;k<4&&from==MAP_N;k++)for(l=0;l<2;l++){
        u16 c=cell_at((u8)(e[0]+step[k][0]),(u8)(e[1]+step[k][1]),l);
        if(c==MAP_N||taken(c))continue;
        unit_place(u,c);W->from_who=W->reach_pre=0;   // no reach kept from where he stood
        if(make_path_cell(U_RAMZA,to)>=2){from=c;break;}
    }
    CHECK(from<MAP_N,1);if(from==MAP_N)return u;
    st.mode=M_WALK;st.path_i=st.walk_t=0;
    for(k=0;k<200&&st.mode==M_WALK;k++)frame();
    CHECK(UNIT_CELL(u),to);
    return u;
}
static u8 trap_of(u8 flags)
{
    u8 i;
    if(!(flags&16))for(i=0;i<4;i++)if(flags>>i&1)return (u8)(i+1);
    return 0;
}
int main(int argc,char **argv)
{
    u8 map=(u8)atoi(argv[1]),e[4][6],k;Save s;
    CHECK(argc,2+24);for(k=0;k<24;k++)e[k/6][k%6]=(u8)atoi(argv[2+k]);
    remove("ffsave.sav");
    for(at=0;at<4;at++){
        const u8 *r=e[at];u8 trap=trap_of(r[3]),item=r[3]&32?0:r[4],common=r[3]&32?0:r[5];
        if(!r[3]&&!r[4]&&!r[5])continue;               // an empty record
        if(!r[4]&&!r[5]&&!trap)continue;
        // without Move-Find Item: the tile's trap, or nothing
        remove("ffsave.sav");visit(r,0,50);CHECK((u8)CD(SOURCE_MAP),map);
        CHECK(W->trap_message,trap);CHECK(st.mode==M_PICK,trap!=0);CHECK(battle_save.discovered[map>>1],0);
        // with it: the rare item at Brave 0, the common one at Brave 100, no trap this time
        if(!item&&!common)continue;
        for(k=0;k<2;k++){
            u8 want=k?common:item;u16 had;
            remove("ffsave.sav");visit(r,24,k?100:0);had=battle_save.inv[want];
            CHECK(st.mode,M_PICK);CHECK(st.pick,want);CHECK(W->trap_message,0);
            CHECK(battle_save.discovered[map>>1],128>>(((map&1)<<2)+at));
            // the win keeps it, and the next battle there finds the tile empty, its trap armed
            save_campaign();CHECK(save_load(&s),1);CHECK(s.inv[want],had);CHECK(had>0,1);
            CHECK(s.discovered[map>>1],128>>(((map&1)<<2)+at));
            visit(r,24,k?100:0);CHECK(battle_save.inv[want],had);CHECK(W->trap_message,trap);
        }
    }
    printf("map %03u: checks %u failures %u\n",map,checks,failures);
    return failures!=0;
}
