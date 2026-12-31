// The beats played on the battle map (campaign/ENGINE.md M2): the chapter's script, its
// descriptor's MAP_SCRIPT (tools/chapter_desc.py), plays sequences of the beats bank
// (beats.inc, opening_story) before the battle and after a victory. A sequence: the stage
// it shows as (st.open_stage, never OPEN_PLAY or OPEN_DONE), the beats' event, MS_* flags,
// the camera (rot, camx, camy). Its last beat leads to the next sequence of the same side
// of the battle (faded or cut), else to the battle, or after it to the end (OPEN_DONE).
// A staged battle's sequences have conditions, a choice, and cues played during the battle
// (map_cue.inc).
// The includer provides opening_battle (the battle starting) and opening_after (the
// chapter's own state put back after it).
#include "scene_skip.h"
#include "scene_fade.inc"

// The parts a sequence needs once in a while -- the face to face's framing (MS_FACE), the
// menus (the skip's, a choice's) -- are MOD_STAGE's (mapcold.inc): with modules the resident runs
// them after this image (map_update, map_render), so they cost the execution zone nothing.
#include "mapcold.inc"
static void f2f_want(u8 how)                    // F2F_*: the framing is due
{
    W->f2f_on = how;
#if MOD_CORE
    f2f_due();
#endif
}

static const u8 *map_next(const u8 *s, u8 after)   // from s on, the next one before / after the battle
{
    const u8 *end = MAP_SCRIPT + 2 + 8 * MAP_SCRIPT[1];
    for (; s < end; s += 8) if ((s[2] & (MS_AFTER | MS_CUE)) == after && map_ok(s, map_down(MAP_SCRIPT[0]))) return s;
    return RT_NULL;
}

static const u8 *map_first(u8 after)            // the first sequence before / after the battle
{
    return HAS_MAP_SCRIPT ? map_next(MAP_SCRIPT + 2, after) : RT_NULL;
}

static void map_stage(u8 stage)
{
    const u8 *s = map_seq(stage);
    st.open_stage = stage; st.open_clock = 0; st.open_seen = 0; st.quit = 0;
    if (!s || !(s[2] & MS_CUE)) memset(W->actor_key, 255, sizeof W->actor_key);
    W->dialog_key = 0xFFFF; W->bg_ok = W->hold = W->frz = 0;
    if (!s) { if (stage == OPEN_PLAY) st.open_stage=OPEN_BEGIN; return; }
    opening_find(s[1]);
    if (s[2] & MS_AFTER) { st.mode = M_BROWSE; st.banner = st.end = 0; st.morph_mask = 0; }
    if (s[2] & MS_CAMERA) { st.rot = s[3] & 3; st.camx = (s16)RD16(s, 2); st.camy = (s16)RD16(s, 3); scene_rot = vbuf_rot = 255; }
    if ((s[2] & (MS_LOOK | MS_CUE)) == MS_LOOK) {   // (a cue keeps the player's view, and glides there)
        st.rot = s[3] & 3; scene_rot = vbuf_rot = 255; map_look(s[5], &st.camx, &st.camy);
    }
    if (s[2] & MS_AFTER) opening_after();       // (who stands there, before the framing looks at them)
    {   // its view and its framing (f2f_due): from this camera, or on from the previous sequence's split
        u8 was = W->f2f_on && !(s[2] & MS_FADE);
        if (s[2] & MS_CUE) f2f_want(F2F_DUE | F2F_BEGIN | F2F_CUE);
        else if (s[2] & MS_PLACED) W->f2f_on = 0;
        else f2f_want((u8)(F2F_DUE | F2F_BEGIN | was));
    }
}

static void map_transition(u8 stage)            // faded out, then in on that stage
{
    if(stage==OPEN_DONE&&!(STAGED&&st.reward_ready)){map_stage(stage);return;}   // the
    st.open_next = stage; st.open_fade = 1;     // program ends: its own fade (rt_ti.c RT_LOADING)
}

