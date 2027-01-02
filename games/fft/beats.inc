// Beats: a scripted scene step (actors, a dialogue or a silent hold), shared by the battle
// engine's map scenes (opening.inc) and the scene player (campaign/scene.c). The includer
// provides st.open_*, W->dialog*/feet*/cover/status, cover(), actor_frame(), ui_text().
// BEATS_PICTURE (the scene player): beats over a picture with depth (vbuf, CHAPEL_*), panned;
// otherwise over the battle map, its camera and its cover masks.
#ifdef BEATS_PICTURE                    // (BEATS_AT_ONCE, scene.c's: a turn's or a cut's people all enter on one frame)
#define ON_PICTURE 1
#define PIC_VPAN st.open_vpan
#else
#define ON_PICTURE 0
#define BEATS_AT_ONCE 0
#define PIC_VPAN 0
#endif
#ifndef BEAT_N
#define BEAT_N(b) ((b)[1] & 15)         // a beat's actors (scene.c: its high nibble is a pan)
#endif
static const u8 *opening_beat(void)
{
    return opening_story + RD16(opening_story + 2, st.open_beat);
}

static const char *opening_speaker(void)
{
    const u8 *b = opening_beat();
    return (const char *)(b + 4 + BEAT_N(b) * 8);
}

static const char *opening_text(void)
{
    const char *s = opening_speaker();
    while (*s++) ;
    return s + st.open_offset;
}

static void opening_dialog_reset(void)
{
    st.open_reveal=0;st.open_offset=0;st.open_clock=0;W->dialog_key=0xFFFF;
}

static u8 opening_find(u8 event)
{
    u8 i;
    for(i=0;i<OPENING_BEATS;i++){
        st.open_beat=i;
        if(opening_beat()[0]==event){opening_dialog_reset();return 1;}
    }
    return 0;
}

// A known speaker's portrait (ffcp, tools/common_portraits.py: names, then 32x29 portraits),
// at the bottom left of the dialogue; pgfx is the includer's (RT_NULL: none). 0xFF: none.
#define DLG_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#include "dialogue_box.inc"
static u8 opening_face(const char *name)
{
    const u8 *p;u8 n;
    if(!pgfx||!*name)return 0xFF;
    for(p=pgfx+7,n=pgfx[6];n;n--){
        const char *a=(const char *)p+1,*b=name;
        while(*a&&*a==*b)a++,b++;
        if(!*a&&!*b)return p[0];
        p++;while(*p++);               // the next entry: its portrait, its name
    }
    return 0xFF;
}
static void opening_face_draw(u8 face,s16 x)   // x: its frame's left, beside the box
{dlg_face(pgfx+RD16(pgfx,2)+(u16)face*348,x,st.open_top?0:RT_H-31,st.open_white);}
// The box at the top or the bottom of the screen: one key toggles it in every dialogue (the
// user, 2026-12-20), for a speaker the box would hide; the face to face frames its camps in
// the band the box leaves (mapbeats.inc).
#define DLG_TOP_KEY K_MODE

// Fit words with the actual canonical glyph advances; six lines maximum, with
// a continuation page instead of truncation. The box has no spare bottom rows.
static void opening_layout(void)
{
    ZB(23);
    const char *s=opening_text();u16 at=0;u8 row=0,maxw=0,limit;
    W->dialog_face=opening_face(opening_speaker());
    limit=W->dialog_face==0xFF?146:146-DLG_FACE_W-2;
    memset(W->dialog,0,sizeof W->dialog);W->dialog_total=0;W->dialog_drawn=0xFFFF;W->dialog_part=0;
    while(s[at] && row<6){
        u16 start=at,last=at;u8 width=0,col=0,lastcol=0,lastwidth=0;
        while(s[at] && s[at]!='\n' && col<47){
            u8 ch=(u8)s[at],adv=UI_SHARED(ADV)[ch>=32&&ch<=126?ch-32:'?'-32];
            if(width+adv>limit)break;
            if(ch==' '){last=at;lastcol=col;lastwidth=width;}
            width+=adv;at++;col++;
        }
        if(s[at] && s[at]!='\n' && last>start){at=last;col=lastcol;width=lastwidth;}
        memcpy(W->dialog[row],s+start,col);W->dialog_total+=col;
        if(width>maxw)maxw=width;
        if(s[at]=='\n')at++;              // (a choice's two answers: a row each)
        else while(s[at]==' ')at++;
        row++;
    }
    W->dialog_n=row;W->dialog_w=maxw+8;W->dialog_h=6+7*row;
    W->dialog_next=(u8)at;W->dialog_key=st.open_beat;W->dialog_white=st.open_white;
#if !defined(__m68k__) && defined(TILOG_H)
    // the Scene Studio's TI timeline (studio/scenes.py): when each line opens, PC only
    tilog("dlg %u %u %s|%s",(unsigned)rt_frame,(unsigned)st.open_beat,opening_speaker(),s);
#endif
    ZE(23);
}

