// A SHOT IN FLIGHT: the original has one model for an arrow and a crossbow's bolt (battle_effect_draw_projectile_model),
// a crossbow's goes straight (battle_effect_linear_projectile_secondary_handler). Six pixels of black in a white outline,
// the point grey. The battle's crossbows (fx_charge.inc) and the scenes' (campaign/scene.c, an actor of group 13).
// From (x, y) on the screen towards (x + dx, y + dy): its point k ticks of n on the way.
#define BOLT_LONG 6
static void bolt_draw(s16 x, s16 y, s16 dx, s16 dy, u8 k, u8 n)
{
    s16 far = dx < 0 ? (s16)-dx : dx, sx, sy;
    u8 pass, i;
    if (far < dy) far = dy;
    if (far < -dy) far = (s16)-dy;
    if (!far || !n || k > n) return;
    sx = (s16)((s16)(dx << 6) / far); sy = (s16)((s16)(dy << 6) / far);     // a pixel along it, in 64ths
    x = (s16)((x << 6) + 32 + (s16)(muls16(dx, k) / n << 6)); y = (s16)((y << 6) + 32 + (s16)(muls16(dy, k) / n << 6));
    for (pass = 0; pass < 2; pass++) {
        s16 px = x, py = y;
        for (i = 0; i < BOLT_LONG; i++, px -= sx, py -= sy) {
            s16 c = (s16)(px >> 6), r = (s16)(py >> 6), a, b;
            for (b = (s16)(r - !pass); b <= r + !pass; b++) for (a = (s16)(c - !pass); a <= c + !pass; a++) {
                u16 o = (u16)((u16)b * RT_PBYTES + ((u16)a >> 3));
                u8 bit = (u8)(0x80 >> (a & 7)), *l = (u8 *)rt_light, *d = (u8 *)rt_dark;
                if ((u16)a >= RT_W || (u16)b >= 100) continue;
                if (pass) { if (i) l[o] |= bit; d[o] |= bit; }
                else { l[o] &= (u8)~bit; d[o] &= (u8)~bit; }
            }
        }
    }
}
