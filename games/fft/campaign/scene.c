// The scene player (fftscn, ENGINE.md): what a chapter shows between battles, read from a scene
// set (tools/scenes.py): a title, scripted beats over a fixed picture with depth (Orbonne's
// chapel: actors walking behind its pillars, dialogue), a chapter card. fftscn(k) plays ffs<k>
// and returns 1 once it is over. ESC asks "Skip scene?" (No/Yes): Yes ends it as if played
// through (same flow written). The beats, dialogue, text and actor bank are the
// battle engine's own code (../beats.inc, ../text.inc, ../actors.inc).
#include "../../../runtime/core/rt.h"
#include "../core_limits.h"
#include "../units.h"
#include "../ui_common.h"
#include <stdlib.h>
#include <string.h>
#include "../base.inc"
#include "../resource_file.h"
#include "../route_part.h"
#include "../view_format.h"
#include "../view_window.inc"
#include "../identity_pool.h"
#include "save.h"
#include "../scene_fade.inc"
#include "story_choice.h"
#include "story_choice_file.h"
#include "flow.h"
#include "flow_draw.inc"
#include "../../../lib/tilog.h"

#ifdef RT_CYCLES
#include "../../../tools/m68kbench/bench.h"
#define ZB(n) BENCH_BEGIN(n)
#define ZE(n) BENCH_END(n)
#else
#define ZB(n)
#define ZE(n)
#endif

enum { STEP_TITLE = 1, STEP_STORY, STEP_CARD, STEP_NARRATE, STEP_OVERLAY, STEP_CHOICE, STEP_BRANCH, STEP_WATER, STEP_PLAY, STEP_FLAG, STEP_RAIN, STEP_VIEW, STEP_SPLIT, STEP_TURN, STEP_BLAST };
enum { OPEN_PLAY, OPEN_TITLE, OPEN_CHAPEL, OPEN_GATE, OPEN_AFTER, OPEN_DONE, OPEN_BANTER, OPEN_CHOICE };
#define NUNIT FFT_CORE_UNIT_MAX         // scripted role capacity; beats carry their own counts
#define COVER_H UNIT_SH
typedef struct { s16 x, y; u8 depth, rot, r0, r1, wet; u16 cm[COVER_H]; } Cover;
typedef struct { s16 x, y; u8 depth; } Feet;

typedef struct {
    u8 step, open_stage, open_beat, open_clock, open_white;
    u16 open_reveal, open_offset, open_seen, tick;
    u8 open_pan, open_fade, open_next, done;
    s16 open_vpan;                      // rows scrolled down a tall picture (beats.inc), < 0 in its sky
    u8 open_top;                        // the dialogue box at the top (beats.inc DLG_TOP_KEY)
    s16 camx, camy;                     // (beats.inc: map scenes only)
    u8 choice_row,choice_error,choice_armed;
    // read by the 3DS emulator's sounds (tools/ti3ds/src/audio_screens.c, current/audio.md)
    u8 set_id, skip_ask;                // the set played; the skip prompt: 0 closed, 1 No / 2 Yes
} State;
State st;

#define ACTOR_SLOTS (NUNIT + 2)
#define ACTOR_UNITS NUNIT
#define ACTOR_KEY(logical) RD16(amap, logical)   // the set's pose table (ffoa: logical -> frame)
#include "../actors.h"

typedef struct {
    ACTOR_FIELDS
    char dialog[6][48];
    u8 dialog_n, dialog_w, dialog_h, dialog_next;
    u16 dialog_total, dialog_key, dialog_drawn;
    u8 dialog_white, dialog_part, dialog_face;
    Cover cover[NUNIT];
    Feet feet[NUNIT];
    u16 feet_k[NUNIT];
    u16 status[2][RT_H * RT_PBYTES / 2];   // the dialogue's own planes, copied box by box
} Work;
static Work *W;
static u8 *vbuf;                        // the picture: colour, colour, depth/mask x 2
static const u8 *set, *amap, *cgfx, *pgfx;   // pgfx: the speakers' portraits (ffcp)
static const u8 *set_amap;              // the set's own pose table; a PLAY step brings its own
static u8 *play;                        // a PLAY step rebuilt: its beats, pose table, own poses
static const u8 *own_poses;
static u16 play_bytes;
static const u8 *scene_assets,*scene_steps;
static const u8 *opening_story, *opening_title;
static const u8 *scene_flow;
static Save scene_save;
static u8 scene_save_loaded,scene_save_dirty;
static const u8 *picture_source;
// The water of the next STORY's or PLAY's picture (a WATER step, tools/igros_scene.py; WATERFALL.md): its
// falls get swaying white ropes in the picture's light plane, its still water the battle's slow
// glints on the screen, each at the record's own pace (a frame shift: calm or violent water, a
// low or a high fall). RT_NULL: a still picture.
static const u8 *scene_water;
static u16 rain_from;                   // the PLAY's first beat under the rain (a RAIN step before it), 65535: none
static u8 snow_on;                      // ...or, its arg, under the snow: 1 calm, 2 blown aside (snow.inc)
// Face to face over the next PLAY's picture (a SPLIT step, campaign/FACE_TO_FACE.md): from beat, to
// beat (excluded), then the cameras of the left and right halves, x, y. RT_NULL: none.
static const u8 *split_step;
static u8 split_on;                     // the screen is split: the halves' cameras, left x, y, right x, y,
static s16 split_cam[4];                // x on a byte column (outside State: its size is how the 3DS app knows it)
// The PLAY ends on a turn of the camera (a TURN step), one or two pictures of the low-poly map drawn as
// the battle's rotation draws them, towards the next PLAY's view, which then opens without a fade.
// RT_NULL: none. turn_view: the PLAY's VIEW step, the route whose tiles turn.
static const u8 *turn_step, *turn_view;
// Explosions over the next PLAY (a BLAST step, tools/blast_assets.py): u8 quakes, darks, pictures, rows of the
// tallest; (from, to excluded) beats of each quake, then of each darkening; per picture u8 beat, ticks after
// that beat's start, 1 over the people / 0 behind them, rows (0: nothing from there on), s16 its top row in the
// PLAY's picture, u16 its LZSA1 stream from here (draw_fire's two planes, 20 bytes a row). RT_NULL: none.
static const u8 *blast_step, *fire_now;
static u8 *fire;                        // the picture on screen, unpacked
static u16 fire_bytes;
static u8 fire_beat, fire_clock;
static u8 flame_ready;                  // a still's blown pictures (draw_flames) made so far, of 4, then tiles, of 3: one a frame, as it fades in
static u8 fade_white;                   // this fade goes through white (a NARRATE step's arg bit 3), not black
static u8 at_once;                      // beats.inc BEATS_AT_ONCE: this frame's people enter together
static u8 water_ph;                     // the rope phase last written into the picture (255: none)
#define PIC_STRIDE_MAX 40                // a picture is 320 pixels wide at most
static u16 pic_stride, pic_plane, picture_bytes, pic_word, pic_rows;
static u8 pic_sky;
#define CHAPEL_STRIDE pic_stride
#define CHAPEL_PLANE pic_plane
#define CHAPEL_ROWS pic_rows
// A STORY picture's stride word: its byte columns in bits 0-5 (40 at most); bits 8-12 the
// 8-row steps it is taller than the screen (the placement extractor's vertical scroll; 0: 100
// rows, 31: 348); its sky in 8-row steps, low 3 bits in 13-15, high 2 in 6-7 (248 rows at
// most): blank rows drawn above the picture, never stored (the PS1 camera opening in the sky
// and coming down to the ground, or going back up at the end: 9 of the 17 chapter I scenes,
// 035 by 260 rows)
#define PIC_COLS(w) ((u16)((w) & 63))
#define PIC_ROWS(w) ((u16)(100 + (((w) >> 8) & 31) * 8))
#define PIC_SKY(w) ((u8)((((w) >> 13) | (((w) >> 3) & 0x18)) << 3))
// The sky's colour: black over an indoor picture, black around, so in its first corner; else white
#define PIC_AROUND ((vbuf[0] & vbuf[pic_plane]) == 255 ? 255 : 0)
static void pic_shape(u16 w)
{
    pic_word = w; pic_stride = PIC_COLS(w); pic_rows = PIC_ROWS(w); pic_sky = PIC_SKY(w);
    pic_plane = (u16)(pic_stride * pic_rows);
}
// A beat's pan byte: on a 100-row picture the column (any value, settled exactly); on a
// tall one (the placement extractor's) its multiple of 8 across, and down 8 rows a step from
// the sky's top: the step's low 3 bits in the pan byte, its high 4 in the actor count's high
// nibble (BEAT_N: 13 actors at most), so a beat costs no byte more
#define PIC_TALL (pic_rows > 100 || pic_sky)
#define BEAT_N(b) ((b)[1] & 15)
static s16 beat_vpan(const u8 *b)
{
    s16 v = (s16)(((b[1] >> 4) << 3 | (b[3] & 7)) << 3) - pic_sky;
    return v > (s16)(pic_rows - 100) ? (s16)(pic_rows - 100) : v;
}
static void pan_jump(u8 p, const u8 *b)
{
    if (PIC_TALL) { st.open_pan = p & ~7; st.open_vpan = b ? beat_vpan(b) : 0; }
    else { st.open_pan = p; st.open_vpan = 0; }
}
#define OPENING_BEATS RD16(opening_story, 0)
#define UI_SHARED(s) (cgfx + UIC_##s)
static const u8 walk_seq[16] = { 2, 1, 1, 0, 0, 0, 1, 1, 2, 3, 3, 4, 4, 4, 3, 3 };

