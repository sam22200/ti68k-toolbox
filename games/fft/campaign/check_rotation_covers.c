// AFTER A CAMERA TURN, EVERY UNIT'S COVER IS THE VIEW'S OWN FROM THE FIRST FRAME (QA.md B18).
//
// A unit's cover mask (what scenery stands in front of it) is computed from the new view's
// depth when the turn ends and then cached while the unit stands. Computed from a view still
// unpacking, or kept from the old one, the unit would sit behind the wall in front of it,
// or in front of the wall behind it, until it moved. Eight quarter turns at Orbonne, four
// each way, with the shipping flags and the calculator's two band slots: the first frame's
// covers must equal covers rebuilt from scratch forty frames later.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#ifdef FFT_PROBE                        // the battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "battle.c"
#endif
static u32 cover_sig(u8 i){ const Cover*c=&W->cover[i]; u32 h=c->r0*31u+c->r1; u8 r; for(r=0;r<COVER_H;r++) h=h*33u+c->cm[r]; return h; }
static void step(u32 k){ rt_prev=rt_keys; rt_keys=k; game_update(); game_render(); rt_frame++; }
int main(void){
  int t, f, i, bad=0, n=0;
  sw_init(101); for(f=0;f<30;f++) step(0);
  for(t=0;t<8;t++){
    u32 press = t<4 ? K_F5 : K_F1;
    u32 first[UNIT_CAPACITY]; u8 vis_at[UNIT_CAPACITY];
    step(press); step(0);
    while(st.turn) step(0);
    step(0);                                       /* the first frame in the new view */
    for(i=0;i<NUNIT;i++){ first[i]=cover_sig(i); vis_at[i]=W->cover[i].rot==st.rot; }
    for(f=0;f<40;f++) step(0);
    for(i=0;i<NUNIT;i++){ u32 later=cover_sig(i); W->cover[i].rot=0xFF; }
    scene_rot=vbuf_rot=0xFF; W->bg_ok=0; step(0);
    for(i=0;i<NUNIT;i++){
      if(!st.unit[i].max_hp||!vis_at[i]) continue; n++;
      if(first[i]!=cover_sig(i)){ bad++; printf("turn %d rot %d u%d: cover on the first frame %08x, fresh %08x (r %d-%d)\n",t,st.rot,i,first[i],cover_sig(i),W->cover[i].r0,W->cover[i].r1); }
    }
  }
  printf("rotation covers: %d of %d wrong on the first frame\n",bad,n);
  return bad!=0;
}