#ifdef BEATS_PICTURE
// A glide's share of the way for this frame, `left` frames before its end: the frames that move are
// spread over the whole beat (0.8 px a frame: every truncated share was 0 at first, and a walker
// stood still 4 frames at the start of each beat). Never there before the last frame: he walks until then.
static s16 glide_step(s16 d,u16 left)
{
    static const u8 spread[8]={4,0,6,2,5,1,7,3};
    u16 a=d<0?-d:d,s=((a<<3)+spread[st.tick&7]*left)/(left<<3);
    if(s>=a)s=a?a-1:0;
    return d<0?-(s16)s:(s16)s;
}
#endif

static void opening_positions(void)
{
    const u8 *b=opening_beat(),*a=b+4;u8 i,enter=0;
    if(BEAT_N(b)&&(a[0]&15)==12){
        // the placement extractor's beats (every actor gfx 12) reuse a slot once its actor
        // has left: a slot this beat does not hold is forgotten, its next actor placed at once
        u16 here=0x8000;
        for(i=0;i<BEAT_N(b);i++)here|=(u16)(1U<<(a[i*8]>>4));
        st.open_seen&=here;
    }
    for(i=0;i<BEAT_N(b);i++,a+=8){
        u8 slot=a[0]>>4,gfx=a[0]&15;
        s16 x=(s16)RD16(a+2,0),y=(s16)RD16(a+4,0);
        if(!(st.open_seen&(1U<<slot))){
            // one placement-extractor actor enters a frame: a new actor always decodes its
            // pose (actors.inc), and 035's seven at once cost 522k cycles; the others wait
            // unseen, so undrawn (scene.c), a frame each
            if(gfx==12&&!BEATS_AT_ONCE&&enter++)continue;
            W->actor_key[slot]=0xFFFF; // a scripted role never borrows a battle actor's body
            W->feet[slot].x=x;W->feet[slot].y=y;
            // the chapel's people walk in along its platform: from the upper left in view 1
            if(ON_PICTURE&&gfx<9){W->feet[slot].x-=40;W->feet[slot].y-=20;}
            if(!ON_PICTURE&&gfx==11)W->feet[slot].x-=64;
            st.open_seen|=(u16)(1U<<slot);W->cover[slot].rot=255;
        }
        if(!ON_PICTURE && b[3] && !(st.open_seen&0x8000) && (gfx==1||gfx==9)){
            W->feet[slot].x=x-64;W->feet[slot].y=y;
        }
        W->feet_k[slot]=W->feet[slot].x!=x||W->feet[slot].y!=y;
        if(gfx==12){
            // a glide (the scene placement extractor): a straight line over the beat's hold,
            // the distance left over the frames left, landing on its last frame; a beat
            // without a hold (a line) places at once
            s16 left=(s16)b[2]-(s16)st.open_clock+1;
            if(left<=1){W->feet[slot].x=x;W->feet[slot].y=y;}
#ifdef BEATS_PICTURE
            else{W->feet[slot].x+=glide_step(x-W->feet[slot].x,left);W->feet[slot].y+=glide_step(y-W->feet[slot].y,left);}
#else
            else{W->feet[slot].x+=(x-W->feet[slot].x)/left;W->feet[slot].y+=(y-W->feet[slot].y)/left;}
#endif
            continue;
        }
        if(W->feet[slot].x!=x)W->feet[slot].x+=x>W->feet[slot].x?1:-1;
        if(W->feet[slot].y!=y)W->feet[slot].y+=y>W->feet[slot].y?1:-1;
    }
    if(!ON_PICTURE&&b[3])st.open_seen|=0x8000;
#ifdef BEATS_PICTURE
    // A silent beat's bit 7: the window's rows spread over its hold, one at a time, instead of
    // 8 every 4 ticks (the chapel's opening: the PS1's camera coming down from the vault)
    if(ON_PICTURE&&PIC_TALL&&b[2]&&(b[0]&0x80)){
        s16 far=beat_vpan(b)-st.open_vpan,k=far<0?-far:far,left=(s16)b[2]-(s16)st.open_clock;
        if(k&&(left<=k||!((u16)left%(u16)((u16)left/(u16)k))))st.open_vpan+=far<0?-1:1;
    }else
#endif
    if(ON_PICTURE && !(st.tick&3)){
        // A partial final step must land on the target, not oscillate around it.
        // A tall picture (scene.c pan_jump): across the multiples of 8, down its beat_vpan.
        u8 to=b[3];
#ifdef BEATS_PICTURE
        if(PIC_TALL){
            s16 v=beat_vpan(b);
            if(st.open_vpan<v)st.open_vpan+=8;else if(st.open_vpan>v)st.open_vpan-=8;
            to&=~7;
        }
#endif
        if(st.open_pan<to)st.open_pan=to-st.open_pan>8?st.open_pan+8:to;
        else if(st.open_pan>to)st.open_pan=st.open_pan-to>8?st.open_pan-8:to;
    }
}