#define ACTOR_OWN(id) ((id) & 0x4000 ? own_poses + (u16)((id) & 0x3FFF) * UNIT_FB : RT_NULL)
#include "../actors.inc"
#include "../text.inc"
#include "../contour.h"
#include "../archive_art.h"
static const u8 *contour_gfx;
#include "../contour_art.inc"
#define HAND_H 14
#include "scene_turn.inc"
#ifdef __m68k__
#define hand_gfx CONTOUR_REF_hand_gfx
#else
static u32 scene_hand[3][HAND_H]; // software sprites use aligned host-order words
#define hand_gfx scene_hand
#endif
static u8 scene_text_width(const char *s){u8 n=0;while(*s)n+=UI_SHARED(ADV)[(u8)*s++-32];return n;}
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) scene_text_width(s)
#include "../choice_menu.inc"
#include "../scene_skip.h"
#include "../rain.inc"
// The battle's snow over the scene's picture: its rows all as long, its masks the picture's fourth and sixth planes.
#define SURF_USE(n) 0
#include "../surface_data.h"
#define SURF_SC_ROW(y) ((u16)(y) * RT_PBYTES)
typedef struct { u16 off; u8 x0, w; } DepthRow;
static const u8 snow_all[PIC_STRIDE_MAX] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
static u8 snow_dark;                    // the scenery darkened (a BLAST step): a flake is white in the void too
#define DEPTH_ROW(y, t, x0, w) if (snow_dark) { t = snow_all; x0 = 0; w = pic_stride; } else do { u16 r_ = (u16)((y) + st.open_vpan); t = vbuf + 2UL * pic_plane + r_ * pic_stride; x0 = 0; w = r_ < pic_rows ? pic_stride : 0; } while (0)
#define DEPTH_STRIDE (snow_dark ? 0 : pic_plane)
#define FLAKE_ROWS
#include "../snow.inc"
static void snow_draw(void)
{
    FlakeJob job;
    DepthRow rows[RT_H + 1];            // the screen's, from the camera's (its sky: none)
    s16 y = st.open_vpan;
    u16 i;
    for (i = 0; i <= RT_H; i++, y++) { rows[i].off = (u16)(y * pic_stride); rows[i].x0 = 0; rows[i].w = (u16)y < pic_rows ? (u8)pic_stride : 0; }
    if (snow_dark) for (i = 0; i <= RT_H; i++) { rows[i].off = 0; rows[i].w = (u8)pic_stride; }
    job.line = (const u8 *)rows; job.mask = vbuf + 3UL * pic_plane; job.mask2 = vbuf + 5UL * pic_plane;
    if (snow_dark) job.mask = job.mask2 = snow_all;
    job.cx = (u16)(st.open_pan + 1); job.cy = 1; job.h = RT_H + 1;
    snow_fall(&job, st.tick, snow_on > 1, st.open_pan, st.open_vpan);
}
#include "../bolt.inc"
#define ACTOR_BOLT 13                   // an actor's group: a shot, its pose word how far it goes (dx, dy) over the beat's hold
#include "story_choice_draw.inc"
static void opening_actor(u8 gfx,u8 slot,s16 x,s16 y,u8 face,u16 logical);
#define BEATS_PICTURE
#define BEATS_AT_ONCE at_once
#define OPENING_DECISION (st.open_stage==OPEN_CHOICE)
#include "../beats.inc"

static const u8 *step_at(u8 i) { return scene_steps + 8 * i; }
static const u8 *choice_record(void){return scene_assets+RD16(step_at(st.step),1);}
static u8 scene_choice_load(Save *s)
{
    if(s!=&scene_save)return 0;
    if(scene_save_loaded)return 1;
    scene_save_loaded=save_load(s);return scene_save_loaded;
}
static u8 scene_choice_store(const Save *s)
{
#ifdef __m68k__
    u8 ok=rt_save(SAVE_NAME,s,sizeof *s);
    if(ok)scene_save_dirty=1;
    return ok;
#else
    u8 ok=story_choice_store_file(s);
    if(!ok)scene_save_loaded=0; // commit's reload must restore the on-disk baseline
    return ok;
#endif
}
static void scene_progress(void)
{
    // the story flag the set's FLAG step names: the scene has been seen, skipped or not
    u8 i;
    for(i=0;i<RD16(set,5);i++){
        const u8 *s=step_at(i);u16 f=RD16(s,1);
        if(s[0]!=STEP_FLAG||!scene_choice_load(&scene_save))continue;
        scene_save.flags[(f-1)>>3]|=(u8)(1U<<((f-1)&7));
        scene_save.guest_raw=(u8)((scene_save.guest_raw&~SAVE_RAW_WEATHER)|s[1]<<4);   // (the event's weather: a random battle's start)
        scene_choice_store(&scene_save);
    }
    if(scene_flow&&(st.set_id==1||st.set_id==2)&&scene_choice_load(&scene_save)) {
        u8 phase=st.set_id==1?1:3;
        if(phase==3&&(scene_save.flow<2||!scene_save.deploy_n||qword(scene_save.deploy_battle)!=200))return;
        if(scene_save.flow<phase)scene_save.flow=phase;
        scene_choice_store(&scene_save);
    }
}

// A PLAY step (tools/scene_pack.py): a STORY packed, its script and its own poses rebuilt in
// `play`, its picture turned back from columns. The picture's buffer, not filled yet, takes
// every unpacked stream in turn.
#define PLAY_HEAD 22                    // its fixed part; then 8 bytes a pose chunk, its stream
#define POSE_CHUNK 48
static u8 play_script(const u8 *s)
{
    const u8 *h = s + PLAY_HEAD, *q, *actor, *text;
    u16 beats = RD16(s, 3), actors = RD16(s, 4), table = RD16(s, 2), i, at, n = RD16(s, 10);
    u8 *o = play + RD16(s, 0), before = 0, last[16][8];
    own_poses = o;
    if (n) {
        char name[9]; u16 size; const u8 *bank;
        memcpy(name, s + 10, 8); name[8] = 0;
        bank = resource_file(name, &size);
        if (!bank || size < 6 || RD32(bank, 0) != 0x46505031UL) return 0;
        for (; n; n--, h += 8) {
            if (RD16(h, 0) >= RD16(bank, 2)) return 0;
            zx0_unpack(bank + RD16(bank + 6, RD16(h, 0)), vbuf);
            for (i = 0, q = vbuf; i < POSE_CHUNK; i++) {
                u8 col, row, *d;
                if (!(h[2 + (i >> 3)] & (0x80 >> (i & 7)))) { q += UNIT_FB; continue; }
                for (col = 0; col < 2; col++)
                    for (row = 0, d = o + col; row < UNIT_SH; row++, d += 2) {
                        d[0] = *q++; d[2 * UNIT_SH] = *q++; d[4 * UNIT_SH] = *q++; d[6 * UNIT_SH] = *q++;
                    }
                o += UNIT_FB;
            }
        }
    }
    zx0_unpack(h, vbuf);
    q = vbuf; actor = q + 4 * beats; text = actor + 8 * actors;
    n = (u16)(RD16(s, 0) - table) >> 1;
    for (i = 0, o = play + table; i < n; i++) { *o++ = text[i]; *o++ = text[i + n]; }
    text += 2 * n;
    memset(last, 0, sizeof last);
    play[0] = 0; play[1] = (u8)beats;
    for (i = 0, at = (u16)(2 + 2 * beats); i < beats; i++, q++) {
        u8 k, a;
        play[2 + 2 * i] = (u8)(at >> 8); play[3 + 2 * i] = (u8)at;
        o = play + at;
        *o++ = q[0]; *o++ = a = q[beats]; *o++ = q[2 * beats]; *o++ = q[3 * beats];
        for (a &= 15; a; a--) {
            const u8 *c = actor++; u8 *p;
            *o++ = before ^= *c; p = last[before >> 4];
            for (k = 1; k < 8; k++) { c += actors; *o++ = p[k] = k > 1 && k < 6 ? (u8)(p[k] + *c) : (u8)(p[k] ^ *c); }
        }
        for (k = 2; k; ) if (!(*o++ = *text++)) k--;
        at = (u16)(o - play);
        if (at & 1) { *o = 0; at++; }
    }
    return 1;
}
static u8 play_picture(const u8 *s)
{
    u8 *t = malloc(pic_plane), *o = vbuf, k;
    if (!t) return 0;
    zx0_unpack(s, vbuf);
    for (k = 0; k < 6; k++, o += pic_plane) {
        const u8 *q = t; u16 x, y;
        memcpy(t, o, pic_plane);
        for (x = 0; x < pic_stride; x++) {
            u8 *d = o + x;
            for (y = pic_rows; y; y--, d += pic_stride) *d = *q++;
        }
    }
    free(t);
    return 1;
}
// The picture of a map that is also fought on: the battle's own view, not a copy (VIEW step)
// A sky (tools/scene_stage.py painted: u16 rows from the top, two planes by columns, ZX0) where the
// picture draws nothing: white, and no depth
static u8 paint_sky(const u8 *s)
{
    u16 rows = RD16(s, 0), n = (u16)(rows * pic_stride), x, y;
    u8 *t = rows <= pic_rows ? malloc((u32)n * 2) : RT_NULL, *q = t, k;
    if (!t) return 0;
    zx0_unpack(s + 2, t);
    for (x = 0; x < pic_stride; x++) {
        u8 *o = vbuf + x;
        for (y = rows; y; y--, o += pic_stride, q++) {
            const u8 *p = o; u8 m = 0;
            for (k = 6; k; k--, p += pic_plane) m |= *p;
            o[0] |= (u8)(q[0] & ~m); o[pic_plane] |= (u8)(q[n] & ~m);
        }
    }
    free(t);
    return 1;
}
static u8 battle_picture(const u8 *s, u16 sky)
{
    u16 size;
    const u8 *v = route_part((char)s[3], s[1], &size);
    return v && view_window(v, core_view_banded_rows(v, size, 255, 'C'), RD16(s, 2), RD16(s, 3), vbuf, pic_stride, pic_rows)
        && (!sky || paint_sky(scene_assets + sky));
}

// A step's arg bit 2: a NARRATE packed as the PLAY after it is (the same picture and poses, stored once), an
// OVERLAY over the picture that NARRATE leaves in vbuf, its people drawn in (keep_people).
#define PACKED(s) ((s)[0]==STEP_PLAY||((s)[0]==STEP_NARRATE&&(s)[1]&4))
#define KEPT(s) ((s)[0]==STEP_OVERLAY&&(s)[1]&4)

