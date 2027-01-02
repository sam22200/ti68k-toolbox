// PS1-inspired front end; three independent saves, existing font/glove/neutral Ramza.
// New Game starts a fresh session (ffsave) without choosing a slot; Continue copies the chosen
// slot into the session; Save (ffttitle(3): world map, chapter prompts) copies the session into
// a slot. No other program writes a slot (save.h).
#include "../../../runtime/core/rt.h"
#include "../art.h"
#include "save.h"
#include <stdlib.h>
#include "../base.inc"
#include "flow.h"
#include "over_code.h"
#include "../portrait32.inc"
#include "../../../lib/tilog.h"
#ifndef FFT_TITLE_VARIANT
#define FFT_TITLE_VARIANT 0             // review1=A faded map;2=B animated serif/black
#endif
#if FFT_TITLE_VARIANT==2
#ifdef FFT_SHARED_SERIF
#include "flow_draw.inc"
static const u8 *title_flow;
#else
#include "../serif_reveal.inc"
#endif
#endif

enum { TITLE_MAIN,TITLE_FILES,TITLE_OVERWRITE,TITLE_OVER};   // OVER: ffttitle(OVER_ARG | why)
enum { SLOT_EMPTY,SLOT_VALID,SLOT_DAMAGED };
typedef struct {u8 kind,level,place;} TitleSlot;
typedef struct {
    u8 screen,row,action,answer,notice,result,slot,wrote;
    u8 help;                         // [MODE]'s help on New Game / Continue (CHOICE_MENU.md 10)
    u8 data;                         // ffttitle(4), the world map's Load: asks first, [SHIFT] back to the map
    u8 quit;                         // "Quit?" on the title (scene_skip.h: 0 closed, 1 No, 2 Yes)
    u8 over,over_t;                  // TITLE_OVER: why (over_code.h), its frames up to OVER_END
    u8 selected[SAVE_SELECT_BYTES];
#if FFT_TITLE_VARIANT==2
    u8 reveal;
#endif
} TitleState;
static TitleState title;
static TitleSlot title_slots[3];
static const u8 *title_bank,*title_mg,*title_id;   // title_id: ffcp, the lost person's name and portrait
static u8 *title_back;
static Save *title_draft;
static u8 title_background;
static u8 title_save_ready;
static u16 tb16(const u8 *p){return (u16)((u16)p[0]<<8|p[1]);}
static const u8 *menu_font(void){return title_mg+tb16(title_mg+18);}
#include "mgtext.inc"
static u8 title_width(const char *s)
{
    const u8 *a=menu_font()+103;u8 w=0;while(*s)w+=a[(u8)*s++-32];return w;
}
#define CHOICE_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define CHOICE_WIDTH(s) title_width(s)
#include "../choice_menu.inc"
#include "../scene_skip.h"
#define ID_TEXT(x,y,s,c,l) text(x,y,s,c,l)
#define ID_ADV(c) (menu_font()[103+(u8)(c)-32])
#include "../item_detail.inc"           // the shared help strip
static const char *title_help(void)
{ return title.row?"Load a saved campaign.":"Start a new campaign from the beginning."; }

static void title_scan(void)
{
    u8 i;
    for(i=0;i<3;i++) {
        TitleSlot *s=&title_slots[i];u8 j;
        memset(s,0,sizeof *s);
        if(!save_load_from(save_slot_name(i+1),title_draft)) {
            if(rt_load(save_slot_name(i+1),title_draft,sizeof *title_draft)||
               rt_load(save_slot_name(i+1),title_draft,SAVE_V2_BYTES))s->kind=SLOT_DAMAGED;
            continue;
        }
        s->kind=SLOT_VALID;s->level=1;
        for(j=0;j<title_draft->n;j++)if(title_draft->unit[j].type==2){s->level=title_draft->unit[j].level;break;}
        s->place=title_draft->flags[0]&2?(title_draft->loc==25?3:title_draft->loc==27?4:title_draft->loc==10?5:title_draft->loc==26?6:title_draft->loc==30?7:title_draft->loc==29?8:title_draft->loc==18?9:2):title_draft->flags[0]&1?1:0;
    }
}