static void map_enter(const u8 *s)              // a sequence, faded in if it says so
{
    if (s[2] & MS_FADE) map_transition(s[0]);
    else map_stage(s[0]);
}

static void map_begin(void)                     // the first sequence (it comes up from the loading
{                                               // picture, rt_ti.c); none: the battle
    const u8 *s = map_first(0);
    if (!s) { map_stage(OPEN_PLAY); return; }
    map_stage(s[0]);
}

static void map_start_step(u8 after)                 // the first sequence before the battle, or after
{                                               // it (test doors)
    if (after) map_stage(map_first(MS_AFTER)[0]); else map_begin();
}

// A sequence's choice: asked on its last line, under it the two answers are the next beat, never
// a line of their own. st.open_seen: the row + 1 while it is asked (no actor is placed then).
#define MAP_ASKS(s) ((s) && (s)[2] & MS_CHOICE && st.open_seen)

static void map_resume(void)                    // a cue is over: the battle where it stopped
{
    u8 i, stage = st.open_stage;
    st.open_stage = st.open_fade = W->f2f_on = 0; W->bg_ok = W->hold = W->frz = 0;
    for (i = 0; i < NUNIT; i++) {
        W->cover[i].rot = 0xFF; W->feet_k[i] = 0;
        if (RD16(map_seq(stage), 3) >> i & 1) { st.unit[i].face = st.open_next & 3; st.open_next >>= 2; }   // (cue_line kept them)
    }
    // the loss it was the word for (incapacity.inc held it back): the clock's next step ends it
    if (W->goal && !st.unit[MAP_SCRIPT[0] - 1].hp) { st.mode = M_CLOCK; st.ai = AI_OFF; }
}

static void map_skip(void)                      // to the battle, or after it to the end
{
    u8 stage=st.open_fade&&st.open_fade<9?st.open_next:st.open_stage;
    if (HAS_MAP_SCRIPT) {
        const u8 *s = map_seq(st.open_stage);
        if (s && s[2] & MS_CUE) { map_resume(); return; }
        s = map_seq(stage);                     // (faded out: from the one it goes to, past an answered choice)
        if (s && !(s[2] & MS_AFTER))            // never past a choice: to its line
            for (; (s = map_next(s, 0)) != RT_NULL; s += 8) if (s[2] & MS_CHOICE) {
                map_stage(s[0]);
                while (st.open_beat + 2 < OPENING_BEATS &&
                       opening_story[RD16(opening_story + 2, st.open_beat + 2)] == s[1]) st.open_beat++;
                st.open_seen = 1;
                return;
            }
    }
    {
    const u8 *s = map_seq(stage);
    map_transition(stage==OPEN_DONE||(s && s[2]&MS_AFTER)?OPEN_DONE:OPEN_PLAY);
    }
}

static void map_leave(const u8 *s)              // a sequence is over: the next one, or the battle
{
    const u8 *n = s && !(s[2] & MS_CUE) ? map_next(s + 8, (u8)(s[2] & MS_AFTER)) : RT_NULL;
    if (n) map_enter(n); else map_skip();
}

static void map_choose(const u8 *s)             // the choice's keys: only an answer leaves it
{
    if (input_pressed(K_UP | K_DOWN)) st.open_seen = (u16)(3 - st.open_seen);
    if (!input_pressed(K_A | K_ENTER)) return;
    st.cue = (u8)((st.cue & ~1) | (st.open_seen - 1));
    if (st.open_seen == 1) W->goal = RT_NULL;   // the first: the named objective is given up
    st.open_seen = 0;
    map_leave(s);
}

static void map_advance(void)
{
    u8 event = opening_beat()[0];
    const u8 *s = map_seq(st.open_stage);
    if (s && s[2] & MS_CHOICE && (st.open_beat + 2 >= OPENING_BEATS ||
        opening_story[RD16(opening_story + 2, st.open_beat + 2)] != event)) { st.open_seen = 1; return; }
    if (st.open_beat + 1 < OPENING_BEATS) {
        st.open_beat++;
        if (opening_beat()[0] == event) { opening_dialog_reset(); return; }
        st.open_beat--;                         // another event's: never seen in this one's fade
    }
    map_leave(s);
}

