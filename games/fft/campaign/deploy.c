// Reuse the reviewed management actor/portrait/font/stat banks and primitives.
#define game_init management_init
#define game_scenario management_scenario
#define game_update management_update
#define game_render management_render
#include "manage.c"
#include "../scene_skip.h"
#undef game_init
#undef game_scenario
#undef game_update
#undef game_render
#include "flow.h"
#include "luck.h"
#include "first_party.h"
#include "deployment.inc"
static Stats deploy_stats;
static u8 stats_unit,stats_placed;
// The unit's own sheet, read only (3DS KCK_06): [MODE] or [APPS] opens it on the plate's unit,
// as the source's deployment shows a unit's status ([MODE] describes the entry, CHOICE_MENU.md
// rule 10: a unit's description is its sheet). [diamond] finds the unit standing on the
// cursor's tile: the plate above shows it, ready for F1/F5 or its sheet. Status / Eqp. / Abil.
// are the management sheet's own pages (manage.c); LEFT/RIGHT change tab, F1/F5 the unit,
// [shift] / [ESC] / [APPS] go back with that unit picked. Nothing on it changes the roster: no
// Learn, no Job, no fitting. The source's own pair (attack_deploy_run_screen): TRIANGLE selects
// the roster unit on the cursor's tile, SQUARE opens the combined equipment and ability panel
// (attack_panel_run_character_status_thread) with L/R still stepping the roster, CROSS closes
// it; the deployment opens no job mastery (JOBSTTS).
static u8 deploy_sheet;                  // 0: the grid, else the tab + 1
static u8 sheet_dirty;
// The sheet's own two planes, so the deployment's picture stays in `cache`: redrawing the
// grid point by point took ~0.75 s on the calculator every time the sheet closed. Without
// the 6 KB it draws into `cache` and the grid is redrawn. CHOICE_MENU.md rule 11's stated
// exception: outside a battle the RAM is there, and the redraw is what the player would wait on.
static u8 *sheet_buf;
// The screen comes in as the original's (attack_deploy_run_screen.c): the unit's plate from above
// and the grid from below, 156 of its 240 lines in 39 of its frames, over the black it fades from.
#define SLIDE_FRAMES 20
#define SLIDE_SPLIT 39                   // the plate and the title above, the grid below
static u8 slide;                         // frames left
// Two squads: the other one's grid comes in from below (the second) or from above (the first), under a plate that stays.
#define SWAP_FRAMES 9
static u8 swap_in;                       // frames left
static void deploy_swap_slide(void)
{
    s16 off=(s16)(swap_in*6),i;u8 k,plane;
    for(plane=0;plane<2;plane++) {
        u8 *p=(u8 *)(plane?rt_dark:rt_light);
        for(i=SLIDE_SPLIT;i<93;i++) {    // the rows it leaves are read before they are written over
            s16 to=dp.squad?(s16)(SLIDE_SPLIT+92-i):i,from=dp.squad?(s16)(to-off):(s16)(to+off);
            u8 *q=p+(u16)to*RT_PBYTES;const u8 *was=p+(u16)from*RT_PBYTES;
            if(from>=SLIDE_SPLIT&&from<93)for(k=6;k<20;k++)q[k]=was[k];
            else for(k=6;k<20;k++)q[k]=0;
        }
    }
}
// Which of the two is on screen: 1 over 2, the current one black, a blinking arrow towards the other.
static void deploy_squads(void)
{
    u8 k;
    for(k=0;k<2;k++) {
        s16 y=48+k*10;u8 on=k==dp.squad;
        draw_rect(147,y,11,11,C_BLACK);if(!on)draw_rect(148,y+1,9,9,C_WHITE);
        text(151,y+3,k?"2":"1",on?C_WHITE:C_BLACK,158);
    }
    if(rt_frame&8)for(k=0;k<4;k++)draw_rect(149+k,dp.squad?46-k:71+k,7-2*k,1,C_BLACK);
}
static void deploy_slide(void)
{
    s16 off=(s16)(slide*13/4),i,to,from;u8 k,plane;
    for(plane=0;plane<2;plane++) {
        u8 *p=(u8 *)(plane?rt_dark:rt_light);
        for(i=0;i<100;i++) {             // the plate's rows down, then the grid's up from the last
            u8 top=i<SLIDE_SPLIT;u32 *q;const u32 *was;
            to=top?i:(s16)(SLIDE_SPLIT+99-i);from=top?(s16)(to+off):(s16)(to-off);
            q=(u32 *)(p+(u16)to*RT_PBYTES);was=(const u32 *)(p+(u16)from*RT_PBYTES);
            if(top?from<SLIDE_SPLIT:from>=SLIDE_SPLIT)for(k=0;k<5;k++)q[k]=was[k];
            else for(k=0;k<5;k++)q[k]=0xFFFFFFFFUL;
        }
    }
}
static void sheet_close(void)
{
    deploy_sheet=0;
    if(sheet_buf){free(sheet_buf);sheet_buf=RT_NULL;}else dirty=1;
}

