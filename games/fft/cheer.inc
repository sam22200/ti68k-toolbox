// The level-up cheer in the air (fft.h: FFT_CHEER; the user's "hourra", 2026-12-20): the
// blow frame lifted 1-8 rows. The resident picks the frame
// (unit_frame, cheer_t, cheer_air) and asks for this drawing (CHEER_DRAW) on the 22 frames in
// the air, which checks the clock again; the drawing lives here, in MOD_BODY (the companion block's renderer, op 251, fft.c:
// companion_body), so the resident keeps only the decision (the battle's RAM: every resident
// byte is a byte of heap less). On the PC (no modules) the resident compiles it.
#if !MOD_CORE || !defined(FFT_MODULES)
// The blow frame's lift (clock - CHEER_UP): the SEQ's -2, -6, -12, -14, -12, -6, -2 PS1 pixels
// x units.SCALE, for 2, 2, 4, 6, 4, 2, 2 frames.
static const u8 cheer_lift[CHEER_DOWN - CHEER_UP] = { 1, 1, 4, 4, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8,
                                                      7, 7, 7, 7, 4, 4, 1, 1 };
// Unit i, the user of a levelling action, its blow frame in the air (CHEER_UP .. CHEER_DOWN,
// checked here again: the resident's cheer_air is only unit_frame's last word), drawn from
// the frame unit_frame resolved (else 0: drawn as usual). Its rows are composed as unit_rows
// does without a flash (the record's planes, cover c's rows r0..r1 taking the body away, the
// inner mask when plain, the resident's FX_PLAIN_UNIT): a copy of those lines, so that the
// resident keeps none of this. The body is drawn lifted, its cover rows with it.
static u8 draw_unit_cheer(s16 sx, s16 sy, u8 i, u8 plain, const Cover *c)
{
    RtSprite s;
    u16 o[3 * UNIT_SH];
    const u8 *g;
    u8 r, e = W->actor_ent[i], r0 = 0, r1 = 255, a;
    r = (u8)(st.act_t - CHEER_T - CHEER_UP);   // the lift's clock: still in the air?
    if (st.mode != M_ACT || !st.lvup || i != st.atk || r >= CHEER_DOWN - CHEER_UP
        || ac_key[e] != W->actor_key[i]) return 0;
    a = cheer_lift[r];
    g = (const u8 *)acache[e];
    if (c) { r0 = c->r0; r1 = c->r1; }
    for (r = 0; r < UNIT_SH; r++) {
        u16 g3 = RD16(g, 3 * UNIT_SH + r), k = c && r >= r0 && r <= r1 ? c->cm[r] & g3 : 0;
        o[2 * UNIT_SH + r] = (plain ? (u16)~g3 : RD16(g, 2 * UNIT_SH + r)) | (r >= UNIT_FOOT ? k : 0);
        o[r] = RD16(g, r) & (u16)~k;
        o[UNIT_SH + r] = RD16(g, UNIT_SH + r) & (u16)~k;
    }
    s.w = 16; s.h = UNIT_SH; s.light = o; s.dark = o + UNIT_SH; s.mask = o + 2 * UNIT_SH;
    draw_sprite(sx - 8, sy - UNIT_FOOT - a, &s);
    W->left -= HUMAN_MISS_K;
    return 1;
}
#endif
#if MOD_CORE
#ifdef FFT_MODULES
#define CHEER_DRAW(sx, sy, i, c) companion_body(251, (sx), (sy), FX_PLAIN_UNIT(i), (i), (c))
#else
#define CHEER_DRAW(sx, sy, i, c) draw_unit_cheer((sx), (sy), (i), FX_PLAIN_UNIT(i), (c))
#endif
#endif