// A step begins (the battle engine's opening_stage for the chapel).
static void step_start(void)
{
    const u8 *s, *water = RT_NULL, *view = RT_NULL, *split = RT_NULL, *turn = RT_NULL, *blast = RT_NULL;
    u16 rain = 65535;
    for (;;) {
        if (st.step >= RD16(set, 5)) { st.done = 1;scene_progress();tilog("scene done");return; }
        s = step_at(st.step);
        if(s[0]==STEP_BRANCH||s[0]==STEP_CHOICE){
            if(!scene_choice_load(&scene_save)){set=RT_NULL;return;}
            if(s[0]==STEP_BRANCH){st.step=(u8)RD16(s,sc_flag(&scene_save,RD16(s,1))==s[1]?3:2);continue;}
            {const u8 *p=choice_record();u8 answer=story_choice_result(&scene_save,p);
             if(answer==255){set=RT_NULL;return;}
             if(answer){st.step=(u8)RD16(s,answer==1?2:3);continue;}
             if(sc_word(p+8)&&sc_flag(&scene_save,sc_word(p+8))!=p[10]){st.step=s[1];continue;}}
            // The immediately preceding story supplies the visible question,
            // including its portrait and final actor positions when skipped.
            {const u8 *prior=step_at((u8)(st.step-1));u8 i;const u8 *b,*a;
             if(picture_source!=scene_assets+RD16(prior,1)||pic_word!=RD16(prior,2)){
                 pic_shape(RD16(prior,2));
                 zx0_unpack(scene_assets+RD16(prior,1),vbuf);picture_source=scene_assets+RD16(prior,1);
             }
             opening_story=scene_assets+RD16(prior,3);st.open_beat=(u8)(OPENING_BEATS-1);
             b=opening_beat();a=b+4;pan_jump(b[3],b);st.open_offset=0;
             st.open_seen=0;for(i=0;i<BEAT_N(b);i++,a+=8){u8 slot=a[0]>>4;
                 W->feet[slot].x=(s16)RD16(a+2,0);W->feet[slot].y=(s16)RD16(a+4,0);
                 W->feet_k[slot]=0;W->cover[slot].rot=255;
             }
            }
            W->dialog_key=65535;opening_layout();st.open_reveal=W->dialog_total;
            if(opening_text()[W->dialog_next]){set=RT_NULL;return;} // the final question must fit, never truncate
            st.open_stage=OPEN_CHOICE;st.open_fade=0;st.choice_row=st.choice_error=0;
            st.choice_armed=!(rt_keys&(K_A|K_ENTER));return;
        }
        // what goes with the next picture
        if (s[0] == STEP_RAIN) { rain = RD16(s, 1); snow_on = s[1]; st.step++; continue; }
        if (s[0] == STEP_VIEW) { view = s; st.step++; continue; }
        if (s[0] == STEP_SPLIT) { split = s; st.step++; continue; }
        if (s[0] == STEP_TURN) { turn = s; st.step++; continue; }
        if (s[0] == STEP_BLAST) { blast = scene_assets + RD16(s, 1); st.step++; continue; }
        if (s[0] == STEP_WATER) { water = scene_assets + RD16(s, 1); st.step++; continue; }
        st.open_clock = 0; st.open_seen = 0;
        memset(W->actor_key, 255, sizeof W->actor_key);
        W->dialog_key = 0xFFFF;
        if (s[0] == STEP_TITLE) { st.open_stage = OPEN_TITLE; opening_title = scene_assets + RD16(s, 1); return; }
        if (s[0] == STEP_STORY||s[0]==STEP_NARRATE||s[0]==STEP_OVERLAY||s[0]==STEP_PLAY) {
            opening_story = scene_assets + RD16(s, 3);
            if(KEPT(s)){st.open_stage=OPEN_DONE;return;}
            pic_shape(RD16(s, 2));
            if(PACKED(s)){
                u8 ok;
                ZB(25);ok=play_script(opening_story)&&(view?battle_picture(view,RD16(s,1)):play_picture(scene_assets+RD16(s,1)));ZE(25);
                if(!ok){set=RT_NULL;return;}
                // (no table of its own: the set's, Orbonne's ffoa, shared with its battle)
                amap=RD16(opening_story,2)<RD16(opening_story,0)?play+RD16(opening_story,2):set_amap;opening_story=play;picture_source=RT_NULL;
                memset(ac_key,255,AC_N*2);  // another PLAY's poses have the same numbers
            }else{
                amap=set_amap;
                zx0_unpack(scene_assets + RD16(s, 1), vbuf);
                picture_source=scene_assets+RD16(s,1);
            }
            scene_water = water; rain_from = rain; split_step = split; split_on = 0; turn_step = turn; turn_view = view;
            blast_step = blast; fire_now = RT_NULL; fire_beat = 255; flame_ready = 0;
            water_ph = 255;
            st.open_stage = OPEN_CHAPEL;
            if(s[0]!=STEP_OVERLAY){opening_find(opening_story[RD16(opening_story, 1)]);st.open_top=opening_beat()[0]>>7;}
            else st.open_stage=OPEN_DONE;
            // NARRATE bit0 means fade-in, not a one-pixel camera offset.
            // (a tall picture opens on its first beat's window, its row beyond the step's byte)
            if(PIC_TALL&&s[0]!=STEP_OVERLAY){const u8 *b=opening_beat();pan_jump(b[3],b);}
            else pan_jump(s[0]==STEP_STORY||s[0]==STEP_PLAY?s[1]:PACKED(s)?opening_beat()[3]:0,RT_NULL);
            return;
        }
        if (s[0] == STEP_CARD) { st.open_stage = OPEN_DONE; return; }
        st.step++;
    }
}

// A NARRATE step's text under its picture rather than over it, shaded (arg bit 1, tools/prologue.py):
// its lines are cut by the builder ('\n'). The next picture replaces it from the bottom row up, behind
// a dithered band, never through black (open_gfx_step_image_crossfade); the text just changes.
#define CAPTION (step_at(st.step)[0]==STEP_NARRATE&&step_at(st.step)[1]&2)
#define CAPTION_Y 74
static void caption_layout(void)
{
    const char *s=opening_text();u8 row=0,col=0;
    memset(W->dialog,0,sizeof W->dialog);W->dialog_total=0;W->dialog_next=0;
    for(;*s;s++,W->dialog_next++){
        if(*s=='\n'){row++;col=0;}
        else if(row<6&&col<47){W->dialog[row][col++]=*s;W->dialog_total++;}
    }
    W->dialog_n=(u8)(row+1);W->dialog_drawn=0xFFFF;W->dialog_key=st.open_beat;
#if !defined(__m68k__) && defined(TILOG_H)
    tilog("dlg %u %u |%s",(unsigned)rt_frame,(unsigned)st.open_beat,opening_text());   // (the films' presses)
#endif
}
static void text_layout(void){if(CAPTION)caption_layout();else opening_layout();}
static void placed(void);
static void next_step(void)
{
    st.step++; step_start();
    // a PLAY lights up whole: its people decoded before its first picture, not one a frame (the
    // user, 2027-01-01, on the Academy after its titles)
    if (set && st.open_stage == OPEN_CHAPEL && step_at(st.step)[0] == STEP_PLAY) placed();
}
#define DISSOLVE 32                      // open_fade from here: the rows replaced so far
#define CAPTION_ROWS 72                  // tools/prologue.py's H
static void transition(void)
{
    u8 from=CAPTION;
    if(st.step+1>=RD16(set,5)){next_step();return;}    // the last one: the program's own fade (rt_ti.c)
    st.open_fade=1;
    {const u8 *n=step_at((u8)(st.step+1));fade_white=n[0]==STEP_NARRATE&&n[1]&8;}
    if(from&&st.step+1<RD16(set,5)&&step_at((u8)(st.step+1))[0]==STEP_NARRATE){next_step();st.open_fade=DISSOLVE;}
}

// People in their places at once, their poses all decoded for this frame: the picture has changed whole.
static void placed(void)
{
    st.open_seen=0;at_once=1;opening_positions();at_once=0;
    W->actor_budget=255;
}
static void turn_picture(void)
{
    pic_shape(RT_W/8);st.open_pan=0;st.open_vpan=0;
    if(!turn_draw((u8)(st.open_beat-turn_step[1]))){set=RT_NULL;return;}
    placed();
}

static void advance(void)
{
    u8 event = opening_beat()[0], i;
    const u8 *a;
    if (st.open_beat + 1 < OPENING_BEATS) {
        st.open_beat++;
        // bit 7 of a beat's event: its dialogue box at the top (the placement extractor
        // puts it where it hides fewer actors); the event is the low six bits,
        // bit 6 a flash (scene_flash)
        if (!((opening_beat()[0] ^ event) & 0x3F)) {
            opening_dialog_reset(); st.open_top = opening_beat()[0] >> 7;
            if(turn_step&&st.open_beat>=turn_step[1])turn_picture();
            // a one-frame beat puts a changed slot in its place: there on this very frame, or a
            // glued body's new strips were drawn once at the old ones' feet (02A)
            else if(opening_beat()[2]==1)for(i=0,a=opening_beat()+4;i<BEAT_N(opening_beat());i++,a+=8)
                if((a[0]&15)==12){W->feet[a[0]>>4].x=(s16)RD16(a+2,0);W->feet[a[0]>>4].y=(s16)RD16(a+4,0);}
            return;
        }
        st.open_beat--;                 // another event's: never seen in this one's fade
    }
    // (a turn's last picture stays while the next PLAY loads)
    if(turn_step||(step_at(st.step)[0]==STEP_NARRATE&&!CAPTION))next_step();else transition();
}

u8 chapter_completed(void) { return st.done == 1; }
#define NAME_ONLY (RD16(set, 5) == 1 && step_at(0)[0] == STEP_OVERLAY)
u16 scene_leave(void) { return set && st.done == 1 && NAME_ONLY ? 0 : 2; }   // RT_LEAVE: stays / fades

static void release(void)
{
    if (acache) free(acache);
    if (vbuf) free(vbuf);
    if (play) free(play);
    if (fire) free(fire);
    if (W) free(W);
    acache = RT_NULL; vbuf = RT_NULL; play = RT_NULL; fire = RT_NULL; W = RT_NULL;
    picture_bytes = play_bytes = fire_bytes = 0;
}

void game_init(void)
{
    u16 identity_size;
#ifndef __m68k__
    release();
#endif
    W = RT_NULL; vbuf = RT_NULL; play = RT_NULL; fire = RT_NULL; acache = RT_NULL;   // statics survive between runs
    picture_bytes = play_bytes = fire_bytes = 0;
    scene_save_loaded=scene_save_dirty=0;picture_source=RT_NULL;
    cgfx = rt_file("ffcu", &identity_size);
    contour_gfx=archive_art_tail(cgfx,identity_size);
    if(!contour_gfx){ // historical extraction controls; shipping shares this tail in ffcu
        const u8 *view=resource_file("ffov0",&identity_size);
        contour_gfx=archive_art_tail(view,identity_size);
    }
#ifndef __m68k__
    if(contour_gfx){u8 plane,row;for(plane=0;plane<3;plane++)for(row=0;row<HAND_H;row++)
        scene_hand[plane][row]=RD32((const u8 *)CONTOUR_REF_hand_gfx[plane],(u16)row*2);}
#endif
    scene_flow=rt_file("ffflow",RT_NULL);if(!qvalid(scene_flow))scene_flow=RT_NULL;
    pgfx = rt_file("ffcp", &identity_size);
    if(!identity_valid(pgfx,identity_size))pgfx=RT_NULL;
    actor_banks(abank);
    W = malloc(sizeof(Work));
    acache = W ? malloc(AC_N * (UNIT_FB + 4)) : RT_NULL;
    if (!acache) { release(); return; }
    ac_key = (u16 *)acache[AC_N]; ac_age = ac_key + AC_N;
#ifdef __m68k__
    atexit(release);
#endif
}

