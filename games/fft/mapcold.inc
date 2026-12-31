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
#define F2F_TURN 0x10                    // MS_TURNS: the next unit turns to the one who will talk
// MS_SKY: a battle's first sequence comes down from the sky before its first line, where the source's
// camera does (tools/sky_openings.py). st.quit is SKY_FALL until it lands (no skip menu then: a key
// lands at once); W->f2f_to is where it lands, W->f2f[1] the rows of sky past copy_view's own
// (sky_slide.inc) and W->f2f[2] its column, until the screen splits.
#define SKY_FALL 254
#define SKY_TOP (RT_H - 1)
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
#include "sky_slide.inc"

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
// Such a line is framed on two people: its speaker and the one he answers (f2f_pair). Both on the
// screen above the box: one still camera between them; else the split (the user, 2026-12-31: a split
// only when the speakers are not on the screen together). Decided at each line, so a sequence can open
// the split on one line and close it on the next.
#define BEAT_WHO(b) ((b)[1] >> 4)
#define F2F_NEAR_W 136                   // both on the screen above a box of two rows (70 free, a body
#define F2F_NEAR_H 44                    // UNIT_SH): a longer box covers the lower one while it is read
// The rows the sequence's longest box leaves free (opening_layout: 7 a row, six at most, its name above),
// from a line's length: 34 letters a row beside a portrait, never fewer.
static u8 f2f_room(void)
{
    const u8 *at = opening_story + 2 + 2 * st.open_beat, *b = opening_story + RD16(at, 0);
    u8 stage = b[0], left = (u8)(RD16(opening_story, 0) - st.open_beat), k, rows = 0;
    for (k = st.open_beat; k && opening_story[RD16(at, -1)] == stage; k--) at -= 2, left++;
    for (; left; left--, at += 2) {
        u16 n = 0;
        b = opening_story + RD16(at, 0);
        if (b[0] != stage) break;
        for (b += 4; *b++; ) ;                      // (no body placed in a told beat: its speaker's name)
        for (k = 1; *b++; ) if (++n == 34) { n = 0; k++; }
        if (k > rows) rows = k;
    }
    return (u8)(84 - 7 * (rows > 6 ? 6 : rows));
}
// The two halves' cameras. x on a word column: a settled split copies without rotating (62k a frame at
// Orbonne's gate with the glides, ~180k at its columns 14 and 8, ti3ds-pc); the camp ±8 px off centre.
static void f2f_halves(s16 x0, s16 y0, s16 x1, s16 y1, s16 band)
{
    W->f2f_to[0] = f2f_clamp((x0 - 32) & ~15, (s16)(SC_W - RT_W));
    W->f2f_to[1] = f2f_clamp(y0 - band, (s16)(SC_H - RT_H));
    W->f2f_to[2] = f2f_clamp((x1 - 112) & ~15, (s16)(SC_W - RT_W));
    W->f2f_to[3] = f2f_clamp(y1 - band, (s16)(SC_H - RT_H));
}
// The speaker's slot before this line in its sequence, + 1 (0: none).
static u8 f2f_last(void)
{
    const u8 *at = opening_story + 2 + 2 * st.open_beat, *p;
    if (!st.open_beat) return 0;
    p = opening_story + RD16(at, -1);
    return (u8)(p[0] == opening_story[RD16(at, 0)] ? BEAT_WHO(p) : 0);
}
// A told line's cameras: its speaker and, among the sequence's speakers, the one he answers: across the
// field before a friend, the last who spoke, then the nearest. 1: the split; 0: one camera on both.
static u8 f2f_pair(u8 me)
{
    const u8 *s = map_seq(st.open_stage);
    u16 told = RD16(s, 3), best = 65535U;
    u8 i, last = f2f_last(), room;
    Feet a = unit_feet(st.rot, me), b = a;
    s16 w, h, x, y;
    for (i = 0; i < NUNIT; i++, told >>= 1) if (told & 1 && i != me && st.unit[i].dc != DC_GONE && st.unit[i].x < MAP_W) {
        Feet f = unit_feet(st.rot, i);
        u16 d = (u16)(abs(f.x - a.x) + abs(f.y - a.y));
        if (i + 1 != last) d += 1024;
        if ((st.unit[i].team == TEAM_ENEMY) == (st.unit[me].team == TEAM_ENEMY)) d += 4096;
        if (d < best) { best = d; b = f; }
    }
    W->f2f_beat = st.open_beat;
    w = (s16)abs(a.x - b.x); h = (s16)abs(a.y - b.y); room = f2f_room();
    if (w <= F2F_NEAR_W && h <= F2F_NEAR_H) {
        if (room < h + UNIT_SH) room = (u8)(h + UNIT_SH);
        x = (s16)((a.x + b.x) >> 1); y = (s16)(((a.y + b.y) >> 1) - UNIT_SH / 2);
        W->f2f_to[2] = f2f_clamp(x - RT_W / 2, (s16)(SC_W - RT_W));
        W->f2f_to[3] = f2f_clamp(y - (st.open_top ? RT_H - room / 2 : room / 2), (s16)(SC_H - RT_H));
        return 0;
    }
    if (h < 56) {                        // one above the other: the lower one not a second time at the box's edge
        Feet *f = (a.y < b.y) ^ st.open_top ? &a : &b;
        if (st.open_top) f->y += 56 - h; else f->y -= 56 - h;
    }
    if (b.x < a.x || (b.x == a.x && b.y < a.y)) { Feet f = a; a = b; b = f; }   // the one further left on the left
    f2f_halves(a.x, a.y - UNIT_SH / 2, b.x, b.y - UNIT_SH / 2, st.open_top ? 72 : 27);
    return 1;
}
static u8 f2f_aim(void)                  // this line's cameras into W->f2f_to; 0: one camp only, or near
{
    s16 lo[2] = { 32767, 32767 }, hi[2] = { -32767, -32767 }, top[2] = { 32767, 32767 },
        bot[2] = { -32767, -32767 }, cx[2], cy[2], sx = 0, sy = 0, band = st.open_top ? 72 : 27;
    u8 i, c, n[2] = { 0, 0 }, who = 2, left;
    const u8 *beat = opening_story + RD16(opening_story + 2, st.open_beat);
    const char *name = (const char *)(beat + 4 + (beat[1] & 15) * 8);   // its speaker's (or his slot told: BEAT_WHO)
    if (BEAT_WHO(beat)) return f2f_pair((u8)(BEAT_WHO(beat) - 1));
    for (i = 0; i < NUNIT; i++) if (st.unit[i].hp && st.unit[i].x < MAP_W) {
        Feet f = unit_feet(st.rot, i);
        const char *a = unit_name(i), *b = name;
        c = st.unit[i].team == TEAM_ENEMY; n[c]++;
        if (f.x < lo[c]) lo[c] = f.x;
        if (f.x > hi[c]) hi[c] = f.x;
        if (f.y < top[c]) top[c] = f.y;
        if (f.y > bot[c]) bot[c] = f.y;
        while (*a && *a == *b) a++, b++;
        if (*name && !*a && !*b) { who = c; sx = f.x; sy = f.y; }
    }
    W->f2f_beat = st.open_beat;
    if (!n[0] || !n[1]) return 0;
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
    f2f_halves(cx[left], cy[left], cx[!left], cy[!left], band);
    return 1;
}

