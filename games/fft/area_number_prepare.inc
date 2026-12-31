#include "status_row.h"
// One cache miss per wind-up update. Actor/target state and battle RNG are read only.
static u8 area_number_prepare(void)
{
    AreaImpact *q=&W->area_impact;u8 i,r;char s[8];u16 shown;
    if(!area_impact_root()||(W->cast.phase!=CAST_BATCH_READY&&W->cast.phase!=CAST_BATCH_APPLIED))return 0;
    shown=W->cast.mask&~q->dead;               // no "Miss" over the dead (batch_prepare.inc)
    while(q->next<NUNIT){
        const CastVictim *v;u8 n=0,kind,heal;u16 amount;
        i=q->next++;if(!(shown&((u16)1<<i))||(q->ready&((u16)1<<i)))continue;
        v=&W->cast.victim[i];kind=v->effect&EFFECT_KIND_MASK;
        if(!v->hit||kind==AB_NULL)n=put_s(s,0,"Miss");
        else if(kind==AB_STEAL_GIL)n=put_s(s,0,"Steal");
        else if(kind==AB_QUICK||kind==AB_GOLEM)n=put_s(s,0,kind==AB_GOLEM?"Golem":v->amount>>8?"CT 0":"Quick");
        else if(kind==AB_STATUS)n=put_s(s,0,status_label(v->amount));
        else if(kind==AB_CLEANSE)n=put_s(s,0,"Cured");
        else if(kind==AB_MP_DAMAGE||kind==AB_MP_HEAL){s[n++]=kind==AB_MP_HEAL?'+':'-';n=put_n(s,n,v->amount);n=put_s(s,n,"MP");}
        else if(kind==AB_BRAVE||kind==AB_FAITH||kind==AB_SPEED||kind==AB_BREAK)n=stat_text(s,kind,W->cast.ability,v->amount,0);
        else{
            amount=abilities[W->cast.ability].formula==0x20?v->amount&1023:v->amount;heal=kind==AB_HEAL;
            if((s16)amount<0){heal=!heal;amount=(u16)(0U-amount);}
            if(heal)s[n++]='+';
            n=put_n(s,n,amount);
        }
        s[n]=0;make_number(0,s);q->width[i]=W->num_w[0];
        for(r=0;r<7;r++)q->glyph[i][r]=W->num[0][0][r];
        q->ready|=(u16)1<<i;W->num_ok&=6|NUM_SELF;
        return 0;
    }
    if(!q->oil_ready){
        const char *word=RT_NULL;q->oil_status=0;
        for(i=0;i<NUNIT;i++)if((W->cast.mask&((u16)1<<i))&&W->cast.victim[i].hit&&
           (W->cast.victim[i].effect&EFFECT_OIL))break;
        if(i<NUNIT)word="Oil-";
        else{                            // a damaging area's added status: its name too, as FFT
            for(i=0;i<NUNIT;i++){
                const CastVictim *v=&W->cast.victim[i];u8 kind=v->effect&EFFECT_KIND_MASK;
                if((W->cast.mask&((u16)1<<i))&&v->hit&&(v->effect&EFFECT_STATUS)&&kind!=AB_STATUS&&kind!=AB_NULL)break;
            }
            if(i<NUNIT&&W->cast.ability<NABIL){
                const u8 *row=ability_status_row(W->cast.ability);u8 b,bit;
                for(b=0;b<5&&!row[b+1];b++){}
                if(b<5){for(bit=128;!(row[b+1]&bit);bit>>=1){}q->oil_status=(u16)b<<8|bit;word=status_label(q->oil_status);}
            }
        }
        if(word){
            make_number(0,word);q->oil_width=W->num_w[0];
            for(r=0;r<7;r++)q->oil[r]=W->num[0][0][r];
            W->num_ok&=6|NUM_SELF;
        }
        q->oil_ready=1;
    }
    q->next=NUNIT+1;return 1;
}