void game_init(void)
{
    management_init();flowbank=rt_file("ffflow",RT_NULL);
    if(!qvalid(flowbank))flowbank=RT_NULL;
    stats_unit=255;dirty=1;deploy_sheet=0;sheet_buf=RT_NULL;
    rt_state=&dp;rt_state_size=sizeof dp;
}
void game_scenario(u16 n)
{
    slide=SLIDE_FRAMES;swap_in=0;
    if(!flowbank||!bank)return;
    deploy_stage=qstaged(flowbank,n>=100?n:200,0,0);
    if(deploy_stage)deploy_init();else flowbank=RT_NULL;   // no such battle: "Missing flow data"
}
u8 chapter_completed(void){return dp.done;}
#include "../../../lib/tilog.h"
static u8 deploy_exit(void){if(sheet_buf)sheet_close();if(cache)free(cache);cache=RT_NULL;return 0;}
u8 game_update(void)
{
    u32 key;
    list_repeat(K_UP|K_DOWN|K_LEFT|K_RIGHT);key=rt_keys&~rt_prev;
    if(!flowbank||!bank||!save.n)return key&K_ESC?deploy_exit():1;
    if(slide){slide--;return 1;}         // no key while it comes in, as in the original
    if(swap_in){swap_in--;return 1;}
    if(dp.confirm>2) {                   // "Quit?": 3 No, 4 Yes
        u8 ask=dp.confirm-2,yes=no_yes_keys(&ask);
        dp.confirm=ask?ask+2:0;
        if(yes!=2)return 1;
        tilog("deploy cancelled");return deploy_exit();
    }
    if(dp.confirm) {
        if(key&(K_B|K_ESC)){dp.confirm=0;return 1;}
        dp.confirm=choice_move(dp.confirm-1,2,key)+1;
        if(key&(K_ENTER|K_A)){if(dp.confirm==1&&deploy_commit()){tilog("deploy start battle: %u units",dp.n);return deploy_exit();}dp.confirm=0;}
        return 1;
    }
    if(deploy_sheet) {
        if(mg.detail){if(key&(K_MODE|K_A|K_ENTER|K_B|K_ESC)){mg.detail=0;sheet_dirty=1;}return 1;}
        if((key&K_MODE)&&deploy_sheet==1){mg.detail=1;sheet_dirty=1;return 1;}   // Status's MODE:help
        if(key&(K_B|K_ESC|K_APPS)){sheet_close();return 1;}
        if(key&(K_LEFT|K_F2))deploy_sheet=deploy_sheet>1?deploy_sheet-1:3;
        if(key&(K_RIGHT|K_F4))deploy_sheet=deploy_sheet<3?deploy_sheet+1:1;
        if(key&(K_F1|K_F5)){u8 tries=save.n;
            do dp.unit=(u8)((dp.unit+(key&K_F1?save.n-1:1))%save.n);while(save_egg(&save,dp.unit)&&--tries);}
        if(key)sheet_dirty=1;
        return 1;
    }
    // A note is read, then closed: the key that closes it does nothing else, so [shift]
    // never takes the unit off the tile the note was about (3DS KCK_05).
    if(dp.note&&(key&(K_A|K_ENTER|K_B|K_ESC))){dp.note=0;return 1;}
    if((key&K_ESC)&&dp.squad){deploy_swap();dirty=1;swap_in=SWAP_FRAMES;return 1;}
    if(key&K_ESC){
        if(qword(deploy_rules())%100){dp.note=8;return 1;}   // a random battle: no way back, as in the original
        dp.confirm=3;return 1;
    }
    if(key)dp.note=0;
    if((key&(K_MODE|K_APPS))&&!save_egg(&save,dp.unit)){sheet_buf=(u8 *)malloc(2*RT_PSIZE);deploy_sheet=1;mg.detail=0;sheet_dirty=1;return 1;}
    if(key&K_C){u8 who=dp.placed[dp.row*5+dp.col];if(who!=255)dp.unit=who;return 1;}
    if(key&K_F1)dp.unit=dp.unit?dp.unit-1:save.n-1;
    if(key&K_F5)dp.unit=dp.unit+1<save.n?dp.unit+1:0;
    if(key&K_LEFT)deploy_move(0,1);
    if(key&K_RIGHT)deploy_move(0,-1);
    if(key&K_UP)deploy_move(1,0);
    if(key&K_DOWN)deploy_move(-1,0);
    if(key&(K_A|K_ENTER)){
        if(deploy_place()){
            const u8 *cell=deploy_cell((u8)(dp.row*5+dp.col));
            tilog("deploy slot %u tile %u,%u face %u count %u",dp.unit,cell[1],cell[2],deploy_rules()[3],dp.n);
        }
    }
    if(key&K_B){u8 cell=(u8)(dp.row*5+dp.col);if(dp.placed[cell]!=255){
        tilog("deploy remove slot %u cell %u",dp.placed[cell],cell);dp.placed[cell]=255;dp.n--;}}
    if(key&K_D){
        if(deploy_two()&&!dp.n)dp.note=10;
        else if(deploy_two()&&!dp.squad){deploy_swap();dirty=1;swap_in=SWAP_FRAMES;}
        else if(deploy_ready())dp.confirm=1;else dp.note=4;
    }
    return 1;
}

