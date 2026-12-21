#ifndef FFT_QSHADE_INC
#define FFT_QSHADE_INC
// The result pages' shaded battlefield (flow_draw.inc, the Brave/Faith notices).
static void qshade(void)
{
    u8 row,k;
    for(row=0;row<100;row++) {
        u8 *l=(u8 *)rt_light+(u16)row*RT_PBYTES,*d=(u8 *)rt_dark+(u16)row*RT_PBYTES;
        for(k=0;k<20;k++){u8 a=l[k],b=d[k];l[k]=(u8)(b|~a);d[k]=(u8)(b|a);}
    }
}
#endif
