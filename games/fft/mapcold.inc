// The map beats' rare parts (mapbeats.inc), an image of their own with modules (MOD_STAGE): the
// framing of the face to face, once a line, and the menus -- skip the scene, a sequence's choice --
// while they are open. The helpers above the image's own part are the beats' too.
#include "map_cue.inc"
static const u8 *map_seq(u8 stage)              // the sequence shown as stage (RT_NULL: none)
{
    const u8 *s = MAP_SCRIPT + 2;
    u8 n = MAP_SCRIPT[1];
    if (!HAS_MAP_SCRIPT) return RT_NULL;
    for (; n; n--, s += 8) if (s[0] == stage) return s;
    return RT_NULL;
}

static s16 f2f_clamp(s16 v, s16 hi) { return v < 0 ? 0 : v > hi ? hi : v; }
static void f2f_glide(void)              // each half glides to its camp (a quarter a frame)
{
    u8 k;
    for (k = 0; k < 4; k++) {
        s16 d = W->f2f_to[k] - W->f2f[k];
        W->f2f[k] = d >= -3 && d <= 3 ? W->f2f_to[k] : W->f2f[k] + (d >> 2);
    }
}
// W->f2f_on: 1 the screen is split. The beats leave F2F_DUE there for the framing: with F2F_BEGIN
// a sequence begins (bit 0: from the previous one's split), else a new line.
#define F2F_DUE 0x80
#define F2F_BEGIN 0x40
#define F2F_CUE 0x20                     // a cue's line, one camera: cue_line
// The camera that shows a unit (MS_LOOK) above the dialogue box or under it.
static void map_look(u8 i, s16 *x, s16 *y)
{
    Feet f = unit_feet(st.rot, i);
    *x = f2f_clamp(f.x - RT_W / 2, (s16)(SC_W - RT_W));
    *y = f2f_clamp(f.y - (st.open_top ? 80 : 45), (s16)(SC_H - RT_H));
}
#if MOD_CORE || MOD_PART(MOD_STAGE)
#if !MOD_CORE
#if defined(__m68k__) && defined(FFT_REACH_CONTOUR)
#define hand_gfx CONTOUR_REF_hand_gfx
#endif
#define CHOICE_TEXT(x,y,s,c,l) ui_text(x,y,s,c,l)
#define CHOICE_WIDTH(s) ui_width(s)
#include "choice_menu.inc"
#endif
#include "scene_skip.h"

// MS_FACE: the sequence's dialogues face to face (campaign/FACE_TO_FACE.md, a scene's staging
// decision in the Scene Studio): the screen split, each half the scene at its own camera on
// one camp (the enemies, everyone else), centred on the camp in the band the dialogue box
// leaves -- on the speaker when the camp is wider than a half -- and gliding there.
// (f2f_copy.inc: included by beats.inc, whose units it cuts at the line)

#ifndef F2F_WIDE                         // (face_checks.c lowers it to reach the case on Orbonne)
#define F2F_WIDE 52                      // a camp's feet wider than this: framed on its speaker
#endif
#define F2F_TALL 48                      // and one spread higher (Gariland's thieves, on two levels)
#define F2F_BIG(c) (hi[c] - lo[c] > F2F_WIDE || bot[c] - top[c] > F2F_TALL)
// A line's own speaker, its slot + 1 (0: not told): the high nibble of an unplaced beat's count.
// Such a sequence's camps are its speakers alone (its last word: their slots), and when they stand so
// close that each half would show them both, nothing is split: one camera between them, which no
// line moves.
#define BEAT_WHO(b) ((b)[1] >> 4)
#define F2F_NEAR_W 72
#define F2F_NEAR_H 26
static u8 f2f_aim(void)                  // this line's cameras into W->f2f_to; 0: one camp only, or near
{
    s16 lo[2] = { 32767, 32767 }, hi[2] = { -32767, -32767 }, top[2] = { 32767, 32767 },
        bot[2] = { -32767, -32767 }, cx[2], cy[2], sx = 0, sy = 0, band = st.open_top ? 72 : 27;
    u8 i, c, n[2] = { 0, 0 }, who = 2, left;
    const u8 *beat = opening_story + RD16(opening_story + 2, st.open_beat);
    const char *name = (const char *)(beat + 4 + (beat[1] & 15) * 8);   // its speaker's (or his slot told: BEAT_WHO)
    u16 told = BEAT_WHO(beat) ? RD16(map_seq(st.open_stage), 3) : 0xFFFF;
    for (i = 0; i < NUNIT; i++, told >>= 1) if (told & 1 && st.unit[i].hp && st.unit[i].x < MAP_W) {
        Feet f = unit_feet(st.rot, i);
        const char *a = unit_name(i), *b = name;
        c = st.unit[i].team == TEAM_ENEMY; n[c]++;
        if (f.x < lo[c]) lo[c] = f.x;
        if (f.x > hi[c]) hi[c] = f.x;
        if (f.y < top[c]) top[c] = f.y;
        if (f.y > bot[c]) bot[c] = f.y;
        while (*a && *a == *b) a++, b++;
        if (BEAT_WHO(beat) ? i == BEAT_WHO(beat) - 1 : *name && !*a && !*b) { who = c; sx = f.x; sy = f.y; }
    }
    W->f2f_beat = st.open_beat;
    if (!n[0] || !n[1]) return 0;
    if (BEAT_WHO(beat)) {
        s16 l = lo[0] < lo[1] ? lo[0] : lo[1], h = hi[0] > hi[1] ? hi[0] : hi[1],
            t = top[0] < top[1] ? top[0] : top[1], u = bot[0] > bot[1] ? bot[0] : bot[1];
        if (h - l <= F2F_NEAR_W && u - t <= F2F_NEAR_H) {
            W->f2f_to[2] = f2f_clamp(((l + h) >> 1) - RT_W / 2, (s16)(SC_W - RT_W));
            W->f2f_to[3] = f2f_clamp(((t + u) >> 1) - UNIT_SH / 2 - band, (s16)(SC_H - RT_H));
            return 0;
        }
    }
    for (c = 0; c < 2; c++) {
        cx[c] = (s16)((lo[c] + hi[c]) >> 1); cy[c] = (s16)(((top[c] + bot[c]) >> 1) - UNIT_SH / 2);
        if (F2F_BIG(c) && c == who) { cx[c] = sx; cy[c] = (s16)(sy - UNIT_SH / 2); }
    }
    left = cx[1] < cx[0];                // the camp further left in the scene on the left
    for (c = 0; c < 2; c++)              // a wide camp nobody of which speaks stays where it is
        if (W->f2f_on && F2F_BIG(c) && c != who) {
            u8 h = c == left ? 0 : 2;
            cx[c] = W->f2f_to[h] + (h ? 112 : 32); cy[c] = W->f2f_to[h + 1] + band;
        }
    // x on a word column: a settled split copies without rotating (62k a frame at Orbonne's
    // gate with the glides, ~180k at its columns 14 and 8, ti3ds-pc); the camp ±8 px off centre
    W->f2f_to[0] = f2f_clamp((cx[left] - 32) & ~15, (s16)(SC_W - RT_W));
    W->f2f_to[1] = f2f_clamp(cy[left] - band, (s16)(SC_H - RT_H));
    W->f2f_to[2] = f2f_clamp((cx[!left] - 112) & ~15, (s16)(SC_W - RT_W));
    W->f2f_to[3] = f2f_clamp(cy[!left] - band, (s16)(SC_H - RT_H));
    return 1;
}