void game_scenario(u16 n)
{
    char name[6] = "ffs0";
    u16 size,asset_size,i,required=0,rebuilt=0,burnt=0;
    memset(&st, 0, sizeof st); st.set_id = (u8)n;
    if(!scene_save_dirty)scene_save_loaded=0;
    picture_source=RT_NULL;scene_water=RT_NULL;split_step=turn_step=blast_step=RT_NULL;fade_white=0;
    // 16 and more: story number n & 15 of ffsa, ffsb... ("FSCN", u16 count, count + 1 u16 offsets)
    name[3] = (char)(n < 16 ? '0' + n : 'a' - 1 + (n >> 4));
    set = resource_file(name, &size);
    if (set && n > 15) {
        u16 k = n & 15, at, end;
        if (size < 6 || RD32(set, 0) != 0x4653434EUL || k >= RD16(set, 2) || size < 10 + 2 * k) { set = RT_NULL; return; }
        at = RD16(set, 3 + k); end = RD16(set, 4 + k);
        if (at & 1 || end > size || at > end) { set = RT_NULL; return; }
        // (its assets may be a later scene's: the same picture, stored once, scenes.py linked)
        asset_size = (u16)(size - at); set += at; size = (u16)(end - at);
    } else asset_size=size;
    if (!W || !set || size<12 || !pgfx || !cgfx || !contour_gfx || !abank[0] || !abank[1] ||
        RD16(set,0)!=0x4653||(RD16(set,1)!=0x4331&&RD16(set,1)!=0x4332)) { set = RT_NULL; return; }
    scene_assets=set;scene_steps=set+12;
    if(RD16(set,1)==0x4332){
        char pool[9];if(size<20){set=RT_NULL;return;}
        memcpy(pool,set+12,8);pool[8]=0;
        scene_assets=resource_file(pool,&asset_size);scene_steps=set+20;
        if(!scene_assets||asset_size<6||RD32(scene_assets,0)!=0x46535031UL){set=RT_NULL;return;}
    }
    if(RD16(set,5)>255||RD16(set,5)*8U>size-(u16)(scene_steps-set)){set=RT_NULL;return;}
    for(i=0;i<RD16(set,5);i++){
        const u8 *s=step_at((u8)i);
        if(s[0]==STEP_BRANCH){
            if(s[1]>1||!RD16(s,1)||RD16(s,1)>FLAG_N||RD16(s,2)<=i||RD16(s,2)>RD16(set,5)||
               RD16(s,3)<=i||RD16(s,3)>RD16(set,5)){set=RT_NULL;return;}
            continue;
        }
        if(s[0]==STEP_CHOICE){
            const u8 *p;u16 at=RD16(s,1),q;const u8 *prior,*beats,*b;u8 j;
            if(!i||step_at((u8)(i-1))[0]!=STEP_STORY||at>=asset_size||
               !story_choice_valid(scene_assets+at,(u16)(asset_size-at))||
               RD16(s,2)<=i||RD16(s,2)>RD16(set,5)||RD16(s,3)<=i||RD16(s,3)>RD16(set,5)){set=RT_NULL;return;}
            p=scene_assets+at;
            if(sc_word(p+8)?s[1]<=i||s[1]>RD16(set,5):s[1]!=0){set=RT_NULL;return;}
            for(j=0;j<2;j++)if(scene_text_width((const char *)p+sc_word(sc_option(p,j)+2))>126){set=RT_NULL;return;}
            prior=step_at((u8)(i-1));q=RD16(prior,3);
            if((q&1)||q>asset_size-2){set=RT_NULL;return;}beats=scene_assets+q;
            if(!RD16(beats,0)||RD16(beats,0)>255||RD16(beats,0)>(asset_size-q-2)/2){set=RT_NULL;return;}
            at=RD16(beats,(u16)RD16(beats,0));
            if((at&1)||at<2+2*RD16(beats,0)||at>asset_size-q||asset_size-q-at<4){set=RT_NULL;return;}
            b=beats+at;at=(u16)(q+at+4);
            if(b[2]||(b[3]&~7)>(PIC_COLS(RD16(prior,2))-RT_W/8)*8U||
               (u16)(((b[1]>>4)<<3|(b[3]&7))<<3)>PIC_ROWS(RD16(prior,2))-100+PIC_SKY(RD16(prior,2))||
               BEAT_N(b)>NUNIT||BEAT_N(b)>(asset_size-at)/8){set=RT_NULL;return;}
            for(j=0;j<BEAT_N(b);j++)if(b[4+8*j]>>4>=NUNIT){set=RT_NULL;return;}
            at+=(u16)BEAT_N(b)*8;
            for(j=0;j<2;j++){
                u16 start=at;
                while(at<asset_size&&scene_assets[at]){
                    if(scene_assets[at]<32||scene_assets[at]>126||at-start>=(j?127:31)){set=RT_NULL;return;}at++;
                }
                if(at==asset_size||(j&&at==start)){set=RT_NULL;return;}at++;
            }
            continue;
        }
        if(s[0]==STEP_FLAG){if(!RD16(s,1)||RD16(s,1)>FLAG_N){set=RT_NULL;return;}continue;}
        if(s[0]==STEP_RAIN||s[0]==STEP_VIEW){u8 next=i+1<RD16(set,5)?step_at((u8)(i+1))[0]:0;
            if(next!=STEP_PLAY&&(s[0]!=STEP_RAIN||next!=STEP_VIEW)){set=RT_NULL;return;}continue;}
        if(s[0]==STEP_SPLIT){            // first of what goes with a PLAY; both cameras inside its picture
            u8 j=(u8)(i+1),k;u16 w;
            while(j<RD16(set,5)&&(step_at(j)[0]==STEP_WATER||step_at(j)[0]==STEP_RAIN||step_at(j)[0]==STEP_VIEW))j++;
            if(j>=RD16(set,5)||step_at(j)[0]!=STEP_PLAY||s[2]>=s[3]){set=RT_NULL;return;}
            w=RD16(step_at(j),2);
            for(k=4;k<8;k+=2)if(s[k]&7||s[k]+RT_W>PIC_COLS(w)*8||s[k+1]+100>PIC_ROWS(w)){set=RT_NULL;return;}
            continue;
        }
        if(s[0]==STEP_TURN){             // before all that goes with a PLAY on a route's view, another PLAY after it; its pictures' beats end the PLAY
            u8 j=(u8)(i+1);u16 beats,at;
            while(j<RD16(set,5)&&step_at(j)[0]>=STEP_WATER&&step_at(j)[0]!=STEP_PLAY&&step_at(j)[0]!=STEP_FLAG&&step_at(j)[0]!=STEP_TURN)j++;
            if((u16)(j+1)>=RD16(set,5)||step_at(j)[0]!=STEP_PLAY||step_at((u8)(j-1))[0]!=STEP_VIEW||step_at((u8)(j+1))[0]<STEP_WATER||step_at((u8)(j+1))[0]==STEP_FLAG){set=RT_NULL;return;}
            at=RD16(step_at(j),3);if((at&1)||at>asset_size-8){set=RT_NULL;return;}
            beats=RD16(scene_assets+at,3);
            if(!s[1]||beats!=s[1]+(s[3]&32?2:1)){set=RT_NULL;return;}
            continue;
        }
        if(s[0]==STEP_BLAST){            // before the rain and the view of its PLAY; its pictures inside the pool
            const u8 *b;u16 at=RD16(s,1),k,left;u8 j=(u8)(i+1);
            while(j<RD16(set,5)&&(step_at(j)[0]==STEP_WATER||step_at(j)[0]==STEP_RAIN||step_at(j)[0]==STEP_VIEW))j++;
            if(j>=RD16(set,5)||step_at(j)[0]!=STEP_PLAY||(at&1)||at>asset_size-4){set=RT_NULL;return;}
            b=scene_assets+at;left=(u16)(asset_size-at);k=(u16)(4+2*(b[0]+b[1]));
            if(b[3]>100||k+8U*b[2]>left){set=RT_NULL;return;}
            for(j=0;j<b[2];j++,k+=8)if(b[k+3]>b[3]||RD16(b+k,3)>=left){set=RT_NULL;return;}
            if(b[3]*40U>burnt)burnt=(u16)(b[3]*40U);
            continue;
        }
        if(s[0]==STEP_WATER){            // falls inside the next picture's colour plane, glints on it
            const u8 *w;u16 at=RD16(s,1),k,plane,rows;u8 ph,next,j=(u8)(i+1);
            while(j<RD16(set,5)&&(step_at(j)[0]==STEP_RAIN||step_at(j)[0]==STEP_VIEW))j++;
            next=j<RD16(set,5)?step_at(j)[0]:0;
            if((next!=STEP_STORY&&next!=STEP_PLAY)||(at&1)||at>asset_size-2){set=RT_NULL;return;}
            w=scene_assets+at;rows=PIC_ROWS(RD16(step_at(j),2));plane=PIC_COLS(RD16(step_at(j),2))*rows;
            if(at>asset_size-4||w[0]>7||w[1]>7){set=RT_NULL;return;}
            w+=2;at+=2;
            if(RD16(w,0)>(asset_size-at-2-224)/4){set=RT_NULL;return;}
            for(k=0;k<RD16(w,0);k++)if(RD16(w+2+4*k,0)>=plane||w[2+4*k+3]>=112){set=RT_NULL;return;}
            at+=2+4*RD16(w,0)+224;
            for(ph=0;ph<4;ph++){
                if(at>asset_size-2||RD16(scene_assets+at,0)>(asset_size-at-2)/2){set=RT_NULL;return;}
                for(k=0;k<RD16(scene_assets+at,0);k++)if(scene_assets[at+3+2*k]>=rows){set=RT_NULL;return;}
                at+=2+2*RD16(scene_assets+at,0);
            }
            continue;
        }
        if(KEPT(s)){                     // (its picture: the packed NARRATE's before it)
            const u8 *p=i?step_at((u8)(i-1)):s;
            if(!i||(!KEPT(p)&&!(p[0]==STEP_NARRATE&&PACKED(p)))||RD16(s,3)>=asset_size){set=RT_NULL;return;}
            continue;
        }
        if(PACKED(s)){
            const u8 *p;u16 at=RD16(s,3);u32 bytes=PIC_COLS(RD16(s,2))*6UL*PIC_ROWS(RD16(s,2)),ram;
            if(RD16(s,1)>=asset_size||(at&1)||at>=asset_size||asset_size-at<=PLAY_HEAD||bytes>0xFFF0UL||
               PIC_COLS(RD16(s,2))<RT_W/8||PIC_COLS(RD16(s,2))>PIC_STRIDE_MAX){set=RT_NULL;return;}
            p=scene_assets+at;ram=RD16(p,0)+(u32)RD16(p,9)*UNIT_FB;
            if(!RD16(p,3)||RD16(p,3)>255||RD16(p,1)>bytes||(RD16(p,10)&&bytes<POSE_CHUNK*UNIT_FB)||
               RD16(p,2)>RD16(p,0)||RD16(p,10)>(asset_size-at-PLAY_HEAD)/8||ram>0xFFF0UL){set=RT_NULL;return;}
            if(bytes>required)required=(u16)bytes;
            if(ram>rebuilt)rebuilt=(u16)ram;
            continue;
        }
        if(s[0]<STEP_TITLE||s[0]>STEP_OVERLAY||RD16(s,1)>=asset_size||
           ((s[0]==STEP_STORY||s[0]==STEP_NARRATE||s[0]==STEP_OVERLAY)&&
            (PIC_COLS(RD16(s,2))<RT_W/8||PIC_COLS(RD16(s,2))>PIC_STRIDE_MAX||
             RD16(s,3)>=asset_size))){set=RT_NULL;return;}
        if(s[0]==STEP_STORY||s[0]==STEP_NARRATE||s[0]==STEP_OVERLAY){
            u32 bytes=PIC_COLS(RD16(s,2))*6UL*PIC_ROWS(RD16(s,2));
            if(bytes>0xFFF0UL){set=RT_NULL;return;}     // one malloc block, a u16 offset
            if(bytes>required)required=(u16)bytes;
        }
    }
    {
        char map[7]; memcpy(map, set + 4, 6); map[6] = 0;
        amap = *map ? resource_file(map, RT_NULL) : RT_NULL;   // (no actors: no pose table)
        if (!amap && map[0] == 'f' && map[1] == 'f' && map[3] == 'a' && !map[4])
            amap = route_part(map[2], 4, RT_NULL);     // a route's pose table, in its container
        if (*map && !amap) { set = RT_NULL; return; }
        set_amap = amap;
    }
    // Reserve once for this set's widest picture, including all four depth
    // planes. Titles/cards need none; narrower sets release the old excess.
    if(required!=picture_bytes){
        if(vbuf)free(vbuf);
        vbuf=RT_NULL;picture_bytes=0;
        if(required){vbuf=malloc(required);if(!vbuf){set=RT_NULL;return;}picture_bytes=required;}
    }
    if(rebuilt!=play_bytes){
        if(play)free(play);
        play=RT_NULL;play_bytes=0;
        if(rebuilt){play=malloc(rebuilt);if(!play){set=RT_NULL;return;}play_bytes=rebuilt;}
    }
    if(burnt!=fire_bytes){
        if(fire)free(fire);
        fire=RT_NULL;fire_bytes=0;
        if(burnt){fire=malloc(burnt);if(!fire){set=RT_NULL;return;}fire_bytes=burnt;}
    }
    memset(W, 0, sizeof *W);
    actor_reset(); W->dialog_key = 0xFFFF;
    tilog("scene %u start: %u steps", n, RD16(set, 5));
    step_start();
}

