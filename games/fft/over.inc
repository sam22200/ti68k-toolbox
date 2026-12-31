// The Game Over's climb (M_END after a defeat, campaign only): the battle's view goes up into a
// sky that falls into night, then the battle returns why it was lost and ffttitle writes the
// letters (campaign/title.c, TITLE_OVER). Cold: MOD_RESULTS, ops 4 (a frame's step) and 5 (the
// sky). User's choice 2026-12-30 (sky A), campaign/TITLE.md.
#define OVER_HOLD 14                    // frames on the field first: no key skips them
#define OVER_NIGHT 124                  // rows from white to black
// The sky's first row over the scene: above it, or above what the view's window cuts (VIEW_HEAD)
static s16 over_top(void)
{
#ifdef FFT_BAND_LZSA1
    if(RD16(views[st.rot],2))return -VIEW_HEAD-1;
#endif
    return -1;
}
// What fftbat returns: OVER_PARTY, or OVER_WHO + the lost person's place among ffcp's speakers
// (their name and portrait). Ramza first, as battle_outcome decides; else the goal's protected.
static u8 over_reason(void)
{
    u8 i,n,k=NUNIT;const u8 *p;
    if(DC_OBJ(st.unit[U_RAMZA].dc))k=U_RAMZA;
    else if(W->goal)for(i=0;i<NUNIT;i++)
        if(GO_PROTECT(W->goal)&(u16)1<<i&&(!st.unit[i].hp||DC_OBJ(st.unit[i].dc)))k=i;
    if(k<NUNIT&&pgfx)for(p=pgfx+7,n=0;n<pgfx[6];n++) {
        const char *a=(const char *)p+1,*b=unit_name(k);
        while(*a&&*a==*b)a++,b++;
        if(!*a&&!*b)return (u8)(OVER_WHO+n);
        p++;while(*p++);
    }
    return OVER_PARTY;
}
static u8 over_step(void)
{
    s16 end=(s16)(over_top()-OVER_NIGHT-RT_H-2),left=(s16)(st.camy-end),v;
    if(!OVER_ON())return !input_pressed(K_A|K_ENTER|K_ESC);   // (no campaign, a page read: over)
    st.tick++;
    if(st.open_clock<OVER_HOLD){st.open_clock++;W->end_n=0;return 1;}
    if(left<=0){st.open_handoff=over_reason();return 0;}
    if(input_pressed(K_A|K_ENTER|K_ESC|K_B)){st.camy=end;return 1;}
    // the speed in 1/16 px a frame: up to 4.2 px, then down to 0.7 for the last rows
    v=(s16)(st.open_clock-OVER_HOLD);
    if(left>40)v=v>63?67:v+4;else v=v<14?11:v-3;
    st.open_clock=(u8)(v+OVER_HOLD);
    v+=W->end_n;W->end_n=(u8)(v&15);
    st.camy-=v>>4;if(st.camy<end)st.camy=end;
    return 1;
}
// Fixed to the scenery: each row's grey, white to black, through the 8x8 ordered weave.
static void over_sky(void)
{
    static const u8 weave[8][8]={{0,32,8,40,2,34,10,42},{48,16,56,24,50,18,58,26},
        {12,44,4,36,14,46,6,38},{60,28,52,20,62,30,54,22},{3,35,11,43,1,33,9,41},
        {51,19,59,27,49,17,57,25},{15,47,7,39,13,45,5,37},{63,31,55,23,61,29,53,21}};
    s16 y,top=over_top();
    u8 *l=(u8 *)rt_light,*d=(u8 *)rt_dark;
    for(y=0;y<RT_H;y++,l+=RT_PBYTES,d+=RT_PBYTES) {
        s16 up=(s16)(top-(st.camy+y));const u8 *w;u8 k,x=(u8)(st.camx&7);u16 a=0,b=0,t;u32 q,*o;
        if(up<0)return;
        t=up>=OVER_NIGHT?192:(u16)((u16)up*99U>>6);
        w=weave[(st.camy+y)&7];
        if(t>=192)a=b=0xFFFF;
        else {
            for(k=8;k;k--) {
                u16 g=t+w[x];x=(x+1)&7;
                a+=a;b+=b;if(g&64)a++;if(g&128)b++;
            }
            a|=a<<8;b|=b<<8;
        }
        q=(u32)a<<16|a;o=(u32 *)l;for(k=RT_W/32;k;k--)*o++=q;
        q=(u32)b<<16|b;o=(u32 *)d;for(k=RT_W/32;k;k--)*o++=q;
    }
}
