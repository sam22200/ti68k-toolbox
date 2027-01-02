// ffs3, the Citadel of Igros (tools/igros_scene.py, WATERFALL.md): the WATER step's falls and
// glints, checked on the scene player's state -- the picture buffer and the screen planes.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "scene.c"
#include "../../../runtime/platform-sw/rt_sw.h"

static u8 base[6 * 20 * 100];           // the picture as unpacked (its light plane first), before any rope

// every fall byte holds its phase's rope; everything else in the light plane is the picture's
static void check_falls(void)
{
    const u8 *p = scene_water + 2, *light = p + 2 + 4 * RD16(p, 0);
    u16 n = RD16(p, 0), i, o;
    u8 seen[20 * 100] = { 0 };
    for (i = 0; i < n; i++, p += 4) {
        u8 m = p[4], k = p[5], ph = water_ph;
        o = RD16(p + 2, 0);
        k = (u8)(k >= ph ? k - ph : k + 112 - ph);
        assert((vbuf[o] & m) == (m & light[k]) && light[k] == light[k + 112]);
        assert((vbuf[o] & ~m) == (base[o] & ~m));
        seen[o] = 1;
    }
    for (o = 0; o < 20 * 100; o++) if (!seen[o]) assert(vbuf[o] == base[o]);
    assert(!memcmp(vbuf + 2000, base + 2000, sizeof base - 2000));   // the rest untouched
}

int main(void)
{
    unsigned i, phases = 0, glinted = 0;
    u8 last = 255;
    assert(!chdir("../opening/data"));   // the actor banks, as test_scene.c finds them
    sw_init(0);
    assert(!chdir("../../campaign/data"));
    sw_init(3);
    assert(set && scene_water && step_at(0)[0] == STEP_WATER && step_at(1)[0] == STEP_STORY);
    assert(st.step == 1 && st.open_stage == OPEN_CHAPEL && pic_stride == 20);
    assert(scene_water[0] == 1 && scene_water[1] == 4);   // ropes every 2 frames, glints every 16
    assert(RD16(scene_water + 2, 0) > 100);        // the three falls: 174 bytes at the review
    zx0_unpack(scene_assets + RD16(step_at(1), 1), base);
    for (i = 0; i < 240; i++) {
        assert(sw_step(0));
        check_falls();
        if (water_ph != last) { phases++; last = water_ph; }
        {   // this frame's glints: both pixels white on the screen
            const u8 *p = scene_water + 4 + 4 * RD16(scene_water + 2, 0) + 224;
            u8 ph = (u8)((st.tick >> 4) & 3), k;
            u16 n;
            for (k = 0; k < ph; k++) p += 2 + 2 * RD16(p, 0);
            n = RD16(p, 0); p += 2;
            assert(n == 64);
            while (n--) {
                u16 x = (u16)(p[0] << 1), o = (u16)(p[1] * RT_PBYTES + (x >> 3));
                u8 b = (u8)(0xC0 >> (x & 7));
                assert(!(((u8 *)rt_light)[o] & b) && !(((u8 *)rt_dark)[o] & b));
                glinted++; p += 2;
            }
        }
    }
    assert(phases >= 119 && phases <= 121);          // a new rope phase every 2 frames
    assert(glinted == 240 * 64);
    for (i = 0; i < 1100 && sw_step(0); i++) {}       // four 250-frame holds, then the fade
    assert(chapter_completed());
    sw_init(3); assert(sw_step(K_B) && sw_step(0) && sw_step(K_UP) && sw_step(0) && !sw_step(K_ENTER));
    assert(chapter_completed());                      // SHIFT, then Yes, leaves the scene
    sw_init(1); assert(!scene_water);                 // a set without WATER: a still picture
    release();
    printf("Water scene: ropes every 2 frames, 64 glints a phase every 16, four holds passed\n");
    return 0;
}
