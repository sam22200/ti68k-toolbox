// Whom a healer looks for (battle_ai_select_peril_target).
// Actions mostly for its side (77 of 128): a healer, unless its whole team is (the least so fights).
static u8 ai_supports(u8 a)
{
    u8 i,low=255,least=255;
    for(i=0;i<NUNIT;i++)if(st.unit[i].hp&&blue(&st.unit[i])==blue(&st.unit[a])&&W->ai_unit[i].help<low){low=W->ai_unit[i].help;least=i;}
    return a!=least&&W->ai_unit[a].help>=0x4D;
}
// The ally a healer looks for, itself when none; *sure: in such need that it is cared for before anything.
static u8 ai_peril(u8 a,u8 *sure)
{
    const Unit *ua=&st.unit[a];u8 cancel[5],revive=0,heals=W->ai_unit[a].heals,i,k,best=a;u32 top=0;
    memset(cancel,0,sizeof cancel);
    for(k=0;k<W->ai_nab;k++){
        AbId ab=W->ai_list[k];
        if(ab>=512)continue;
        if(abilities[ab].kind==AB_REVIVE)revive=1;
        else if(abilities[ab].kind==AB_CLEANSE){const u8 *r=cj_section(common,CJ_STATUS)+6*abilities[ab].y+1;for(i=0;i<5;i++)cancel[i]|=r[i];}
    }
    for(i=0;i<NUNIT;i++){
        const Unit *u=&st.unit[i];u8 need=0,near_,lost,s1,s2;s16 dx=(s16)u->x-ua->x,dz=(s16)u->z-ua->z;u32 v;
        if(DC_OBJ(u->dc)||u->x>=MAP_W||blue(u)!=blue(ua)||(!u->hp&&!revive))continue;
        near_=(u8)(255-(dx<0?-dx:dx)-(dz<0?-dz:dz));
        lost=(u8)(128-divs32_16((long)u->hp<<7,(short)u->max_hp));
        s1=core_status_removable(&u->statuses,1)&cancel[1];s2=core_status_removable(&u->statuses,2)&cancel[2];
        if(!u->hp)need=0x78;
        else if(heals&&(u16)(u->hp*5)<=u->max_hp)need=0x77;
        else if(s1&4)need=0x76;
        else if(s1&128)need=0x75;
        else if(s1&16)need=0x74;
        else if(s2&2)need=0x73;
        else if(heals&&(u16)(u->hp*2)<u->max_hp)need=0x72;
        if(need)v=(u32)need<<24|(u32)near_<<16|(u16)lost<<8;
        else{
            if(ai_supports(i))continue;
            v=(u32)lost<<16|(i==a?0:near_);
        }
        if(v>top){top=v;best=i;}
    }
    *sure=top>0x02000000UL;
    return best;
}
