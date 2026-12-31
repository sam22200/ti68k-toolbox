// A human attacker's gesture (skill fft-unit-gestures), chosen once an action, at ACT_WIND - 1:
// MOD_ACTION on the calculator, so the resident only reads Work. Each ability's kind is
// tools/action_anims.py's gesture_table (gesture_kind, campaign/data/weapons.h); a weapon's own
// strike follows its range: a bow, a crossbow and a gun aim, a book and an instrument sway.
enum { GK_CAST, GK_SWAY, GK_SWAY_ONCE, GK_STEAL, GK_CROUCH, GK_SEAL, GK_HALF, GK_STRIKE, GK_FIST, GK_AIM,
    GK_SPELL, GK_SUMMON, GK_RUIN };      // the raised arms, or a strike, after the casting lights (fx_charge.inc)
static u8 gesture_start(void)                // 1: a monster's, monster_body_start's to start
{
    // By GK_*: until which tick the first pose, that pose, until which the second, it, the last;
    // then the ticks the action waits for (the theft, the shot: the source's).
    static const u8 step[][6] = { { 0, 0, 0, 0, 0, 0 },
        { 8, P_GEST + GP_SWAY, 0, 0, P_GEST + GP_SWAY2, 0 }, { 8, P_GEST + GP_SWAY, 0, 0, P_GEST + GP_SWAY2, 0 },
        { 14, P_KNEEL, 17, P_GEST + GP_HALF, P_WIND, 20 }, { 0, 0, 0, 0, P_KNEEL, 0 },
        { 7, P_GEST + GP_HALF, 0, 0, P_KNEEL, 0 }, { 0, 0, 0, 0, P_GEST + GP_HALF, 0 },
        { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, { 5, P_GEST + 1, 0, 0, P_GEST + GP_AIM, 23 } };
    u8 light = 0, k = GK_STRIKE, weapon = current_weapon(st.atk), reach = WEAPON_REACH(&st.unit[st.atk]);
    W->body_who = W->body_t = W->body_need = W->gest_blow = W->charge = 0;
    if (unit_monster(&st.unit[st.atk])) { memset(W->gest, 0, sizeof W->gest); return 1; }
    if (st.abil != NO_ABIL) {
        k = st.abil < 2 * sizeof gesture_kind ? gesture_kind[st.abil >> 1] : 0;
        k = st.abil & 1 ? k & 15 : k >> 4;
        if (k >= GK_SPELL) {                    // (a reaction has none, as in the original)
            light = k == GK_SUMMON ? CHARGE_SUMMON : CHARGE_SPELL;
            k = k == GK_RUIN ? GK_STRIKE : GK_CAST;
        }
    }
    if (k == GK_STRIKE && reach > 2) k = reach > 3 ? GK_AIM : GK_SWAY;
    memcpy(W->gest, step[k], 5);
    W->gest_wrap = k == GK_SWAY ? 15 : 255;
    W->body_need = step[k][5];
    if (light && !st.primary.running) {
        W->gest[1] = light; W->charge = ACT_HIT - ACT_BLOW;
        W->body_need = light == CHARGE_SUMMON ? 61 : 50;
    }
    // the blow frames: 2 with the blade, 1 without (bare hands, beyond the next tile: a spear)
    W->gest_blow = k == GK_FIST ? 1 : k == GK_STRIKE ? weapon == 255 || reach > 1 ? 1 : 2 : 0;
    return 0;
}
