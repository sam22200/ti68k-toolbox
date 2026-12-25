// The amounts landing digit by digit (number_land.h), on the real font and in a real blow:
// state and composed glyphs, no picture.
#include <assert.h>
#include <stdio.h>
#include "fft.c"
#include "../../runtime/platform-sw/rt_sw.h"

static u32 cell_of(u8 cells, u8 n)      // the columns of the n-th cell from the right, the third
{                                       // with all that stands left of it, the units with the tail
    u8 first = (u8)(1 + 4 * (cells - 1 - n));
    u32 m = n ? 15UL << (28 - first) : 0xffffffffUL >> first;
    return n == 2 || n == cells - 1 ? m | ~(0xffffffffUL >> first) : m;
}

static void lands(const char *text, u8 want, u8 tail, u8 crit, u8 up)
{
    u8 cells, t, n, r, h, k;
    make_number(0, text);
    cells = NUM_CELLS(W->num_w[0], tail);
    assert(cells == want);
    assert(!NUM_GAIN(W->num[0][0]) == !up);
    for (t = 0; t < NUM_LANDED; t++) {
        u32 rows[NUM_TALL], left[NUM_TALL], *out;
        s16 top;
        h = number_land(rows, W->num[0][0], cells, t, crit, &top);
        out = rows + NUM_FAR + top;
        assert(h >= NUM_ROWS && top >= -NUM_FAR && NUM_FAR + top + h <= NUM_TALL);
        memcpy(left, out, h * sizeof *left);
        for (n = 0; n < 3 && n < cells; n++) {
            s16 at, dy;
            if (t < NUM_STEP * n) break;            // the next digit is not there yet
            k = (u8)(t - NUM_STEP * n);
            dy = k < NUM_LANDS ? num_travel[crit][k] : 0;
            if (!up) dy = -dy;                      // a loss comes from above
            at = dy - top; assert(at >= 0 && at + NUM_ROWS <= h);
            for (r = 0; r < NUM_ROWS; r++) {
                u32 want_row = W->num[0][0][r] & cell_of(cells, n);
                assert((out[at + r] & cell_of(cells, n) & want_row) == want_row);
                left[at + r] &= ~want_row;
            }
        }
        for (r = 0; r < h; r++) assert(!left[r]);   // and nothing else is on screen
        if (t == NUM_STEP * (cells - 1) + NUM_LANDS - 1)
            assert(!top && h == NUM_ROWS && !memcmp(out, W->num[0][0], 28));   // in place, whole
    }
}

static void blow(void)
{
    sw_init(9);
    while (st.mode != M_ACT || st.act_t < ACT_HIT) sw_step(0);
    st.hit = 1; st.dmg = 123; W->num_ok = 0;
    sw_step(0);
    assert((W->num_ok & (1 | NUM_DIGITS | NUM_MP)) == (1 | NUM_DIGITS));
    assert(NUM_T - NUM_LANDED >= 16);               // still for as long as the rising number was
    assert(NUM_T <= GAIN_T && ACT_HIT + NUM_T <= ACT_END);  // nothing waits for it
    sw_init(9);
    while (st.mode != M_ACT || st.act_t < ACT_HIT) sw_step(0);
    st.hit = 0; W->num_ok = 0; sw_step(0);
    assert((W->num_ok & (1 | NUM_DIGITS)) == 1);    // "Miss" rises whole
}

int main(void)
{
    char s[8];
    u16 v;
    u8 n;
    sw_init(9);
    for (v = 0; v < 1000; v++) {
        u8 digits = v > 99 ? 3 : v > 9 ? 2 : 1;
        s[0] = '+'; n = put_n(s, 1, v); s[n] = 0;
        lands(s + 1, digits, 0, 0, 0); lands(s + 1, digits, 0, 1, 0);
        lands(s, (u8)(digits + 1), 0, 0, 1);
        s[0] = '-'; n = put_s(s, n, "MP"); s[n] = 0;
        lands(s, (u8)(digits + 1), NUM_MP >> 4, 0, 0);
    }
    blow();
    printf("numbers: 1000 amounts, their signs and MP land units first, whole by frame %u of %u\n", NUM_LANDED, NUM_T);
    return 0;
}
