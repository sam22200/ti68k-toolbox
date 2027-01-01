#ifndef FFT_MENU_HELP_INC
#define FFT_MENU_HELP_INC
// [MODE] in the turn menus (CHOICE_MENU.md rule 10, 3DS KCK_09): the entry the glove points
// at, described in the shared help strip (item_detail.inc) -- FFT's own text for a command
// set or an ability (ffid), a line of ours for the turn menu's fixed entries, the name when the
// disc has none. Up to three lines; the list keeps moving under it and the text follows.
// It lives in MOD_TURN, which has room to spare: beside the strip in AREA_UI it took that image
// 1,092 bytes up and the execution zone 318 (measured 2026-12-06).
#include "order_rows.h"
// The Turn window's row under the glove (turn_order.inc): an action's code has ORDER_ACT.
#define ORDER_ROW() (st.turns[(u8)(st.status_row - (u8)W->win_k[1])])
static void menu_help(void)
{
    const Unit *u=&st.unit[st.act];const char *t,*name;u8 k=st.sub,base=(u8)(2+ACTS_TWO(st.act));
    if(st.mode==M_MENU)t=name=st.menu==MN_MOVE?"Move to another panel.":st.menu==MN_ACT?"Choose an action to perform."
        :st.menu==MN_WAIT?"End the turn and choose a facing.":st.menu==MN_STATUS?"Check this unit's status."
        :"Let the AI play, with an order or without.";   // no pointer table: an image has no relocations
    else if(st.mode==M_AUTO)t=name=!k?"Play every unit by hand again.":k==1?"The AI plays this unit."
        :k==2?"The AI plays all your units.":k==3?"Fight the enemy you choose, to the end."
        :k==4?"Look after the ally you choose first.":k==5?"Help whoever is close to falling first."
        :"Keep away from the enemies.";
    // The Turn window: an action's own text (rule 10); a unit's row is its name (a list of units
    // is exempt, and the strip opens only on an action, but up and down carry it on).
    else if(st.mode==M_ORDER&&!(ORDER_ROW()&ORDER_ACT))t=name=unit_name(ORDER_ROW());
    else if(st.mode==M_SKILLS||st.mode==M_ORDER){AbId ab=st.mode==M_ORDER?order_ability(ORDER_ROW()):known_cmd(st.act,st.skill);
        name=ABIL_NAME(ab);t=ability_help(ab);}
    else if(k==base+u->defend)t=name="Change this unit's equipment.";
    else if(k==base)t=name="Raises evasion until the next turn.";
    else if(k){u8 x=k==2?u->set2:u->set;name=SKILL_NAME(x);t=set_help(x);}
    else t=name="Attack with the equipped weapon.";
    if(!*t)t=name;
    help_strip(t);
}
// Who turns into a crystal or a chest, while it dissolves (FFT's messages 0x183D and 0x183C):
// the name, after the diamond the map puts above an enemy's head.
static void loot_draw(u8 i)
{
    const Unit *u=&st.unit[i];char s[64];u8 n,k,x=3;
    n=put_s(s,0,unit_name(i));
    n=put_s(s,n,u->dc==DC_CHEST?" dropped a treasure chest":"'s spirit turned to crystal");s[n]=0;
    draw_rect(0,0,160,11,C_BLACK);draw_rect(0,1,160,9,C_WHITE);
    if(u->team==TEAM_ENEMY){
        for(k=0;k<5;k++){u8 e=k<3?k:(u8)(4-k);draw_rect((s16)(5-e),(s16)(3+k),(u8)(1+2*e),1,C_BLACK);}
        x=11;
    }
    ui_text(x,3,s,C_BLACK,158);
}
// [MODE] in the turn menus describes the entry the glove points at (CHOICE_MENU.md rule 10,
// 3DS KCK_09; menu_help() above draws it), and in the Turn window an action's row (KCK_19);
// [CATALOG] still opens the settings there. Up and down
// move under it; [MODE], [shift] or [ESC] close it and do nothing else, any other key closes
// it and acts as usual. 1: the key is used up. Not in SCREENS, which sets the execution zone
// (118 bytes up there), nor in the resident (148 bytes of heap there), 2026-12-06.
static u8 help_key(void)
{
    u32 k = input_pressed(~(u32)0);
    if (W->help) {
        if (!(k & ~(u32)(K_UP | K_DOWN))) return 0;
        W->help = 0;
        return ((u16)k & (K_MODE | K_B | K_ESC)) != 0;
    }
    // The job mastery's pages (mastery.inc): [MODE] opens and closes the detail of the row.
    if (((u16)k & (K_MODE | K_CATALOG)) == K_MODE && st.mode == M_STATUS && st.page > 2) {
        st.status_info ^= 1;
        return 1;
    }
    if (((u16)k & (K_MODE | K_CATALOG)) == K_MODE && !st.config && !st.ai
        && (st.mode == M_MENU || (st.mode == M_AUTO && !(st.sub & AUTO_PICK)) || (u8)(st.mode - M_ACTS) < 2 || (st.mode == M_ORDER && (ORDER_ROW() & ORDER_ACT)))) {
        // [diamond] held on an action's row (turn_order.inc, ORDER_AREA): the key does nothing.
        if (st.mode != M_ORDER || !(st.status_info & ORDER_AREA)) W->help = 1;
        return 1;
    }
    return 0;
}
#endif
