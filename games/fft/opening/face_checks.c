// Face to face (campaign/FACE_TO_FACE.md, mapbeats.inc MS_FACE) on Orbonne's gate, forced on
// its sequence: each half is exactly the scene the ordinary renderer draws at that half's
// camera, cut at the line; each camp is centred in the band the box leaves; a wide camp
// follows its speaker; the box goes to the top and back with DLG_TOP_KEY.
static short f2f_wide = 52;
#define F2F_WIDE f2f_wide
#include "opening.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
static u8 px(const u8 *p, s16 x, s16 y) { return p[y * RT_PBYTES + (x >> 3)] >> (7 - (x & 7)) & 1; }
static s16 lx(s16 y) { return 87 - 14 * y / 99; }
static u8 shot[2][RT_PBYTES * RT_H];
static void camp(u8 enemy, s16 *cx, s16 *cy)   // a camp's feet box centre (the body's middle)
{
    s16 lo = 32767, hi = -32767, top = 32767, bot = -32767;u8 i;
    for (i = 0; i < NUNIT; i++) if (st.unit[i].hp && (st.unit[i].team == TEAM_ENEMY) == enemy) {
        Feet f = unit_feet(st.rot, i);
        if (f.x < lo) lo = f.x;
        if (f.x > hi) hi = f.x;
        if (f.y < top) top = f.y;
        if (f.y > bot) bot = f.y;
    }
    *cx = (lo + hi) >> 1; *cy = ((top + bot) >> 1) - UNIT_SH / 2;
}
static void settle(void) { unsigned i; for (i = 0; i < 40; i++) assert(sw_step(0)); }
static void plain(s16 x, s16 y)          // the ordinary renderer at one camera, no split
{
    u8 on = W->f2f_on; s16 kx = st.camx, ky = st.camy;
    W->f2f_on = 0; st.camx = x; st.camy = y; map_render();
    st.camx = kx; st.camy = ky; W->f2f_on = on;
}
static FILE *film;                       // FACE_FILM=F: every frame's planes (light, dark rows)
static void filmed(unsigned n, u32 k)
{
    unsigned i;
    for (i = 0; i < n; i++) {
        assert(sw_step(i ? 0 : k));
        if (film) { fwrite(rt_light, RT_PBYTES, RT_H, film); fwrite(rt_dark, RT_PBYTES, RT_H, film); }
    }
}
int main(void)
{
    s16 ax, ay, ex, ey, y, x;u8 p;unsigned diff;
    if (access("ffoa.bin", R_OK)) assert(!chdir("data"));
    sw_init(0);
    ((u8 *)map_seq(3))[2] |= MS_FACE;     // the gate's sequence face to face
    map_stage(3); assert(W->f2f_on);
    settle();
    for (p = 0; p < 4; p++) assert(W->f2f[p] == W->f2f_to[p]);   // glided home
    camp(0, &ax, &ay); camp(1, &ex, &ey);
    assert(ax < ex);                      // the allies left, the Goltana knights right
    assert(W->f2f[0] == ((ax - 32) & ~15) && W->f2f[1] == ay - 27);   // x on word columns
    assert(W->f2f[2] == ((ex - 112) & ~15) && W->f2f[3] == ey - 27);
    // the split frame against the two plain ones, above the box (rows 0..50)
    map_render(); memcpy(shot[0], rt_light, sizeof shot[0]); memcpy(shot[1], rt_dark, sizeof shot[1]);
    for (y = 0; y < 51; y++) for (p = 0; p < 2; p++) {
        assert(px(shot[p], lx(y), y) == 1 && px(shot[p], lx(y) - 1, y) == 0 && px(shot[p], lx(y) + 1, y) == 0);
    }
    plain(W->f2f[0], W->f2f[1]); diff = 0;
    for (y = 0; y < 51; y++) for (x = 0; x < lx(y) - 1; x++)
        diff += px(shot[0], x, y) != px(rt_light, x, y) || px(shot[1], x, y) != px(rt_dark, x, y);
    assert(!diff);
    plain(W->f2f[2], W->f2f[3]); diff = 0;
    for (y = 0; y < 51; y++) for (x = lx(y) + 2; x < RT_W; x++)
        diff += px(shot[0], x, y) != px(rt_light, x, y) || px(shot[1], x, y) != px(rt_dark, x, y);
    assert(!diff);
    // the box at the top: the camps lower in their halves, the box drawn up there
    rt_prev = 0; assert(sw_step(DLG_TOP_KEY)); assert(st.open_top); settle();
    assert(W->f2f[1] == (ay - 72 < 0 ? 0 : ay - 72) && W->f2f[3] == (ey - 72 < 0 ? 0 : ey - 72));
    { unsigned dark = 0; for (y = 5; y < 25; y++) for (x = 60; x < 140; x++) dark += px(rt_dark, x, y);
      assert(dark > 1000); }
    {   // the name tab under the box: a white frame row at the box's bottom and the tab's
        s16 h = W->dialog_h, bx = DLG_FACE_W + 2 + ((RT_W - DLG_FACE_W - 2 - W->dialog_w) >> 1);
        assert(!px(rt_light, bx + 2, h - 1) && !px(rt_dark, bx + 2, h - 1));
        assert(!px(rt_light, bx + 2, h + 9) && !px(rt_dark, bx + 2, h + 9));
        assert(px(rt_light, bx + 2, h + 4) && px(rt_dark, bx + 2, h + 4));   // the tab's black inside
    }
    assert(sw_step(DLG_TOP_KEY) && !st.open_top); settle();
    // a camp wider than a half follows its speaker and stays on them while the other camp
    // speaks: the threshold lowered under both camps' widths (allies 36 px, knights 48 px)
    f2f_wide = 30; map_stage(3); settle();
    { Feet ag = unit_feet(st.rot, 1), gaf = unit_feet(st.rot, 2); u8 b;
      assert(!strcmp(opening_speaker(), "Agrias"));
      assert(W->f2f[0] == ((ag.x - 32) & ~15) && W->f2f[1] == ag.y - UNIT_SH / 2 - 27);
      assert(W->f2f[2] == ((ex - 112) & ~15));   // nobody of the knights' camp spoke yet: its centre
      for (b = st.open_beat; st.open_beat == b; ) { rt_prev = 0; assert(sw_step(K_ENTER)); assert(sw_step(0)); }
      assert(!strcmp(opening_speaker(), "Goltana Knight")); settle();
      assert(W->f2f[0] == ((ag.x - 32) & ~15));   // the allies stay on Agrias
      for (b = st.open_beat; st.open_beat == b; ) { rt_prev = 0; assert(sw_step(K_ENTER)); assert(sw_step(0)); }
      assert(!strcmp(opening_speaker(), "Gafgarion")); settle();
      assert(W->f2f[0] == ((gaf.x - 32) & ~15) && W->f2f[1] == gaf.y - UNIT_SH / 2 - 27);
    }
    f2f_wide = 52;
    if (getenv("FACE_FILM")) {            // the review film: the gate's lines, then the box up
        u8 k;
        assert((film = fopen(getenv("FACE_FILM"), "wb")) != 0);
        ((u8 *)map_seq(3))[2] &= (u8)~MS_FACE;
        sw_init(0); filmed(40, 0);         // today's single camera, fading in
        ((u8 *)map_seq(3))[2] |= MS_FACE; ((u8 *)map_seq(6))[2] |= MS_FACE;
        map_stage(3); filmed(90, 0);       // the halves glide apart, Agrias types
        for (k = 0; k < 5; k++) filmed(70, K_ENTER);
        filmed(60, DLG_TOP_KEY); filmed(60, K_ENTER); filmed(70, DLG_TOP_KEY);
        ((u8 *)map_seq(6))[2] &= (u8)~MS_FACE;
        fclose(film); film = 0;
    }
    // the next sequence has no MS_FACE: the ordinary single camera again
    ((u8 *)map_seq(6))[2] &= (u8)~MS_FACE; map_stage(6); assert(!W->f2f_on);
    printf("Face to face: halves = plain renders at their cameras, line, centring, box top/bottom passed\n");
    return 0;
}
