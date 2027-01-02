#include "title.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <limits.h>
static Save sample;
static void reset_files(void)
{
    u8 i;remove("ffslot.sav");remove("ffsave.sav");
    for(i=1;i<=3;i++){char name[24];snprintf(name,sizeof name,"%s.sav",save_slot_name(i));remove(name);}
}
static void press(u32 key){assert(sw_step(key));assert(sw_step(0));}
static void finish(u8 expected){assert(title_finish()==expected&&title_verified()==expected);title_cleanup();}
int main(void)
{
    char origin[PATH_MAX],folder[]="/tmp/fft-title-test-XXXXXX",path[PATH_MAX];Save back;
    FILE *f;u8 i;
    assert(getcwd(origin,sizeof origin));assert(mkdtemp(folder));
    for(i=0;i<3;i++) {
        const char *name=i==2?"ffcp.bin":i?"ffmg.bin":"fftitle.bin";
        snprintf(path,sizeof path,"%s/data/%s",origin,name);char target[PATH_MAX];
        snprintf(target,sizeof target,"%s/%s",folder,name);assert(!symlink(path,target));
    }
    assert(!chdir(folder));sw_init(0);assert(title_bank&&title_mg&&title_back&&title_draft);
    assert(title.screen==TITLE_MAIN&&!strcmp(SAVE_NAME,SAVE_SESSION_NAME));
    // Game Over (over_code.h): the letters, then who fell; a key ends them, the next leaves for
    // the menu, or the files where a chapter has no New Game. A name out of the bank shows none.
    for(i=0;i<3;i++) {
        u16 blank,whole;u8 n;
        sw_init(i==0?OVER_ARG|OVER_PARTY:i==1?OVER_ARG|OVER_FILES|(OVER_WHO+6):OVER_ARG|0xFF);
        assert(title.screen==TITLE_OVER&&sw_step(0));blank=sw_checksum();
        for(n=0;n<OVER_LETTER*4;n++)assert(sw_step(0));assert(sw_checksum()!=blank&&title.screen==TITLE_OVER);
        press(K_ENTER);assert(title.screen==TITLE_OVER&&title.over_t==OVER_END);whole=sw_checksum();
        for(n=0;n<200;n++)assert(sw_step(0));assert(sw_checksum()==whole);
        press(K_ENTER);assert(title.screen==(i==1?TITLE_FILES:TITLE_MAIN)&&!title.result);
        title_cleanup();
    }
    sw_init(0);
    // Continue on an empty slot is refused; SHIFT goes back.
    press(K_DOWN);press(K_ENTER);assert(title.action&&title.screen==TITLE_FILES);
    press(K_UP);assert(title.row==2);press(K_ENTER);assert(title.notice==1&&!title.result);
    press(K_B);press(K_B);assert(title.screen==TITLE_MAIN);
    // [MODE]: the entry's help (CHOICE_MENU.md rule 10, 3DS KCK_09); [shift] closes it and stays.
    press(K_MODE);assert(title.help&&title.screen==TITLE_MAIN&&title.row==1);
    if(getenv("SHOT_HELP"))sw_write_png(getenv("SHOT_HELP"),3);
    press(K_UP);assert(title.help&&!title.row);press(K_B);assert(!title.help&&title.screen==TITLE_MAIN);
    press(K_DOWN);
    // New Game: a fresh session at once, no slot chosen or written.
    press(K_UP);assert(!sw_step(K_ENTER));finish(1);
    assert(save_load(&back)&&!back.n&&back.money[2]==7&&back.money[3]==208);
    for(i=1;i<=3;i++)assert(!save_load_from(save_slot_name(i),&sample));
    {FILE *g=fopen("ffslot.sav","rb");assert(!g);}
    // Continue copies the chosen slot into the session; the slot itself is untouched.
    back.n=1;back.unit[0].type=2;back.unit[0].level=17;back.flags[0]=3;back.loc=7;
    assert(save_profile_set(&back,8,1));assert(save_profile_set(&back,9,2));
    save_raw_set(&back,0,1);
    back.poach[17]=255;back.poach[22]=7;
    prop_set_status(&back.missions.dispatches,30,PROP_COMPLETE|PROP_ATTEMPTED);
    prop_set_date(back.missions.completed_date,30,3*32+20);
    prop_set_date(back.missions.treasure_date,5,3*32+20);
    assert(rt_save("ffsave2",&back,sizeof back));sample=back;sample.unit[0].level=31;
    assert(rt_save("ffsave3",&sample,sizeof sample));
    sw_init(0);assert(title_slots[1].level==17&&title_slots[2].level==31);
    press(K_DOWN);press(K_ENTER);press(K_DOWN);press(K_DOWN);assert(!sw_step(K_ENTER));finish(2);
    assert(save_load(&back)&&back.unit[0].level==31&&save_raw_current(&back,0));
    assert(save_profile(&back,8)==1&&save_profile(&back,9)==2);
    assert(back.poach[17]==255&&back.poach[22]==7);
    assert(prop_date(back.missions.completed_date,30)==3*32+20);
    assert(prop_date(back.missions.treasure_date,5)==3*32+20);
    assert(save_load_from("ffsave3",&back)&&back.unit[0].level==31&&save_load_from("ffsave2",&back)&&back.unit[0].level==17);
    // Progress changes only the session...
    assert(save_load(&back));back.unit[0].level=40;assert(rt_save(SAVE_NAME,&back,sizeof back));
    assert(save_load_from("ffsave3",&sample)&&sample.unit[0].level==31);
    // ...until Save copies it into a slot: the last slot preselected, explicit overwrite.
    sw_init(3);assert(title.action==2&&title.row==2&&title_save_ready);
    assert(sw_step(K_ENTER)&&title.screen==TITLE_OVERWRITE&&title.answer==1);
    assert(sw_step(0));
    press(K_ENTER);assert(title.screen==TITLE_FILES);
    press(K_UP);assert(title.row==1);
    press(K_ENTER);assert(title.screen==TITLE_OVERWRITE);press(K_DOWN);
    assert(!sw_step(K_A));finish(3);
    assert(save_load_from("ffsave2",&back)&&back.unit[0].level==40&&save_raw_current(&back,0));
    assert(save_profile(&back,8)==1&&save_profile(&back,9)==2);
    assert(back.poach[17]==255&&back.poach[22]==7);
    assert(prop_date(back.missions.completed_date,30)==3*32+20);
    assert(prop_date(back.missions.treasure_date,5)==3*32+20);
    assert(save_load_from("ffsave3",&sample)&&sample.unit[0].level==31);
    sw_init(3);assert(!sw_step(K_B)&&!title.result);title_cleanup();
    // The world map's Load, ffttitle(4): asked first, [SHIFT] back to the map with nothing done.
    sw_init(4);assert(title.screen==TITLE_FILES&&title.action==1&&title.row==1);
    press(K_DOWN);press(K_ENTER);assert(title.screen==TITLE_OVERWRITE&&title.answer==1&&!title.result);
    if(getenv("SHOT_LOAD"))sw_write_png(getenv("SHOT_LOAD"),6);
    press(K_ENTER);assert(title.screen==TITLE_FILES&&save_load(&back)&&back.unit[0].level==40);
    press(K_UP);press(K_UP);press(K_ENTER);assert(title.notice==1&&!title.result);press(K_B);press(K_UP);
    press(K_ENTER);press(K_DOWN);assert(!sw_step(K_ENTER));finish(2);
    assert(save_load(&back)&&back.unit[0].level==31);
    sw_init(4);assert(!sw_step(K_B)&&!title.result);title_cleanup();
    // [ESC] on the title asks too: No first and selected, Yes under it.
    sw_init(0);press(K_ESC);assert(title.quit==1);press(K_ENTER);assert(!title.quit);
    press(K_ESC);press(K_B);assert(!title.quit);press(K_ESC);press(K_DOWN);assert(title.quit==2&&!sw_step(K_ENTER)&&!title.result);title_cleanup();
    // An old-format slot is converted into the session on Continue, the slot left as it was.
    reset_files();memcpy(sample.magic,"FSV2",4);sample.unit[0].level=22;
    assert(rt_save("ffsave1",&sample,SAVE_V2_BYTES));sw_init(2);
    assert(title_slots[0].kind==SLOT_VALID&&title_slots[0].level==22);assert(!sw_step(K_ENTER));finish(2);
    assert(save_load(&back)&&back.unit[0].level==22&&back.money[2]==7&&back.money[3]==208);
    f=fopen("ffsave1.sav","rb");assert(f);assert(fseek(f,0,SEEK_END)==0&&ftell(f)==SAVE_V2_BYTES);fclose(f);
    // Invalid metadata is ignored; corrupt data cannot be continued.
    {const u8 bad[]={ 'F','S','L','1',4,0 };assert(rt_save(SAVE_SELECT_NAME,bad,sizeof bad));}
    reset_files();memcpy(sample.magic,"BAD!",4);
    assert(rt_save("ffsave3",&sample,sizeof sample));sw_init(2);assert(title_slots[2].kind==SLOT_DAMAGED);
    press(K_UP);press(K_ENTER);assert(title.notice==2&&!title.result);
    title_cleanup();reset_files();remove("fftitle.bin");remove("ffmg.bin");remove("ffcp.bin");assert(!chdir(origin));assert(!rmdir(folder));
    puts("Title: session New Game/Continue/Save, slots written only by Save, overwrite cancellation/confirmation, old-format conversion, invalid data and metadata passed");
    return 0;
}
