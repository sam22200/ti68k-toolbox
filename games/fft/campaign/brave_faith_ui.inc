// The Brave/Faith notices after the spoils' three pages (result_ui.inc): one page each, in the
// source's order (brave_faith.h), the unit speaking in the campaign's dialogue box -- its
// portrait, its name, its line, and the results' keys (result_keys). The departure is the
// save's: result_keys marks the leavers gone (bf_send_away) as the last page closes.
// The lines are the source's own (EVENT/REQUIRE.OUT through tools/management_data.py), read
// in place from ffmg's roster section after Remove Unit's thirteen entries: per notice twelve
// generic lines (man, woman, monster; the variant is the unit's slot & 3, as the source's
// battle slot & 3), then the story characters' "Name\nline" entries, found by the unit's name.
// Their image is MOD_CONFIG's, cold and small (4.4 KB; MOD_MASTERY's until the recruits' pages
// filled it, 2026-12-23): in MOD_RESULTS they took the largest image, the execution zone, from
// 9.6 to 11.2 KB, and MOD_BEATS from 8.9 to 10.2 KB (measured 2026-12-21); there it stays.
#include "../brave_faith.h"
#include "qshade.inc"
#ifndef FFT_DIALOGUE_BOX_INC
#define DLG_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#include "../dialogue_box.inc"
#endif
#define BF_TEXT_FIRST 13                 // management_data.py WORLD_TEXT's entries come first
#define BF_ROWS 6
#define BF_WIDTH (146 - DLG_FACE_W - 2)  // the text beside the portrait (beats.inc's limit)

static u8 bf_pages(void){u8 k=255;bf_next(&k);return (u8)(255-k);}

static const char *bf_entry(const u8 *p,u8 k){return (const char *)flow_ui+qword(p+2+2*k);}

static const char *bf_text(u8 i,u8 kind)
{
    const Unit *u=&st.unit[i];const u8 *p;u8 n,j,monster=unit_monster(u);
    if(!flow_ui)return "";
    p=flow_ui+qword(flow_ui+4+2*8);      // ffmg section 8: the roster's text
    if(p[0]<BF_TEXT_FIRST+BF_KINDS*12)return "";
    n=(u8)((p[0]-BF_TEXT_FIRST-BF_KINDS*12)>>2);      // story characters, four lines each
    if(!monster) {
        const char *name=unit_name(i);
        for(j=0;j<n;j++) {
            const char *s=bf_entry(p,(u8)(BF_TEXT_FIRST+BF_KINDS*12+kind*n+j)),*a=name;
            while(*a&&*a==*s)a++,s++;
            if(!*a&&*s=='\n')return s+1;
        }
    }
    return bf_entry(p,(u8)(BF_TEXT_FIRST+kind*12+(monster?8:u->female?4:0)+(i&3)));
}

static u8 bf_adv(u8 ch){return UI_SHARED(ADV)[ch>=32&&ch<=126?ch-32:'?'-32];}