static void deploy_tile(s16 x,s16 y,u8 valid,u8 selected)
{
    s16 row;
    // Only legal placement slabs; four-pixel sides make their thickness visible.
    if(!valid)return;
    y--;
    for(row=-4;row<=4;row++) {
        s16 half=9-2*(row<0?-row:row);
        draw_rect(x-half,y+row+4,2*half+1,1,C_WHITE);
        if(half>1) {
            draw_rect(x-half+1,y+row+4,half,1,C_DGRAY);
            draw_rect(x+1,y+row+4,half-1,1,C_BLACK);
        }
    }
    for(row=-4;row<=4;row++) {
        s16 half=9-2*(row<0?-row:row),rim=selected?2:1;
        draw_rect(x-half,y+row,2*half+1,1,C_WHITE);
        if(half>=rim)draw_rect(x-half+rim,y+row,2*(half-rim)+1,1,C_DGRAY);
    }
}

static void deploy_line(s16 x,s16 y,s16 end_x,s16 end_y,u8 color)
{
    s16 dx=abs(end_x-x),dy=-abs(end_y-y),sx=x<end_x?1:-1,sy=y<end_y?1:-1,error=dx+dy;
    for(;;) {
        s16 twice;
        draw_rect(x,y,1,1,color);if(x==end_x&&y==end_y)break;
        twice=error+error;
        if(twice>=dy){error+=dy;x+=sx;}
        if(twice<=dx){error+=dx;y+=sy;}
    }
}

static void deploy_rim(s16 x,s16 y,u8 color)
{
    deploy_line(x,y-4,x+9,y,color);deploy_line(x+9,y,x,y+4,color);
    deploy_line(x,y+4,x-9,y,color);deploy_line(x-9,y,x,y-4,color);
}

// Two-pixel contour selected in review A; keep the lower edge horizontal.
static void deploy_arrow_line(s16 x,s16 y,s16 ex,s16 ey,u8 color)
{
    deploy_line(x,y,ex,ey,color);deploy_line(x+1,y,ex+1,ey,color);
    deploy_line(x,y+1,ex,ey+1,color);deploy_line(x+1,y+1,ex+1,ey+1,color);
}