static u8 scene_choice_update(void)
{
    const u8 *p=choice_record();u8 result;u32 pressed=rt_keys&~rt_prev;
    W->actor_budget=1;W->actor_misses=W->actor_mirror=0;W->ac_now++;
    st.tick++;
    if(!(rt_keys&(K_A|K_ENTER)))st.choice_armed=1;
    if(pressed&(K_ESC|K_B)){st.choice_row=st.choice_error=0;return 1;}
    if(pressed&(K_UP|K_DOWN)){st.choice_row=choice_move(st.choice_row,2,pressed);st.choice_error=0;}
    if(st.choice_armed&&(pressed&(K_A|K_ENTER))&&W->dialog_drawn!=65535&&W->dialog_drawn>=W->dialog_total){
        result=story_choice_commit(&scene_save,p,sc_word(p+4),st.choice_row,scene_choice_load,scene_choice_store);
        if(result==SC_APPLIED||result==SC_REPLAY){
            u8 answer=story_choice_result(&scene_save,p);
            st.step=(u8)RD16(step_at(st.step),answer==1?2:3);step_start();return !st.done;
        }
        st.choice_error=result;
    }
    return 1;
}
static u8 scene_skip_remaining(void)
{
    while(st.step<RD16(set,5)){
        const u8 *s=step_at(st.step);
        if(s[0]==STEP_BRANCH||s[0]==STEP_CHOICE){
            step_start();
            if(!set)return 1;
            if(st.done)return 0;
            if(st.open_stage==OPEN_CHOICE)return 1; // explicit answer is mandatory
        }else st.step++;
    }
    step_start();return 0;
}
// The split: both halves leave the scene's window for their own cameras, and come back to it, where
// the line goes away. x by whole byte columns (the picture is copied, never rotated).
static void split_move(void)
{
    const u8 *s=split_step;u8 k,on,apart=0;
    if(!s)return;
    on=st.open_beat>=s[2]&&st.open_beat<s[3];
    if(!split_on){
        if(!on)return;
        split_on=1;
        split_cam[0]=split_cam[2]=st.open_pan&~7;
        split_cam[1]=split_cam[3]=st.open_vpan<0?0:st.open_vpan;
    }
    for(k=0;k<4;k++){
        s16 to=on?s[4+k]:k&1?(st.open_vpan<0?0:st.open_vpan):st.open_pan&~7,d=to-split_cam[k],n=d<0?-d:d,m;
        if(!n)continue;
        m=k&1?(n>>2<4?4:n>>2):((n>>2)&~7)<8?8:(n>>2)&~7;
        if(m>n)m=n;
        split_cam[k]+=d<0?-m:m;apart=1;
    }
    if(!on&&!apart)split_on=0;
}
// The explosion's clock, from the first frame of its beat, and the picture it has reached.
#define BLAST_QUAKES (blast_step+4)
#define BLAST_DARKS (BLAST_QUAKES+2*blast_step[0])
static u8 blast_on(const u8 *p,u8 n){for(;n;n--,p+=2)if(st.open_beat>=p[0]&&st.open_beat<p[1])return 1;return 0;}
static void fire_tick(void)
{
    const u8 *p=BLAST_DARKS+2*blast_step[1],*now=RT_NULL;u8 n=blast_step[2];
    if(fire_clock<255)fire_clock++;
    for(;n;n--,p+=8){
        if(p[0]==st.open_beat&&fire_beat!=p[0]){fire_beat=p[0];fire_clock=0;}
        if(p[0]==fire_beat&&p[1]<=fire_clock)now=p;
    }
    if(now==fire_now)return;
    fire_now=now;
    if(now[3])lzsa1_asm(blast_step+RD16(now,3),fire);
}
u8 game_update(void)
{
    if(st.done) {
        return 0;
    }
    if (!set) return !input_pressed(K_ESC);
    if(st.open_stage==OPEN_CHOICE)return scene_choice_update();
    {u8 skip=scene_skip_input(&st.skip_ask);if(skip){
        if(skip==2){tilog("scene skipped at step %u",st.step);return scene_skip_remaining();}
        if(st.open_fade>=DISSOLVE)st.open_fade=0;   // the question is drawn on rows the dissolve would keep
        return 1;
    }}
    W->actor_budget = 1; W->actor_misses = W->actor_mirror = 0; W->ac_now++;
    st.tick++; if (st.open_clock < 250) st.open_clock++;
    if (st.open_fade >= DISSOLVE) { if (++st.open_fade == DISSOLVE + CAPTION_ROWS + 8) st.open_fade = 0; }
    else if (st.open_fade) {            // out over 8 frames, the next step in over 8 more
        if (++st.open_fade == 9) { next_step(); if (st.done) return 0; st.open_fade = 9; }
        else if (st.open_fade >= 17) st.open_fade = 0;
        return 1;
    }
    if (st.open_stage == OPEN_TITLE) {
        // Do not consume the ENTER which launched the program. Finish the source-letter
        // reveal and leave a readable hold before skipping.
        // Then it is wiped out left to right from 120 (draw_title); [2nd]/[ENTER]
        // from 110 starts the wipe instead of cutting the title off.
        if (st.open_clock >= 150) next_step();
        else if (st.open_clock >= 110 && st.open_clock < 120 && input_pressed(K_A | K_ENTER)) st.open_clock = 120;
        return !input_pressed(K_ESC);
    }
    if (st.open_stage == OPEN_DONE) {
        u8 overlay = step_at(st.step)[0] == STEP_OVERLAY;
        // A title over a picture leaves as the place name does: wiped left to right from
        // 120 (draw_overlay); [2nd]/[ENTER] from 30 starts the wipe rather than cutting.
        // A set that is only a place's name leaves it up: the next program loads under it (loading.c).
        if (overlay && st.open_clock >= (NAME_ONLY ? 120 : 150)) { next_step(); return !st.done; }
        if (input_pressed(K_A | K_ENTER)) {
            if (!overlay) { next_step(); return 1; }
            if (st.open_clock >= 30 && st.open_clock < 120) st.open_clock = 120;
        }
        return !input_pressed(K_ESC);
    }
    opening_positions(); split_move();
    if(blast_step)fire_tick();
    if (input_pressed(K_CATALOG)) { st.open_white ^= 1; W->dialog_key = 0xFFFF; }
    if (input_pressed(DLG_TOP_KEY)) { st.open_top ^= 1; W->dialog_key = 0xFFFF; }
    if (opening_beat()[2]) {
        if (st.open_clock >= opening_beat()[2]) advance();
        return !st.done && !input_pressed(K_ESC);
    }
    if (W->dialog_key != st.open_beat) text_layout();
    if (st.open_reveal < W->dialog_total) {
        st.open_reveal += CAPTION ? 1 : 3;
        if (st.open_reveal > W->dialog_total) st.open_reveal = W->dialog_total;
        if (input_pressed(K_A | K_ENTER)) st.open_reveal = W->dialog_total;
    } else if (input_pressed(K_A | K_ENTER)) {
        const char *s = opening_text();
        if (W->dialog_drawn != 0xFFFF && W->dialog_drawn < W->dialog_total) return 1;
        if (s[W->dialog_next]) { st.open_offset += W->dialog_next; st.open_reveal = 0; W->dialog_key = 0xFFFF; return 1; }
        advance();
    }
    return !st.done && !input_pressed(K_ESC);
}

