#define BODY_BLIT_CODE
#include "body_blit.h"
// Wide monster bodies (monster_body.h), drawn in 16-column strips straight from the
// archive. Same rules as the human sprite: covered interior white, covered shadow
// transparent, the depth-1 water crop with its light edge, the hit flash.
// The bank that draws this job, or none: a chapter's families may need two.
static const u8 *monster_body_of(u8 job)
{
    u8 b;
    for(b=0;b<MB_BANKS;b++)
        if(body_gfx[b]&&monster_body_box(body_gfx[b],job)!=RT_NULL)return body_gfx[b];
    return RT_NULL;
}
static u8 monster_body_active(u8 i)
{
    return (u8)(!DC_OBJ(st.unit[i].dc)&&monster_body_of(st.unit[i].job)!=RT_NULL);
}
// The technique's row in ffme. The Grenade's and the Explosive's Small Bomb (0xE1, 0xE2), the only
// monster abilities numbered below the block, are the Bomb's (0x114): same gesture, same effect.
static u16 monster_ability(void)
{
    return (u16)(st.abil<MB_ABILITY0?MB_SMALL_BOMB:st.abil-MB_ABILITY0);
}
// The technique unit i is performing has its own gesture: its row in ffme, or null.
static const u8 *monster_gesture(void)
{
    const u8 *b=body_gfx[MB_BANKS];u16 k=monster_ability();
    return b&&st.abil!=NO_ABIL&&k<MB_ABILITIES&&b[8+k]?b+MG_ROWS+MG_ROW*(b[8+k]-1):RT_NULL;
}
// The attacker's gesture begins (attack_step, MOD_BODY op 250): its length each way, and the
// tick the action waits for. Without ffme nothing waits: the old eleven ticks.
static u8 monster_body_start(u8 i)
{
    const u8 *b=body_gfx[MB_BANKS],*bank=monster_body_of(st.unit[i].job),*g;u8 f;u16 k=monster_ability();
    if(!b||!bank||st.abil==ABIL_DEFEND)return 0;
    W->body_who=(u8)(i+1);
    g=monster_gesture();
    if(g){W->body_ticks[0]=g[3];W->body_ticks[1]=g[7];f=g[8];goto strikes;}
    f=st.unit[i].job;
    g=bank+MB_ANIM(RD16(bank,2),MB_ANIMS*bank[8+f-MB_JOB0]+2*MB_ATTACK);
    W->body_ticks[0]=g[3];W->body_ticks[1]=g[7];
    for(f=(u8)(f-MB_JOB0),i=0;f>=3;f=(u8)(f-3))i++;     // three jobs a family
    f=b[(st.abil==NO_ABIL?MG_LANDS:MG_STRIKES)+i];
strikes:                                 // its effect begins during the gesture, as the original's
    W->body_need=W->gest_wrap=f;
    if(st.abil!=NO_ABIL&&k<MB_ABILITIES&&b[MG_BEGINS+k])W->body_need=b[MG_BEGINS+k];
    return 1;
}
// The gesture still playing for unit i on this facing: 1, and its picture is the attacker's.
static u8 monster_body_acts(u8 i,u8 back)
{
    return (u8)(st.mode==M_ACT&&i==st.atk&&W->body_who==i+1&&st.act_t>=ACT_WIND&&
                st.unit[i].hp&&W->body_t<W->body_ticks[back]);
}
// The current frame: Dead, hurt, the attacker's blow, the walker, otherwise the idle loop,
// staggered per unit like the human idle.
static const u8 *monster_body_pose(const u8 *bank,u8 rot,u8 i)
{
    u8 dir=unit_direction(rot,i),pose=unit_pose(i),anim=MB_IDLE,hold=0;
    u16 t=st.end==END_VICTORY?0:(u16)(st.tick+11*i);           // won: it stops too (fft.c unit_frame)
    if(pose==P_KO)anim=MB_DEAD;
    else if(pose==P_HIT)anim=MB_HURT;
    else if(monster_body_acts(i,(u8)(dir&1))){anim=MB_ATTACK;hold=1;t=W->body_t;}
    else if(st.mode==M_ACT&&W->body_who==i+1){}          // it is over: idle until the action ends
    else if(pose==P_WIND||pose==P_BLOW||pose==P_THROW){
        anim=MB_ATTACK;hold=1;t=st.mode==M_ACT&&i==st.atk?(u16)(st.act_t-ACT_WIND):0;
    }else if(st.mode==M_WALK&&i==st.sel)anim=MB_WALK;
    return monster_body_frame(bank,st.unit[i].job,(u8)(2*anim+(dir&1)),t,hold);
}
// Every byte mirrored: one read a byte (two nibble reads and three shifts cost 367 cycles a word).
#define R2(n) (n),(n)+128,(n)+64,(n)+192
#define R4(n) R2(n),R2((n)+32),R2((n)+16),R2((n)+48)
#define R6(n) R4(n),R4((n)+8),R4((n)+4),R4((n)+12)
static const u8 rev_byte[256]={R6(0),R6(2),R6(1),R6(3)};
#undef R2
#undef R4
#undef R6
// One 16-column word, mirrored: p is the row inside a plane's strip block (2 bytes, word aligned).
#define body_mirrored(p) ((u16)(rev_byte[(p)[1]]<<8|rev_byte[(p)[0]]))
#define body_word(p,mirror) ((mirror)?body_mirrored(p):(u16)((p)[0]<<8|(p)[1]))
// n rows of one plane's strip, native words, mirrored or not: 22 cycles a row, 62 mirrored.
static void __attribute__((noinline)) body_strip(u16 *o,const u8 *p,u16 n,u8 mirror)
{
#ifdef __m68k__
    register u16 *a1 asm("%a1")=o;
    register const u8 *a0 asm("%a0")=p;
    register u16 d2 asm("%d2")=(u16)(n-1);
    if(!mirror){
        asm volatile("1:\tmove.w\t(%%a0)+,(%%a1)+\n\tdbra\t%%d2,1b\n"
            : "+a"(a0), "+a"(a1), "+d"(d2) : : "memory", "cc");
    }else{
        register const u8 *a2 asm("%a2")=rev_byte;
        asm volatile(
            "\tmoveq\t#0,%%d0\n\tmoveq\t#0,%%d1\n"
            "1:\tmove.b\t(%%a0)+,%%d0\n\tmove.b\t(%%a0)+,%%d1\n"
            "\tmove.b\t(%%a2,%%d1.w),(%%a1)+\n\tmove.b\t(%%a2,%%d0.w),(%%a1)+\n"
            "\tdbra\t%%d2,1b\n"
            : "+a"(a0), "+a"(a1), "+d"(d2) : "a"(a2) : "d0", "d1", "memory", "cc");
    }
#else
    for(;n;n--,p+=2)*o++=body_word(p,mirror);
#endif
}
// The depth planes of the current view, read once per body: in a chapter SC_H is a
// runtime value, so VDEPTH and DEPTH_STRIDE each cost a multiply every time they are named.
typedef struct { const u8 *base; u16 stride, h; } BodyDepth;
#ifdef FFT_VIEW_SPLIT
#define BODY_BASE vbuf
#define BODY_ROW(v,y,t_,x0_,w_) do{const DepthRow *r_=(const DepthRow *)(v)->base+(y); \
    t_=(v)->base+r_->off;x0_=r_->x0;w_=r_->w;}while(0)