// A cue's line begins, or a line whose speaker is told: he turns to the one who spoke before, and
// the camera's aim is on him (f2f_to[2..3]; the beats glide there). The speakers' own faces in the
// battle are kept in st.open_next (no fade in a cue), two bits each, the lowest slot last in, for
// map_resume.
static void cue_line(u8 begin)
{
    const u8 *b = opening_story + RD16(opening_story + 2, st.open_beat);
    u8 i, who = BEAT_WHO(b), last = 0;
    if (begin) {
        u16 told = RD16(map_seq(st.open_stage), 3);
        st.open_next = 0;
        for (i = NUNIT; i--;) if (told >> i & 1) st.open_next = (u8)(st.open_next << 2 | st.unit[i].face);
    } else if (st.open_beat) {                          // (the box moved on the first line: no one yet)
        const u8 *p = opening_story + RD16(opening_story + 2, st.open_beat - 1);
        if (p[0] == b[0]) last = BEAT_WHO(p);
    }
    W->f2f_beat = st.open_beat;
    if (!W->f2f_on) map_look(who ? who - 1 : map_seq(st.open_stage)[5], &W->f2f_to[2], &W->f2f_to[3]);
    if (who && last && last != who) {
        Unit *u = &st.unit[who - 1], *v = &st.unit[last - 1];
        s16 dx = v->x - u->x, dz = v->z - u->z;
        if (abs(dx) > abs(dz)) u->face = dx > 0 ? 0 : 1; else u->face = dz > 0 ? 2 : 3;
    }
}

static void f2f_due(void)
{
    u8 how = W->f2f_on, begin = how & F2F_BEGIN,
        told = BEAT_WHO(opening_story + RD16(opening_story + 2, st.open_beat));
    W->f2f_on = how & 1;
    if (how & F2F_CUE || told) cue_line(how & F2F_CUE ? begin : 0);
    if (how & F2F_CUE && !(told && map_seq(st.open_stage)[2] & MS_FACE)) return;   // one camera, on him
    if (!begin) { if (f2f_aim()) f2f_glide(); return; }
    if (!f2f_aim()) W->f2f_on = 0;
    else if (!W->f2f_on) {               // from the scene's camera
        W->f2f[0] = W->f2f[2] = f2f_clamp(st.camx, (s16)(SC_W - RT_W));
        W->f2f[1] = W->f2f[3] = f2f_clamp(st.camy, (s16)(SC_H - RT_H));
        W->f2f_on = 1;
    }
}

static void map_choice_draw(void)
{
    const char *t = (const char *)opening_story + RD16(opening_story + 2, st.open_beat + 1) + 4;
    const char *labels[2];
    static const ChoiceLayout menu = { 0, 4, 64, 27, 3, CHOICE_TAB, 3, 1, 0, 6, 10, 6, 152, -16, 7 };
    ChoiceLayout p;                             // (story_choice_draw.inc's; copied by hand: an image has no memcpy)
    u8 i, w;
    for (i = 0; i < sizeof p; i++) ((u8 *)&p)[i] = ((const u8 *)&menu)[i];
    while (*t++) ;                              // the speaker
    for (i = 0; i < 2; i++) {
        labels[i] = t; w = (u8)(ui_width(t) + 10);
        if (w > p.width) p.width = w;
        while (*t++) ;
    }
    p.x = 156 - p.width;
    choice_frame(&p, "Choice"); choice_list(&p, labels, 2, (u8)(st.open_seen - 1), C_BLACK, C_BLACK, W->frz_n);
}

static void map_prompt_draw(void)               // over the whole frame, the fade included
{
    if (st.quit) scene_skip_draw(st.quit, W->frz_n);
    else map_choice_draw();
}
#endif
