// The six recruits of a new campaign (first_party.h): drawn for each one, within the original's
// bounds. Four thousand campaigns: everything varies, nothing leaves main_unit_calculate_entd_data's
// ranges, the JP spent are those of what was learned, and each ability is learned at its own rate.
#include "deploy.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <stdio.h>
#include <unistd.h>
static unsigned checks,failures;
#define CHECK(c) do{checks++;if(!(c)&&++failures<20)printf("line %d: seed %u, unit %u: %s\n",__LINE__,seed,i,#c);}while(0)
int main(void)
{
    static Save first,s;static u32 got[2][22],tried[2][22],names[2][256];
    u16 seed=0;u8 i=0,c,j;u32 same=0,brave=0;const u8 *boot,*t;
    if(access("ffflow.bin",R_OK)&&chdir("data"))return 1;
    remove("ffsave.sav");sw_init(0);
    boot=qpart(flowbank,Q_ROSTER);t=boot+262+7*sizeof(SaveUnit);first=save;
    CHECK(!memcmp(save.unit,boot+261,7*sizeof(SaveUnit)));      // the PC keeps the source's own party
    s=first;first_party_roll(&s,t,0);CHECK(!memcmp(&s,&first,sizeof s));
    for(seed=1;seed<=4000;seed++) {
        Save before=s;
        s=first;first_party_roll(&s,t,(u16)(seed*40503U));
        CHECK(save_world_valid(&s));
        for(i=0;i<7;i++) {
            const SaveUnit *u=&s.unit[i],*w=&first.unit[i];
            CHECK(u->job==w->job&&u->gfx==w->gfx&&u->type==w->type&&u->level==1&&!memcmp(u->eq,w->eq,5));
            for(c=0;c<5;c++) {
                u32 raw=(u32)u->raw[c][0]<<16|(u32)u->raw[c][1]<<8|u->raw[c][2],low=(u32)t[FPR_BASE+5*u->type+c]<<14;
                CHECK(raw>=low&&raw<=low+((32767UL*t[FPR_VAR+5*u->type+c])>>1));
            }
            for(c=0;c<CAREER_N;c++) {
                u16 all=qword(u->tjp[c]);
                if(c==(u->type==1?17:18))CHECK(!all&&!qword(u->jp[c]));else CHECK(all>=100&&all<200);
            }
            if(!i){CHECK(u->brave==70&&u->faith==70&&!u->name&&!memcmp(u->learned,w->learned,sizeof u->learned));continue;}
            CHECK(u->brave>=45&&u->brave<75&&u->faith>=45&&u->faith<75&&u->exp<100&&u->zodiac<12&&u->name<255);
            for(j=1;j<i;j++)CHECK(s.unit[j].type!=u->type||s.unit[j].name!=u->name);
            same+=u->name==before.unit[i].name;brave+=u->brave;names[u->type][u->name]++;
            {
                const u8 *r=t+FPR_RULES;
                for(c=0;c<2;c++) {
                    u8 n=r[1];u16 left=qword(u->tjp[c]);
                    for(r+=2;n;n--,r+=6) {
                        u8 has=(u8)(u->learned[c][r[0]>>3]>>(7-(r[0]&7))&1);
                        if(qword(r+2)<=left)tried[c][r[0]]++,got[c][r[0]]+=has;else CHECK(!has);
                        if(has)left-=qword(r+2);
                    }
                    CHECK(left==qword(u->jp[c]));
                }
            }
            {   // what is equipped was learned, and is of its kind
                const u8 *e[3]={u->reaction,u->support,u->movement};
                for(c=0;c<3;c++) {
                    u16 id=qword(e[c]);const u8 *r=t+FPR_RULES;u8 k,ok=0;
                    if(!id)continue;
                    for(k=0;k<2;k++){u8 n=r[1];for(r+=2;n;n--,r+=6)if(qword(r+4)==id&&u->learned[k][2]>>(7-(r[0]&7))&1)ok=1;}
                    CHECK(ok&&(id<0x1C6?0:id<0x1E6?1:2)==c);
                }
            }
        }
    }
    i=0;
    {const u8 *r=t+FPR_RULES;for(c=0;c<2;c++){u8 n=r[1];for(r+=2;n;n--,r+=6)if(tried[c][r[0]]>2000) {
        long off=(long)(got[c][r[0]]*1000/tried[c][r[0]])-10L*r[1];CHECK(off>-25&&off<25);}}}
    CHECK(same<24000/100);CHECK(brave/24000>=58&&brave/24000<=60);
    for(c=0;c<2;c++)for(j=0;j<255;j++)CHECK(names[c][j]>10);    // every name comes up
    printf("first party: %u checks, %u failures\n",checks,failures);
    return failures!=0;
}