#else
#define BODY_BASE VDEPTH
#define BODY_ROW(v,y,t_,x0_,w_) do{t_=(v)->base+(u16)((y)*SC_BYTES);x0_=0;w_=SC_BYTES;}while(0)
#endif
// The cover bytes of one body row, every strip at once: one row lookup instead of one per
// strip. Measured: a lookup per strip and per row cost 43% of a13-body frame.
static void body_cover_row(const BodyDepth *v,s16 y,s16 b0,u8 depth,u8 nb,u8 *out)
{
    const u8 *t,*t1,*t2,*t3;u16 x0,w;u8 j,c;
    if((u16)y>=v->h){for(j=0;j<nb;j++)out[j]=0;return;}
    BODY_ROW(v,y,t,x0,w);
    t+=b0;t1=t+v->stride;t2=t1+v->stride;t3=t2+v->stride;   // the four planes walked, not indexed
    for(j=0;j<nb;j++,t++,t1++,t2++,t3++,b0++){
        c=0;
        if((u16)(b0-x0)<w){
            if(*t>depth)c=*t1;
            if(*t2>depth)c|=*t3;
        }
        out[j]=c;
    }
}
// A slot goes to the first unit that asks for one and stays with it; the claimed ones
// come first, so finding a free slot means this unit owns none.
static BodyShift *body_shift_slot(u8 i)
{
    u8 k,me=(u8)(i+1);BodyShift *b=W->bshift;
    for(k=0;k<W->bshift_n;k++,b++){
        if(b->owner==me)return b;
        if(!b->owner){b->owner=me;return b;}   // Work is zeroed, so its picture is null
    }
    return RT_NULL;
}
// A picture and where it stands: the bank's own feet, or a gesture's (which may leave the
// ground, and whose picture may be unpacked: never kept shifted, and no family box, e).
typedef struct { const u8 *g,*e; s8 ay,ax; } BodyPic;
// The top row of the drawn body relative to the feet (for the markers above it).
static u8 body_picture(s16 sx,s16 sy,u8 rot,u8 i,const Cover *c,const BodyPic *pic)
{
    const u8 *g=pic->g,*e=pic->e;u8 h,wb,ay,mirror,strips,c0,sc,r,rows,wet,flash=unit_flash(i),depth;
    u8 r0[3],r1[3],first=0,last=0;u16 n,bh,l[2*MB_ROWS],d[2*MB_ROWS],m[2*MB_ROWS],kw[3*MB_ROWS];u8 cb[10];
    s16 x,y,wy;RtSprite sp;BodyShift *bshift;u8 bkey;
    h=g[0];wb=g[1];ay=(u8)pic->ay;mirror=(u8)(unit_direction(rot,i)>>1);
    x=sx-(mirror?(s16)(8*wb-pic->ax):(s16)pic->ax);y=sy-ay;
    g+=4;n=(u16)(h*wb);rows=h;strips=(u8)(wb>>1);bh=(u16)(2*h);
    wet=(u8)(c?c->wet:unit_in_water(i));depth=c?c->depth:255;
    if(c&&CLEAR_WHITE(depth))flash=2;             // the clear view's allies: a white body
    wy=sy-UNIT_FOOT+WATER_ROWS;                // the human crop line, from the same feet
    if(wet){if(y>=wy)return ay;if(y+rows>wy)rows=(u8)(wy-y);}
    // Two strips, not mirrored: keep this body composed and shifted to where it stands,
    // and a frame that finds it unmoved blits it on word boundaries without reading the
    // scenery, the picture or ExtGraph's shift again. A 16-column body is already inside
    // the budget thirteen at a time (248,346 cycles against 458,284), so it stays on the
    // ExtGraph path and spares both a slot and the code.
    bshift=(e&&strips<=2&&rows<=MB_SHIFT_ROWS&&
            (u16)x<=(u16)(RT_PBYTES*8-32))?body_shift_slot(i):RT_NULL;
    bkey=(u8)(flash|(u8)(wet<<2)|(u8)(mirror<<3));   // mirrored about its middle, a body keeps its x
    if(bshift&&bshift->g==g&&bshift->x==x&&bshift->y==y&&bshift->d==depth&&
       bshift->rot==rot&&bshift->flags==bkey&&          // the height follows from them
       body_rows_blit(x,y,bshift->row,rows))return ay;
    for(c0=0;c0<3;c0++){r0[c0]=rows;r1[c0]=0;}  // per strip: the rows the scenery really bites
    if(depth!=255){
        static const u8 none[4];             // a gesture: no box, its own rows are read instead
        const u8 *box=e?e:none;
        u8 eh=box[0],ewb=box[1],eay=box[2],eax=box[3],enb=(u8)(ewb+1),f0,f1,kept;
        s16 ebx=(s16)(sx-(mirror?(s16)(8*ewb-eax):(s16)eax)+st.camx),eby=(s16)(sy-eay+st.camy);
        s16 bx=x+st.camx,by=(s16)(y+st.camy),b0=bx>>3,off,into=(s16)(b0-(ebx>>3));
        u8 shift=(u8)(bx&7),nb=(u8)(wb+1);BodyDepth v;
        v.base=BODY_BASE;v.stride=DEPTH_STRIDE;v.h=SC_H;
        // The family's box holds every one of its poses, so what stands in front of it is
        // the same whatever the body is doing: read once per place, and keep those rows'
        // bytes, so a new picture of the same animation reads nothing at all.
        if(!e){f0=1;f1=0;kept=0;first=0;last=rows;}
        else if(c&&c->bvalid&&c->bx==ebx&&c->by==eby&&c->bd==depth&&c->brot==rot){
            f0=c->b0;f1=c->b1;kept=(u8)(c->bvalid==2);
        }else{
            Cover *keep=(Cover *)c;      // W->cover is the unit's own mutable record
            u8 r2,j,any;
            f0=1;f1=0;kept=(u8)(enb<=MB_CACHE_BYTES);
            if(keep)memset(keep->bc,0,sizeof keep->bc);
            for(r2=0;r2<eh;r2++){
                body_cover_row(&v,(s16)(eby+r2),ebx>>3,depth,enb,cb);
                any=0;for(j=0;j<enb;j++)any|=cb[j];
                if(!any)continue;
                if(f0>f1)f0=r2;
                f1=r2;
                if(r2-f0>=MB_CACHE_ROWS||!keep)kept=0;
                else if(kept)memcpy(keep->bc[r2-f0],cb,enb);
            }
            if(keep){keep->bvalid=(u8)(kept?2:1);keep->bx=ebx;keep->by=eby;
                keep->bd=depth;keep->brot=rot;keep->b0=f0;keep->b1=f1;}
        }
        off=(s16)(eay-ay);                   // pose row r is box row r + off
        if(f0<=f1){
            s16 lo=(s16)f0-off,hi=(s16)f1-off+1;
            if(lo<0)lo=0;
            if(hi>(s16)rows)hi=(s16)rows;
            if(lo<hi){first=(u8)lo;last=(u8)hi;}
        }
        {   // the interior plane of each strip, once: the row loop only indexes it
            const u8 *in[3];
            for(c0=0;c0<strips;c0++){
                sc=mirror?(u8)(strips-1-c0):c0;
                in[c0]=g+3*n+sc*bh;
            }
            for(r=first;r<last;r++){         // only these rows are read again below
                const u8 *row;u16 *kwp=kw+r;
                if(kept)row=c->bc[r+off-f0]+into;
                else{body_cover_row(&v,(s16)(by+r),b0,depth,nb,cb);row=cb;}
                for(c0=0;c0<strips;c0++,kwp+=MB_ROWS){
                    u16 k=(u16)((u16)((u16)(row[2*c0]<<8|row[2*c0+1])<<shift)|(u16)(row[2*c0+2]>>(8-shift)));
                    if(k){
                        k&=body_word(in[c0]+2*r,mirror);
                        if(k){if(r<r0[c0])r0[c0]=r;r1[c0]=r;}
                    }
                    *kwp=k;
                }
            }
        }
    }
    sp.w=16;
    for(c0=0;c0<strips;c0++){
        const u8 *pl,*pd,*pm,*pi;u8 top=0,bottom=rows;
        u16 *lp=l+(bshift?(u16)c0*MB_ROWS:0),*dp=d+(bshift?(u16)c0*MB_ROWS:0),
            *mp=m+(bshift?(u16)c0*MB_ROWS:0);
        sc=mirror?(u8)(strips-1-c0):c0;
        pl=g+sc*bh;pd=pl+n;pm=pd+n;pi=pm+n;
        // The planes as they are, then the rows a flash or the scenery changes.
        body_strip(lp,pl,rows,mirror);body_strip(dp,pd,rows,mirror);body_strip(mp,pm,rows,mirror);
        if(flash)for(r=0;r<rows&&r+1<ay;r++){u16 in=body_word(pi+2*r,mirror);
            lp[r]=(u16)((lp[r]&~in)|(flash&1?in:0));dp[r]=(u16)((dp[r]&~in)|(flash==3?in:0));}
        for(r=first;r<last;r++){
            u16 k=kw[c0*MB_ROWS+r];
            if(k){lp[r]&=(u16)~k;dp[r]&=(u16)~k;if(r>=ay||(wet&&r+1==rows))mp[r]|=k;}
        }
        if(wet){lp[rows-1]=(u16)~mp[rows-1];dp[rows-1]=0;}
        if(bshift)continue;                    // kept for the shift below, drawn after it
        sp.h=(u8)(bottom-top);sp.light=lp+top;sp.dark=dp+top;sp.mask=mp+top;
        draw_sprite(x+16*c0,(s16)(y+top),&sp);
    }
    // Both strips composed: shift each row once into the slot, which the next frames
    // blit untouched, and draw it.
    if(bshift){
        u8 sh=(u8)(x&15);
        if(strips<2)for(r=0;r<rows;r++){l[MB_ROWS+r]=d[MB_ROWS+r]=0;m[MB_ROWS+r]=0xFFFF;}
        body_rows_shift(bshift->row,l,d,m,rows,sh);
        bshift->g=g;bshift->x=x;bshift->y=y;bshift->d=depth;bshift->rot=rot;
        bshift->flags=bkey;
        body_rows_blit(x,y,bshift->row,rows);
    }
    return ay;
}
// The slot of the gesture's own clock; a stream is unpacked on the stack for this frame only
// (350 bytes on average: about 12,000 cycles, one unit).
static u8 __attribute__((noinline)) draw_monster_gesture(s16 sx,s16 sy,u8 rot,u8 i,const Cover *c,const u8 *bank,const u8 *row,u8 back)
{
    const u8 *b=body_gfx[MB_BANKS],*seq=row+4*back,*w,*p;u16 raw[2+2*MB_ROWS*6],slots=RD16(b,2),at=RD16(seq,0);
    u8 n=seq[2],t=W->body_t;BodyPic pic;
    p=b+MG_ROWS+MG_ROW*b[6];w=p+2*slots;
    while(--n&&t>=w[at])t=(u8)(t-w[at++]);
    pic.e=RT_NULL;
    pic.ay=(s8)w[slots+at];pic.ax=(s8)w[(u16)(2*slots)+at];
    at=RD16(p,at);
    if(at&1){lzsa1_asm(b+(at&~1U),(u8 *)raw);pic.g=(const u8 *)raw;}
    else pic.g=bank+at;
    return body_picture(sx,sy,rot,i,c,&pic);
}
static u8 draw_monster_body(s16 sx,s16 sy,u8 rot,u8 i,const Cover *c)
{
    const u8 *bank=DC_OBJ(st.unit[i].dc)?RT_NULL:monster_body_of(st.unit[i].job),*row;
    u8 back=(u8)(unit_direction(rot,i)&1);BodyPic pic;
    if(!bank)return 0;
    if(monster_body_acts(i,back)&&unit_pose(i)!=P_HIT&&(row=monster_gesture())!=RT_NULL)
        return draw_monster_gesture(sx,sy,rot,i,c,bank,row,back);
    pic.g=monster_body_pose(bank,rot,i);pic.e=monster_body_box(bank,st.unit[i].job);
    pic.ay=(s8)pic.g[2];pic.ax=(s8)pic.g[3];
    return body_picture(sx,sy,rot,i,c,&pic);
}