void title_cleanup(void)
{
    if(title_back)free(title_back);
    title_back=RT_NULL;
    if(title_draft)free(title_draft);
    title_draft=RT_NULL;
}
void game_init(void)
{
    u16 size,mg_size;
    title_cleanup();memset(&title,0,sizeof title);memset(title_slots,0,sizeof title_slots);title_save_ready=0;
    title_bank=rt_file("fftitle",&size);title_mg=rt_file("ffmg",&mg_size);
#if FFT_TITLE_VARIANT==2 && defined(FFT_SHARED_SERIF)
    title_flow=rt_file("ffflow",RT_NULL);
    if(!qvalid(title_flow))title_bank=RT_NULL;
#endif
    if(title_bank&&(size<10||memcmp(title_bank,
#if FFT_TITLE_VARIANT==2
#ifdef FFT_SHARED_SERIF
       "FTB2",
#else
       "FTB1",
#endif
#else
       "FTL2",
#endif
       4)||tb16(title_bank+4)<8||
       tb16(title_bank+6)<=tb16(title_bank+4)||tb16(title_bank+6)>=size))title_bank=RT_NULL;
    if(title_mg&&(mg_size<6416||memcmp(title_mg,"FMG5",4)||
       tb16(title_mg+18)>mg_size-2668U||tb16(title_mg+14)>mg_size-6396U))title_mg=RT_NULL;
    title_id=rt_file("ffcp",RT_NULL);
    if(title_id&&memcmp(title_id,"FCP2",4))title_id=RT_NULL;
    title_back=malloc(4000);title_draft=malloc(sizeof *title_draft);title_background=255;
    if(title_draft)title_scan();
    rt_state=&title;rt_state_size=sizeof title;
}
// The files, to save in (action 2) or to load from a running campaign, on the last slot used.
static void title_files(u8 action)
{
    u8 selected[SAVE_SELECT_BYTES];
    title.screen=TITLE_FILES;title.action=action;title.row=0;
    if(rt_load(SAVE_SELECT_NAME,selected,sizeof selected)&&!memcmp(selected,SAVE_SELECT_MAGIC,4)&&
       selected[4]>=1&&selected[4]<=3&&!selected[5])title.row=selected[4]-1;
    if(action!=2)return;
    title_save_ready=title_draft&&save_load(title_draft);
    if(!title_save_ready)title.notice=2;
}
void game_scenario(u16 n)
{
    title.over=title.over_t=title.data=title.quit=0;
    if(n&OVER_ARG){title.over=(u8)n;n=n&OVER_FILES?2:0;}
    title.screen=n==2||n==3?TITLE_FILES:TITLE_MAIN;title.action=n==3?2:n==2;
    if(title.over)title.screen=TITLE_OVER;
    title.row=title.answer=title.notice=title.result=title.slot=title.wrote=0;
    if(n==3)title_files(2);
    if(n==4){title_files(1);title.data=1;}
#if FFT_TITLE_VARIANT==2
    title.reveal=n?180:0;
#endif
}
// The variable the choice writes: the chosen slot for Save, else the session.
static const char *title_target(void)
{
    return title.action==2?save_slot_name(title.slot):SAVE_SESSION_NAME;
}
static u8 title_accept(void)
{
    TitleSlot *s=&title_slots[title.row];title.slot=title.action?title.row+1:0;
    if(title.action==2) {
        if(!title_save_ready){title.notice=2;return 1;}
    }else if(title.action) {
        if(s->kind!=SLOT_VALID){title.notice=s->kind==SLOT_DAMAGED?2:1;return 1;}
        if(!save_load_from(save_slot_name(title.slot),title_draft)){title.notice=2;return 1;}
    } else {
        save_init(title_draft);
    }
    title.wrote=1;
    if(!rt_save(title_target(),title_draft,sizeof *title_draft)){title.notice=3;title.wrote=0;return 1;}
    title.result=title.action==2?3:title.action?2:1;
    tilog("title %s slot %u",title.action==2?"save":title.action?"continue":"new game",title.slot);
    return 0;
}
// Game Over: a letter fades in over OVER_LETTER frames, then a pause, then who fell.
enum { OVER_LETTER=8,OVER_CARD=8*OVER_LETTER+14,OVER_END=OVER_CARD+12 };
u8 game_update(void)
{
    u32 pressed;
    list_repeat(K_UP|K_DOWN);pressed=rt_keys&~rt_prev;
    if(!title_bank||!title_mg||!title_back||!title_draft)return !(pressed&K_ESC);
    if(title.notice){if(pressed&(K_ENTER|K_A|K_B|K_ESC))title.notice=0;return 1;}
    if(title.screen==TITLE_OVER) {      // a key ends the letters, the next one leaves
        if(title.over_t<OVER_END){title.over_t=pressed?OVER_END:(u8)(title.over_t+1);return 1;}
        if(pressed&(K_ENTER|K_A|K_B|K_ESC))title.screen=title.action?TITLE_FILES:TITLE_MAIN;
        return 1;
    }
#if FFT_TITLE_VARIANT==2
    if(title.screen==TITLE_MAIN&&title.reveal<180) {
        if(pressed)title.reveal=180;else title.reveal++;
        return 1; // the skip key never also chooses or exits
    }
#endif
    if(title.screen==TITLE_MAIN) {
        if(title.quit)return no_yes_keys(&title.quit)!=2;
        // [MODE] describes the entry (CHOICE_MENU.md rule 10): up and down move under it,
        // [MODE], [shift] or [ESC] close it, any other key closes it and acts.
        if(title.help){if(pressed&~(u32)(K_UP|K_DOWN)){title.help=0;if(pressed&(K_MODE|K_B|K_ESC))return 1;}}
        else if(pressed&K_MODE){title.help=1;return 1;}
        if(pressed&K_ESC){title.quit=1;return 1;}
        title.row=choice_move(title.row,2,pressed);
        if(pressed&(K_ENTER|K_A)){
            title.action=title.row;title.row=0;
            if(!title.action)return title_accept();   // New Game: a fresh session, no slot
            title.screen=TITLE_FILES;
        }
    } else if(title.screen==TITLE_FILES) {
        if(pressed&(K_B|K_ESC)){if(title.data||title.action==2)return 0;title.screen=TITLE_MAIN;title.row=title.action;return 1;}
        title.row=choice_move(title.row,3,pressed);
        if(pressed&(K_ENTER|K_A)) {
            if(title.action!=1?title_slots[title.row].kind!=SLOT_EMPTY:title.data&&title_slots[title.row].kind==SLOT_VALID){title.screen=TITLE_OVERWRITE;title.answer=1;}
            else return title_accept();
        }
    } else {
        u8 yes=no_yes_keys(&title.answer);
        if(!title.answer)title.screen=TITLE_FILES;
        if(yes==2)return title_accept();
    }
    return 1;
}

