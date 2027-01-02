#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
static unsigned char fail_picture; // only armed for game_scenario's picture allocation
static void *scene_malloc(size_t bytes){return fail_picture?NULL:malloc(bytes);}
static int text_lines, text_hidden, text_front = -1;   // the card's lines drawn this frame
#define SCENE_TEXT_HOOK(sweep, front) \
    (text_lines++, text_hidden += (sweep) <= 0, text_front = (front))
#define malloc scene_malloc
#include "scene.c"
#undef malloc
#include "../../../runtime/platform-sw/rt_sw.h"
static void press(u32 k){assert(sw_step(k));assert(sw_step(0));}
int main(void)
{
    unsigned i;u8 prior;
    // ffs0, Orbonne's title and chapel (opening/data)
    assert(!chdir("../opening/data"));
    sw_init(0);assert(st.open_stage==OPEN_TITLE);
    assert(vbuf&&picture_bytes==6U*20*180); // the chapel, up to its vault; widest picture in this set, not the engine maximum
    press(K_ENTER);assert(st.open_stage==OPEN_TITLE);   // the launch key cannot hide the title
    for(i=0;i<110;i++)assert(sw_step(0));
    press(K_ENTER);assert(st.open_stage==OPEN_TITLE&&st.open_clock>120);  // ENTER starts the wipe
    for(i=0;i<40&&st.open_stage==OPEN_TITLE;i++)assert(sw_step(0));
    assert(st.open_stage==OPEN_CHAPEL);                // ...and the title leaves once wiped
    {   // the window comes down from the vault a row at a time, then the first line opens
        s16 v=st.open_vpan,top=v,n;
        for(i=0;i<400&&!W->dialog_n;i++){
            assert(sw_step(0));n=st.open_vpan;assert(n==v||n==v+1);v=n;
        }
        assert(!top&&v==80&&i>200&&i<300);
    }
    for(i=0;i<30;i++)assert(sw_step(0));
    assert(st.open_reveal>30);press(K_CATALOG);assert(st.open_white);
    press(K_CATALOG);assert(!st.open_white);
    for(i=0;i<10;i++)assert(sw_step(0));
    prior=st.open_beat;press(K_ENTER);press(K_ENTER);assert(st.open_beat>prior);
    for(i=0;i<4000&&sw_step(i%2?0:K_ENTER);i++){}  // every chapel message, then the fade
    assert(i<4000&&chapter_completed());
    sw_init(0);for(i=0;i<110;i++)assert(sw_step(0));press(K_ENTER);
    for(i=0;i<40&&st.open_stage==OPEN_TITLE;i++)assert(sw_step(0));   // the wipe
    press(K_B);assert(st.skip_ask==1&&!chapter_completed());   // SHIFT asks as ESC does: no scene is cut by one key
    press(K_B);assert(!st.skip_ask);press(K_B);press(K_UP);assert(!sw_step(K_ENTER)&&chapter_completed());
    // ESC asks "Skip scene?": No (default) or SHIFT/ESC resumes, Yes ends it as played through.
    sw_init(0);assert(sw_step(K_ESC)&&st.skip_ask==1);assert(sw_step(0));
    press(K_ENTER);assert(!st.skip_ask&&!chapter_completed());
    assert(sw_step(K_ESC)&&st.skip_ask);assert(sw_step(0));assert(sw_step(K_ESC)&&!st.skip_ask);assert(sw_step(0));
    assert(sw_step(K_ESC));assert(sw_step(0));assert(sw_step(K_DOWN)&&st.skip_ask==2);assert(sw_step(0));
    assert(!sw_step(K_ENTER)&&chapter_completed());
    // ffs1: the narration and the dark chapter/location titles over the hall and its people, then the scene.
    {   // (read once and kept: the abduction, a scene of ffsa, is played on Orbonne's battle views)
        static const char *const views[]={"ffov0","ffov1","ffov2","ffov3","ffoa","ffoi","ffod"};
        for(i=0;i<7;i++)assert(rt_file(views[i],RT_NULL));
    }
    assert(!chdir("../../campaign/data"));
    sw_init(1);assert(st.open_stage==OPEN_CHAPEL&&!st.open_fade);   // (the loading picture fades it in)
    assert(vbuf&&picture_bytes==6U*23*108);
    assert(!st.open_pan&&st.open_vpan==8); // its first beat's window; the fade-in flag must never become a camera offset
    assert(step_at(0)[0]==STEP_NARRATE&&step_at(1)[0]==STEP_OVERLAY);
    assert(step_at(2)[0]==STEP_OVERLAY&&step_at(3)[0]==STEP_PLAY);
    for(i=0;i<10;i++)assert(sw_step(0));
    assert(!st.open_fade);
    {
        // Both directions and a target not divisible by8: settle exactly.
        static const u8 script[]={0,1,0,4,0,0,0,3};
        const u8 *prior_story=opening_story;u8 prior_beat=st.open_beat,start;
        opening_story=script;st.open_beat=0;
        for(start=0;start<24;start++) {
            st.open_pan=start;st.tick=0;
            for(i=0;i<8;i++)opening_positions();
            assert(st.open_pan==(PIC_TALL?0:3));   // (a tall picture's window: whole bytes)
        }
        opening_story=prior_story;st.open_beat=prior_beat;st.open_pan=0;
    }
    for(i=0;i<1000&&st.step==0;i++)assert(sw_step(i%2?0:K_ENTER));
    assert(st.step==1&&st.open_stage==OPEN_DONE);
    for(i=0;i<30;i++)assert(sw_step(0));
    press(K_ENTER);assert(st.step==1&&st.open_clock>120);   // ENTER starts the card's wipe
    for(i=0;i<40&&st.step==1;i++)assert(sw_step(0));
    assert(st.step==2);
    for(i=0;i<30;i++)assert(sw_step(0));
    press(K_ENTER);
    for(i=0;i<40&&st.step==2;i++)assert(sw_step(0));
    assert(st.step==3&&st.open_stage==OPEN_CHAPEL);
    for(i=0;i<2000&&sw_step(i%2?0:K_ENTER);i++){}
    assert(i<2000&&chapter_completed());
    {   // ffsa, then ffsb, the chapter's stories, sixteen a variable: fftscn(16), (17)...; none past the last
        u8 k,n=0;
        for(k=0;k<32;k++){game_scenario((u16)(16+k));if(!set)break;assert(st.step<RD16(set,5)&&(step_at(st.step)[0]==STEP_PLAY||step_at(st.step)[0]==STEP_NARRATE)&&!scene_water==(step_at((u8)(step_at(0)[0]==STEP_SPLIT))[0]!=STEP_WATER));
            for(i=st.step;i<RD16(set,5)&&step_at((u8)i)[0]!=STEP_FLAG;i++){}
            assert(i>=RD16(set,5)-1);n++;   // (Wiegraf's sets no flag; the abduction plays five shots)
            for(i=0;i<20000&&sw_step(i%2?0:K_ENTER);i++){}assert(i>100&&i<20000&&chapter_completed());}   // each plays to its end
        assert(n==RD16((const u8 *)rt_file("ffsa",RT_NULL),2)+RD16((const u8 *)rt_file("ffsb",RT_NULL),2));for(;k<32;k++){game_scenario((u16)(16+k));assert(!set);}
    }
    {   // Igros face to face (a SPLIT step): each half is the ordinary view at its own camera, the line
        // between them (a glint on it is dropped whole); the halves meet again and the line goes away.
        static u8 cut[2][RT_H*RT_PBYTES],one[2][2][RT_H*RT_PBYTES];
        u8 seen=0,over=0;
        game_scenario(19);assert(set&&split_step);
        for(i=0;i<20000&&!over;i++){
            assert(sw_step(i%2?0:K_ENTER));
            if(split_on&&!seen&&opening_beat()[2]>30&&st.open_clock>20){
                u8 h,p;s16 x,y,v=st.open_vpan;u8 pan=st.open_pan;
                for(h=0;h<4;h++)assert(split_cam[h]==split_step[4+h]);
                game_render();memcpy(cut[0],rt_light,sizeof cut[0]);memcpy(cut[1],rt_dark,sizeof cut[1]);
                split_on=0;
                for(h=0;h<2;h++){
                    st.open_pan=(u8)split_cam[2*h];st.open_vpan=split_cam[2*h+1];game_render();
                    memcpy(one[h][0],rt_light,sizeof cut[0]);memcpy(one[h][1],rt_dark,sizeof cut[1]);
                }
                split_on=1;st.open_pan=pan;st.open_vpan=v;seen=1;
                assert(memcmp(one[0],one[1],sizeof one[0]));
                for(p=0;p<2;p++)for(y=0;y<100;y++)for(x=0;x<160;x++){
                    s16 at=y*RT_PBYTES+(x>>3),d=x-(87-14*y/99);u8 b=(u8)(0x80>>(x&7));
                    assert(d==-2||d==2||!(cut[p][at]&b)==(d<-1?!(one[0][p][at]&b):d>1?!(one[1][p][at]&b):d!=0));
                }
            }
            over=seen&&!split_on;
        }
        assert(over&&st.open_beat>=split_step[3]&&!chapter_completed());
    }
    {   // A scene fades to full black through the greys, never through dots (scene_fade.inc): all the
        // pixels of a level come out alike, darker at each step.
        static const u8 want[3][4]={{1,2,3,3},{2,3,3,3},{3,3,3,3}};
        u8 f;
        for(f=1;f<17;f++){
            u8 k=(u8)(f<9?f:17-f),r,c,b;k=k>6?2:k>3;
            for(r=0;r<100;r++)for(c=0;c<20;c++){((u8 *)rt_light)[r*RT_PBYTES+c]=0x55;((u8 *)rt_dark)[r*RT_PBYTES+c]=0x33;}
            scene_fade(f);
            for(r=0;r<100;r++)for(c=0;c<20;c++)for(b=0;b<8;b++){
                u8 l=((u8 *)rt_light)[r*RT_PBYTES+c]>>(7-b)&1,d=((u8 *)rt_dark)[r*RT_PBYTES+c]>>(7-b)&1;
                assert(l+2*d==want[k][b&3]);
            }
        }
    }
    {   // ffs9, Alazlam's introduction (tools/prologue.py): a picture and its lines under it,
        // letter by letter; [ENTER] completes the page, then turns it; four pictures, each replacing
        // the one before from the bottom up, never through black
        int pages=0;u8 beat,turned=0,top[20];
        sw_init(9);assert(set&&CAPTION&&st.set_id==9&&!st.open_fade);
        for(i=0;i<30;i++)assert(sw_step(0));
        assert(W->dialog_n==2&&st.open_reveal>10&&st.open_reveal<W->dialog_total);
        press(K_ENTER);assert(st.open_reveal==W->dialog_total&&!st.open_beat);
        press(K_ENTER);assert(st.open_beat==1&&!st.step);
        for(i=0;i<4000&&!st.done;i++){
            beat=(u8)(st.step*16+st.open_beat);assert(W->dialog_n<=4);
            memcpy(top,rt_light+30*RT_PBYTES,20);
            sw_step(i%2?0:K_ENTER);pages+=beat!=(u8)(st.step*16+st.open_beat);
            if(!st.done&&st.step!=beat/16){
                turned++;assert(st.open_fade==DISSOLVE&&!memcmp(top,rt_light+30*RT_PBYTES,20));
                while(st.open_fade){assert(st.open_fade>=DISSOLVE);assert(sw_step(0));}
            }
        }
        assert(st.done==1&&st.step==4&&pages==10&&turned==3);          // the 11 kept, one already turned, the end
        sw_init(9);for(i=0;i<20;i++)assert(sw_step(0));     // skipped whole, asked first
        press(K_ESC);assert(st.skip_ask==1);press(K_DOWN);assert(st.skip_ask==2);
        assert(!sw_step(K_ENTER)&&chapter_completed());
    }
    fail_picture=1;game_scenario(0);assert(!set&&!vbuf&&!picture_bytes&&W&&acache);
    fail_picture=0;game_scenario(0);assert(vbuf&&picture_bytes==6U*20*180);
    game_scenario(1);assert(vbuf&&picture_bytes==6U*23*108); // shrink on same-process reuse
    {   // A title card over a picture goes out as it came in (skill ti-art-refs): the text is
        // there in the hold, then wiped left to right to its background before the card leaves --
        // read from the render's own numbers (SCENE_TEXT_HOOK), not the pixels: overlay_wipe
        // leaves no text once its front is 6 dithered pixels past the screen's 160.
        int last = -1;
        sw_init(1);
        for(i=0;i<1000&&st.step==0;i++)assert(sw_step(i%2?0:K_ENTER));
        for(i=0;i<110&&st.open_clock<110;i++)assert(sw_step(0));
        text_lines=text_hidden=0;assert(sw_step(0));
        assert(text_lines&&!text_hidden&&text_front==0);         // every line revealed, no wipe
        while(step_at(st.step)[0]==STEP_OVERLAY){text_front=-1;assert(sw_step(0));if(text_front>=0)last=text_front;}
        assert(last>=160+6);                                      // wiped whole before it left
    }
    sw_init(2);assert(step_at(0)[0]==STEP_OVERLAY);
    press(K_ENTER);assert(!chapter_completed());
    for(i=0;i<160&&sw_step(0);i++){}
    assert(i<160&&chapter_completed());
    assert(text_front==0&&!scene_leave());      // a set that is only a name leaves it on screen
    {
        // Title/card-only sets reserve no picture; reject a narrower-than-LCD
        // picture before allocating or asking the decoder to write anything.
        char folder[]="/tmp/fft-scene-memory-XXXXXX",cwd[4096];FILE *f;
        u8 card[22]={'F','S','C','1',0,0,0,0,0,0,0,1,STEP_CARD,0,0,20,0,0,0,0,0,0};
        assert(getcwd(cwd,sizeof cwd)&&mkdtemp(folder)&&!chdir(folder));
        f=fopen("ffs3.bin","wb");assert(f&&fwrite(card,1,sizeof card,f)==sizeof card);fclose(f);
        game_scenario(3);assert(set&&!vbuf&&!picture_bytes&&st.open_stage==OPEN_DONE);
        card[12]=STEP_STORY;card[17]=19;
        f=fopen("ffs4.bin","wb");assert(f&&fwrite(card,1,sizeof card,f)==sizeof card);fclose(f);
        game_scenario(4);assert(!set&&!vbuf&&!picture_bytes);
        assert(!unlink("ffs3.bin")&&!unlink("ffs4.bin")&&!chdir(cwd)&&!rmdir(folder));
    }
    release();assert(!W&&!vbuf&&!acache&&!picture_bytes);
    printf("Scene player: chapel, narration, timed titles, Academy, Gariland and the skip prompt passed\n");
    return 0;
}