// The place name leaves as it came: a front sweeping left to right, light grey,
// dark grey, then black -- the reveal's three steps (serif_reveal.inc) in reverse.
static void title_erase(s16 front)
{
    u8 row;
    for (row = 36; row < 64; row++) {
        u8 *l = (u8 *)rt_light + (u16)row * RT_PBYTES, *d = (u8 *)rt_dark + (u16)row * RT_PBYTES;
        s16 x = front >= 12 ? (front - 12) & ~7 : 0;
        if (x > 160) x = 160;
        memset(l, 0xFF, (u16)x >> 3); memset(d, 0xFF, (u16)x >> 3);
        for (; x < front && x < 160; x++) {
            s16 a = front - x; u8 b = (u8)(0x80 >> (x & 7)), k = (u8)(x >> 3);
            if (a > 12) { l[k] |= b; d[k] |= b; } else if (a > 6) d[k] |= b; else l[k] |= b;
        }
    }
}
// The same wipe over a shaded picture: the columns left of the front show the picture
// again (its row recomposed as draw_picture and qshade make it), and the 6 pixels before
// the front every other pixel, a soft edge on any background.
#ifndef SCENE_TEXT_HOOK
#define SCENE_TEXT_HOOK(sweep, front)   // (test_scene.c reads each card line's reveal and wipe)
#endif
static void overlay_wipe(u8 y0, u8 y1, s16 front)
{
    u8 row, k, bl[20], bd[20], dark = KEPT(step_at(st.step));
    if (front <= 0) return;
    for (row = y0; row < y1 && row < 100; row++) {
        u8 *l = (u8 *)rt_light + (u16)row * RT_PBYTES, *d = (u8 *)rt_dark + (u16)row * RT_PBYTES;
        s16 r = (s16)row + st.open_vpan;              /* < 0: the sky, blank */
        u16 at = (u16)(r < 0 ? 0 : r) * pic_stride + (st.open_pan >> 3);
        for (k = 0; k < 20; k++) {                       /* draw_picture's row, then qshade */
            u8 a = r < 0 ? PIC_AROUND : vbuf[at + k], b = r < 0 ? a : vbuf[pic_plane + at + k];
            bl[k] = (u8)(b | ~a); bd[k] = (u8)(b | a);
            if (dark) { a = bl[k]; b = bd[k]; bl[k] = (u8)(b | ~a); bd[k] = (u8)(b | a); }
        }
        for (k = 0; k < 20; k++) {
            s16 x = (s16)(k * 8);
            u8 m = 0, b;
            if (x >= front) break;
            if (x + 8 <= front - 6) m = 0xFF;
            else for (b = 0; b < 8; b++) {
                s16 px = (s16)(x + b);
                if (px < front - 6 || (px < front && ((px + row) & 1))) m |= (u8)(0x80 >> b);
            }
            l[k] = (u8)((l[k] & ~m) | (bl[k] & m));
            d[k] = (u8)((d[k] & ~m) | (bd[k] & m));
        }
    }
}
static void draw_title(void)
{
#ifdef FFT_SHARED_SERIF
    draw_rect(0,0,160,100,C_BLACK);
    if(scene_flow)qtitle_reveal(scene_flow,12,42,(u16)st.open_clock*2);
    if(st.open_clock>120)title_erase((s16)(st.open_clock-120)*6);
#else
    u8 col, y; u16 sweep = (u16)st.open_clock * 2;
    draw_rect(0, 0, 160, 100, C_BLACK);
    for (col = 0; col < 18; col++) {
        const u8 *p = opening_title + (u16)col * 42; u8 l[14], d[14], m[14], white = 0, mid = 0, dim = 0, x;
        for (x = 0; x < 8; x++) {
            s16 delta = (s16)sweep - col * 8 - x; u8 bit = 0x80 >> x;
            if (delta >= 16) white |= bit; else if (delta >= 8) mid |= bit; else if (delta >= 0) dim |= bit;
        }
        for (y = 0; y < 14; y++) {
            u8 ink = (u8)~p[28 + y]; m[y] = (u8)~(ink & (white | mid | dim));
            l[y] = (p[y] & white) | (ink & mid); d[y] = (p[14 + y] & white) | (ink & dim);
        }
        { RtSprite sp = { 8, 14, l, d, m }; draw_sprite(8 + col * 8, 42, &sp); }
    }
#endif
}

static void draw_card(void)
{
    const u8 *p = scene_assets + RD16(step_at(st.step), 1);
    u8 n = *p++;
    draw_rect(0, 0, 160, 100, C_BLACK);
    while (n--) {
        ui_text(p[0], p[1], (const char *)p + 3, p[2], 158);
        p += 3; while (*p++) ;
    }
}

// The captions' next picture coming in: a row not reached yet stays as the screen holds it, the
// eight rows of the front take its pixels by quarters.
static void draw_dissolve(void)
{
    static const u8 part[4]={0x88,0xAA,0xEE,0xFF};
    u8 i,k,m;
    for(i=0;i<CAPTION_ROWS;i++){
        s16 in=(s16)(st.open_fade-DISSOLVE)-(CAPTION_ROWS-1-i);
        const u8 *q=vbuf+(u16)i*pic_stride;
        u8 *l=(u8 *)rt_light+(u16)i*RT_PBYTES,*d=(u8 *)rt_dark+(u16)i*RT_PBYTES;
        if(in<=0)continue;
        m=part[in<8?in>>1:3];if(i&1)m=(u8)(m<<1|m>>7);
        for(k=0;k<20;k++){l[k]^=(u8)((l[k]^q[k])&m);d[k]^=(u8)((d[k]^q[pic_plane+k])&m);}
    }
}
static void draw_picture(void)
{
    u8 i=0;
    if(st.open_fade>=DISSOLVE){draw_dissolve();i=CAPTION_ROWS;}
    if(st.open_vpan<0){                     // the sky above the picture: blank rows
        i=(u8)(st.open_vpan<-100?100:-st.open_vpan);
        memset(rt_light,PIC_AROUND,(u16)i*RT_PBYTES);memset(rt_dark,PIC_AROUND,(u16)i*RT_PBYTES);
    }
    for(;i<100;i++) {
        u16 at=(u16)(i+st.open_vpan)*pic_stride+(st.open_pan>>3);
        memcpy((u8 *)rt_light+(u16)i*RT_PBYTES,vbuf+at,20);
        memcpy((u8 *)rt_dark+(u16)i*RT_PBYTES,vbuf+pic_plane+at,20);
    }
}
// The two halves, cut along the battles' line (f2f_copy.inc: x 87 at the top, 73 at the bottom, white |
// black | white). By bytes: a picture's stride can be odd, which the battle's copy by longs cannot take.
// A band of rows with one line column, one plane: 9 bytes of the left half, the 3 the line crosses
// (m: per byte, the left half's pixels, all but the line's, its black), 8 of the right half.
// A frame's 200 rows: 122k cycles, 225k in C with memcpy (ti-cycles).
static void split_rows(const u8 *a, const u8 *b, u8 *o, u16 n, const u8 *m)
{
#ifdef __m68k__
    register const u8 *a0 asm("%a0") = a;
    register const u8 *a2 asm("%a2") = b + 9;
    register u8 *a1 asm("%a1") = o;
    register const u8 *a3 asm("%a3") = m;
    register u16 d2 asm("%d2") = (u16)(n - 1);
    register u16 d3 asm("%d3") = (u16)(pic_stride - 12);
    register u16 d4 asm("%d4") = (u16)(pic_stride - 11);
#define SPLIT_B "\tmove.b\t(%%a0)+,(%%a1)+\n"
#define SPLIT_M(l, w, k) "\tmove.b\t(%%a0)+,%%d0\n\tmove.b\t(%%a2)+,%%d1\n\teor.b\t%%d1,%%d0\n" \
    "\tand.b\t" #l "(%%a3),%%d0\n\teor.b\t%%d1,%%d0\n\tand.b\t" #w "(%%a3),%%d0\n\tor.b\t" #k "(%%a3),%%d0\n\tmove.b\t%%d0,(%%a1)+\n"
#define SPLIT_R "\tmove.b\t(%%a2)+,(%%a1)+\n"
    asm volatile(
        "0:\n" SPLIT_B SPLIT_B SPLIT_B SPLIT_B SPLIT_B SPLIT_B SPLIT_B SPLIT_B SPLIT_B
        SPLIT_M(0, 1, 2) SPLIT_M(3, 4, 5) SPLIT_M(6, 7, 8)
        SPLIT_R SPLIT_R SPLIT_R SPLIT_R SPLIT_R SPLIT_R SPLIT_R SPLIT_R
        "\tadda.w\t%%d3,%%a0\n\tadda.w\t%%d4,%%a2\n\tlea\t10(%%a1),%%a1\n\tdbra\t%%d2,0b\n"
        : "+a"(a0), "+a"(a1), "+a"(a2), "+d"(d2) : "a"(a3), "d"(d3), "d"(d4) : "d0", "d1", "cc", "memory");
#undef SPLIT_B
#undef SPLIT_M
#undef SPLIT_R
#else
    for(;n;n--,a+=pic_stride,b+=pic_stride,o+=RT_PBYTES){
        u8 k;
        memcpy(o,a,9);memcpy(o+12,b+12,8);
        for(k=0;k<3;k++)o[9+k]=(u8)((((a[9+k]^b[9+k])&m[3*k])^b[9+k])&m[3*k+1])|m[3*k+2];
    }
#endif
}
static void draw_split(void)
{
    const u8 *a=vbuf+(u16)split_cam[1]*pic_stride+(split_cam[0]>>3);
    const u8 *b=vbuf+(u16)split_cam[3]*pic_stride+(split_cam[2]>>3);
    u8 *l=(u8 *)rt_light,*d=(u8 *)rt_dark,y=0,n,k,m[9];
    s16 lx=87,acc=0;
    for(;y<100;y+=n,lx--){
        u32 left=0xFFFFFFUL>>(lx-72),line=7UL<<(94-lx),black=1UL<<(95-lx);
        for(k=0;k<3;k++){u8 sh=(u8)(16-8*k);m[3*k]=(u8)~(left>>sh);m[3*k+1]=(u8)~(line>>sh);m[3*k+2]=(u8)(black>>sh);}
        for(n=0;y+n<100;){n++;if((acc+=14)>=99){acc-=99;break;}}
        split_rows(a,b,l,n,m);split_rows(a+pic_plane,b+pic_plane,d,n,m);
        k=n;while(k--){a+=pic_stride;b+=pic_stride;l+=RT_PBYTES;d+=RT_PBYTES;}
    }
}
// The falls' ropes, written into the picture's light plane when their phase moves (1 px down
// every 1 << speed frames): the pixels of each fall byte's mask take its phase's light-plane pattern
// (white ropes, light grey between: the dark plane is clear there), the others are untouched.
// The pattern table is stored twice, so a byte's phase minus the frame's needs no wrap.
static void water_falls(void)
{
    const u8 *p = scene_water + 2, *light;
    u16 n = RD16(p, 0);
    u8 ph = (u8)((st.tick >> scene_water[0]) % 112);
    if (ph == water_ph) return;
    water_ph = ph; light = p + 2 + 4 * n + 112 - ph; p += 2;
    while (n--) {
#ifdef __m68k__
        u8 *q = vbuf + *(const u16 *)p;          // even: the record and its 4-byte entries
#else
        u8 *q = vbuf + ((u16)p[0] << 8 | p[1]);
#endif
        *q ^= (u8)((*q ^ light[p[3]]) & p[2]);
        p += 4;
    }
}
// the still water's glints, white over the picture: a phase every 1 << speed frames (the
// battle's fft.c draw_glints: every 8)
static void water_glints(void)
{
    const u8 *p = scene_water + 2;
    u8 ph = (u8)((st.tick >> scene_water[1]) & 3);
    u16 n;
    p += 2 + 4 * RD16(p, 0) + 224;
    while (ph--) p += 2 + 2 * RD16(p, 0);
    n = RD16(p, 0); p += 2;
    while (n--) {
        s16 x = (s16)(p[0] << 1) - st.open_pan, y = (s16)p[1] - st.open_vpan;
        u16 o = (u16)(y * RT_PBYTES + (x >> 3));
        u8 b = (u8)~(0xC0 >> (x & 7));          // x even: both pixels in one byte
        p += 2;
        if (x < 0 || x >= RT_W || y < 0 || y >= 100) continue;
        if (opening_clip && (x < 72 ? opening_clip == 2 : x > 88 ? opening_clip == 1 :      // split: its half only
            opening_clip == 1 ? x + 2 >= 87 - 14 * y / 99 : x < 89 - 14 * y / 99)) continue;
        ((u8 *)rt_light)[o] &= b; ((u8 *)rt_dark)[o] &= b;
    }
}
// A packed NARRATE's people, who never move, into the picture's own greys: the titles after it
// (KEPT) show them without drawing them.
static void keep_people(void)
{
    u8 i;
    for(i=0;i<100;i++){
        u16 at=(u16)(i+st.open_vpan)*pic_stride+(st.open_pan>>3);
        memcpy(vbuf+at,(u8 *)rt_light+(u16)i*RT_PBYTES,20);
        memcpy(vbuf+pic_plane+at,(u8 *)rt_dark+(u16)i*RT_PBYTES,20);
    }
}
static void draw_narration(void)
{
    u8 row,y;u16 reveal=st.open_reveal;
    if(W->dialog_key!=st.open_beat)text_layout();
    y=(u8)((CAPTION?CAPTION_Y+101:100)-W->dialog_n*7)/2;
    for(row=0;row<W->dialog_n;row++) {
        char line[48];u8 n=(u8)strlen(W->dialog[row]),k;u16 width=0;
        for(k=0;k<n;k++)width+=UI_SHARED(ADV)[(u8)W->dialog[row][k]-32];
        if(n>reveal)n=(u8)reveal;
        memcpy(line,W->dialog[row],n);line[n]=0;reveal-=n;
        ui_text((160-width)/2,y+row*7,line,C_WHITE,158);
    }
}