static void deploy_orientation(void)
{
    s16 i;
    // Ground-plane wedge below the grid, matching the source reference's slant.
    // Distinct from the hovering tile marker and from tactical unit facing.
    static const s16 x[3]={56,61,84},y[3]={75,87,87};
    for(i=0;i<3;i++) {
        s16 next=i==2?0:i+1;
        deploy_arrow_line(x[i]-1,y[i],x[next]-1,y[next],C_WHITE);
        deploy_arrow_line(x[i]+1,y[i],x[next]+1,y[next],C_WHITE);
        deploy_arrow_line(x[i],y[i]-1,x[next],y[next]-1,C_WHITE);
        deploy_arrow_line(x[i],y[i]+1,x[next],y[next]+1,C_WHITE);
    }
    for(i=0;i<3;i++){s16 next=i==2?0:i+1;deploy_arrow_line(x[i],y[i],x[next],y[next],C_BLACK);}
}

static void deploy_background(void)
{
    u8 r,c; s16 diagonal;
    draw_clear();
    if(!flowbank||!bank||!save.n){black(3,40,"Missing flow data");return;}
    heading(QS_TITLE(flowbank,deploy_stage));
    draw_rect(0,38,160,1,C_WHITE);
    black(2,45,dp.squad?"Squad 2":"Squad 1");black(2,52,"Limit");number(26,52,deploy_rules()[2]);
    black(2,59,"Left");
    black(2,66,deploy_two()&&!dp.squad?"ALPHA:next":"ALPHA:go");
    black(2,73,"ENTER:set");
    black(2,80,"DIAMOND:find");
    black(2,87,"MODE:sheet");
    // Full5x5 reference grid, outline only at ground level: no inactive slabs.
    for(r=0;r<5;r++)for(c=0;c<5;c++)deploy_rim(100+((s16)r-c)*9,88-((s16)r+c)*4,C_LGRAY);
    for(diagonal=8;diagonal>=0;diagonal--)for(r=0;r<5;r++) {
        s16 col=diagonal-r;
        if(col<0||col>=5)continue;
        c=(u8)col;
        deploy_tile(100+((s16)r-c)*9,86-diagonal*4,deploy_cell((u8)(r*5+c))[0],0);
    }
    // Finish every top perimeter after adjacent sides, including both extreme tips.
    for(r=0;r<5;r++)for(c=0;c<5;c++)if(deploy_cell((u8)(r*5+c))[0]) {
        s16 x=100+((s16)r-c)*9,y=85-((s16)r+c)*4;
        deploy_rim(x-1,y,C_DGRAY);deploy_rim(x+1,y,C_DGRAY);
        deploy_rim(x,y,C_WHITE);
    }
    deploy_orientation();
    draw_rect(0,93,160,1,C_BLACK);
}

// FFT greys the portrait of a unit already placed. The plate's own portrait (32x29 at its left,
// portrait32.inc) goes one step darker in place -- white, light grey, dark grey, black -- so no
// second picture is stored; the plate's black ground under it stays black.
static void deploy_dim_portrait(s16 top)
{
    u8 *l=(u8 *)rt_light+top*RT_PBYTES,*d=(u8 *)rt_dark+top*RT_PBYTES,r,b;
    for(r=0;r<29;r++,l+=RT_PBYTES,d+=RT_PBYTES)for(b=0;b<4;b++){u8 lo=l[b],hi=d[b];l[b]=(u8)(~lo|hi);d[b]=(u8)(lo|hi);}
}