static u8 map_step(void)
{
    const u8 *s;
    if(st.open_stage==OPEN_BEGIN)return 1; // resident resumes after this image returns
    if (!W || !opening_story) return !input_pressed(K_ESC);
    if (st.open_beat == CUE_NEW) map_stage(st.open_stage);
    if ((W->f2f_on & (F2F_DUE | F2F_CUE)) == (F2F_DUE | F2F_CUE)) {   // a cue begins: its view and its first line's framing first
#if MOD_CORE
        f2f_due();                       // (its turn over: asked again)
#endif
        return 1;
    }
    s = map_seq(st.open_stage);
    // A completed script hands over to the next program (the scene player's chapter card).
    if (st.open_stage == OPEN_DONE) {
        if(STAGED&&st.reward_ready) {
            st.open_stage=st.open_fade=0;st.story_done=1;st.mode=M_END;st.end=END_VICTORY;
            st.reward_page=st.open_clock=0;W->bg_ok=0;return 1;
        }
        st.open_handoff = 1; return 0;
    }
    if(!st.open_stage&&!st.open_fade){ // settle entry before accepting ESC, including fade-out
        st.quit=0;s=map_first(MS_AFTER);
        if(s)map_enter(s);else map_transition(OPEN_DONE);
    }
    // The ordinary quit selector is idle during map dialogue. Reuse its byte
    // for the scene prompt, without adding battle/save/overlay state.
    if (MAP_ASKS(s)) W->frz_n++;
    else {u8 skip=scene_skip_input(&st.quit);if(skip){W->frz_n++;if(skip==2)map_skip();return 1;}}
    st.tick++; if (st.open_clock < 250) st.open_clock++;
    if (st.open_fade) {
        if (++st.open_fade == 9) { map_stage(st.open_next); st.open_fade = 9; }
        else if (st.open_fade >= 17) st.open_fade = 0;
        return !input_pressed(K_ESC);
    }
    s = map_seq(st.open_stage);
    if (s && s[2] & MS_PLACED) opening_positions();
    if (!(W->f2f_on & 1) && s && s[2] & MS_LOOK && (s[2] & MS_CUE || opening_beat()[1] >> 4)) {   // the camera glides to the speaker (cue_line)
        if (W->f2f_beat != st.open_beat) f2f_want(F2F_DUE | F2F_CUE);
        W->f2f[2] = st.camx; W->f2f[3] = st.camy; f2f_glide(); st.camx = W->f2f[2]; st.camy = W->f2f[3];
    }
    if (input_pressed(K_CATALOG)) { st.open_white ^= 1; W->dialog_key = 0xFFFF; }
    if (input_pressed(DLG_TOP_KEY)) { st.open_top ^= 1; W->dialog_key = 0xFFFF; W->f2f_beat = 255; }
    if (W->f2f_on & 1) {
        if (W->f2f_beat != st.open_beat) f2f_want(F2F_DUE | 1);   // a new line, or the box moved
        else f2f_glide();
    }
    if (s && s[3] & MS_TURNS && s[2] & MS_AFTER && (u16)(st.open_clock - TURNS_AT) < NUNIT)   // one after the other, as the source's
        f2f_want((u8)(F2F_DUE | F2F_TURN | (W->f2f_on & 1)));
    if (input_pressed(K_B) && !MAP_ASKS(s)) { map_skip(); return 1; }
    if (opening_beat()[2]) {
        if (st.open_clock >= opening_beat()[2]) map_advance();
        return !input_pressed(K_ESC);
    }
    if (W->dialog_key != st.open_beat) opening_layout();
    if (st.open_reveal < W->dialog_total) {
        st.open_reveal += 3;
        if (st.open_reveal > W->dialog_total) st.open_reveal = W->dialog_total;
        if (input_pressed(K_A | K_ENTER)) st.open_reveal = W->dialog_total;
    } else if (MAP_ASKS(s)) {
        map_choose(s); return 1;
    } else if (input_pressed(K_A | K_ENTER)) {
        const char *t = opening_text();
        if (W->dialog_drawn != 0xFFFF && W->dialog_drawn < W->dialog_total) return 1;
        if (t[W->dialog_next]) { st.open_offset += W->dialog_next; st.open_reveal = 0; W->dialog_key = 0xFFFF; return 1; }
        map_advance();
    }
    return !input_pressed(K_ESC);
}