static u8 opening_tactical_cover;        // what stands in front leaves the body's white shape, as in the battle
// Face to face (mapbeats.inc): 1 draws only left of the split line, 2 only right of it
static u8 opening_clip;
static u8 opening_fade;                  // an enemy leaving the field: 1 to 4 quarters of it shown through
#include "f2f_copy.inc"                  // the split copy and the units' cut, 68000 asm
static void opening_actor(u8 gfx,u8 slot,s16 x,s16 y,u8 face,u16 logical)
{
    u8 pose=W->feet_k[slot]?walk_seq[st.tick&15]:0;
    const u8 *g=actor_frame(W->feet_k[slot]&&gfx<11&&!(!ON_PICTURE&&opening_beat()[3])?(u16)(gfx*44+(face&1?5:0)+pose+(face&2?22:0)):logical,slot);
    RtSprite sp;u16 l[UNIT_SH],d[UNIT_SH],m[UNIT_SH];u8 r;
    Cover *c=&W->cover[slot<NUNIT?slot:0];u8 depth=face>>2;
    // Cached per-byte depth sampling, the tactical cover algorithm at stride 20.
    // Six actors x 26 x 16 per-pixel tests cost ~0.9M cycles in the first version.
    if(c->x!=x||c->y!=y||c->depth!=depth||c->rot!=(ON_PICTURE?42:43)){
#ifdef BEATS_PICTURE
        s16 bx=(x-8)>>3,shift=(x-8)&7;
#endif
#ifndef BEATS_PICTURE
        cover(c->cm,x,y,depth);
#else
        {   // a row pointer stepped by the stride, the three bytes' columns checked once,
            // the 24 bits gathered in 16: 30k cycles an actor were 8 at a cut (00f: 471k)
            u16 stride=CHAPEL_STRIDE,plane=CHAPEL_PLANE,rows=CHAPEL_ROWS;
            s16 sy=y-UNIT_FOOT;u8 ok=0,j;
            const u8 *row=vbuf+2*plane+(s32)sy*stride+bx;
            for(j=0;j<3;j++)if((u16)(bx+j)<stride)ok|=(u8)(1<<j);
#ifdef __m68k__
            if(ok==7&&(u16)sy<rows&&(u16)(sy+UNIT_SH-1)<rows){
                // every row and byte inside the picture (the usual case): per byte, the
                // depth of each of the two layers against the actor's, its mask or'ed in;
                // the 24 bits shifted right by 8 - shift into the row's word
                const u8 *p0=row,*p1=row+2*(u32)plane;u16 *o=c->cm;
                u32 pl=plane,st_=stride;u16 n=UNIT_SH-1,rsh=(u16)(8-shift);u8 dp=depth;
                asm volatile(
                    "0:\tmoveq\t#0,%%d0\n"
                    "\tmove.b\t(%0),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t1f\n\tor.b\t0(%0,%4.l),%%d0\n"
                    "1:\tmove.b\t(%1),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t2f\n\tor.b\t0(%1,%4.l),%%d0\n"
                    "2:\tlsl.w\t#8,%%d0\n"
                    "\tmove.b\t1(%0),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t3f\n\tor.b\t1(%0,%4.l),%%d0\n"
                    "3:\tmove.b\t1(%1),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t4f\n\tor.b\t1(%1,%4.l),%%d0\n"
                    "4:\tlsl.l\t#8,%%d0\n"
                    "\tmove.b\t2(%0),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t5f\n\tor.b\t2(%0,%4.l),%%d0\n"
                    "5:\tmove.b\t2(%1),%%d1\n\tcmp.b\t%6,%%d1\n\tbls.s\t6f\n\tor.b\t2(%1,%4.l),%%d0\n"
                    "6:\tlsr.l\t%7,%%d0\n\tmove.w\t%%d0,(%2)+\n"
                    "\tadda.l\t%5,%0\n\tadda.l\t%5,%1\n\tdbra\t%3,0b\n"
                    : "+a"(p0), "+a"(p1), "+a"(o), "+d"(n)
                    : "d"(pl), "a"(st_), "d"(dp), "d"(rsh)
                    : "d0", "d1", "cc", "memory");
            } else
#endif
            for(r=0;r<UNIT_SH;r++,sy++,row+=stride){
                u8 v[3];
                for(j=0;j<3;j++){
                    u8 bit=0;
                    if((ok>>j&1)&&(u16)sy<rows){
                        const u8 *q=row+j;
                        if(q[0]>depth)bit=q[plane];
                        if(q[2*plane]>depth)bit|=q[3*plane];
                    }
                    v[j]=bit;
                }
                c->cm[r]=(u16)((u16)(v[0]<<8|v[1])<<shift|v[2]>>(8-shift));
            }
        }
#endif
        c->x=x;c->y=y;c->depth=depth;c->rot=ON_PICTURE?42:43;
    }
    for(r=0;r<UNIT_SH;r++){
        // The rear abduction is a staged foreground shot: the static battle
        // mesh lacks the original event's moving/hidden parts. Preserve the
        // tactical terrain shader in battle and the chapel's own cover here.
#if ON_PICTURE
        // What stands in front leaves the body's white shape. An actor of a stage with bit 0 of its
        // depth byte is hidden whole, as on the PS1 (02A: Wiegraf leaves behind the pillar); at the
        // feet, only by what hides the legs too: the floor in front is no cover.
        u8 hide=gfx==12&&face&1;
        u16 covered=c->cm[r]&(hide?r>UNIT_FOOT-5?c->cm[UNIT_FOOT-5]:0xFFFF:RD16(g,3*UNIT_SH+r));
        l[r]=RD16(g,r)&~covered;d[r]=RD16(g,UNIT_SH+r)&~covered;m[r]=RD16(g,2*UNIT_SH+r)|(hide?covered:0);
#else
        static const u16 thins[5][2]={{0,0},{0xAAAA,0},{0xAAAA,0x5555},{0xFFFF,0x5555},{0xFFFF,0xFFFF}};
        u16 thin=thins[opening_fade][r&1],covered=(opening_tactical_cover?c->cm[r]&RD16(g,3*UNIT_SH+r):0)|thin;
        l[r]=RD16(g,r)&~covered;d[r]=RD16(g,UNIT_SH+r)&~covered;m[r]=RD16(g,2*UNIT_SH+r)|thin;
#endif
    }
    if(opening_clip){
        // the split line (x 87 at the top of the screen, 14 px of tilt over 99 rows): the
        // sprite's columns past it shown through (mask 1 = the background kept)
        s16 x0=x-8-(ON_PICTURE?st.open_pan:st.camx),y0=y-UNIT_FOOT-(ON_PICTURE?PIC_VPAN:st.camy),sy=y0>0?y0:0,lx=87-(s16)(14*sy/99);
        if(!(opening_clip==1?x0+16<=72:x0>=89))   // (wholly on the other side: map_render)
            f2f_clip(l,d,m,UNIT_SH,opening_clip==1?lx-1-x0:lx+2-x0,(s16)(14*sy%99),y0<0?-y0:0,opening_clip==1?0:0xFFFF);
    }
    sp.w=16;sp.h=UNIT_SH;sp.light=l;sp.dark=d;sp.mask=m;draw_sprite(x-8-(ON_PICTURE?st.open_pan:st.camx),y-UNIT_FOOT-(ON_PICTURE?PIC_VPAN:st.camy),&sp);
}

