// A human reuses its monster-only cover scratch for composed rows. Each row
// keeps shifted light/dark longs and the original16-bit opaque mask (10 bytes).
// Up to25 nontransparent rows fit the existing256 bytes; larger poses fall back.
// The pose key is the actor cache's actual key, including budget deferral/mirror.
#include <stddef.h>
typedef char UnitBlitAlignment[(offsetof(Cover,bc)&1)?1:-1];
typedef char UnitBlitCapacity[(UNIT_SH==26&&sizeof(((Cover *)0)->bc)>=251)?1:-1];
// `plain` drops the white outline: the composed rows keep the frame's INNER body
// instead of its opaque mask. It is part of the cached picture, so it rides in
// `bvalid` -- the byte the cache already validates against -- as a second valid
// value rather than a second field: a unit recomposes once when an action takes
// its outline away and once when it gives it back, and hits the cache in between.
// Bypassing the cache instead would charge HUMAN_MISS_K (16k) on EVERY frame of
// the action, for every unit that is not the victim.
#define UNIT_BLIT_VALID(plain) ((u8)((plain)?5:3))
// Whether the composed rows can be blitted as they stand. The caller asks first
// so that it can skip resolving the pose: `g` is read only when the rows have to
// be composed again, and resolving a pose costs 2,334 cycles against the 2,539
// the whole cache-hit blit costs -- a hit used to pay nearly double for a
// pointer it never read (campaign/RENDER_OPTIMIZATION.md).
// At any x: a new x & 15 only slides the composed longs (unit_blit_slide), so a camera pan
// no longer recomposes every unit on screen (~10k each a frame, +40-55k a pan frame).
#define UNIT_BLIT_FRESH(c,x,pose_key,plain) \
    ((c)&&(c)->bvalid==UNIT_BLIT_VALID(plain)&&RD16(&(c)->bd,0)==(pose_key))
