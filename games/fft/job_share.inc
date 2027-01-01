#ifndef FFT_JOB_SHARE_INC
#define FFT_JOB_SHARE_INC
// The JP a unit receives in a job it does not fight in (rewards.inc award_rewards), kept in the
// BattleBag until the victory writes them (save.inc): added to its saved record, 9,999 at most.
static void share_add(u8 *p,u16 jp)
{
    jp+=qword(p);if(jp>9999)jp=9999;
    p[0]=(u8)(jp>>8);p[1]=(u8)jp;
}
static void share_apply(SaveUnit *s,u8 i)
{
    u8 k;
    for(k=0;k<SHARE_JOBS;k++){
        u16 jp=battle_save.share[i][k];u8 c=(u8)(battle_save.share_job[k]-1);
        if(jp){share_add(s->jp[c],jp);share_add(s->tjp[c],jp);}
    }
    for(k=0;k<battle_save.ncrystal;k++) {  // and what a crystal taught it
        const u8 *p=battle_save.crystal[k];u8 n;
        if(p[0]==i)for(n=0;n<3;n++)s->learned[p[1]][n]|=p[2+n];
    }
}
#endif
