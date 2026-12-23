// The packed step (STEP_PLAY, tools/scene_pack.py): what the player rebuilds in RAM is byte for
// byte what was packed. The set, its pose bank and the expected bytes: check_scene_pack.py.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "scene.c"
#include "../../../runtime/platform-sw/rt_sw.h"
static u8 want[400000];
int main(void)
{
    const u8 *w = want; u16 step, block, poses, beats;
    FILE *f = fopen("expect.raw", "rb");
    assert(f && fread(want, 1, sizeof want, f) > 0); fclose(f);
    sw_init(3); assert(set && play && vbuf);
    for (step = 0; step < 2; step++) {          // per step: block, poses, beats, the three
        block = RD16(w, 0); poses = RD16(w, 1); beats = RD16(w, 2); w += 6;
        assert(st.step == step && opening_story == play && OPENING_BEATS == beats);
        assert(!memcmp(play, w, block)); w += block;
        assert(own_poses == play + block && !memcmp(own_poses, w, poses * UNIT_FB)); w += poses * UNIT_FB;
        assert(!memcmp(vbuf, w, 6 * pic_plane)); w += 6 * pic_plane;
        if (poses) {                            // a pose of its own, straight then mirrored
            static u8 a[UNIT_FB]; const u8 *b; u16 i, j;
            memcpy(a, actor_frame(0, 0), UNIT_FB); assert(!memcmp(a, own_poses, UNIT_FB));
            W->actor_budget = 1; b = actor_frame(1, 0);
            for (i = 0; i < UNIT_FB / 2; i++) for (j = 0; j < 16; j++)
                assert((RD16(a, i) >> j & 1) == (RD16(b, i) >> (15 - j) & 1));
        }
        next_step();
    }
    assert(st.done);
    sw_init(4); assert(!set);                   // a script bigger than its picture's buffer
    sw_init(5); assert(!set);                   // a pose bank that is not there
    release(); puts("scene pack: OK");
    return 0;
}
