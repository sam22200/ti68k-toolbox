// The battle's Equip Change, drawn as Formation's (the user, 2027-01-01): the unit's plate with the
// change previewed in it, the five slots with their pictograms and icons, then the list of what a
// slot can take. A piece is changed at once in a draft (W->ai_tt) and leaving the screen is what
// validates it, as the source's equip_entrypoint: the turn's action goes only when something changed.
//
// MOD_EQUIP_UI's image with modules; opening and committing are MOD_EQUIPMENT's (equipment_runtime.inc).
// st.status_col: 0 the slots, 1 a slot's list (W->ai_grid, W->ai_no); st.status_row: the slot, as
// shown; st.sub: the glove; st.status_info: [MODE]'s description.
#if !MOD_CORE
#define US_TEXT(x,y,t,c,l) ui_text(x,y,t,c,l)
#define US_WIDTH(t) ui_width(t)
#include "campaign/data/slot_icons.h"
#define US_PAGES
#include "portrait32.inc"
#define US_PORTRAIT(p,x,y) portrait32(p,x,y)
#include "unit_sheet.inc"
#include "status_header.inc"
#include "item_help.inc"
#include "gear_page.inc"
#define JM_JOB(c) ((const u8 *)0)                // (no career is read here: the panels' rules only)
#include "job_mastery.h"
#include "job_mastery.inc"
#include "detail_panel.inc"
#endif
#include "list_more.inc"
enum { EQUIP_ROWS = 6, EQUIP_TOP = 41 };       // management's list (campaign/manage.c ROWS, LIST_Y)
#define EQUIP_SLOT (status_slot_order[st.status_row])
static const char equipment_slots[5][10]={"Head","Body","Accessory","R.Hand","L.Hand"};
static u8 equipment_stock(u8 id)
{
    s16 n=battle_save.inv[id];u8 k;
    for(k=0;k<5;k++){n+=st.unit[st.act].eq[k]==id;n-=W->ai_tt[k]==id;}
    return n<0?0:n>99?99:(u8)n;
}
static u8 equipment_fits(const u8 *eq,u8 slot,u8 id)
{
    const Unit *u=&st.unit[st.act];
    return core_equipment_allowed(common,u->job,u->female,st.support[st.act],eq,slot,id);
}
static void equipment_choices(void)
{
    u8 eq[5];u16 id;
    memcpy(eq,W->ai_tt,5);
    if(EQUIP_SLOT==EQ_WEAPON)eq[EQ_SHIELD]=255;   // a two-handed weapon takes the shield off (equipment_put)
    W->ai_no=1;W->ai_grid[0]=255;
    for(id=1;id<255;id++)if((equipment_stock((u8)id)||W->ai_tt[EQUIP_SLOT]==id)&&equipment_fits(eq,EQUIP_SLOT,(u8)id))
        W->ai_grid[W->ai_no++]=(u8)id;
}
static void equipment_put(u8 *eq,u8 id)
{
    eq[EQUIP_SLOT]=id;
    if(EQUIP_SLOT==EQ_WEAPON&&!equipment_fits(eq,EQ_SHIELD,eq[EQ_SHIELD]))eq[EQ_SHIELD]=255;
}
static u8 equipment_pointed(void)               // the item under the glove, 255: none
{ return st.status_col?W->ai_grid[st.sub]:W->ai_tt[status_slot_order[st.sub]]; }
static u8 equipment_input(void)                 // 1: left with a change, to commit
{
    if(st.status_info){                         // [MODE] itself is menu_help.inc's: it would open the Settings
        if(input_pressed(K_A|K_ENTER|K_B|K_ESC))st.status_info=0;
        else item_page(equipment_pointed());
        return 0;
    }
    if(input_pressed(K_B|K_ESC)){
        if(st.status_col){st.status_col=0;st.sub=st.status_row;return 0;}
        if(memcmp(W->ai_tt,st.unit[st.act].eq,5))return 1;
        st.mode=M_ACTS;st.sub=(u8)(2+st.unit[st.act].defend);return 0;
    }
    st.sub=choice_move(st.sub,st.status_col?(u8)W->ai_no:5,rt_keys&~rt_prev);
    if(!input_pressed(K_ENTER|K_A))return 0;
    if(!st.status_col){
        u8 k;
        st.status_row=st.sub;equipment_choices();st.status_col=1;st.sub=0;
        for(k=1;k<W->ai_no;k++)if(W->ai_grid[k]==W->ai_tt[EQUIP_SLOT])st.sub=k;   // on the piece worn
    }else{equipment_put(W->ai_tt,W->ai_grid[st.sub]);st.status_col=0;st.sub=st.status_row;}
    return 0;
}
// The plate, and the same unit with the draft on -- with the piece under the glove too on a list. It
// tells the maxima: a change of armour moves those, never what is left of them.
static void equipment_plate(void)
{
    Unit *u=&st.unit[st.act],was;u8 affinity[sizeof st.affinity[0]];UnitSheet now,soon;
    memcpy(&was,u,sizeof was);memcpy(affinity,st.affinity[st.act],sizeof affinity);
    status_fill(&now,st.act);
    memcpy(u->eq,W->ai_tt,5);
    if(st.status_col)equipment_put(u->eq,W->ai_grid[st.sub]);
    unit_stats(u);status_fill(&soon,st.act);
    memcpy(u,&was,sizeof was);memcpy(st.affinity[st.act],affinity,sizeof affinity);
    now.v[US_HP]=now.max_hp;now.v[US_MP]=now.max_mp;soon.v[US_HP]=soon.max_hp;soon.v[US_MP]=soon.max_mp;
    now.max_hp=now.max_mp=0;
    unit_sheet_plate(&now,&soon,0);
}
static void equipment_body(u8 first)
{
    u8 k,id;char s[4];
    if(!st.status_col){status_gear(W->ai_tt);return;}
    for(k=0;k<EQUIP_ROWS&&first+k<W->ai_no;k++){
        s16 y=(s16)(EQUIP_TOP+2+k*LIST_PITCH);
        id=W->ai_grid[first+k];
        if(id==255){ui_text(26,y,"Remove",C_BLACK,159);continue;}
        us_icon(24,(s16)(y-2),status_icon(id));ui_text(36,y,items[id].name,C_BLACK,131);
        ui_text(132,y,"x",C_BLACK,159);s[put_n(s,0,equipment_stock(id))]=0;ui_text(137,y,s,C_BLACK,151);
    }
    list_more(EQUIP_TOP,EQUIP_ROWS,first,(u8)W->ai_no);
}
static void equipment_bar(void)
{
    const char *name[1];
    name[0]=st.status_col?equipment_slots[EQUIP_SLOT]:"Equip Change";
    unit_sheet_tabs(US_PLATE_H,name,1,0,0);
    ui_text(91,US_PLATE_H+1,st.status_col||st.status_info||!memcmp(W->ai_tt,st.unit[st.act].eq,5)?"MODE:help ESC:back":"MODE:help ESC:done",C_LGRAY,159);
}
// A piece a frame into the sheet's planes: the bar and the page, then the plate (196k cycles on its
// own), which follows the glove on a list. Then only shown, the glove over it.
static void equipment_draw(void)
{
    void *sl=rt_light,*sd=rt_dark;
    u8 first=st.status_col&&st.sub>=EQUIP_ROWS?(u8)(st.sub-EQUIP_ROWS+1):0,page=(u8)(1+st.status_col);
    if(W->status_i!=st.act+1||W->status_page!=page||W->status_row!=first){
        W->status_i=(u8)(st.act+1);W->status_page=page;W->status_row=first;W->status_n=0;W->status_info=0;
    }else if(W->status_n>1&&st.status_col&&W->status_col!=st.sub)W->status_n=1;
    if(W->status_n>1&&detail_shown())return;
    if(!st.status_info&&W->status_info)W->status_info=W->status_n=0;      // closed: the page again
    rt_light=W->status[0];rt_dark=W->status[1];
    if(!W->status_n){
        draw_rect(0,US_PLATE_H+US_TAB_H,160,100-US_PLATE_H-US_TAB_H,C_WHITE);
        equipment_bar();equipment_body(first);W->status_n=1;
    }else if(W->status_n==1){equipment_plate();W->status_col=st.sub;W->status_n=2;}
    rt_light=sl;rt_dark=sd;copy_box(W->status[0],W->status[1],0,0,10,100);
    draw_hand(st.status_col?5:US_EQ_HAND_X,st.status_col?(s16)(EQUIP_TOP-1+(st.sub-first)*LIST_PITCH):US_EQ_HAND_Y(st.sub));
}
