static int hand_x = -1, hand_y = -1;     // the confirm menu's animated glove, this frame
#define CHOICE_HAND_HOOK(x, y) (hand_x = (x), hand_y = (y))
#include "deploy.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
int main(void)
{
    Save old,back;u8 i,cells[8],n=0;u8 reserve[2][sizeof(SaveUnit)];
    if(access("ffflow.bin",R_OK))assert(!chdir("data"));
    remove("ffsave.sav");sw_init(0);
    assert(sizeof(SaveUnit)==176&&sizeof(Save)==4684);
    assert(save.n==7&&qlong(save.money)==2000&&dp.n==1&&deploy_where(0)==8);
    {   // The entrance (deploy_slide): the plate comes down and the grid up, over black, in
        // SLIDE_FRAMES frames; a row on the way is the settled picture's, 13/4 rows a frame off.
        u8 seen[2][20],k;const u8 *l=(const u8 *)rt_light;
        while(slide>4)assert(sw_step(0));
        memcpy(seen[0],l+20*RT_PBYTES,20);memcpy(seen[1],l+80*RT_PBYTES,20);
        for(k=0;k<20;k++)assert(l[38*RT_PBYTES+k]==255&&l[39*RT_PBYTES+k]==255);
        while(slide)assert(sw_step(0));
        assert(!memcmp(seen[0],l+33*RT_PBYTES,20)&&!memcmp(seen[1],l+67*RT_PBYTES,6));
    }
    // A placed unit's plate portrait is the same portrait one step darker (deploy_dim_portrait):
    // Ramza, placed from the start, against Ramza taken back; nothing else of the plate moves.
    {
        u8 dark[2][29*4],moved=0,r,b;
        const u8 *l=(const u8 *)rt_light,*d=(const u8 *)rt_dark;
        assert(dp.unit==0&&sw_step(0));
        for(r=0;r<29;r++)for(b=0;b<4;b++){dark[0][r*4+b]=l[(7+r)*RT_PBYTES+b];dark[1][r*4+b]=d[(7+r)*RT_PBYTES+b];}
        dp.placed[deploy_where(0)]=255;dp.n--;assert(sw_step(0));
        for(r=0;r<29;r++)for(b=0;b<4;b++) {
            u8 lo=l[(7+r)*RT_PBYTES+b],hi=d[(7+r)*RT_PBYTES+b];
            assert(dark[0][r*4+b]==(u8)(~lo|hi)&&dark[1][r*4+b]==(u8)(lo|hi));
            moved|=dark[0][r*4+b]!=lo||dark[1][r*4+b]!=hi;
        }
        assert(moved);
        deploy_init();assert(sw_step(0)&&dp.n==1&&deploy_where(0)==8);
    }
    assert(sw_step(K_F1)&&dp.unit==6);assert(sw_step(0));
    assert(sw_step(K_F5)&&dp.unit==0);assert(sw_step(0));
    // Real direction inputs cannot leave the legal bitmap or raise a tile error.
    for(i=0;i<80;i++) {
        static const u32 arrows[4]={K_LEFT,K_UP,K_RIGHT,K_DOWN};
        assert(sw_step(arrows[(i/5)&3])&&sw_step(0));
        assert(deploy_cell((u8)(dp.row*5+dp.col))[0]&&!dp.note);
    }
    deploy_init();assert(sw_step(0));
    assert(sw_step(K_F1)&&dp.unit==6&&sw_step(0));
    assert(sw_step(K_LEFT)&&sw_step(0));assert(sw_step(K_A)&&dp.n==2&&sw_step(0));
    deploy_init();assert(sw_step(0)&&dp.n==1);
    for(i=0;i<25;i++)if(deploy_cell(i)[0])cells[n++]=i;
    assert(n==8&&deploy_ready());
    dp.row=dp.col=0;assert(!deploy_place()&&dp.n==1);
    for(i=0;i<5;i++){dp.unit=i;dp.row=cells[i]/5;dp.col=cells[i]%5;assert(deploy_place());}
    assert(dp.n==5&&deploy_ready());
    // Confirmation is a real choice menu: wrap, return, SHIFT/ESC cancellation,
    // no file/state commit until Start Battle is explicitly selected.
    assert(sw_step(0)&&sw_step(K_D)&&dp.confirm==1);
    {
        Save frozen=save;Deployment placed=dp;
        int first_x,first_y;u8 f,moved=0;            // the glove sways (CHOICE_HAND_HOOK), period 32
        hand_x=-1;assert(sw_step(0)&&hand_x>=0);first_x=hand_x;first_y=hand_y;
        for(f=0;f<32;f++){assert(sw_step(0)&&hand_y==first_y);moved|=hand_x!=first_x;}
        assert(moved&&hand_x==first_x);
        assert(!memcmp(&frozen,&save,sizeof save)&&!memcmp(&placed,&dp,sizeof dp));
    }
    assert(sw_step(0)&&sw_step(K_UP)&&dp.confirm==2);
    assert(sw_step(0)&&sw_step(K_DOWN)&&dp.confirm==1);
    assert(sw_step(0)&&sw_step(K_DOWN)&&dp.confirm==2);
    assert(sw_step(0)&&sw_step(K_ENTER)&&!dp.confirm&&!dp.done);
    assert(access("ffsave.sav",F_OK));
    assert(sw_step(0)&&sw_step(K_D)&&dp.confirm==1);
    assert(sw_step(0)&&sw_step(K_ESC)&&!dp.confirm&&!dp.done);
    // [ESC] on the grid asks before it leaves: No first and selected.
    assert(sw_step(0)&&sw_step(K_ESC)&&dp.confirm==3&&sw_step(0)&&sw_step(K_ENTER)&&!dp.confirm);
    assert(sw_step(0)&&sw_step(K_ESC)&&sw_step(0)&&sw_step(K_DOWN)&&dp.confirm==4&&sw_step(0)&&sw_step(K_B)&&!dp.confirm);
    assert(sw_step(0)&&sw_step(K_D)&&dp.confirm==1);
    assert(sw_step(0)&&sw_step(K_B)&&!dp.confirm&&!dp.done);
    assert(sw_step(0)&&sw_step(K_D)&&dp.confirm==1); // physical ALPHA
    assert(sw_step(0)&&sw_step(K_B)&&!dp.confirm);
    // [MODE] / [APPS] open the unit's sheet, read only, not a second start key; [diamond] finds
    // the unit on the cursor's tile (3DS KCK_06, and its KO of 2026-12-07).
    {
        Save frozen=save;Deployment placed=dp;
        static u8 grid[2*RT_PSIZE];
        u8 here=dp.row*5+dp.col,c,other=255;
        for(c=0;c<25;c++)if(dp.placed[c]!=255&&dp.placed[c]!=dp.unit){other=c;break;}
        assert(other!=255);
        dp.row=other/5;dp.col=other%5;
        assert(sw_step(0)&&sw_step(K_C)&&dp.unit==placed.placed[other]&&!deploy_sheet&&!dp.confirm);
        dp.row=placed.row;dp.col=placed.col;
        for(c=0;c<25;c++)if(dp.placed[c]==255){dp.row=c/5;dp.col=c%5;break;}
        assert(sw_step(0)&&sw_step(K_C)&&dp.unit==placed.placed[other]&&!deploy_sheet);   // an empty tile: nobody
        dp.unit=placed.unit;dp.row=here/5;dp.col=here%5;
        assert(sw_step(0));memcpy(grid,cache,sizeof grid);
        assert(sw_step(0)&&sw_step(K_MODE)&&deploy_sheet==1&&!dp.confirm&&sheet_buf);
        assert(sw_step(0)&&!memcmp(grid,cache,sizeof grid));    // the grid's picture is kept
        assert(sw_step(0)&&sw_step(K_MODE)&&mg.detail&&sw_step(0)&&sw_step(K_B)&&!mg.detail&&deploy_sheet==1);
        assert(sw_step(0)&&sw_step(K_RIGHT)&&deploy_sheet==2&&sw_step(0)&&sw_step(K_RIGHT)&&deploy_sheet==3);
        assert(sw_step(0)&&sw_step(K_RIGHT)&&deploy_sheet==1&&sw_step(0)&&sw_step(K_LEFT)&&deploy_sheet==3);
        assert(sw_step(0)&&sw_step(K_ENTER)&&sw_step(0)&&sw_step(K_A)&&sw_step(0)&&sw_step(K_D)&&deploy_sheet==3);
        assert(sw_step(0)&&sw_step(K_F5)&&dp.unit==placed.unit+1&&deploy_sheet==3);
        assert(sw_step(0)&&sw_step(K_B)&&!deploy_sheet&&dp.unit==placed.unit+1&&!dp.confirm&&!dp.done);
        assert(!sheet_buf&&!dirty);                                // closing redraws no grid
        assert(!memcmp(&frozen,&save,sizeof save)&&!memcmp(placed.placed,dp.placed,sizeof dp.placed)&&dp.n==placed.n);
        assert(sw_step(0)&&sw_step(K_MODE)&&deploy_sheet&&sw_step(0)&&sw_step(K_ESC)&&!deploy_sheet&&!dp.done);
        assert(sw_step(0)&&sw_step(K_APPS)&&deploy_sheet&&sw_step(0)&&sw_step(K_APPS)&&!deploy_sheet);
        assert(sw_step(0)&&sw_step(K_MODE)&&deploy_sheet&&sw_step(0)&&sw_step(K_C)&&deploy_sheet==1&&sw_step(0)&&sw_step(K_B)&&!deploy_sheet);   // [diamond] stays
        dp.unit=placed.unit;
    }
    // A note closed with [shift] takes nobody off the tile it is about (3DS KCK_05).
    {
        u8 other=dp.placed[cells[1]]==dp.unit?cells[2]:cells[1],who=dp.placed[other];
        dp.row=other/5;dp.col=other%5;
        assert(who!=255&&who!=dp.unit&&sw_step(0)&&sw_step(K_ENTER)&&dp.note==2&&dp.n==5);
        assert(sw_step(0)&&sw_step(K_B)&&!dp.note&&dp.placed[other]==who&&dp.n==5);
        assert(sw_step(0)&&sw_step(K_ENTER)&&dp.note==2&&sw_step(0)&&sw_step(K_ESC)&&!dp.note&&!dp.done&&dp.placed[other]==who);
        assert(sw_step(0)&&sw_step(K_B)&&dp.placed[other]==255&&dp.n==4);   // [shift] alone still undoes
        dp.placed[other]=who;dp.n=5;
    }
    assert(save.flow!=2);
    dp.unit=5;dp.row=cells[5]/5;dp.col=cells[5]%5;assert(!deploy_place()&&dp.n==5);
    memcpy(reserve[0],&save.unit[5],sizeof(SaveUnit));memcpy(reserve[1],&save.unit[6],sizeof(SaveUnit));
    assert(deploy_commit());assert(rt_load(SAVE_NAME,&back,sizeof back));
    assert(back.n==7&&back.deploy_n==5&&back.flow==2&&qword(back.deploy_battle)==200);
    assert(!memcmp(reserve[0],&back.unit[5],sizeof(SaveUnit))&&!memcmp(reserve[1],&back.unit[6],sizeof(SaveUnit)));
    sw_init(0);assert(dp.n==5&&save.n==7&&deploy_ready());
    // Mandatory Ramza is checked on confirmation, including a partially filled squad.
    dp.placed[deploy_where(0)]=255;dp.n--;assert(!deploy_commit());
    // Actual old-format load: same full roster/flags/items, new balance initialized.
    old=back;old.flags[3]=0x40;old.inv[7]=19;memcpy(old.magic,"FSV2",4);
    assert(rt_save(SAVE_NAME,&old,SAVE_V2_BYTES));
    assert(save_load(&back)&&back.flags[3]==0x40&&back.inv[7]==19&&back.n==7&&qlong(back.money)==2000);
    assert(!memcmp(old.unit,back.unit,sizeof old.unit));
    // [MODE] opens nothing: the source's deployment has no Formation or equipment (QA 2026-12-05).
    remove("ffsave.sav");sw_init(0);assert(sw_step(0)&&dp.n==1);
    {Deployment before=dp;assert(sw_step(K_MODE)&&!dp.done&&!memcmp(&before,&dp,sizeof dp));}
    // Two squads (the Cellar of Sand Mouse, door 1700): [ALPHA] goes on to the second one's grid,
    // [ESC] back to the first; two units at most in each, a unit in one alone, the battle asked for
    // on the second, five fields a unit saved at the tiles of both.
    remove("ffsave.sav");sw_init(1700);while(slide)assert(sw_step(0));
    {
        u8 k,ways=0,home[2]={255,255};
        assert(deploy_two()&&!dp.squad&&dp.n==1&&dp.placed[deploy_rules()[79]]==0&&deploy_rules()[2]==2);
        for(i=0;i<25;i++)if(deploy_cell(i)[0]&&dp.placed[i]==255){home[0]=i;break;}
        dp.unit=1;dp.row=home[0]/5;dp.col=home[0]%5;assert(deploy_place()&&dp.n==2);
        for(i=0;i<25;i++)if(deploy_cell(i)[0])ways++;
        assert(ways==7);
        assert(sw_step(0)&&sw_step(K_D)&&dp.squad==1&&swap_in&&!dp.confirm&&!dp.n&&deploy_rules()[2]==2);
        while(swap_in)assert(sw_step(0));                                   // it comes in: no key
        assert(dp.unit!=0&&dp.unit!=1&&deploy_cell((u8)(dp.row*5+dp.col))[0]);
        for(i=0,ways=0;i<25;i++)if(deploy_cell(i)[0]){ways++;if(home[1]==255)home[1]=i;}
        assert(ways==7);
        assert(sw_step(0)&&sw_step(K_D)&&!dp.confirm&&dp.note==10);        // nobody in it yet
        assert(sw_step(0)&&sw_step(K_A)&&!dp.note);
        k=dp.unit;dp.unit=0;assert(!deploy_place()&&dp.note==9&&!dp.n);    // Ramza is in the first
        dp.note=0;dp.unit=k;assert(sw_step(0)&&sw_step(K_A)&&dp.n==1);
        assert(sw_step(0)&&sw_step(K_ESC)&&!dp.squad&&dp.n==2&&deploy_where(0)!=255);
        while(swap_in)assert(sw_step(0));
        assert(sw_step(0)&&sw_step(K_D)&&dp.squad==1&&dp.n==1);
        while(swap_in)assert(sw_step(0));
        assert(sw_step(0)&&sw_step(K_D)&&dp.confirm==1&&sw_step(0));
        assert(!sw_step(K_ENTER)&&dp.done);
    }
    assert(rt_load(SAVE_NAME,&back,sizeof back)&&back.deploy_n==3&&qword(back.deploy_battle)==1700);
    // (the second squad's first: it is the one on screen when the battle is asked for)
    assert(back.deploy[0][1]>2&&back.deploy[1][1]<2&&back.deploy[2][1]<2);
    assert(back.deploy[1][3]==back.deploy[2][3]&&back.deploy[0][3]!=back.deploy[1][3]&&back.deploy[0][3]<4&&back.deploy[1][3]<4);
    for(i=1,n=0;i<3;i++)n|=(u8)(1<<back.deploy[i][0]);
    assert(n==3&&back.deploy[0][0]>1);
    sw_init(1700);assert(!dp.squad&&dp.n==2&&deploy_ready());deploy_swap();assert(dp.squad&&dp.n==1);
    remove("ffsave.sav");puts("Deployment: source Ramza/six recruits, automatic mandatory slot, legal grid, capacity, reserves, explicit save, resume and FSV2 migration passed");
    return 0;
}