// The battle's own drawing of a unit, without its markers: a monster's body anywhere (no human
// frame is his), everyone in a cue, where the battle stands still (KO bodies, crystals).
static void map_unit(u8 i, const Feet *f)
{
    Cover *c = &W->cover[i];
    Unit *u = &st.unit[i];
    u8 team = u->team, look = st.scenery;
    c->bvalid = 0; c->x = f->x; c->y = f->y; c->depth = f->depth; c->rot = st.rot;
    cover(c->cm, f->x, f->y, f->depth);
    c->wet = unit_in_water(i); c->r0 = 0; c->r1 = UNIT_SH - 1;
    u->team = TEAM_GUEST; st.scenery |= SCENERY_NO_PICTO;
    draw_unit_covered(f->x - st.camx, f->y - st.camy, st.rot, i, c);
    u->team = team; st.scenery = look;
}

// A unit of the still battle in its frame of that pose (P_KO: lying), without battle timers or
// markers; face to face, once a half with that half's camera, cut at the line.
static void map_still(u8 i, const Feet *f, u8 pose)
{
    const Unit *u = &st.unit[i];
    s16 kx = st.camx, ky = st.camy;
    u16 old = W->feet_k[i];
    u8 dir = unit_direction(st.rot, i), body = unit_monster(u) || DC_OBJ(u->dc), pass;
    W->feet_k[i] = 0;
    for (pass = 0; pass <= W->f2f_on; pass++) {
        if (W->f2f_on) {
            s16 x;
            st.camx = W->f2f[2 * pass]; st.camy = W->f2f[2 * pass + 1]; opening_clip = pass + 1;
            // wholly past the line: nothing fetched (+190k a frame at the gate); a body no human
            // frame draws is not cut: only wholly on its side
            x = f->x - st.camx;
            if (body ? (pass ? x < 104 : x > 57) : pass ? x + 8 <= 72 : x - 8 >= 88) continue;
        }
        if (body) map_unit(i, f);
        else opening_actor(u->gfx, i, f->x, f->y, (f->depth << 2) | dir, still_frame(u->gfx, pose, dir));
    }
    W->feet_k[i] = old; st.camx = kx; st.camy = ky; opening_clip = 0;
}

static void map_cue_units(void)                 // back to front, as the battle draws them
{
    Feet f[UNIT_CAPACITY];
    u8 ord[UNIT_CAPACITY], n = 0, i, j;
    for (i = 0; i < NUNIT; i++) if (st.unit[i].x < MAP_W && st.unit[i].dc != DC_GONE) {
        f[i] = unit_feet(st.rot, i);
        for (j = n++; j && f[ord[j - 1]].depth > f[i].depth; j--) ord[j] = ord[j - 1];
        ord[j] = i;
    }
    for (j = 0; j < n; j++) {
        s16 x = f[ord[j]].x - st.camx, y = f[ord[j]].y - st.camy;
        i = ord[j];
        if (W->f2f_on) map_still(i, &f[i], st.unit[i].hp ? 0 : P_KO);
        else if (x > -24 && x < RT_W + 24 && y > 0 && y < RT_H + 40) map_unit(i, &f[i]);
    }
}

static u8 map_prompt(void)                      // a menu is due over this frame: the skip's, the choice's
{
    const u8 *s = map_seq(st.open_stage);
    return (u8)(st.quit || (MAP_ASKS(s) && !st.open_fade && st.open_reveal >= W->dialog_total));
}