void game_render(void)
{
    u8 r,c,placed;s16 diagonal;
    if(!flowbank||!bank||!save.n||!cache){draw_clear();draw_text(3,40,"Missing flow data / RAM",F_SMALL,C_BLACK);return;}
    if(deploy_sheet) {                   // a still page, drawn once into the cache
        u8 *buf=sheet_buf?sheet_buf:cache;
        if(sheet_dirty) {
            void *light=rt_light,*dark=rt_dark;
            rt_light=buf;rt_dark=buf+RT_PSIZE;
            draw_clear();mg.unit=dp.unit;
            plate_unit(unit(dp.unit),RT_NULL,0);
            unit_sheet_tabs(TAB_Y,tab_name,3,(u8)(deploy_sheet-1),save.n>1?"F1 F5":RT_NULL);
            body();
            if(deploy_sheet==1)status_page();else if(deploy_sheet==2)equip_page();else set_page();
            if(mg.detail)legend_panel();
            rt_light=light;rt_dark=dark;sheet_dirty=0;
        }
        memcpy(rt_light,buf,RT_PSIZE);memcpy(rt_dark,buf+RT_PSIZE,RT_PSIZE);
        return;
    }
    placed=deploy_where(dp.unit)!=255||deploy_other(dp.unit);
    if(dirty||stats_unit!=dp.unit||stats_placed!=placed) {
        void *light=rt_light,*dark=rt_dark;
        rt_light=cache;rt_dark=cache+RT_PSIZE;
        if(dirty)deploy_background();
        deploy_stats=stats(unit(dp.unit));stats_unit=dp.unit;stats_placed=placed;
        plate_unit(unit(dp.unit),RT_NULL,7);   // the sheet's own plate (unit_sheet.inc)
        if(placed)deploy_dim_portrait(7);
        rt_light=light;rt_dark=dark;dirty=0;
    }
    memcpy(rt_light,cache,RT_PSIZE);memcpy(rt_dark,cache+RT_PSIZE,RT_PSIZE);
    number(26,59,deploy_rules()[2]-dp.n);
    // White floor selection, underneath the actors; no hovering tile arrow.
    {
        s16 row,x=100+((s16)dp.row-dp.col)*9,y=85-((s16)dp.row+dp.col)*4;
        for(row=-4;row<=4;row++) {
            s16 half=9-2*(row<0?-row:row);
            draw_rect(x-half,y+row,2*half+1,1,C_WHITE);
        }
        deploy_rim(x,y,C_BLACK);
    }
    // Actors are sorted back-to-front too; later tiles cannot erase their feet.
    for(diagonal=8;diagonal>=0;diagonal--)for(r=0;r<5;r++) {
        s16 col=diagonal-r;u8 cell;
        if(col<0||col>=5)continue;
        c=(u8)col;cell=(u8)(r*5+c);
        if(dp.placed[cell]!=255&&!(dp.placed[cell]==dp.unit&&(rt_frame&8))) {
            const SaveUnit *u=unit(dp.placed[cell]);
            if(u->type==3)monster_actor(92+((s16)r-c)*9,63-diagonal*4,u);
            else actor(92+((s16)r-c)*9,63-diagonal*4,picture(u,career(u)));
        }
    }
    if(swap_in)deploy_swap_slide();
    if(deploy_two()&&!dp.confirm)deploy_squads();
    // The raised arrow clears the footer; keep its separator continuous.
    draw_rect(0,93,160,1,C_BLACK);
    text(2,95,dp.confirm?"ENTER:ok":"F1/F5:unit",C_BLACK,53);
    if(dp.squad&&!dp.confirm)text(50,95,"ESC:squad 1",C_BLACK,106);
    text(dp.squad&&!dp.confirm?112:91,95,dp.confirm?"SHIFT:back":"SHIFT:undo",C_BLACK,159);
    if(dp.confirm>2)no_yes_draw("Quit?",dp.confirm-2,rt_frame);
    else if(dp.confirm) {
        static const ChoiceLayout menu={65,43,94,27,3,CHOICE_TAB,3,1,0,6,10,8,157,-15,7};
        choice_frame(&menu,"Start battle?");
        choice_row(&menu,0,"Start Battle",C_BLACK);choice_row(&menu,1,"Return",C_BLACK);
        choice_cursor_animated(&menu,dp.confirm-1,rt_frame);
    } else if(dp.note) {
        static const char *const notes[]={"","Not a legal tile","Tile occupied","Squad full","Ramza must deploy","Save failed","An egg cannot fight","Unit away on mission","No way out of this one","In the other squad","Place one here first"};
        // over the plate, never over the grid: drawn there it hid the units placed behind
        // it, which read as taken off (3DS KCK_05)
        draw_rect(12,9,136,21,C_BLACK);draw_rect(13,10,134,19,C_WHITE);
        black(18,13,notes[dp.note]);
    }
    if(slide)deploy_slide();
}