// Words fitted with the glyphs' own advances, a source line break kept as one; over the
// shaded battlefield, as the spoils' pages; `dy` moves the box off the middle.
static void bf_box(const char *name,const u8 *face,const char *s,s16 dy)
{
    char rows[BF_ROWS][48];
    u8 n=0,w=0,nw,r;
    s16 x,y;
    qshade();
    while(*s&&n<BF_ROWS) {
        u8 len=0,cut=0,lw=0,cw=0;
        while(s[len]&&s[len]!='\n'&&len<47) {
            u8 a=bf_adv((u8)s[len]);
            if(lw+a>BF_WIDTH)break;
            if(s[len]==' '){cut=len;cw=lw;}
            lw+=a;len++;
        }
        if(s[len]&&s[len]!='\n'&&cut){len=cut;lw=cw;}
        memcpy(rows[n],s,len);rows[n][len]=0;
        if(lw>w)w=lw;
        s+=len;while(*s==' '||*s=='\n')s++;
        n++;
    }
    for(nw=8,r=0;name[r];r++)nw+=bf_adv((u8)name[r]);
    w=(u8)(w+8);if(w<nw)w=nw;
    x=DLG_FACE_W+2+((RT_W-DLG_FACE_W-2-w)>>1);
    y=(s16)(((RT_H-(6+7*n)+11)>>1)+dy);
    dlg_frame(x,y,w,(u8)(6+7*n),0);
    dlg_name(x,(s16)(y-11),nw,name,0);
    for(r=0;r<n;r++)ui_text(x+4,y+4+r*7,rows[r],C_WHITE,156);
    if(face)dlg_face(face,(s16)(x-DLG_FACE_W-2),(s16)(y-11),0);
}
static const u8 *bf_face(u8 i){return identity_portrait(pgfx,pgfx[UI_PORTRAITS+GFX_PORTRAIT(st.unit[i].gfx)]);}
#include "recruit_ui.inc"
// The battle's last picture (the user, 2026-12-31). The source's scripts, once the spoils are read: the dark screen
// off, 60 to 110 frames of the field, then black in 60 frames (the camera climbs with it at Fort Zeakden). Here after
// every victory: the field in its own greys, everyone still (st.tick stays), the view climbs off the map, black.
#define LAST_PAGE 200                    // st.reward_page
#define LAST_HOLD 40                     // st.open_clock: the frames on the field, then the speed, then the fade
#define LAST_FADE 200
// copy_view takes 99 rows above the scene at the very most (one more ran over the plane's end and broke the heap):
// from there bf_notice_draw slides the drawn picture down by st.open_reveal rows.
#define LAST_TOP (RT_H-1)
static u8 last_step(void)
{
    u16 more=1;s16 v;
#ifdef FFT_BAND_LZSA1
    if(RD16(views[st.rot],2))more+=VIEW_HEAD;    // what the view's window cuts above the scene is drawn too
#endif
    if(st.open_clock>=LAST_FADE) {
        if(++st.open_clock<LAST_FADE+12)return 1;
        st.reward_page=3;bf_send_away();return 0;
    }
    if(st.open_clock>14&&input_pressed(K_A|K_ENTER|K_ESC|K_B)){st.camy=-LAST_TOP;st.open_reveal=more;}
    else if(st.open_clock<LAST_HOLD){st.open_clock++;return 1;}
    if(st.open_reveal>=more){st.open_clock=LAST_FADE;return 1;}
    if(st.open_clock<LAST_HOLD+64)st.open_clock++;                // 1/16 px a frame: up to 4 px
    v=(s16)(st.open_clock-LAST_HOLD+st.reward_scroll);st.reward_scroll=(u8)(v&15);
    st.camy-=v>>4;
    if(st.camy<-LAST_TOP){st.open_reveal+=(u16)(-LAST_TOP-st.camy);st.camy=-LAST_TOP;}
    return 1;
}
static void last_slide(u8 *p)
{
    u16 n=(st.open_reveal<RT_H?st.open_reveal:RT_H)*RT_PBYTES;
    memmove(p+n,p,RT_H*RT_PBYTES-n);memset(p,0,n);
}
static void bf_notice_draw(void)
{
    if(st.reward_page==LAST_PAGE) {
        u8 k=st.open_clock>LAST_FADE?(u8)((u8)(st.open_clock-LAST_FADE+3)>>2):0;
        if(st.open_reveal){last_slide(rt_light);last_slide(rt_dark);}
        while(k--)qshade();              // a grey darker each time
        return;
    }
    u8 k=(u8)(st.reward_page-3),i=bf_next(&k);
    if(i==255)recruit_page((u8)(st.reward_page-3-bf_pages()));   // the notices are all read
    else bf_box(unit_name(i&31),bf_face(i&31),bf_text(i&31,(u8)(i>>5)),0);
}

// The results' keys (fft.c update, M_END), cold code kept out of the resident: the spoils'
// three pages (result_ui.inc: [ESC] skips them, [UP]/[DOWN] scroll the items), then a notice
// a page, which [ESC] does not skip, a unit leaving says so, then a question a recruit
// (recruit_ui.inc), then the
// battle's last picture (last_step). 0 once it is black: the leavers are then marked gone
// (bf_send_away), and the save takes them out.
static u8 result_keys(void)
{
    u8 n=bf_pages();
    if(st.reward_page==LAST_PAGE)return last_step();
    if(st.reward_page<3) {
        if(input_pressed(K_ESC)){st.reward_page=3;st.reward_scroll=0;}
        else {
            if(st.open_clock<250)st.open_clock++;
            if(st.reward_page==2) {
                if(input_pressed(K_UP)&&st.reward_scroll)st.reward_scroll--;
                if(input_pressed(K_DOWN)&&st.reward_scroll+4<st.reward_n)st.reward_scroll++;
            }
            if(input_pressed(K_A|K_ENTER)){st.open_clock=0;if(++st.reward_page==3)st.reward_scroll=0;}
            if(st.reward_page<3)return 1;
        }
    } else if((u8)(st.reward_page-3)>=n) {
        if(recruit_keys((u8)(st.reward_page-3-n)))return 1;
        goto last;
    } else if(input_pressed(K_A|K_ENTER))st.reward_page++;
    if((u8)(st.reward_page-3)<n||recruit_next((u8)(st.reward_page-3-n))!=255)return 1;
last:
    st.reward_page=LAST_PAGE;st.open_clock=st.reward_scroll=0;st.open_reveal=0;
    return 1;
}
