#ifndef FFT_FIRST_PARTY_H
#define FFT_FIRST_PARTY_H
#include "services.h"
#include "start_jp.h"
// The six who join at the Academy (event 008, ENTD 0x188): jobs, sexes and equipment are the
// record's; the rest is drawn for each new campaign, as main_unit_calculate_entd_data,
// main_unit_calculate_abilities and main_unit_calculate_rsm do. Their tables come from the disc,
// behind the roster (tools/flow_assets.py first_party_rules).
enum { FPR_BASE=0,FPR_VAR=15,FPR_ZODIAC=30,FPR_INNATE=54,FPR_RULES=70 };   // rules: two lists, a count (u16) then 6 bytes an ability
static u16 fpr_word(const u8 *p){return (u16)((u16)p[0]<<8|p[1]);}
static u8 first_roll(Save *s,u8 n){return (u8)(((u32)(service_world_draw(s)&32767U)*n)>>15);}
static void first_party_roll(Save *s,const u8 *t,u16 seed)
{
    u8 i,j,k,c;
    if(!seed)return;                                            // a check: the source's observed party
    s->world_rng[0]=(u8)(seed>>8);s->world_rng[1]=(u8)seed;     // (never 0: the two others are not)
    for(i=0;i<8;i++)(void)service_world_draw(s);                // xorshift: neighbouring seeds part after a few
    for(i=0;i<s->n;i++) {
        SaveUnit *u=&s->unit[i];
        u16 pick[3];u8 seen[3];
        for(k=0;k<5;k++) {
            u32 raw=((u32)t[FPR_BASE+5*u->type+k]<<14)+(((u32)(service_world_draw(s)&32767U)*t[FPR_VAR+5*u->type+k])>>1);
            u->raw[k][0]=(u8)(raw>>16);u->raw[k][1]=(u8)(raw>>8);u->raw[k][2]=(u8)raw;
        }
        memset(u->jp,0,sizeof u->jp);memset(u->tjp,0,sizeof u->tjp);
        if(u->type<2) {
            u16 day=(u16)(1+(((u32)(service_world_draw(s)&32767U)*365)>>15));
            for(k=0;k<12&&day>=fpr_word(t+FPR_ZODIAC+2*k);k++);
            u->zodiac=(u8)((k+9)%12);
            u->brave=(u8)(45+first_roll(s,30));u->faith=(u8)(45+first_roll(s,30));u->exp=first_roll(s,100);
            do {
                u->name=first_roll(s,255);
                for(j=0;j<i&&(s->unit[j].type!=u->type||s->unit[j].name!=u->name);j++);
            } while(j<i);
            memset(u->learned,0,sizeof u->learned);memset(seen,0,sizeof seen);memset(pick,0,sizeof pick);
            {
                const u8 *r=t+FPR_RULES,*innate=t+FPR_INNATE+(u->job==0x4B?8:0);
                for(c=0;c<2;c++) {                              // the two jobs open from the start
                    u8 jp=(u8)(100+first_roll(s,100)),n=r[1];
                    u->tjp[c][1]=jp;
                    for(r+=2;n;n--,r+=6)if(first_roll(s,100)<r[1]&&fpr_word(r+2)<=jp) {
                        u16 id=fpr_word(r+4);
                        jp-=r[3];u->learned[c][r[0]>>3]|=(u8)(0x80>>(r[0]&7));
                        if(!id)continue;
                        for(k=0;k<4&&fpr_word(innate+2*k)!=id;k++);
                        if(k<4)continue;                        // the job has it already
                        k=id<0x1C6?0:id<0x1E6?1:2;              // one of each kind, at even odds
                        if(!first_roll(s,++seen[k]))pick[k]=id;
                    }
                    u->jp[c][1]=jp;
                }
            }
            u->reaction[0]=(u8)(pick[0]>>8);u->reaction[1]=(u8)pick[0];
            u->support[0]=(u8)(pick[1]>>8);u->support[1]=(u8)pick[1];
            u->movement[0]=(u8)(pick[2]>>8);u->movement[1]=(u8)pick[2];
        }
        save_start_jp(u);                                       // the other jobs'
    }
}
#endif