// The explosion's picture, a full row wide. Two bits a pixel, a and b: white 00, light grey 10, black 11, the scene 01
// (so its mask is b & ~a, its light plane a, its dark one a & b): a third less to store and to unpack than three
// planes. 100 rows: 67k cycles.
static void draw_fire(u8 over)
{
    s16 y,n;u16 skip=0;const u8 *a,*b;u8 *l,*d;
    if(!fire_now||!fire_now[3]||fire_now[2]!=over)return;
    y=(s16)RD16(fire_now,2)-st.open_vpan;n=fire_now[3];
    b=fire+(u16)n*20;
    if(y<0){skip=(u16)(-y*20);n+=y;y=0;}
    if(y+n>100)n=100-y;
    if(n<=0)return;
    a=fire+skip;b+=skip;l=(u8 *)rt_light+(u16)y*RT_PBYTES;d=(u8 *)rt_dark+(u16)y*RT_PBYTES;
#ifdef __m68k__
    {
        register const u8 *a0 asm("%a0")=a;
        register const u8 *a1 asm("%a1")=b;
        register u8 *a2 asm("%a2")=l;
        register u8 *a3 asm("%a3")=d;
        register u16 d4 asm("%d4")=(u16)(n-1);
#define FIRE_L "\tmove.l\t(%%a0)+,%%d0\n\tmove.l\t(%%a1)+,%%d1\n\tmove.l\t%%d0,%%d2\n\tnot.l\t%%d2\n\tand.l\t%%d1,%%d2\n\tand.l\t%%d0,%%d1\n" \
    "\tmove.l\t(%%a2),%%d3\n\tand.l\t%%d2,%%d3\n\tor.l\t%%d0,%%d3\n\tmove.l\t%%d3,(%%a2)+\n" \
    "\tmove.l\t(%%a3),%%d3\n\tand.l\t%%d2,%%d3\n\tor.l\t%%d1,%%d3\n\tmove.l\t%%d3,(%%a3)+\n"
        asm volatile("0:\n" FIRE_L FIRE_L FIRE_L FIRE_L FIRE_L "\tlea\t10(%%a2),%%a2\n\tlea\t10(%%a3),%%a3\n\tdbra\t%%d4,0b\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+d"(d4) : : "d0", "d1", "d2", "d3", "cc", "memory");
#undef FIRE_L
    }
#else
    for(;n;n--,l+=RT_PBYTES,d+=RT_PBYTES){
        u8 k;
        for(k=0;k<20;k++,a++,b++){u8 m=(u8)(*b&~*a);l[k]=(u8)((l[k]&m)|*a);d[k]=(u8)((d[k]&m)|(*a&*b));}
    }
#endif
}

// A still's flames (a NARRATE step's arg bit 4, tools/still_picture.py), blown up and to the right, 2 pixels a row (the
// user, 2027-01-01). The picture is declared FLAME_PLANE bytes a plane for the room behind it: the burning sky and the
// blaze, masks; the picture 1 and 2 steps downwind, made here; two tiles of noise, 32 pixels by 64 rows, which also repeat
// 32 pixels on and 13 rows up, so a column of 32 pixels reads 13 rows further than the one before it. In the burning
// sky a pixel takes the one 1 or 2 steps upwind where the noise says so; in the blaze tongues a grey lighter drift
// twice as fast, darker ones between them. Where the flames end in points, at the right (a mask 96 pixels wide after the
// picture's 100 rows), the wind drops: a third tile, small tongues that climb 2 rows a pixel.
#define FLAME_H 72
#define FLAME_PLANE 2960
#define FLAME_TILE 218                   // a tile's rows with the overrun
#define FLAME_ROWS 141                   // the rows a frame reads of one: FLAME_H + 4 * 13 + 17
// A tile where the wind has it: pixels across, rows up
static void flame_tile(u32 *out, const u8 *tile, u16 at, u16 up)
{
    u16 s = at & 31, n = FLAME_ROWS - 1;
    tile += 4 * ((u16)(up - 13 * (at >> 5) - 13) & 63);
#ifdef __m68k__
    {
        register const u8 *a0 asm("%a0") = tile;
        register u32 *a1 asm("%a1") = out;
        register u16 d2 asm("%d2") = s, d3 asm("%d3") = (u16)(32 - s), d4 asm("%d4") = n;
        asm volatile("0:\tmove.l\t52(%%a0),%%d0\n\tmove.l\t(%%a0)+,%%d1\n\tlsr.l\t%%d2,%%d0\n\tlsl.l\t%%d3,%%d1\n\tor.l\t%%d1,%%d0\n"
                     "\tmove.l\t%%d0,(%%a1)+\n\tdbra\t%%d4,0b\n" : "+a"(a0), "+a"(a1), "+d"(d4) : "d"(d2), "d"(d3) : "d0", "d1", "cc", "memory");
    }
#else
    {
        u8 *o = (u8 *)out;
        for (n++; n; n--, tile += 4, o += 4) {
            u32 v = RD32(tile, 26) >> s | (s ? RD32(tile, 0) << (32 - s) : 0);
            o[0] = (u8)(v >> 24); o[1] = (u8)(v >> 16); o[2] = (u8)(v >> 8); o[3] = (u8)v;
        }
    }
#endif
}
static void draw_flames(void)
{
    static u32 blown[3][FLAME_ROWS];
    u16 t = (u16)(st.tick >> 2);
    const u8 *noise = vbuf + 5U * FLAME_PLANE;
    if (pic_plane != FLAME_PLANE) return;
    if (flame_ready < 4) {                  // (light, dark, one step on: 73 rows; then the second step from the first)
        u8 two = flame_ready >> 1, y, x;
        u8 *o = vbuf + (two ? 4U : 3U) * FLAME_PLANE + (flame_ready & 1) * 1460U;
        const u8 *q = two ? o - FLAME_PLANE : vbuf + (flame_ready & 1) * FLAME_PLANE;
        for (y = (u8)(73 - two), q += 20; y; y--) { u8 left = 0; for (x = 20; x; x--) { *o++ = (u8)(left | *q >> 2); left = (u8)(*q++ << 6); } }
    }
    if (flame_ready == 4 || (flame_ready == 7 && !(st.tick & 3))) flame_tile(blown[0], noise, (u16)(2 * t), t);
    if (flame_ready == 5 || (flame_ready == 7 && (st.tick & 3) == 2)) flame_tile(blown[1], noise + 4 * FLAME_TILE, (u16)(4 * t), (u16)(2 * t));
    if (flame_ready == 6 || (flame_ready == 7 && (st.tick & 3) == 1)) flame_tile(blown[2], noise + 8 * FLAME_TILE, t, (u16)(2 * t));
    if (flame_ready < 7) { flame_ready++; return; }
#ifdef __m68k__
    {
        register const u8 *a0 asm("%a0") = vbuf, *a1 asm("%a1") = (u8 *)blown[0], *a2 asm("%a2") = vbuf + 2000, *a3 asm("%a3") = (u8 *)blown[1];
        register u8 *a4 asm("%a4") = (u8 *)rt_light;
        register s32 d7 asm("%d7") = (u8 *)rt_dark - (u8 *)rt_light;
        register u16 d6 asm("%d6") = FLAME_H - 1;
#define TAKE(plane, o) /* light d1 and dark d2 where d3: the picture a step or two upwind */ \
    "\tmove.l\t" #plane "*2960+" o "(%%a0),%%d4\n\teor.l\t%%d1,%%d4\n\tand.l\t%%d3,%%d4\n\teor.l\t%%d4,%%d1\n" \
    "\tmove.l\t" #plane "*2960+1460+" o "(%%a0),%%d4\n\teor.l\t%%d2,%%d4\n\tand.l\t%%d3,%%d4\n\teor.l\t%%d4,%%d2\n"
#define WIND(o, n) FLAME(o, n, "\tmove.l\t2*2960+" o "(%%a0),%%d0\n\tbeq.w\t9f\n", "\tmove.l\t2*2960+1440+" o "(%%a0),%%d0\n", \
    "\tmove.l\t%%d0,%%d3\n\tand.l\t" n "(%%a3),%%d3\n", "\tand.l\t68+" n "(%%a3),%%d0\n")
#define TIPS(o, n, p) FLAME(o, n, "\tmove.l\t" p "(%%a2),%%d5\n\tmove.l\t2*2960+" o "(%%a0),%%d0\n\tbne.s\t7f\n\ttst.l\t%%d5\n\tbeq.w\t9f\n7:\n", \
    "\tmove.l\t2*2960+1440+" o "(%%a0),%%d0\n\tor.l\t%%d5,%%d0\n", \
    "\tmove.l\t2*2960+1440+" o "(%%a0),%%d3\n\tand.l\t" n "(%%a3),%%d3\n\tand.l\t564+" n "(%%a3),%%d5\n\tor.l\t%%d5,%%d3\n", \
    "\tmove.l\t2*2960+1440+" o "(%%a0),%%d0\n\tand.l\t68+" n "(%%a3),%%d0\n\tmove.l\t" p "(%%a2),%%d5\n\tand.l\t564+68+" n "(%%a3),%%d5\n\tor.l\t%%d5,%%d0\n")
