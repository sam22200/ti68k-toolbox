// The recruits' pages, after the Brave/Faith notices (recruit.h): the unit in the campaign's
// dialogue box -- portrait, name, level, job and figures -- and the shared choice menu, Join
// first as in the source. One page a unit. In a full party Join opens the members one by one
// (the source's L1/R1), the picked one answers with its farewell, and Remove makes the place;
// Quit goes back to the members, [ESC] there to the question. In MOD_CONFIG's image with the
// notices, cold. The page is st.reward_scroll (the spoils' list is behind): the question's row,
// or a member's save slot with one of these.
#include "../recruit.h"
#define RECRUIT_PICK 0x40                // choosing the member
#define RECRUIT_ASK 0x80                 // its farewell, and Remove / Quit (row 1: RECRUIT_QUIT)
#define RECRUIT_QUIT 0x10
#define BF_BYE 5                         // management_data.py WORLD_TEXT: its eight farewells

// \1..\5: v's numbers; the job's name after the level.
static void recruit_text(char *d,const char *p,const u16 *v,u8 job)
{
    char c;
    while((c=*p++)!=0) {
        if(c<=5) {
            char t[5];u8 n=0;u16 w=v[c-1];
            do{t[n++]=(char)('0'+w%10);w/=10;}while(w);
            while(n)*d++=t[--n];
            if(c==1){const char *s=JOB_NAME(job);*d++=' ';while(*s)*d++=*s++;}
        } else *d++=c;
    }
    *d=0;
}
static void recruit_menu(const char *title,const char *first,const char *second,u8 row)
{
    // Fitted to its two options (CHOICE_MENU.md rules 2 and 3); the glove stays outside, its
    // finger just touching the left border at the end of its sway (the user, 2026-12-23).
    static const ChoiceLayout menu={118,66,35,31,7,CHOICE_TAB,3,1,0,6,12,9,152,-20,CHOICE_HAND_Y(12)};
    const char *rows[2];
    choice_frame(&menu,title);
    rows[0]=first;rows[1]=second;          // (a module holds no table of addresses)
    choice_list(&menu,rows,2,row,C_BLACK,C_BLACK,st.tick);
}
// The saved member of `slot`, its name and portrait as in the management screens.
static void recruit_member_page(u8 slot,u8 ask)
{
    const SaveUnit *m=&battle_save.view->unit[slot];
    const u8 *face=RT_NULL;
    u8 i,job=(u8)(m->job-0x4A);
    u16 v[5];
    char s[96];
    const char *name;
    v[0]=m->level;v[3]=m->brave;v[4]=m->faith;
    for(i=0;i<NUNIT;i++)if(st.unit[i].slot==slot){v[0]=st.unit[i].level;v[3]=st.unit[i].brave;v[4]=st.unit[i].faith;}
    if(m->type==3){name=monster_formation_name(rt_file("ffma",RT_NULL),m->name);if(!name)name=JOB_NAME(m->job);}
    else {
        name=identity_name(pgfx,(u16)m->name+(m->type==1?255:0));
        if(flow_ui)face=identity_portrait(pgfx,flow_ui[qword(flow_ui+4+2*6)+2*(job<20?job:0)+(m->type==1)]);
    }
    if(ask&&flow_ui) {
        const u8 *p=flow_ui+qword(flow_ui+4+2*8);
        bf_box(name,face,bf_entry(p,(u8)(BF_BYE+((u8)(m->brave+m->faith+m->level)&7))),-14);
        recruit_menu("Dismiss?","Remove","Quit",(ask&RECRUIT_QUIT)!=0);
        return;
    }
    recruit_text(s,"Level \1\nBrave \4  Faith \5",v,m->job);
    bf_box(name,face,s,-14);
    draw_rect(0,0,160,9,C_BLACK);ui_text(4,2,"The party is full: who leaves?",C_WHITE,156);
    draw_rect(0,91,160,9,C_BLACK);ui_text(4,93,"< >:others  ENTER:choose  ESC:back",C_WHITE,156);
}
static void recruit_page(u8 taken)
{
    char s[96];
    u16 v[5];
    u8 i=recruit_next(taken),page=st.reward_scroll;const Unit *u=&st.unit[i];
    if(i==255)return;
    if(page&(RECRUIT_PICK|RECRUIT_ASK)){recruit_member_page((u8)(page&15),(u8)(page&RECRUIT_ASK?page:0));return;}
    v[0]=u->level;v[1]=u->max_hp;v[2]=u->max_mp;v[3]=u->brave;v[4]=u->faith;
    recruit_text(s,recruit_room(taken)?"Level \1\nHP \2  MP \3\nBrave \4  Faith \5":
                                       "Level \1\nHP \2  MP \3\nBrave \4  Faith \5\nYour party is full.",v,u->job);
    bf_box(unit_name(i),bf_face(i),s,-14);
    recruit_menu("Recruit?","Join","Refuse",page);
}
// 1 while a unit awaits its answer. [ESC] goes to Refuse, as the source's CROSS never answers.
static u8 recruit_keys(u8 taken)
{
    u8 i=recruit_next(taken),page=st.reward_scroll,slot=(u8)(page&15);
    u8 yes=input_pressed(K_A|K_ENTER)!=0,back=input_pressed(K_ESC)!=0;
    if(i==255)return 0;
    if(page&RECRUIT_ASK) {
        u8 row=(page&RECRUIT_QUIT)!=0;
        if(back||(yes&&row))page=(u8)(RECRUIT_PICK|slot);
        else if(yes){recruit_replace(i,slot);page=0;}
        else page=(u8)(RECRUIT_ASK|slot|(choice_move(row,2,rt_keys&~rt_prev)?RECRUIT_QUIT:0));
    } else if(page&RECRUIT_PICK) {
        if(back)page=0;
        else if(yes)page=(u8)(RECRUIT_ASK|slot);
        else if(input_pressed(K_RIGHT|K_DOWN))page=(u8)(RECRUIT_PICK|recruit_member(slot,1));
        else if(input_pressed(K_LEFT|K_UP))page=(u8)(RECRUIT_PICK|recruit_member(slot,-1));
    } else if(back)page=1;
    else if(yes) {
        if(page){st.unit[i].dc=DC_GONE;page=0;}       // the next one takes this page
        else if(recruit_room(taken))st.reward_page++;
        else {slot=recruit_member(255,1);if(slot!=255)page=(u8)(RECRUIT_PICK|slot);}
    } else page=choice_move(page,2,rt_keys&~rt_prev);
    st.reward_scroll=page;
    return recruit_next((u8)(st.reward_page-3-bf_pages()))!=255;
}