// A cue's line begins, or a line whose speaker is told: he turns to the one who spoke before, and
// the camera's aim is on him (f2f_to[2..3]; the beats glide there). The speakers' own faces in the
// battle are kept in st.open_next (no fade in a cue), two bits each, the lowest slot last in, for
// map_resume.
static void unit_faces(u8 i, u8 to)
{
    Unit *u = &st.unit[i], *v = &st.unit[to];
    s16 dx = v->x - u->x, dz = v->z - u->z;
    if (abs(dx) > abs(dz)) u->face = dx > 0 ? 0 : 1; else u->face = dz > 0 ? 2 : 3;
}

static void cue_line(u8 begin)
{
    const u8 *b = opening_story + RD16(opening_story + 2, st.open_beat);
    u8 i, who = BEAT_WHO(b), last = 0;
    if (begin) {
        u16 told = RD16(map_seq(st.open_stage), 3);
        st.open_next = 0;
        for (i = NUNIT; i--;) if (told >> i & 1) st.open_next = (u8)(st.open_next << 2 | st.unit[i].face);
    } else last = f2f_last();                           // (the box moved on the first line: no one yet)
    W->f2f_beat = st.open_beat;
    if (!W->f2f_on) map_look(who ? who - 1 : map_seq(st.open_stage)[5], &W->f2f_to[2], &W->f2f_to[3]);
    if (who && last && last != who) unit_faces(who - 1, last - 1);
}