static void map_render(void)
{
    u8 i;
    const u8 *s;
    if (!opening_story) { draw_rect(0, 0, 160, 100, C_WHITE); ui_text(3, 40, "Missing data or memory", C_BLACK, 160); return; }
    if (st.open_beat == CUE_NEW) map_stage(st.open_stage);
    if (st.open_stage == OPEN_DONE) {           // the fade's last, black frame; none: the last picture stays
        if (st.open_fade) draw_rect(0, 0, 160, 100, C_BLACK);
    }
    else {
        const u8 *b = opening_beat(), *a = b + 4;
        ZB(21);
        ensure_scene(st.rot);
        if (W->f2f_on & 1) f2f_copy(scene_l, scene_d, (u16)SC_BYTES, W->f2f, rt_light, rt_dark); else copy_view();
        s = map_seq(st.open_stage);
        if(flow_bank&&s&&(s[2]&MS_AFTER)) {
            u16 represented=0,hidden_roles=0;u8 j;
            if(s[2]&MS_PLACED)for(j=0;j<b[1];j++) {
                const u8 *role=b+4+8*j;u8 k,dead=0;
                for(k=0;k<NUNIT;k++)if(st.unit[k].team!=TEAM_ENEMY&&st.unit[k].gfx==(role[0]&15)) {
                    if(!st.unit[k].hp)dead=1;
                    else if(!(represented&(1U<<k))){represented|=(u16)(1U<<k);break;}
                }
                if(k==NUNIT&&dead)hidden_roles|=(u16)(1U<<(role[0]>>4));
            }
            // Keep unrepresented allies at their actual ending tiles, including
            // KO poses. Scripted living roles retain the existing choreography.
            for(i=0;i<NUNIT;i++)if(!(st.scene_hide&(1U<<i))&&!(represented&(1U<<i))&&st.unit[i].x<MAP_W) {
                Feet f=unit_feet(st.rot,i);
                u8 pose=st.unit[i].hp?2:P_KO;
                if(i+1==MAP_SCRIPT[0]) {            // the one they came for: helped up after the first line, or MS_FALLS
                    if(st.open_beat&&opening_story[RD16(opening_story+2,st.open_beat-1)]==b[0])pose=s[3]&MS_FALLS?P_KO:2;
                    else if(s[3]&MS_FALLS)pose=P_KNEEL;
                }
                opening_tactical_cover=1;map_still(i,&f,pose);opening_tactical_cover=0;
            }
            if(s[2]&MS_PLACED)for(i=0;i<b[1];i++,a+=8)if(!(hidden_roles&(1U<<(a[0]>>4)))) {
                u8 slot=a[0]>>4;
                opening_actor(a[0]&15,slot,W->feet[slot].x,W->feet[slot].y,a[1],RD16(a+6,0));
            }
        }
        else if (s && s[2] & MS_PLACED) {
            for (i = 0; i < b[1]; i++, a += 8) {
                u8 slot = a[0] >> 4;
                opening_actor(a[0] & 15, slot, W->feet[slot].x, W->feet[slot].y, a[1], RD16(a + 6, 0));
            }
        } else if (s && s[2] & MS_CUE) { opening_tactical_cover = 1; map_cue_units(); opening_tactical_cover = 0; }
        else for (i = 0; i < NUNIT; i++) if (st.unit[i].hp && st.unit[i].x < MAP_W) {
            Feet f = unit_feet(st.rot, i);
            map_still(i, &f, 0);
        }
        ZE(21);
        if (st.open_stage && !b[2]) {           // (not over the battle fading in: its last line is said)
            if (W->dialog_key != st.open_beat) opening_layout();
            ZB(22); opening_dialog_draw(); ZE(22);
        }
    }
    if (st.open_fade) scene_fade(st.open_fade);
#if MOD_CORE
    if (map_prompt()) map_prompt_draw();
#endif
}