// Run after the runtime has torn down: TI rt_save holds one pending write only.
// The slot is flushed first by rt_ti; selection metadata is a second small write.
u8 title_finish(void)
{
    Save *verified;u8 valid;
    if(!title.result||!title_draft)return 0;
    verified=malloc(sizeof *verified);if(!verified)return 0;
    valid=save_load_from(title_target(),verified);
    if(title.wrote)valid&=!memcmp(verified,title_draft,sizeof *verified);
    free(verified);if(!valid)return 0;
    if(!title.slot)return title.result;     // New Game: no slot involved
    memcpy(title.selected,SAVE_SELECT_MAGIC,4);title.selected[4]=title.slot;title.selected[5]=0;
    return rt_save(SAVE_SELECT_NAME,title.selected,sizeof title.selected)?title.result:0;
}
u8 title_verified(void)
{
    u8 selected[SAVE_SELECT_BYTES];
    if(title.result&&!title.slot)return title.result;
    return title.result&&rt_load(SAVE_SELECT_NAME,selected,sizeof selected)&&
           !memcmp(selected,title.selected,sizeof selected)?title.result:0;
}
static void title_background_draw(u8 which)
{
    u16 y;
#if FFT_TITLE_VARIANT==2
    if(title_background!=which){zx0_unpack(title_bank+tb16(title_bank+4),title_back);title_background=which;}
#else
    if(title_background!=which){zx0_unpack(title_bank+tb16(title_bank+4+2*which),title_back);title_background=which;}
#endif
    for(y=0;y<100;y++) {
        const PlaneWord *s=(const PlaneWord *)(title_back+y*20),*t=(const PlaneWord *)(title_back+2000+y*20);
        PlaneWord *l=(PlaneWord *)((u8 *)rt_light+y*RT_PBYTES),*d=(PlaneWord *)((u8 *)rt_dark+y*RT_PBYTES);
        l[0]=s[0];l[1]=s[1];l[2]=s[2];l[3]=s[3];l[4]=s[4];
        d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];d[4]=t[4];
    }
}
static void title_ramza(s16 x,s16 y)
{
    const u8 *p=title_mg+tb16(title_mg+14)+40U*156U;
#ifdef __m68k__
    RtSprite sp={16,26,p,p+52,p+104};
#else
    u16 rows[3][26];u8 i,j;RtSprite sp={16,26,rows[0],rows[1],rows[2]};
    for(i=0;i<3;i++)for(j=0;j<26;j++)rows[i][j]=tb16(p+i*52+2*j);
#endif
    draw_sprite(x,y,&sp);
}
// `steps` greys darker over columns x0..x1 of rows y0..y1: how the Game Over page fades in
static void title_veil(u8 x0,u8 x1,u8 y0,u8 y1,u8 steps)
{
    u8 b,y,k,m;
    for(b=x0>>3;b<20&&b*8<x1;b++) {
        u8 *l=(u8 *)rt_light+(u16)y0*RT_PBYTES+b,*d=(u8 *)rt_dark+(u16)y0*RT_PBYTES+b;
        m=0xFF;
        if(b*8<x0)m=(u8)(0xFF>>(x0-b*8));
        if(b*8+8>x1)m&=(u8)(0xFF<<(b*8+8-x1));
        for(y=y0;y<y1;y++,l+=RT_PBYTES,d+=RT_PBYTES)for(k=0;k<steps;k++) {
            u8 a=*l,c=*d;*l=(u8)((a&~m)|((c|~a)&m));*d=(u8)(c|(a&m));
        }
    }
}
// Sky A (user 2026-12-30): white on the night the battle's climb ended in (over.inc)
static void title_over_draw(void)
{
    static const u8 cut[9]={7,32,48,68,80,104,118,130,153};   // the letters' first columns
    const u8 *p=title_id;const char *who=RT_NULL;
    u8 t=title.over_t,k,y,w;s16 x=80;
    draw_rect(0,0,160,100,C_BLACK);
    if(title_background!=2){zx0_unpack(title_bank+tb16(title_bank+8),title_back);title_background=2;}
    for(y=0;y<31;y++) {
        memcpy((u8 *)rt_light+(u16)(8+y)*RT_PBYTES,title_back+y*20,20);
        memcpy((u8 *)rt_dark+(u16)(8+y)*RT_PBYTES,title_back+620+y*20,20);
    }
    if(t<8*OVER_LETTER) {
        k=t/OVER_LETTER;
        title_veil(cut[k],cut[k+1],8,39,(u8)(3-(t&7)/2));
        if(k<7)title_veil(cut[k+1],160,8,39,3);
        return;
    }
    if(t<=OVER_CARD)return;
    if(p&&title.over>=OVER_WHO&&title.over-OVER_WHO<p[6]) {
        for(k=(u8)(title.over-OVER_WHO),p+=7;k;k--){p++;while(*p++);}
        who=(const char *)p+1;
        p=title_id+tb16(title_id+4)+(u16)p[0]*348U;
        {   // framed on the portrait's own columns
            u8 b,left=32,right=0;
            for(k=0;k<116;k++)for(b=0;b<8;b++)if(!(p[232+k]&0x80>>b)) {
                u8 at=(u8)((k&3)*8+b);if(at<left)left=at;if(at>=right)right=(u8)(at+1);
            }
            w=(u8)(right-left);x=(s16)(80-(w>>1));
            draw_rect(x-3,47,w+6,33,C_WHITE);draw_rect(x-2,48,w+4,31,C_LGRAY);
            portrait32(p,x-left,49);
        }
        w=(u8)(title_width(who)+title_width(" has fallen"));
        text(text((s16)(80-(w>>1)),85,who,C_WHITE,159),85," has fallen",C_WHITE,159);
    } else {
        static const char all[]="The whole party has fallen";
        text((s16)(80-(title_width(all)>>1)),63,all,C_WHITE,159);
    }
    if(t<OVER_END)title_veil(0,160,47,100,(u8)(3-(t-OVER_CARD)/4));
}
void game_render(void)
{
    u8 i;
    if(!title_bank||!title_mg||!title_back||!title_draft){draw_clear();draw_text(3,35,"Missing title data / RAM",0,C_BLACK);return;}
    if(title.screen==TITLE_OVER){title_over_draw();return;}
#if FFT_TITLE_VARIANT==2
    if(title.screen==TITLE_MAIN)draw_rect(0,0,160,100,C_BLACK);
    else title_background_draw(1);
#else
    title_background_draw(title.screen!=TITLE_MAIN);
#endif
    if(title.screen==TITLE_MAIN) {
        static const char *const labels[]={"New Game","Continue"};
        static const ChoiceLayout menu={0,0,160,100,0,CHOICE_BARE,0,0,0,65,78,10,155,44,75};
#if FFT_TITLE_VARIANT==2
        u8 t=title.reveal;
#ifdef FFT_SHARED_SERIF
        qtitle_reveal(title_flow,10,24,(u16)(t<86?t:86)*2);
#else
        if(title_background!=2){zx0_unpack(title_bank+tb16(title_bank+6),title_back);title_background=2;}
        serif_reveal(title_back,20,16,0,24,(u16)(t<86?t:86)*2);
#endif
        if(t>86) {
            u8 w=t<114?(u8)((t-86)*4):112;
            draw_rect(24,47,w,1,C_WHITE);
        }
        if(t>114) {
#ifdef FFT_SHARED_SERIF
            qtitle_reveal(title_flow,11,55,(u16)(t-114)*3);
#else
            serif_reveal(title_back+960,20,16,0,55,(u16)(t-114)*3);
#endif
        }
        if(t<180)return;
#else
        draw_rect(64,67,32,8,C_BLACK);text(69,69,"- 68k -",C_WHITE,96);
        for(i=0;i<2;i++)draw_rect(63,76+10*i,45,9,C_BLACK);
#endif
        choice_frame(&menu,""); // CHOICE_BARE deliberately draws no title or frame
        choice_list(&menu,labels,2,title.row,C_WHITE,C_LGRAY,rt_frame);
        if(title.help)help_strip(title_help());
        if(title.quit)no_yes_draw("Quit?",title.quit,rt_frame);
    } else {
        static const ChoiceLayout cursor={0,0,160,100,0,CHOICE_BARE,0,0,0,47,12,28,159,3,18};
        static const char *const places[]={"Orbonne Monastery","Military Academy","Gariland","Mandalia Plains","Sweegy Woods","Slums in Dorter","Fovoham Plains","Lenalia Plateau","Zeklaus Desert","Thieves Fort"};
        draw_rect(0,0,160,7,C_BLACK);text(5,1,title.action==2?"Save - Select data":title.data?"Load - Select data":title.action?"Continue - Select data":"New Game - Select data",C_WHITE,157);
        for(i=0;i<3;i++) {
            TitleSlot *s=&title_slots[i];s16 y=9+28*i;
            char label[]="Data 1";label[5]+=(char)i;
            draw_rect(22,y,136,28,C_BLACK);draw_rect(23,y+1,134,26,i==title.row?C_WHITE:C_LGRAY);
            choice_row(&cursor,i,label,C_BLACK);
            if(s->kind==SLOT_VALID) {
                title_ramza(26,y+1);black(47,y+11,"Ramza");black(83,y+11,"Lv");number(94,y+11,s->level);
                black(47,y+19,places[s->place]);
            } else black(65,y+13,s->kind==SLOT_DAMAGED?"Damaged data":"No data");
        }
        if(title.screen==TITLE_FILES)choice_cursor_animated(&cursor,title.row,rt_frame);
        draw_rect(0,94,160,6,C_BLACK);text(3,95,title.screen==TITLE_OVERWRITE&&title.action==1?"Progress since the last save is lost":"ENTER:select  SHIFT:back",C_WHITE,159);
        if(title.screen==TITLE_OVERWRITE)no_yes_draw(title.action==1?"Load this data?":"Overwrite data?",title.answer,rt_frame);
    }
    if(title.notice) {
        static const char *const notes[]={"","No saved data.","Cannot read this data.","Could not save data."};
        panel(20,39,120,23);black(27,43,notes[title.notice]);black(27,52,"ENTER or SHIFT");
    }
}
