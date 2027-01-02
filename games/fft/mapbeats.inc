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
#if !MOD_CORE
#include "rain.inc"                             // the battle's rain goes on with it (map_render)
#endif

// The parts a sequence needs once in a while -- the face to face's framing (MS_FACE), the
// menus (the skip's, a choice's) -- are MOD_STAGE's (mapcold.inc): with modules the resident runs
// them after this image (map_update, map_render), so they cost the execution zone nothing.
#include "mapcold.inc"
#if MOD_CORE
#include "map_prompt.inc"
#endif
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

// An after sequence goes on from the battle's own picture, never through black (the source's events have no
// fade between the victory and the first line: 006, 00C, 017, 020, 029, 032, 043, 04B, 058): nobody and
// nothing moves. Nor is there one before the spoils, which shade the field themselves (result_ui.inc).
static u8 __attribute__((noinline)) beat_event(u16 k) { return opening_story[RD16(opening_story + 2, k)]; }
static u8 map_line(void)                        // the line's number in its sequence, from 0
{
    u8 n = 0, k = st.open_beat, event = opening_beat()[0];
    while (k-- && beat_event(k) == event) n++;
    return n;
}
// The enemies after the battle: they stay where it left them, and leave together (ENEMIES_GO).
// 0 there, 255 gone, QUIET_ON no word yet (QUIET), else the steps since they began to.
static u8 __attribute__((noinline)) map_going(const u8 *s)
{
    u8 go, n;
    if (!s || !(s[2] & MS_AFTER)) return 0;
    n = map_line();
    if (!n && st.open_clock < QUIET(s)) return QUIET_ON;
    go = ENEMIES_GO(s) - 1;                     // (none: 255)
    return n < go ? 0 : n > go || st.open_clock >= GO_T ? 255 : (u8)(st.open_clock + 1);
}

static void map_stage(u8 stage)
{
    const u8 *s = map_seq(stage), *was = map_seq(st.open_stage);
    u8 on = s && was && MS_ON(s) && MS_ON(was);  // on from another one, on the same field: no cut (MS_ON)
    st.open_stage = stage; st.open_clock = 0; st.open_seen = 0; st.quit = 0;
    if (!on && (!s || !(s[2] & (MS_CUE | MS_AFTER)))) memset(W->actor_key, 255, sizeof W->actor_key);
    W->dialog_key = 0xFFFF; W->bg_ok = W->hold = W->frz = 0; W->f2f_beat = 255;
    if (!s) { if (stage == OPEN_PLAY) st.open_stage=OPEN_BEGIN; return; }
    opening_find(s[1]);
    if (s[2] & MS_AFTER) { st.mode = M_BROWSE; st.banner = st.end = 0; st.morph_mask = 0; }
    if (s[2] & MS_CAMERA) { st.rot = s[3] & 3; st.camx = (s16)RD16(s, 2); st.camy = (s16)RD16(s, 3); scene_rot = vbuf_rot = 255; }
    if (!on && (s[2] & (MS_LOOK | MS_CUE | MS_AFTER)) == MS_LOOK) {   // (a cue keeps the player's view, and glides there)
        st.rot = s[3] & 3; scene_rot = vbuf_rot = 255; map_look(s[5], &st.camx, &st.camy);
    }
    {   // its view and its framing (f2f_due): from this camera, or on from the previous sequence's split
        u8 was = s[2] & MS_FADE ? 0 : W->f2f_on & 1;
        if (on || s[2] & (MS_CUE | MS_AFTER)) f2f_want(s[2] & MS_AFTER ? F2F_DUE | F2F_BEGIN | F2F_CUE | F2F_AFTER : F2F_DUE | F2F_BEGIN | F2F_CUE);
        else if (!(s[2] & MS_PLACED)) f2f_want((u8)(F2F_DUE | F2F_BEGIN | was));
        else W->f2f_on = 0;
    }
}

static void map_transition(u8 stage)            // faded out, then in on that stage
{
    if (stage == OPEN_DONE || stage == OPEN_PLAY) {         // the spoils, or the program ends: its own fade; the battle
        st.open_fade = 0; map_stage(stage); st.open_next = 1; return;         // starts on the last line's own picture, never through black
    }
    st.open_next = stage; st.open_fade = 1;                 // (rt_ti.c RT_LOADING)
}

