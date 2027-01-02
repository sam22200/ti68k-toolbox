// The map beats' rare parts (mapbeats.inc), an image of their own with modules (MOD_STAGE): the
// framing of the face to face, once a line, and who comes in. What is drawn over the whole frame is map_prompt.inc.
// The helpers above the image's own part are the beats' and map_prompt.inc's too.
#ifndef FFT_MAPCOLD_INC
#define FFT_MAPCOLD_INC
#include "map_cue.inc"
static const u8 *map_seq(u8 stage)              // the sequence shown as stage (RT_NULL: none)
{
    const u8 *s = MAP_SCRIPT + 2;
    u8 n = MAP_SCRIPT[1];
    if (!HAS_MAP_SCRIPT) return RT_NULL;
    for (; n; n--, s += 8) if (s[0] == stage) return s;
    return RT_NULL;
}

// A line before a battle is staged as the source's (tools/event_staging.py), behind its text: the view it is said
// from | 4 * n, then n who turn as it begins (slot << 2 | the way). RT_NULL: the sequence's own view and ways.
static const u8 *line_staged(const u8 *s)
{
    const u8 *b = opening_story + RD16(opening_story + 2, st.open_beat) + 4;
    if (!MS_ON(s)) return RT_NULL;
    while (*b++) ;
    while (*b++) ;
    return b;
}
// Behind them, who comes in before that line (the original: a door opens, they walk out of it): a count, then a slot
// and the door's tile each, in their order; IN_HERE: he is simply there from then on, IN_PARTY: he and every slot
// after his, the player's people. Until then they are nowhere: their x has IN_LATER.
#define IN_LATER 128
#define IN_HERE 255
#define IN_PARTY 254
// The camera on its way to an MS_ON sequence's unit, both ways at once, slowing at the end; 1: there.
#define PAN_MAX 6
static u8 map_there(void) { return st.camx == W->f2f_to[2] && st.camy == W->f2f_to[3]; }
static void map_pan(void)
{
    s16 dx = (s16)(W->f2f_to[2] - st.camx), dy = (s16)(W->f2f_to[3] - st.camy), m = abs(dx), v;
    if (abs(dy) > m) m = abs(dy);
    if (!m) return;
    v = (s16)((m >> 2) + 1);
    if (v > PAN_MAX) v = PAN_MAX;
    st.camx += (s16)(dx * v / m); st.camy += (s16)(dy * v / m);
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
#define F2F_RESUME 4                      // a cue is over: map_resume
#define F2F_AFTER 8                       // after the battle: opening_after first
#define F2F_TURN 0x10                    // MS_TURNS: the next unit turns to the one who will talk
// MS_SKY: a battle's first sequence comes down from the sky before its first line, where the source's
// camera does (tools/sky_openings.py). st.quit is SKY_FALL until it lands (no skip menu then: a key
// lands at once); W->f2f_to is where it lands, W->f2f[1] the rows of sky past copy_view's own
// (sky_slide.inc) and W->f2f[2] its column, until the screen splits.
#define SKY_FALL 254
#define SKY_TOP (RT_H - 1)
#define COME_IN 253                     // st.quit too, as SKY_FALL: someone comes in, no line yet (come_in)
// The camera that shows a unit (MS_LOOK) above the dialogue box or under it.
static void map_look(u8 i, s16 *x, s16 *y)
{
    Feet f = unit_feet(st.rot, i);
    *x = f2f_clamp(f.x - RT_W / 2, (s16)(SC_W - RT_W));
    *y = f2f_clamp(f.y - (st.open_top ? 80 : 45), (s16)(SC_H - RT_H));
}
// A still body's frame: a pose of the walk has five a facing, the others one (units.h).
static u16 __attribute__((noinline)) still_frame(u8 gfx,u8 pose,u8 dir)
{
    if(dir&1)pose+=pose<P_HIT?5:1;
    if(dir&2)pose+=22;
    return (u16)(gfx*44+pose);
}
// The scenery above the view's window, over the white (tools/sky_art.py): Orbonne's tower.
static const u8 *sky_sprite(void)
{
    const u8 *s = MAP_SCRIPT + 2;
    return SKY_ART(s) ? s + 12 * MAP_SCRIPT[1] : RT_NULL;     // (behind MS_MORE's)
}
#if MOD_CORE || MOD_PART(MOD_STAGE)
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
static void unit_faces_tile(u8 i, u8 x, u8 z)
{
    Unit *u = &st.unit[i];
    s16 dx = x - u->x, dz = z - u->z;
    if (abs(dx) > abs(dz)) u->face = dx > 0 ? 0 : 1; else u->face = dz > 0 ? 2 : 3;
}
static void unit_faces(u8 i, u8 to) { unit_faces_tile(i, st.unit[to].x, st.unit[to].z); }

static void cue_line(u8 begin)
{
    const u8 *b = opening_story + RD16(opening_story + 2, st.open_beat);
    const u8 *way = line_staged(map_seq(st.open_stage));
    u8 i, who = BEAT_WHO(b), last = 0;
    if (begin) {
        u16 told = RD16(map_seq(st.open_stage), 3);
        st.open_next = 0;
        for (i = NUNIT; i--;) if (told >> i & 1) st.open_next = (u8)(st.open_next << 2 | st.unit[i].face);
    } else last = f2f_last();                           // (the box moved on the first line: no one yet)
    W->f2f_beat = st.open_beat;
    if (!W->f2f_on) {
        Unit *u = &st.unit[who ? who - 1 : map_seq(st.open_stage)[5]];
        u8 x = u->x;
        u->x &= (u8)~IN_LATER;                          // (who is about to come in: where they go)
        map_look((u8)(u - st.unit), &W->f2f_to[2], &W->f2f_to[3]);
        u->x = x;
    }
    if (way) for (i = (u8)(*way >> 2); i; i--) st.unit[way[i] >> 2].face = way[i] & 3;
    else if (who && last && last != who) unit_faces(who - 1, last - 1);
}

// The view that shows the most of a sequence's speakers, the current one unless another shows more
// (the user, 2026-12-31: never behind a building); before a battle, a line's: the source's own, unless it hides
// here who it is on (the user, 2027-01-01). They stand where the fight left them, so it is asked
// here, of the map's MOVE_SEEN table (campaign/water_dump.c: a nibble a tile, the views its ground shows in).
static u8 line_on(const u8 *s)          // the slot this line's camera is on
{
    u8 who = BEAT_WHO(opening_story + RD16(opening_story + 2, st.open_beat));
    return who ? (u8)(who - 1) : s[5];
}
static u8 map_view(const u8 *s)
{
    const u8 *t = cdesc + CD(MOVE_SEEN), *way = line_staged(s);
    u16 who = RD16(s, 3) & WHO_SLOTS;
    u8 n[4] = { 0, 0, 0, 0 }, i, q, r, best = way ? *way & 3 : s[2] & (MS_CUE | MS_AFTER) ? st.rot : s[3] & 3;
    if (way) who = (u16)(1U << line_on(s));
    else if (!who && s[2] & (MS_CUE | MS_AFTER)) who = (u16)(1U << s[5]);   // one speaker: the camera's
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
// The sequence's first line framed before the fall: straight above it, or between its two halves; over the
// tower first when the map has one.
static void map_rise(const u8 *s, u8 told)
{
    s16 *to = W->f2f_to;
    u8 split = 0;
    W->f2f_on = 0;
    if (told || line_staged(s)) cue_line(0);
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
// after the battle, the chapter's own state (the charges waiting) put back
static void opening_after(void)
{
    memset(st.pending,0,sizeof st.pending);
    if(flow_bank) {
        u8 i,saved=W->actor_budget;
        const u8 *q=map_seq(st.open_stage);
        const u8 *b=opening_story+RD16(opening_story+2,st.open_beat),*a=b+4;
        u16 up=RD16(MS_MORE(q),0);          // those the script raises
        st.scene_hide=0;W->actor_budget=255;
        for(i=0;i<NUNIT;i++) {
            Unit *u=&st.unit[i];u8 dir;
            if(up>>i&1&&!u->hp&&!DC_OBJ(u->dc))u->hp=1;
            if(u->x>=MAP_W||unit_monster(u))continue;    // (a monster has no human frame)
            dir=unit_direction(st.rot,i);
            actor_frame(still_frame(u->gfx,!u->hp?P_KO:CROUCHED(u)?P_KNEEL:2,dir),i);
        }
        // The script and surviving battle actors share the LRU frame bank, but
        // not their roles. Warm both while entering the scene, before fade-in.
        for(i=0;i<(b[1]&15);i++,a+=8)actor_frame(RD16(a+6,0),a[0]>>4);
        W->actor_budget=saved;
    }
}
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

// The camera of a dialogue's turn, step by step: straight over the field from where it is to who will talk (the turn's
// pivot), x and y away on the screen, while the field turns. So what is left of the way turns with it: a quarter later
// (x, y) is (2y, -x / 2), the field being seen at half its height.
#define TURN_NEAR 32                     // rows of the field hide behind its edge when a turn starts farther than that: a blank screen
static void turn_path(s16 x, s16 y)
{
    static const u8 co[TURN_FRAMES + 2] = { 255, 237, 181, 98, 0 };     // a quarter of a quarter each
    s16 qx = (s16)(2 * y), qy = (s16)-(x >> 1), *to = TURN_PATH;
    u8 k;
    if (st.turn < 0) { qx = (s16)-qx; qy = (s16)-qy; }
    for (k = 1; k <= TURN_FRAMES + 1; k++) {
        u8 i = (u8)(st.turn == 2 ? 2 * k : k), left = (u8)(TURN_FRAMES + 1 - k);
        s16 c = i > 4 ? (s16)-co[8 - i] : co[i], n = co[i > 4 ? i - 4 : 4 - i];
        s16 px = (s16)((muls16(x, c) + muls16(qx, n)) >> 8), py = (s16)((muls16(y, c) + muls16(qy, n)) >> 8);
        px = (s16)(W->f2f_to[2] - ((px * left) >> 2)); py = (s16)(W->f2f_to[3] - ((py * left) >> 2));
        if (k == 1) { st.camx = px; st.camy = py; } else { *to++ = px; *to++ = py; }
    }
}

// Who comes in before line k or one after it is hidden from now on: they wait behind the door.
static const u8 *line_arrivals(u16 k, const u8 *s)
{
    u16 was = st.open_beat;
    const u8 *w;
    st.open_beat = k; w = line_staged(s); st.open_beat = was;
    return w + 1 + (*w >> 2);
}
static void hide_later(void)
{
    const u8 *end = MAP_SCRIPT + 2 + 8 * MAP_SCRIPT[1];
    u16 k;
    for (k = st.open_beat; k < OPENING_BEATS; k++) {
        const u8 *s = MAP_SCRIPT + 2, *a;
        u8 n;
        while (s < end && s[1] != opening_story[RD16(opening_story + 2, k)]) s += 8;    // (by the line's event)
        if (s >= end || !MS_ON(s)) continue;
        a = line_arrivals(k, s);
        for (n = *a++; n; n--, a += 2) {
            u8 i = *a;
            do if (st.unit[i].x < MAP_W) st.unit[i].x |= IN_LATER; while (a[1] == IN_PARTY && ++i < NUNIT);
        }
    }
}
// They come in one after the other, once the camera is on the door: each on its tile, then straight to their place at
// the scenes' slow walk (16 frames a tile; who stays on it steps out on the spot). The battle's own walk draws them:
// M_WALK, steps of CLIMB_FRAMES without a hop. 1: they are all there (a key: at once).
#define CAME_FACE st.path[PATH_MAX - 1]  // the way they face in the battle
static u8 come_in(void)
{
    const u8 *a = line_arrivals(st.open_beat, map_seq(st.open_stage));
    u8 n, now = input_pressed(K_A | K_ENTER) != 0;
    st.tick++;
    if (now) { st.camx = W->f2f_to[2]; st.camy = W->f2f_to[3]; }
    if (!map_there()) { map_pan(); return 0; }
    if (st.mode == M_WALK) {
        if (!now && (st.tick & 1 || ++st.walk_t < CLIMB_FRAMES)) return 0;
        st.walk_t = 0;
        if (!now && ++st.path_i + 1 < st.path_n) return 0;
        st.mode = M_BROWSE; st.unit[st.sel].face = CAME_FACE;
    }
    for (n = *a++; n; n--, a += 2) {
        Unit *u = &st.unit[*a];
        u8 c = a[1], to = UNIT_CELL(u), way;
        s8 d;
        if (!(u->x & IN_LATER)) continue;
        if (c == IN_PARTY) { u8 i = *a; for (; i < NUNIT; i++) if (st.unit[i].x < IN_LATER + MAP_W) st.unit[i].x &= (u8)~IN_LATER; }
        u->x &= (u8)~IN_LATER;
        if (now || c >= IN_PARTY) continue;
        st.sel = *a; CAME_FACE = u->face;
        if (TILE_X[c] == u->x) { d = c < to ? (s8)MAP_W : (s8)-MAP_W; way = c < to ? 2 : 3; }
        else { d = c < to ? 1 : -1; way = c < to ? 0 : 1; }
        st.path_n = 0;
        if (c == to) way = u->face;
        u->face = way;
        for (;; c = (u8)(c + d)) { W->path_step[st.path_n] = 1 << 6; st.path[st.path_n++] = c; if (c == to) break; }
        st.path_i = st.walk_t = 0; st.mode = M_WALK;
        return 0;
    }
    return 1;
}

static void f2f_due(void)
{
    u8 how = W->f2f_on, begin = how & F2F_BEGIN,
        told = BEAT_WHO(opening_story + RD16(opening_story + 2, st.open_beat));
    if (st.quit == SKY_FALL) {
        if (map_fall()) { st.quit = 0; W->f2f_on &= 1; W->f2f_beat = st.open_beat; }
        return;
    }
    if (st.quit == COME_IN) { if (come_in()) { st.quit = 0; W->f2f_on = 0; } return; }
    if (begin && line_staged(map_seq(st.open_stage))) hide_later();
    if (how & F2F_RESUME) { map_resume(); return; }
    if (how & F2F_AFTER) {               // (who stands there, before the framing looks at them)
        opening_after();
        W->f2f_on = how &= (u8)~F2F_AFTER;
        if (!(how & F2F_BEGIN)) { W->f2f_on = 0; return; }
    }
    if (how & F2F_TURN) {
        const u8 *s = map_seq(st.open_stage), *m = MS_MORE(s);
        u8 i = (u8)(st.open_clock - TURNS_AT);
        if (ALL_FACE(s)) st.unit[i].face = (u8)(ALL_FACE(s) - 1);
        else if (st.unit[i].hp && (!CROUCHED(&st.unit[i]) || RD16(m, 0) >> i & 1)) {   // (the crouched keep their way, but those raised)
            if (m[3] != 255) unit_faces_tile(i, m[2], m[3]);
            else if (i != m[2]) unit_faces(i, m[2]);
        }
        W->f2f_on = how & 1;
        return;
    }
    if (begin || line_staged(map_seq(st.open_stage))) {
        const u8 *s = map_seq(st.open_stage);
        u8 v = (u8)((map_view(s) - st.rot) & 3);
        if (how & F2F_CUE) {             // a cue: the battle's own turn first (update), then asked again
            u8 down = (u8)(s[2] & (MS_CUE | MS_AFTER) ? 0 : RD16(MS_MORE(s), 0) >> 12);
            if (down) {                  // (the turn draws the battle's poses: on one knee, its own test)
                Unit *u = &st.unit[down - 1];
                if (v) u->max_hp |= 0x8000U; else u->max_hp &= 0x7FFF;
            }
            if (v) {                     // it turns around who it is going to, and goes there at the same time (fft.c)
                s16 x = 0, y = 0;
                W->f2f_to[2] = st.camx; W->f2f_to[3] = st.camy;
                if (line_staged(s)) {
                    const u8 *a = line_arrivals(st.open_beat, s);
                    u8 to = line_on(s), rot = st.rot, n, i;
                    Feet was, f;
                    for (n = *a++; n; n--, a += 2) if (a[1] >= IN_PARTY) {  // there from now on, before the camera comes (it looks at them)
                        i = *a;
                        do if (st.unit[i].x < IN_LATER + MAP_W) st.unit[i].x &= (u8)~IN_LATER; while (a[1] == IN_PARTY && ++i < NUNIT);
                    }
                    was = unit_feet(rot, to);
                    st.cx = st.unit[to].x; st.cz = st.unit[to].z;
                    st.rot = (u8)((rot + v) & 3);               // where they will be on the screen once it is over
                    map_look(to, &W->f2f_to[2], &W->f2f_to[3]); f = unit_feet(st.rot, to);
                    W->f2f_to[2] += (s16)(was.x - f.x); W->f2f_to[3] += (s16)(was.y - f.y);
                    st.rot = rot;
                    x = (s16)(W->f2f_to[2] - st.camx); y = (s16)(W->f2f_to[3] - st.camy);
                    if (abs(x) > TURN_NEAR || abs(y) > TURN_NEAR / 2) {     // far: over the field first, the view as it is
                        s16 tx = W->f2f_to[2], ty = W->f2f_to[3], was_x = st.camx, was_y = st.camy;
                        W->f2f_to[2] = f2f_clamp(tx, (s16)(SC_W - RT_W)); W->f2f_to[3] = f2f_clamp(ty, (s16)(SC_H - RT_H));
                        map_pan();
                        if (input_pressed(K_A | K_ENTER)) { st.camx = W->f2f_to[2]; st.camy = W->f2f_to[3]; }
                        if (st.camx != was_x || st.camy != was_y) return;   // (asked again next frame: the beat is not framed)
                        W->f2f_to[2] = tx; W->f2f_to[3] = ty;
                    }
                }
                st.turn = v == 3 ? -1 : (s8)v; st.turn_t = 0;
                turn_path(x, y);
                return;
            }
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
    if (how & F2F_CUE && !(told && map_seq(st.open_stage)[2] & MS_FACE)) {         // one camera, on him
        const u8 *s = map_seq(st.open_stage), *a = line_staged(s) ? line_arrivals(st.open_beat, s) : RT_NULL;
        if (a && *a && st.unit[a[1]].x & IN_LATER) { st.quit = COME_IN; W->f2f_on = F2F_DUE | F2F_CUE; }
        return;
    }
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
#endif
#endif