#define FLAME(o, n, SKY, BLAZE, LIGHTER, DARKER) \
    SKY "\tmove.l\t" o "(%%a0),%%d1\n\tmove.l\t2960+" o "(%%a0),%%d2\n" \
    "\tmove.l\t%%d0,%%d3\n\tand.l\t" n "(%%a1),%%d3\n" TAKE(3, o) \
    "\tmove.l\t%%d0,%%d3\n\tand.l\t68+" n "(%%a1),%%d3\n" TAKE(4, o) \
    BLAZE "\tbeq.w\t8f\n" LIGHTER                                                            /* a grey lighter */ \
    "\tmove.l\t%%d1,%%d4\n\tor.l\t%%d2,%%d4\n\tand.l\t%%d3,%%d4\n\tmove.l\t%%d1,%%d5\n\tnot.l\t%%d5\n\tand.l\t%%d2,%%d5\n\tand.l\t%%d3,%%d5\n" \
    "\teor.l\t%%d4,%%d1\n\teor.l\t%%d5,%%d2\n" \
    DARKER "\tand.l\t36+" n "(%%a1),%%d0\n\tnot.l\t%%d3\n\tand.l\t%%d3,%%d0\n"   /* darker, dark grey at most */ \
    "\tmove.l\t%%d2,%%d4\n\tnot.l\t%%d4\n\tand.l\t%%d0,%%d4\n\tmove.l\t%%d4,%%d5\n\tand.l\t%%d1,%%d5\n\teor.l\t%%d5,%%d2\n\teor.l\t%%d4,%%d1\n" \
    "8:\tmove.l\t%%d1," o "(%%a4)\n\tmove.l\t%%d2," o "(%%a4,%%d7.l)\n9:\n"
        asm volatile("0:\n" WIND("0", "0") WIND("4", "52") TIPS("8", "104", "0") TIPS("12", "156", "4") TIPS("16", "208", "8")
            "\tlea\t20(%%a0),%%a0\n\taddq.l\t#4,%%a1\n\tlea\t12(%%a2),%%a2\n\taddq.l\t#4,%%a3\n\tlea\t30(%%a4),%%a4\n\tdbra\t%%d6,0b\n"
            : "+a"(a0), "+a"(a1), "+a"(a2), "+a"(a3), "+a"(a4), "+d"(d6) : "d"(d7) : "d0", "d1", "d2", "d3", "d4", "d5", "cc", "memory");
#undef FLAME
#undef WIND
#undef TIPS
#undef TAKE
    }
#else
    {
        const u8 *grain = (const u8 *)blown[0], *tongue = (const u8 *)blown[1], *tips = (const u8 *)blown[2];
        u8 y, x;
        for (y = 0; y < FLAME_H; y++) for (x = 0; x < 20; x++) {
            const u8 *p = vbuf + (u16)y * 20 + x, *one = p + 3U * FLAME_PLANE, *two = p + 4U * FLAME_PLANE;
            u16 n = (u16)(4 * y + 52 * (x >> 2) + (x & 3));
            u8 l = p[0], d = p[FLAME_PLANE], sky = p[2 * FLAME_PLANE], blaze = p[2 * FLAME_PLANE + 1440], tip = x < 8 ? 0 : vbuf[2000 + 12 * y + x - 8], m = (u8)(sky & grain[n]), a;
            l ^= (u8)((l ^ one[0]) & m); d ^= (u8)((d ^ one[1460]) & m);
            m = (u8)(sky & grain[n + 68]);
            l ^= (u8)((l ^ two[0]) & m); d ^= (u8)((d ^ two[1460]) & m);
            m = (u8)((blaze & tongue[n]) | (tip & tips[n]));
            a = (u8)((l | d) & m); d ^= (u8)(d & ~l & m); l ^= a;
            m = (u8)(((blaze & tongue[n + 68]) | (tip & tips[n + 68])) & grain[n + 36] & ~m);
            a = (u8)(~d & m); d ^= (u8)(a & l); l ^= a;
            ((u8 *)rt_light)[(u16)y * RT_PBYTES + x] = l; ((u8 *)rt_dark)[(u16)y * RT_PBYTES + x] = d;
        }
    }
#endif
}

// A mortal blow's flash (a beat's bit 6; the user, 2026-12-28), an eighth of a second as on the PS1:
// the picture two levels lighter, then one.
static void scene_flash(u8 most)
{
    u8 r, w;
    for (r = 0; r < 100; r++) {
        PlaneWord *l = (PlaneWord *)((u8 *)rt_light + (u16)r * RT_PBYTES), *d = (PlaneWord *)((u8 *)rt_dark + (u16)r * RT_PBYTES);
        for (w = 5; w; w--, l++, d++) {
            u32 a = *l, b = *d;
            *l = most ? a & b : b & ~a;
            *d = most ? 0 : a & b;
        }
    }
}

// A fade through white: scene_fade's, the other way (1..8 out, 9..16 in).
static void scene_whiten(u8 f)
{
    u8 k=(u8)(f<9?f:17-f);
    if(k>6)draw_rect(0,0,160,100,C_WHITE);else scene_flash(k>3);
}

void game_render(void)
{
    u8 i;
    if (!set) { draw_rect(0, 0, 160, 100, C_WHITE); ui_text(3, 40, "Missing scene set", C_BLACK, 160); return; }
    if (st.done) return;
    if (st.open_stage == OPEN_TITLE) draw_title();
    else if (st.open_stage == OPEN_DONE&&step_at(st.step)[0]==STEP_OVERLAY) {
        const u8 *p=scene_assets+RD16(step_at(st.step),3);u8 n=*p++;
        draw_picture();qshade();if(KEPT(step_at(st.step)))qshade();
        if(!scene_flow)ui_text(3,40,"Missing flow data",C_WHITE,158);
        else {
            u8 line=0;
            while(n--){
                s16 sweep=(s16)st.open_clock*3-line*48;
                qtitle_reveal(scene_flow,p[0],p[1],sweep>0?(u16)sweep:0);
                SCENE_TEXT_HOOK(sweep,st.open_clock>120?(s16)(st.open_clock-120)*6:0);
                if(st.open_clock>120)overlay_wipe((u8)(p[1]>2?p[1]-2:0),(u8)(p[1]+18),(s16)(st.open_clock-120)*6);
                p+=2;line++;
            }
        }
    }
    else if (st.open_stage == OPEN_DONE) draw_card();
    else {
        const u8 *b = opening_beat(), *a = b + 4;
        u8 pan = st.open_pan, half = split_on; s16 vpan = st.open_vpan;
        ZB(23); if (scene_water) water_falls(); ZE(23);
        ZB(21);
        // an explosion: everything one pixel lower every other 2 ticks, the box aside; the scenery one grey darker
        if (blast_step && (st.tick & 2) && blast_on(BLAST_QUAKES, blast_step[0])) st.open_vpan--;
        ZB(27); if (half) draw_split(); else draw_picture(); ZE(27);
        snow_dark = blast_step && blast_on(BLAST_DARKS, blast_step[1]);
        if (blast_step) { ZB(28); if (snow_dark) scene_fade(1); draw_fire(0); ZE(28); }
        do {                                // once, or a half at a time, each at its own camera
        if (half) { opening_clip = half; st.open_pan = (u8)split_cam[2 * half - 2]; st.open_vpan = split_cam[2 * half - 1]; }
        ZB(24); if (scene_water) water_glints(); ZE(24);
        for (i = 0, a = b + 4; i < BEAT_N(b); i++, a += 8) {
            u8 slot = a[0] >> 4; u16 pose;
            // a placement-extractor actor entering on this frame's beat change: not placed
            // yet (opening_positions runs before advance), so drawn from the next frame on,
            // never once at its slot's old feet
            if ((a[0] & 15) == 12 && !(st.open_seen & (1U << slot))) continue;
            if ((a[0] & 15) == ACTOR_BOLT) {
                bolt_draw((s16)(RD16(a + 2, 0) - st.open_pan), (s16)(RD16(a + 4, 0) - st.open_vpan), (s8)a[6], (s8)a[7], st.open_clock, b[2]);
                continue;
            }
            // wholly past the line: nothing fetched
            if (half) { s16 x = W->feet[slot].x - st.open_pan; if (half == 1 ? x - 8 >= 88 : x + 8 <= 72) continue; }
            pose = RD16(a + 6, 0);              // bit 15: a walk's five pictures from there, its middle one at rest;
                                                // bit 14: the slow walk
            if (pose & 0x8000) pose = (u16)((pose & 0x3FFF) + (W->feet_k[slot] ? walk_seq[(pose & 0x4000 ? st.tick >> 1 : st.tick) & 15] : 2));
            opening_actor(a[0] & 15, slot, W->feet[slot].x, W->feet[slot].y, a[1], pose);
#if !defined(__m68k__) && defined(TILOG_H)
            // the scene pilot's trace of the real player (studio/scenepilot_ti.py), PC only
            tilog("act %u %u %u %d %d %u %u %u %u %u %d",(unsigned)rt_frame,(unsigned)st.open_beat,(unsigned)slot,
                  W->feet[slot].x,W->feet[slot].y,(unsigned)a[1],(unsigned)RD16(a+6,0),
                  (unsigned)W->feet_k[slot],(unsigned)W->actor_key[slot],(unsigned)st.open_pan,
                  (int)st.open_vpan);
#endif
        }
        } while (half && ++half < 3);
        if (blast_step) draw_fire(1);
        opening_clip = 0; st.open_pan = pan; st.open_vpan = vpan;
#if !defined(__m68k__) && defined(TILOG_H)
        if(!b[2])tilog("box %u %u %u %u",(unsigned)rt_frame,(unsigned)st.open_top,(unsigned)W->dialog_h,(unsigned)W->dialog_w);
#endif
        ZE(21);
        if (st.open_beat >= rain_from) { ZB(26); if (snow_on) snow_draw(); else rain_draw(st.tick); ZE(26); }
        if(step_at(st.step)[0]==STEP_NARRATE){
            if(PACKED(step_at(st.step))&&st.open_vpan>=0&&!W->actor_misses)keep_people();
            if(step_at(st.step)[1]&16){ZB(28);draw_flames();ZE(28);}
            if(!CAPTION)qshade();if(PACKED(step_at(st.step)))qshade();   // twice over people: their white outlines go dark
            draw_narration();
        }
        else if (!b[2]) {
            if (W->dialog_key != st.open_beat) opening_layout();
            // A box opening cold (frame, name tab, portrait: up to 193k cycles) waits for a
            // frame without a pose decode (the actors: up to 240k; 02c peaked at 435k with
            // both): a frame or two later, never both in one frame.
            if (W->dialog_drawn != 0xFFFF || W->actor_budget) { ZB(22); opening_dialog_draw(); ZE(22); }
        }
        else if ((b[0] & 0x40) && st.open_clock < 4) scene_flash(st.open_clock < 2);
    }
    if (st.open_fade && st.open_fade < DISSOLVE) { if (fade_white) scene_whiten(st.open_fade); else scene_fade(st.open_fade); }
    if(st.skip_ask)scene_skip_draw(st.skip_ask,rt_frame);
    if(st.open_stage==OPEN_CHOICE)scene_choice_draw(choice_record(),st.choice_row,st.choice_error,rt_frame);
}