// The composed rows moved to another x & 15: each row's light and dark longs hold a 16-bit
// word shifted by 16 - (x & 15) (1..16), so the word stays whole within the long and the new
// shift is the old one slid by d = old x & 15 - new x & 15, left or right. ~90 cycles a row
// (25 rows: ~2.3k) against 9,972 for composing them again.
static void __attribute__((noinline)) unit_blit_slide(u8 *row,u16 n,s16 d)
{
#ifdef __m68k__
    register u8 *a0 asm("%a0")=row;
    register u16 d0 asm("%d0")=(u16)(n-1);
    register s16 d1 asm("%d1")=d;
    asm volatile(
        "\ttst.w\t%%d1\n"
        "\tjbmi\t3f\n"
        "1:\tmove.l\t(%%a0),%%d2\n\tlsl.l\t%%d1,%%d2\n\tmove.l\t%%d2,(%%a0)+\n"
        "\tmove.l\t(%%a0),%%d2\n\tlsl.l\t%%d1,%%d2\n\tmove.l\t%%d2,(%%a0)+\n"
        "\taddq.l\t#2,%%a0\n"                       /* the row's mask word stays */
        "\tdbra\t%%d0,1b\n"
        "\tjbra\t5f\n"
        "3:\tneg.w\t%%d1\n"
        "4:\tmove.l\t(%%a0),%%d2\n\tlsr.l\t%%d1,%%d2\n\tmove.l\t%%d2,(%%a0)+\n"
        "\tmove.l\t(%%a0),%%d2\n\tlsr.l\t%%d1,%%d2\n\tmove.l\t%%d2,(%%a0)+\n"
        "\taddq.l\t#2,%%a0\n"
        "\tdbra\t%%d0,4b\n"
        "5:\n"
        : "+a"(a0), "+d"(d0), "+d"(d1) : : "d2", "memory", "cc");
#else
    for(;n;n--,row+=10){              // (WR32 reads its value twice off the 68000)
        u32 l=RD32(row,0),k=RD32(row,2);
        WR32(row,0,d>0?l<<d:l>>-d);WR32(row,2,d>0?k<<d:k>>-d);
    }
#endif
}
static u8 __attribute__((noinline)) unit_blit_covered(s16 x,s16 y,const u8 *g,Cover *c,u16 pose_key,u8 plain)
{
    u16 r,first,last,shift=(u16)(16-(x&15));u8 *row,*dl,*dd,changed=0;
    if(!c||(u16)x>=RT_PBYTES*8-16)return 0;
    if(!UNIT_BLIT_FRESH(c,x,pose_key,plain)){
        c->bvalid=0;first=0;last=UNIT_SH;
        // One transparent endpoint is enough to fit25 rows. Avoid a full trim
        // scan; oversized poses retain the ordinary compositor.
        if(RD16(g,0)==0&&RD16(g,UNIT_SH)==0&&RD16(g,2*UNIT_SH)==65535U)first=1;
        else if(RD16(g,UNIT_SH-1)==0&&RD16(g,2*UNIT_SH-1)==0&&RD16(g,3*UNIT_SH-1)==65535U)last--;
        else return 0;
        row=(u8 *)c->bc+1;                 // bc starts at an odd byte in Cover
        {
            // Composing the rows IS what a cache miss costs: 9,972 cycles for 25
            // rows, 399 a row, against 2,539 for the whole blit that reuses them.
            // Every row paid for four indexed reads off `g`, the inner mask read
            // twice, and the `plain` test -- none of which varies with the row.
            // One walking pointer and constant word offsets, not four pointers:
            // the 68000 has eight address registers and four live across the row
            // spilled the rest (performance KB: pointers instead of indexing,
            // hoist what is read again, not what is walked).
            // `g` is a big-endian plane record, so it is walked as bytes and read
            // through RD16, which is a byte pair on the PC and a word on the 68000:
            // casting it to `const u16 *` builds fine and is wrong off the 68000.
            const u8 *gp=g+2*first; const u16 *cmr=c->cm+first;
            // `plain` keeps the frame's INNER body instead of its opaque mask,
            // inverted: one source and one xor instead of a branch a row.
            u16 moff=plain?3*UNIT_SH:2*UNIT_SH,inv=plain?(u16)0xFFFF:(u16)0;
            u16 r0=c->r0,r1=c->r1;
            for(r=first;r<last;r++,row+=10,gp+=2,cmr++){
                u16 k=r>=r0&&r<=r1?(u16)(*cmr&RD16(gp,3*UNIT_SH)):0;
                WR32(row,0,(u32)(u16)(RD16(gp,0)&~k)<<shift);
                WR32(row,2,(u32)(u16)(RD16(gp,UNIT_SH)&~k)<<shift);
                WR16(row,4,(u16)~((u16)(RD16(gp,moff)^inv)|(r>=UNIT_FOOT?k:0)));
            }
        }
        c->bx=x&15;WR16(&c->bd,0,pose_key);
        c->b0=(u8)first;c->b1=(u8)last;c->bvalid=UNIT_BLIT_VALID(plain);
        changed=1;
    } else if(c->bx!=(x&15)){
        unit_blit_slide((u8 *)c->bc+1,(u16)(c->b1-c->b0),(s16)c->bx-(s16)(x&15));
        c->bx=x&15;
    }
    first=c->b0;last=c->b1;
    if(y+(s16)first<0)first=(u16)-y;
    if(y+(s16)last>RT_DRAW_ROWS)last=(u16)(RT_DRAW_ROWS-y);
    if(first>=last||y>=RT_DRAW_ROWS)return (u8)(1+changed);
    row=(u8 *)c->bc+1+10*(first-c->b0);
    dl=(u8 *)rt_light+(u16)(y+first)*RT_PBYTES+2*(x>>4);
    dd=(u8 *)rt_dark+(u16)(y+first)*RT_PBYTES+2*(x>>4);
#define HUMAN_ROW() do {u32 keep=~((u32)RD16(row,4)<<shift); \
    WR32(dl,0,(RD32(dl,0)&keep)|RD32(row,0)); \
    WR32(dd,0,(RD32(dd,0)&keep)|RD32(row,2)); \
    row+=10;dl+=RT_PBYTES;dd+=RT_PBYTES;} while(0)
    if((last-first)&1)HUMAN_ROW();
    for(r=(u16)((last-first)>>1);r;r--){HUMAN_ROW();HUMAN_ROW();}
#undef HUMAN_ROW
    return (u8)(1+changed);
}