static void opening_copy_rect(s16 x,s16 y,u8 w,u8 h)
{
    u8 a=(u8)(x>>3),b=(u8)((x+w-1)>>3),r;
    u8 left=(u8)(0xFF>>(x&7)),right=(u8)(0xFF<<(7-((x+w-1)&7)));
    for(r=0;r<h;r++){
        u16 at=(u16)((y+r)*RT_PBYTES);u8 p;
        for(p=0;p<2;p++){
            u8 *dst=(u8*)(p?rt_dark:rt_light)+at;const u8 *src=(const u8*)W->status[p]+at;
            if(a==b){u8 mask=left&right;dst[a]=(dst[a]&~mask)|(src[a]&mask);}
            else{dst[a]=(dst[a]&~left)|(src[a]&left);dst[b]=(dst[b]&~right)|(src[b]&right);if(b>a+1)memcpy(dst+a+1,src+a+1,b-a-1);}
        }
    }
}

static void opening_dialog_draw(void)
{
    u8 row,col;u16 n=0;u8 w=W->dialog_w,h=W->dialog_h;
    // with a portrait, the frame and the box are centred together
    s16 x=W->dialog_face==0xFF?(RT_W-w)>>1:DLG_FACE_W+2+((RT_W-DLG_FACE_W-2-w)>>1),y=st.open_top?0:RT_H-h;
    const char *name=opening_speaker();s16 nw=8;
    void *saved_l=rt_light,*saved_d=rt_dark;
    u8 cold=W->dialog_drawn==0xFFFF;
    u16 visible=st.open_reveal,from=cold?0:W->dialog_drawn;
    if(visible>from+8)visible=from+8;
    rt_light=W->status[0];rt_dark=W->status[1];
    for(col=0;name[col];col++)nw+=UI_SHARED(ADV)[(u8)name[col]-32];
    if(nw>156)nw=156;
    if(cold){
        dlg_frame(x,y,w,h,st.open_white);
        // the name tab above the box, or under it when the box is at the top (the user,
        // 2026-12-20: the screen's top rows kept for the scene), its open side on the box
        if(*name&&!st.open_top)dlg_name(x,(s16)(y-11),(u8)nw,name,st.open_white);   // (anonymous: no name box)
        if(*name&&st.open_top){dlg_name(x,(s16)(y+h-1),(u8)nw,name,st.open_white);draw_rect(x,y+h+9,(u8)nw,1,st.open_white?C_BLACK:C_WHITE);}
    }
    // the text not yet revealed is drawn ahead, dimmed, half a row a frame (dialog_part counts
    // half rows: a whole row in one frame cost up to 121k cycles, a box opening 237k)
    if(cold||W->dialog_drawn!=st.open_reveal||W->dialog_part<2*W->dialog_n){
        for(row=0;row<W->dialog_n;row++){
            s16 sx=x+4;char ch[2]={0,0};
            u8 hcut=row==(W->dialog_part>>1)?(u8)((strlen(W->dialog[row])+1)>>1):0;
            for(col=0;W->dialog[row][col];col++,n++){
                ch[0]=W->dialog[row][col];
                if((hcut&&(col<hcut)!=(W->dialog_part&1))||(W->dialog_drawn!=0xFFFF&&n>=W->dialog_drawn&&n<visible+3)){
                    u8 color=n<visible?(st.open_white?C_BLACK:C_WHITE):n<visible+3?(st.open_white?C_DGRAY:C_LGRAY):(st.open_white?C_LGRAY:C_DGRAY);
                    ui_text(sx,y+4+row*7,ch,color,156);
                }
                sx+=UI_SHARED(ADV)[(u8)ch[0]-32];
            }
        }
        if(W->dialog_part<2*W->dialog_n)W->dialog_part++;
        W->dialog_drawn=visible;
    }
    rt_light=saved_l;rt_dark=saved_d;
    // Only the fitted window rectangle is copied, not a second whole screen.
    opening_copy_rect(x,y,w,h);
    if(*name)opening_copy_rect(x,st.open_top?y+h:y-11,(u8)nw,st.open_top?10:11);
    if(W->dialog_face!=0xFF)opening_face_draw(W->dialog_face,x-DLG_FACE_W-2);
#ifndef OPENING_DECISION
#define OPENING_DECISION 0
#endif
    if(!OPENING_DECISION&&st.open_reveal>=W->dialog_total)dlg_continue(x+w-5,st.open_top?y+h-4:96,st.tick,st.open_white);
}