static void map_enter(const u8 *s)              // a sequence, faded in if it says so
{
    if (s[2] & MS_FADE) map_transition(s[0]);
    else map_stage(s[0]);
}

static void map_begin(void)                     // the first sequence (it comes up from the loading
{                                               // picture, rt_ti.c); none: the battle
    const u8 *s = map_first(0);
    map_stage(s ? s[0] : OPEN_PLAY);
}

static void map_start_step(u8 after)                 // the first sequence before the battle, or after
{                                               // it (test doors)
    if (after) map_stage(map_first(MS_AFTER)[0]); else map_begin();
}

// A sequence's choice: its last line, the two answers in the mouth of who chooses, a row each (the source's own
// staging). st.open_seen: the row + 1 once it is all there (no actor is placed then).
#define MAP_ASKS(s) ((s) && (s)[2] & MS_CHOICE && st.open_seen)

static u8 map_last(void)                        // the sequence's last line
{
    return (u8)(st.open_beat + 1 >= OPENING_BEATS || beat_event(st.open_beat + 1) != opening_beat()[0]);
}

static void map_skip(void)                      // to the battle, or after it to the end
{
    u8 stage=st.open_fade&&st.open_fade<9?st.open_next:st.open_stage;
    if (HAS_MAP_SCRIPT) {
        const u8 *s = map_seq(st.open_stage);
        if (s && s[2] & MS_CUE) { f2f_want(F2F_DUE | F2F_RESUME); return; }
        s = map_seq(stage);                     // (faded out: from the one it goes to, past an answered choice)
        if (s && !(s[2] & MS_AFTER))            // never past a choice: to its line
            for (; (s = map_next(s, 0)) != RT_NULL; s += 8) if (s[2] & MS_CHOICE) {
                map_stage(s[0]);
                while (!map_last()) st.open_beat++;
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
    if (input_pressed(K_UP | K_DOWN) && LIST_REP != 3) st.open_seen = (u16)(3 - st.open_seen);
    if (!input_pressed(K_A | K_ENTER)) return;
    st.cue = (u8)((st.cue & ~1) | (st.open_seen - 1));
    if (st.open_seen == 1) W->goal = RT_NULL;   // the first: the named objective is given up
    st.open_seen = 0;
    map_leave(s);
}

static void map_advance(void)
{
    const u8 *s = map_seq(st.open_stage);
    if (!map_last()) { st.open_beat++; opening_dialog_reset(); return; }   // (another event's: never seen in this one's fade)
    map_leave(s);
}

static u8 map_step(void)
{
    const u8 *s;
    u8 going;
    if(st.open_stage==OPEN_BEGIN)return 1; // resident resumes after this image returns
    if (!W || !opening_story) goto esc;
    if (st.open_beat == CUE_NEW) map_stage(st.open_stage);
    if (W->f2f_on & F2F_CUE) {   // still due: a cue begins (its view and its first line's framing first), or the sky (map_fall)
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
        goto esc;
    }
    s = map_seq(st.open_stage);
    if (!s) goto esc;                           // (the battle's own stage: no line)
    if (s[2] & MS_PLACED) opening_positions();
    going = map_going(s);
    if (going - 1U < QUIET_ON - 1) goto esc;    // the enemies leave: no line yet
    if (MS_ON(s)) {
        if (W->f2f_beat != st.open_beat) { f2f_want(F2F_DUE | F2F_CUE); goto esc; }
        if (!map_there()) {
            if (input_pressed(K_A | K_ENTER)) { st.camx = W->f2f_to[2]; st.camy = W->f2f_to[3]; }
            map_pan(); goto esc;
        }
    } else if (!(W->f2f_on & 1) && s[2] & MS_LOOK && (s[2] & MS_CUE || opening_beat()[1] >> 4)) {   // the camera glides to the speaker (cue_line)
        if (W->f2f_beat != st.open_beat) f2f_want(F2F_DUE | F2F_CUE);
        map_pan();
    }
    if (input_pressed(K_CATALOG | DLG_TOP_KEY)) {
        if (input_pressed(K_CATALOG)) st.open_white ^= 1; else { st.open_top ^= 1; W->f2f_beat = 255; }
        W->dialog_key = 0xFFFF;
    }
    if (W->f2f_on & 1) {
        if (W->f2f_beat != st.open_beat) f2f_want(F2F_DUE | 1);   // a new line, or the box moved
        else f2f_glide();
    }
    if (s[3] & MS_TURNS && s[2] & MS_AFTER && (u16)(st.open_clock - TURNS_AT) < NUNIT && (!ALL_FACE(s) || map_line()))   // one after the other, as the source's
        f2f_want((u8)(F2F_DUE | F2F_TURN | (W->f2f_on & 1)));
    if (going == QUIET_ON) goto esc;
    if (opening_beat()[2]) {
        if (st.open_clock >= opening_beat()[2]) map_advance();
        goto esc;
    }
    if (W->dialog_key != st.open_beat) opening_layout();
    if (st.open_reveal < W->dialog_total) {
        st.open_reveal += 3;
        if (st.open_reveal > W->dialog_total) st.open_reveal = W->dialog_total;
        if (input_pressed(K_A | K_ENTER)) st.open_reveal = W->dialog_total;
    } else if (s[2] & MS_CHOICE && map_last()) {
        if (!st.open_seen) st.open_seen = 1; else map_choose(s);
        return 1;
    } else if (input_pressed(K_A | K_ENTER)) {
        const char *t = opening_text();
        if (W->dialog_drawn != 0xFFFF && W->dialog_drawn < W->dialog_total) return 1;
        if (t[W->dialog_next]) { st.open_offset += W->dialog_next; st.open_reveal = 0; W->dialog_key = 0xFFFF; return 1; }
        map_advance();
    }
esc:
    return !input_pressed(K_ESC);
}

// The battle's own drawing of a unit, without its markers: a monster's body anywhere (no human
// frame is his), everyone in a cue, where the battle stands still (KO bodies, crystals).
static u8 map_cued(void) { const u8 *s = map_seq(st.open_stage); return s && s[2] & MS_CUE; }

static void map_unit(u8 i, const Feet *f)
{
    Cover *c = &W->cover[i];
    Unit *u = &st.unit[i];
    u8 team = u->team, look = st.scenery, end = st.end;
    if (!map_cued()) st.end = END_VICTORY;          // before the battle and after it they stand still (fft.c unit_frame)
    c->bvalid = 0; c->x = f->x; c->y = f->y; c->depth = f->depth; c->rot = st.rot;
    cover(c->cm, f->x, f->y, f->depth);
    c->wet = unit_in_water(i); c->r0 = 0; c->r1 = UNIT_SH - 1;
    u->team = TEAM_GUEST; st.scenery |= SCENERY_NO_PICTO;
    draw_unit_covered(f->x - st.camx, f->y - st.camy, st.rot, i, c);
    u->team = team; st.scenery = look; st.end = end;
}

// A unit of the still battle in its frame of that pose (P_KO: lying), without battle timers or
// markers; face to face, once a half with that half's camera, cut at the line.
static void map_still(u8 i, const Feet *f, u8 pose)
{
    const Unit *u = &st.unit[i];
    s16 kx = st.camx, ky = st.camy;
    u16 old = W->feet_k[i];
    u8 dir = unit_direction(st.rot, i), body = unit_monster(u) || DC_OBJ(u->dc), split = W->f2f_on & 1, pass;
    W->feet_k[i] = 0;
    for (pass = 0; pass <= split; pass++) {
        if (split) {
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

// An enemy who leaves the field (map_going): gone, or dissolving; 0: the caller draws it. A monster,
// whom no human frame draws, is gone at once.
static u8 map_leaves(u8 i, const Feet *f, u8 going)
{
    if (!going || going == QUIET_ON || st.unit[i].team != TEAM_ENEMY) return 0;
    if (going == 255) return 1;
    opening_fade = (u8)(going / (GO_T / 5 + 1));
    if (!unit_monster(&st.unit[i])) map_still(i, f, st.unit[i].hp ? 2 : P_KO);
    opening_fade = 0;
    return 1;
}

// The pose of a unit in a cue or after the battle; 0: the battle's own drawing. After it (skill
// fft-story-battle, "The end of every battle") everyone stands still, the KO lie, those with little HP left
// and those the script raised are crouched, as is who crouches to speak. The one they came for (the watched
// unit), beaten and not raised, is helped up after the first line, or with MS_FALLS has it on one knee, then lies.
static u8 map_pose(u8 i)
{
    const u8 *s = map_seq(st.open_stage);
    const Unit *u = &st.unit[i];
    u8 pose = u->hp ? 0 : P_KO, kneels;
    if (!s) return pose;
    kneels = i + 1 == RD16(MS_MORE(s), 0) >> 12;
    if (!(s[2] & MS_AFTER)) return kneels && !pose ? P_KNEEL : pose;
    if (!pose) return CROUCHED(u) || (kneels && BEAT_WHO(opening_beat()) == i + 1) ? P_KNEEL : 0;
    if (i + 1 == MAP_SCRIPT[0]) {
        if (map_line()) pose = s[3] & MS_FALLS ? P_KO : 2;
        else if (s[3] & MS_FALLS) pose = P_KNEEL;
    }
    return pose;
}

static void map_cue_units(void)                 // back to front, as the battle draws them
{
    Feet f[UNIT_CAPACITY];
    u8 ord[UNIT_CAPACITY], n = 0, i, j, pose, going = map_going(map_seq(st.open_stage));
    u8 told = opening_tactical_cover & 2;       // a cue, or after the battle; before it: who will fight, standing still
    for (i = 0; i < NUNIT; i++) if (st.unit[i].x < MAP_W && (told ? st.unit[i].dc != DC_GONE : st.unit[i].hp)) {
        f[i] = unit_feet(st.rot, i);
        for (j = n++; j && f[ord[j - 1]].depth > f[i].depth; j--) ord[j] = ord[j - 1];
        ord[j] = i;
    }
    for (j = 0; j < n; j++) {
        s16 x = f[ord[j]].x - st.camx, y = f[ord[j]].y - st.camy;
        i = ord[j];
        if (map_leaves(i, &f[i], going)) continue;
        pose = map_pose(i);
        if (told && !W->f2f_on && pose == (st.unit[i].hp ? 0 : P_KO)) {
            if (x > -24 && x < RT_W + 24 && y > 0 && y < RT_H + 40) map_unit(i, &f[i]);
            continue;
        }
        if (!pose && !map_cued()) pose = 2;     // the source's STAND, both feet down
        if (st.mode == M_WALK && i == st.sel) pose = walk_seq[st.tick >> 1 & 15];      // (come_in)
        map_still(i, &f[i], pose);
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
        if (s && s[2] & MS_PLACED) {
            for (i = 0; i < b[1]; i++, a += 8) {
                u8 slot = a[0] >> 4;
                opening_actor(a[0] & 15, slot, W->feet[slot].x, W->feet[slot].y, a[1], RD16(a + 6, 0));
            }
        } else { opening_tactical_cover = s && s[2] & (MS_CUE | MS_AFTER) ? 2 : 1; map_cue_units(); opening_tactical_cover = 0; }
        if (s && !(s[2] & MS_CUE) && RAIN_ON() && !FX_OPT_WEATHER(st.fx_opt)) rain_draw(st.tick);
        ZE(21);
        if (st.open_stage && !b[2] && (s8)st.quit >= 0 && map_going(s) - 1U >= 254 &&
            !(MS_ON(s) && (W->f2f_on & F2F_CUE || W->f2f_beat != st.open_beat || !map_there()))) {   // (no line yet from the sky, SKY_FALL; none over the battle fading in)
            if (W->dialog_key != st.open_beat) opening_layout();
            ZB(22); opening_dialog_draw(); ZE(22);
        }
    }
    if (st.open_fade) scene_fade(st.open_fade);
#if MOD_CORE
    if (map_prompt()) map_prompt_draw();
#endif
}
