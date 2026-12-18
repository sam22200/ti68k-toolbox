/* Pure cold-reference boundaries, including the actual big-endian 68000. */
#ifdef __m68k__
#define USE_TI89
#include <tigcclib.h>
#include "../../../tools/m68kbench/bench.h"
#undef off
#else
#include <stdio.h>
#include <string.h>
#endif
#include "../../../runtime/core/rt.h"
static u8 ref[22],other[16],payload[38],dir0[48],dir1[16];
static u16 ref_n,other_n,payload_n,dir0_n,dir1_n,failures,checks;
static u32 digest=17;
static u8 same(const char *a,const char *b)
{
    while(*a&&*a==*b){a++;b++;}
    return *a==*b;
}
const void *rt_file(const char *name,u16 *size)
{
    const u8 *p=0;u16 n=0;
    if(same(name,"alias")){p=ref;n=ref_n;}
    if(same(name,"bank")){p=payload;n=payload_n;}
    if(same(name,"other")){p=other;n=other_n;}
    if(same(name,"ffor0")){p=dir0;n=dir0_n;}
    if(same(name,"ffor1")){p=dir1;n=dir1_n;}
    if(same(name,"ffgv1")){p=payload;n=payload_n;}
    if(size)*size=n;
    return p;
}
#include "../resource_file.h"
#include "../route_part.h"
static void check(u16 ok)
{checks++;digest=(digest<<3|digest>>29)^ok;if(!ok)failures++;}
static void reset(void)
{
    u16 i;memset(ref,0,sizeof ref);memcpy(ref,"FRF1bank",8);
    ref[13]=2;ref[15]=12;ref_n=16;payload_n=32;other_n=16;
    for(i=0;i<32;i++)payload[i]=(u8)(i+1);
}
/* An FRP1 route 'o': part 5 at 30 in ff?r0 itself, part 2 at 6 in ff?r1 (route_part). */
static void route_reset(void)
{
    static const u8 head[22]={'F','R','P','1',0,2, 5,'o','0',0,0,30,0,10, 2,'o','1',0,0,6,0,6};
    u16 i;memset(dir0,0,sizeof dir0);memset(dir1,0,sizeof dir1);
    memcpy(dir0,head,22);for(i=30;i<40;i++)dir0[i]=(u8)i;dir0_n=40;
    memcpy(dir1,"FRP1\0\0",6);for(i=6;i<12;i++)dir1[i]=(u8)(100+i);dir1_n=12;
}
static void route_trials(void)
{
    const u8 *p;u16 n;
    reset();route_reset();
    p=route_part('o',5,&n);check(p==dir0+30&&n==10);
    p=route_part('o',2,&n);check(p==dir1+6&&n==6&&p[0]==106);
    n=9;check(!route_part('o',3,&n)&&!n);                 /* not in the directory */
    check(route_part('g',1,&n)==payload&&n==32);           /* no ffgr0: ffgv1 itself */
    n=9;check(!route_part('g',4,&n)&&!n);                  /* ffga missing */
    memcpy(dir0+40,"\0dat\0\370",6);dir0_n=46;
    check(route_part('o',5,&n)==dir0+30&&n==10);           /* AMS trailer */
    route_reset();dir0[3]='2';check(!route_part('o',5,&n)&&!n);
    route_reset();dir0_n=21;check(!route_part('o',2,&n)&&!n);   /* directory cut short */
    route_reset();dir0[11]=31;check(!route_part('o',5,&n)&&!n); /* odd offset */
    route_reset();dir0[13]=11;check(!route_part('o',5,&n)&&!n); /* past its container */
    route_reset();dir0[16]='2';check(!route_part('o',2,&n)&&!n);/* missing container */
}
static void trials(void)
{
    const u8 *p;u16 n,i;
    reset();p=resource_file("alias",&n);check(p==payload+2);check(n==12);
    check(resource_file("alias",0)==payload+2);
    check(resource_file("bank",&n)==payload&&n==32);
    n=99;check(!resource_file("missing",&n)&&!n);
    memcpy(ref+16,"\0dat\0\370",6);ref_n=22;
    memcpy(payload+32,"\0dat\0\370",6);payload_n=38;
    check(resource_file("alias",&n)==payload+2&&n==12);
    check(resource_file("bank",&n)==payload&&n==32);
    for(i=4;i<16;i++){reset();ref_n=i;check(!resource_file("alias",&n)&&!n);}
    reset();ref_n=17;check(!resource_file("alias",&n)&&!n);
    reset();ref[13]=1;check(!resource_file("alias",&n)&&!n);
    reset();ref[13]=34;check(!resource_file("alias",&n)&&!n);
    reset();ref[15]=31;check(!resource_file("alias",&n)&&!n);
    reset();ref[15]=0;check(!resource_file("alias",&n)&&!n);
    reset();ref[13]=32;ref[15]=1;check(!resource_file("alias",&n)&&!n);
    reset();ref[13]=0;ref[15]=32;check(resource_file("alias",&n)==payload&&n==32);
    reset();memcpy(ref+4,"other\0\0\0",8);memcpy(other,ref,16);
    check(!resource_file("alias",&n)&&!n); /* cycle/nesting */
    reset();memcpy(ref+4,"missing\0",8);check(!resource_file("alias",&n)&&!n);
    reset();ref[4]=0;check(!resource_file("alias",&n)&&!n);
    reset();ref[4]='.';check(!resource_file("alias",&n)&&!n);
    reset();ref[10]='x';check(!resource_file("alias",&n)&&!n);
    reset();ref[6]='/';check(!resource_file("alias",&n)&&!n);
    reset();memcpy(payload,"FRF1",4);check(!resource_file("alias",&n)&&!n);
    route_trials();
}
#ifdef __m68k__
void _main(void){trials();BENCH_VALUE(digest);BENCH_VALUE(failures);BENCH_VALUE(checks);}
#else
int main(void){trials();printf("resources %08lX failures %u checks %u\n",(unsigned long)digest,failures,checks);return failures!=0;}
#endif
