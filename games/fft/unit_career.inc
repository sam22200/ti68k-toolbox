#ifndef FFT_UNIT_CAREER_INC
#define FFT_UNIT_CAREER_INC
// A battle unit's careers as a saved record (SaveUnit): its job, the JP of each job, what it has
// learned. The victory's save writes them (save.inc save_new_unit); the job mastery shows them
// for a unit the campaign save does not know yet (mastery.inc). Nothing is drawn: the JP come
// from the unit's raw stats (campaign/start_jp.h), so both read the same.
#include "campaign/start_jp.h"
static void be16(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static void learn(u8 *bits, u8 p) { bits[p >> 3] |= (u8)(0x80 >> (p & 7)); }

static void unit_career(SaveUnit *s, const Unit *u, u8 i)
{
    const u8 *rsm=cdesc+CD(RSM_POS);u8 c,k;
    s->job = u->job;
    c = (u8)(s->job - 0x4A);           // its career row (another job: the Squire's)
    if (c >= CAREER_N) c = 0;
    s->gfx = UNIT_NAMED(u->gfx)?u->gfx:255;   // (a generic's follows his job: job_bodies)
    s->type = unit_monster(u)?3:(u8)(i == U_RAMZA && u->team == TEAM_PLAYER ? 2 : u->female); s->name = u->name;
    for(k=0;k<5;k++){
        s->raw[k][0]=(u8)(u->raw[k]>>16);s->raw[k][1]=(u8)(u->raw[k]>>8);s->raw[k][2]=(u8)u->raw[k];
    }
    be16(s->jp[c], u->jp); be16(s->tjp[c], u->tjp);
    save_start_jp(s);
    for (k = 0; k < SET_N; k++) if (u->learned & (1U << k)) learn(s->learned[c], k);
    if (s->type > 1) return;           // Ramza, a monster
    if (c && u->sq_tjp) {              // another job: the Squire's drawn too
        be16(s->jp[0], u->sq_jp); be16(s->tjp[0], u->sq_tjp);
        for (k = 0; k < SET_N; k++)
            if (u->sq_learned & (1U << k)) learn(s->learned[0], k);
    }
    for (k = 0; k < NRSM_PRE; k++) if (u->rsm & (1 << k)) learn(s->learned[0], rsm[k]);
    if (u->rsm & 0x80) learn(s->learned[0], rsm[NRSM_PRE]);
    if(!W->guest_key[i])learn(s->learned[1], (u8)CD(EQUIP_CHANGE_POS));
    if(u->set2)for(c=0;c<CAREER_N;c++)if(job_sets[0x4A+c]==u->set2) {   // the Secondary command he was drawn with
        s->secondary=u->set2;
        for(k=0;k<SET_N;k++)if(u->learned2&(1U<<k))learn(s->learned[c],k);
    }
}
#endif
