/* CATALOG off: the battle plays its ordinary action. */
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif
static unsigned checks, failures;
static void check(const char *w,int ok){checks++;if(!ok){failures++;printf("FAIL %s\n",w);}}
int main(void)
{
    u8 i;
    sw_init(201);
    // 0x09f (Holy Explosion) and no longer 0x09b: the nine banked abilities left
    // `ffex` with the decoded banks (campaign/COMBAT_FX.md). What this holds is
    // the CATALOG bit, which is about having an index entry at all.
    st.ai=0;st.banner=0;st.tick=0;st.mode=M_ACT;st.atk=8;st.tgt=10;st.abil=0x09f;
    st.effect_kind=AB_DAMAGE;st.hit=1;st.act_t=ACT_WIND;fx_wash_t=0;
    st.scenery&=(u8)~SCENERY_NO_FX;
    fxb_for=0xFFFF;                      /* forget whatever is open */
    check("avec CATALOG: l entree est la", fx_baked_has(st.abil) && (fx_baked_for(st.abil),fxb_entry));
    check("...et le lavage dure ce que dit l entree", fx_wash_len()!=0);
    st.scenery|=SCENERY_NO_FX; fxb_for=0xFFFF;
    fx_baked_for(st.abil);
    check("CATALOG off: aucune entree", !fxb_entry && !fxb_prim && !fxb_bank);
    check("...et l'action ordinaire reprend", fx_wash_len()==41);  /* la table de maintien, 0x09f */
    for(i=ACT_WIND;i<ACT_HIT+8;i++){st.act_t=i;fx_wash_hold();}
    check("...rien ne reste a rendre", !fxb_borrowed);
    st.scenery&=(u8)~SCENERY_NO_FX;
    printf("catalog-fx failures %u checks %u\n",failures,checks);
    return failures!=0;
}