// The view that shows the most of a sequence's speakers, the current one unless another shows more
// (the user, 2026-12-31: never behind a building). They stand where the fight left them, so it is asked
// here, of the map's MOVE_SEEN table (ai_camera.inc: a nibble a tile, the views its ground shows in).
static u8 map_view(const u8 *s)
{
    const u8 *t = cdesc + CD(MOVE_SEEN);
    u16 who = RD16(s, 3) & WHO_SLOTS;
    u8 n[4] = { 0, 0, 0, 0 }, i, q, r, best = st.rot;
    if (!who && s[2] & (MS_CUE | MS_AFTER)) who = (u16)(1U << s[5]);   // one speaker: the camera's
    if (t == cdesc || !(s[2] & (MS_LOOK | MS_CUE))) return best;
    for (i = 0; i < NUNIT; i++, who >>= 1) if (who & 1 && st.unit[i].x < MAP_W) {
        u16 c = UNIT_CELL(&st.unit[i]);
        r = t[c >> 1];
        if (c & 1) r >>= 4;
        for (q = 0; q < 4; q++, r >>= 1) n[q] += r & 1;
    }
    for (r = 1; r < 4; r++) {                    // quarter turns first
        q = (u8)((st.rot + (r ^ r >> 1)) & 3);
        if (views[q] && n[q] > n[best]) best = q;
    }
    return best;
}
// Down from the sky to the first line's own framing, in one move (the user, 2026-12-31: no stop on the field, then
// a rush to the speaker): five rows a frame, slowing over the last twenty. W->f2f[0]: that line is split -- the
// screen opens SKY_OPEN rows higher, and its halves go on to their places at the same pace. 1: landed.
#define SKY_OPEN 20
static s16 fall_pace(s16 d)              // from a distance, signed
{
    s16 v = (s16)((abs(d) >> 2) + 1);
    if (v > 5) v = 5;
    return d < 0 ? (s16)-v : d ? v : 0;
}
static u8 map_fall(void)
{
    s16 *at = W->f2f, *to = W->f2f_to, goal = to[3], v;
    u8 k, left = 0, now = input_pressed(K_A | K_ENTER | K_ESC | K_B) != 0;
    st.tick++;
    if (!(W->f2f_on & 1)) {
        u8 split = (u8)at[0];
        if (split && to[1] < goal) goal = to[1];
        v = (s16)(goal - st.camy + at[1]);
        if (v) st.camx += (s16)((at[2] - st.camx) * fall_pace(v) / v);      // both arrive together
        v = fall_pace(v);
        if (at[1] >= v) at[1] -= v;
        else { st.camy += (s16)(v - at[1]); at[1] = 0; }
        if (now || st.camy == goal) { st.camy = goal; st.camx = at[2]; at[1] = 0; }
        if (!split) return st.camy == goal;
        if (at[1] || st.camy < 0 || st.camy < goal - SKY_OPEN) return 0;
        at[0] = at[2] = st.camx; at[1] = at[3] = st.camy; W->f2f_on |= 1;
    } else for (k = 0; k < 4; k++) at[k] += fall_pace((s16)(to[k] - at[k]));
    for (k = 0; k < 4; k++) {
        if (now) at[k] = to[k];
        left |= at[k] != to[k];
    }
    return !left;
}
// The scenery above the view's window, over the white (tools/sky_art.py): Orbonne's tower.
static const u8 *sky_sprite(void)
{
    const u8 *s = MAP_SCRIPT + 2;
    return SKY_ART(s) ? s + 8 * MAP_SCRIPT[1] : RT_NULL;
}
// n words (n > 0) at pixel x of a row: from the screen's left side; past its right one, the plane's 80 hidden pixels.
static void sky_words(u8 *row, s16 x, const u8 *w, u8 n)
{
    s16 c = (s16)(x >> 4);
    u8 k = (u8)(16 - (x & 15));
    for (; c < -1; c++, w += 2) if (!--n) return;
    if (c < 0) {                                // half out: its right part alone
        if (k < 16) WR16(row, 0, (u16)(RD16(row, 0) | RD16(w, 0) << k));
        if (!--n) return;
        c = 0; w += 2;
    }
    row += 2 * c;
#ifdef __m68k__
    {
        register u8 *d asm("%a1") = row;
        register const u8 *p asm("%a0") = w;
        register u16 i asm("%d1") = (u16)(n - 1);
        register u16 by asm("%d2") = k;
        asm volatile("1: moveq #0,%%d0\n move.w (%0)+,%%d0\n lsl.l %3,%%d0\n or.l %%d0,(%1)\n addq.l #2,%1\n dbf %2,1b"
                     : "+a"(p), "+a"(d), "+d"(i) : "d"(by) : "d0", "cc", "memory");
    }
#else
    for (; n; n--, row += 2, w += 2) {
        u32 v = (u32)RD16(w, 0) << k;
        WR16(row, 0, (u16)(RD16(row, 0) | v >> 16)); WR16(row, 1, (u16)(RD16(row, 1) | v));
    }
#endif
}
static void sky_art(void)
{
    const u8 *p = sky_sprite();
    s16 y;
    u8 rows;
    if (!p) return;
    rows = p[0]; y = (s16)(W->f2f[1] - st.camy - rows);        // its first row on the screen
    for (p += 2; rows; rows--, y++) {
        u8 n = p[1];
        if (n && y >= 0 && y < RT_H) {
            u16 at = (u16)((u16)y * RT_PBYTES);
            s16 x = (s16)(16 * p[0] - st.camx);
            sky_words((u8 *)rt_light + at, x, p + 2, n); sky_words((u8 *)rt_dark + at, x, p + 2 + 2 * n, n);
        }
        p += 2 + 4 * n;
    }
}
// The sequence's first line framed before the fall: straight above it, or between its two halves; over the
// tower first when the map has one.
static void map_rise(const u8 *s, u8 told)
{
    s16 *to = W->f2f_to;
    u8 split = 0;
    W->f2f_on = 0;
    if (told) cue_line(0);
    if (s[2] & MS_FACE) split = f2f_aim();
    if (!told && !split) { to[2] = st.camx; to[3] = st.camy; }
    st.camx = W->f2f[2] = split ? (s16)((to[0] + to[2]) >> 1) : to[2]; st.camy = -SKY_TOP;
    W->f2f[0] = split; W->f2f[1] = 1;
    if (sky_sprite()) { W->f2f[1] += sky_sprite()[0]; st.camx = (s16)(2 * sky_sprite()[1]); }
#ifdef FFT_BAND_LZSA1
    if (RD16(views[st.rot], 2)) W->f2f[1] += VIEW_HEAD;   // what the view's window cuts above the scene
#endif
    st.quit = SKY_FALL; W->f2f_on = F2F_DUE | F2F_CUE;   // (asked again each frame: map_step)
}
static void f2f_due(void)
{
    u8 how = W->f2f_on, begin = how & F2F_BEGIN,
        told = BEAT_WHO(opening_story + RD16(opening_story + 2, st.open_beat));
    if (st.quit == SKY_FALL) {
        if (map_fall()) { st.quit = 0; W->f2f_on &= 1; W->f2f_beat = st.open_beat; }
        return;
    }
    if (how & F2F_TURN) {
        u8 i = (u8)(st.open_clock - TURNS_AT), to = map_seq(st.open_stage)[5];
        if (i != to && st.unit[i].hp) unit_faces(i, to);
        W->f2f_on = how & 1;
        return;
    }
    if (begin) {
        const u8 *s = map_seq(st.open_stage);
        u8 v = (u8)((map_view(s) - st.rot) & 3);
        if (how & F2F_CUE) {             // a cue: the battle's own turn first (update), then asked again
            if (v) { st.turn = v == 3 ? -1 : (s8)v; st.turn_t = 0; return; }
            W->bg_ok = 0;
        } else {
            if (v) {
                st.rot = (u8)((st.rot + v) & 3); scene_rot = vbuf_rot = 255;
                map_look(s[5], &st.camx, &st.camy);
            }
            if (SKY_SEQ(s)) { map_rise(s, told); return; }   // the view is chosen: up
            if (!(s[2] & MS_FACE)) { W->f2f_on = 0; return; }
        }
    }
    W->f2f_on = how & 1;
    if (how & F2F_CUE || told) cue_line(how & F2F_CUE ? begin : 0);
    if (how & F2F_CUE && !(told && map_seq(st.open_stage)[2] & MS_FACE)) return;   // one camera, on him
    if (!f2f_aim()) {
        if (told && W->f2f_on) {         // the halves close: from the one nearer to what comes
            u8 h = abs(W->f2f[0] - W->f2f_to[2]) + abs(W->f2f[1] - W->f2f_to[3]) <
                   abs(W->f2f[2] - W->f2f_to[2]) + abs(W->f2f[3] - W->f2f_to[3]) ? 0 : 2;
            st.camx = W->f2f[h]; st.camy = W->f2f[h + 1];
        }
        if (told || begin) W->f2f_on = 0;
    }
    else if (W->f2f_on) { if (!begin) f2f_glide(); }
    else if (told || begin) {            // from the scene's camera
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
    if (st.quit == SKY_FALL) {
        if (W->f2f_on & 1) return;
        if (W->f2f[1]) { sky_slide(rt_light, W->f2f[1]); sky_slide(rt_dark, W->f2f[1]); }
        sky_art();
    } else if (st.quit) scene_skip_draw(st.quit, W->frz_n);
    else map_choice_draw();
}
#endif
