// AN AREA CAST PRESENTS ITS VICTIMS ONE AT A TIME (games/fft/fx_play.inc).
//
// The engine used to give the whole batch one impact tick: every victim's
// number rose at the same `act_t - ACT_HIT` and the effect, anchored on
// `st.tgt`, played once. The original replays the whole animation on each
// victim in turn, or -- for twelve of the seventy-five planned -- plays once
// over the map and then walks the victims for their numbers alone.
//
// What has to hold here is the thing that makes it safe: THE PARADE IS
// PRESENTATION ONLY. The batch commits once, nothing is recomputed, and the
// scalar state the drawing reads is re-armed from `W->cast.victim[]` for each
// victim in turn. If any of that slips, an area cast deals its damage twice.
#include <stdio.h>
#include <string.h>
#include "../../../runtime/platform-sw/rt_sw.h"
#ifdef FFT_PROBE                        // the Gariland battle compiled once (../tools/probe_build.py)
#include FFT_PROBE
#else
#include "gariland.c"
#endif

static u16 checks, failures;
static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

// Three victims in the batch, with amounts that tell them apart.
static void stage(u8 a, u8 v0, u8 v1, u8 v2, u16 abil)
{
    u8 i;
    memset(&W->cast, 0, sizeof W->cast);
    memset(&W->area_impact, 0, sizeof W->area_impact);
    st.mode = M_ACT; st.atk = a; st.tgt = v0; st.abil = abil;
    st.effect_kind = AB_DAMAGE; st.hit = 1; st.dmg = 10;
    st.act_t = ACT_HIT;
    W->cast.actor = a; W->cast.ability = abil;
    W->cast.phase = CAST_BATCH_APPLIED;
    W->cast.mask = (u16)((1u << v0) | (1u << v1) | (1u << v2));
    for (i = 0; i < NUNIT; i++)
        if (W->cast.mask & ((u16)1 << i)) {
            W->cast.victim[i].hit = 1;
            W->cast.victim[i].effect = AB_DAMAGE;
            W->cast.victim[i].amount = (u16)(100 + i);
        }
    st.action.phase = CTX_IMPACT;
}

// WHAT AN ACTION GIVES BACK TO ITS OWN USER (NUM_SELF, fft.h; the user, 2026-12-31): the
// target's number, the camera back on the user, a rest, the user's number -- two seconds at
// least after the first -- its plate only then, and the EXP last. Never a second blow.
static void paid_back(const char *what, u8 a, u8 tgt)
{
    u16 t, first = 0, paid = 0, gain = 0, n;
    u8 still = 1, plate = 1, due = 0;
    for (n = 0; n < 400 && st.mode == M_ACT; n++) {
        t = st.act_t;
        if (st.tgt != tgt) still = 0;
        if (!first && t >= ACT_HIT) first = n + 1;
        if (t >= ACT_HIT) draw_number();
        if (W->num_ok & NUM_SELF) due = 1;
        else if (!paid && due) paid = n + 1;
        if (!paid && t > BACK_T && (fx_victim() != a || !(W->num_ok & NUM_BACK))) plate = 0;
        if (!gain && st.gain) gain = n + 1;
        attack_step();
    }
    printf("%s: nombre %u, rendu %u, EXP %u, fin %u\n", what, first, paid, gain, n);
    check("...l'action se termine", n < 400);
    check("...la cible n'est jamais remplacee par le lanceur", still);
    check("...la camera revient sur le lanceur avant son nombre", plate);
    check("...une seconde et demie environ entre les deux nombres (21 pas par seconde)", first && paid >= first + 28);
    check("...et l'EXP vient apres", !gain || gain > paid);
}

int main(void)
{
    u8 a, v0, v1, v2, i, seen[FFT_CORE_UNIT_MAX], n;
    u16 hp0[FFT_CORE_UNIT_MAX];
    sw_init(201);
    st.ai = 0; st.banner = 0;

    // Three living units on the board, and an ability the index names. It is
    // 0x09f (Holy Explosion) and no longer 0x09b: the nine banked abilities
    // left `ffex` when the decoded banks did (campaign/COMBAT_FX.md), and what
    // the parade turns on is an INDEX ENTRY that is not global, which a
    // recorded program is as much as a bank ever was.
    a = 8; v0 = 10; v1 = 9; v2 = 7;
    stage(a, v0, v1, v2, 0x09f);

    fx_parade_arm();
    check("une zone a plusieurs victimes arme un defile", W->area_impact.parade != 0);
    check("...sur la victime que l'action montrait deja",
          W->area_impact.parade == (u8)(v0 + 1));

    for (i = 0; i < NUNIT; i++) hp0[i] = st.unit[i].hp;

    // Walk it to the end, collecting who was presented and in what order.
    n = 0;
    while (fx_parade_next() && n < FFT_CORE_UNIT_MAX) {
        seen[n++] = st.tgt;
        check("...la victime presentee porte le curseur partage",
              W->area_impact.parade == (u8)(st.tgt + 1));
        check("...et son propre montant, relu de la salve",
              st.dmg == W->cast.victim[st.tgt].amount);
        check("...le defile rembobine l'horloge", st.act_t < ACT_HIT + 1);
        // Rewound to ACT_WIND, the clock comes back through ACT_HIT, where
        // attack_step arms the parade: that must not restart it (QA.md B14 --
        // it did, and two victims were presented in turn forever).
        { u8 was = W->area_impact.parade;
          st.act_t = ACT_HIT; fx_parade_arm();
          check("...repasser par l'impact ne rearme pas le defile", W->area_impact.parade == was); }
        st.act_t = ACT_END;                 // as attack_step would, next time round
    }
    check("les deux autres victimes passent", n == 2);
    check("...sans jamais rejouer la premiere",
          n == 2 && seen[0] != v0 && seen[1] != v0);
    check("...chacune une seule fois", n == 2 && seen[0] != seen[1]);
    check("...et le defile se referme", W->area_impact.parade == 0);

    // THE POINT OF THE WHOLE THING: nothing was applied a second time.
    for (i = 0; i < NUNIT; i++)
        check("aucun PV n'a bouge pendant la presentation", st.unit[i].hp == hp0[i]);

    // THE FIRST WASH FALLS ON A VICTIM, NOT ON THE CASTER (2026-12-04: Agrias' Stasis
    // Sword drew its ice on Agrias). batch_prepare starts the action on the caster
    // (act_start(a,a)) and batch_commit only walks st.tgt over the victims at ACT_HIT,
    // after the first wash: the drawing, the light and the camera read fx_victim().
    stage(a, v0, v1, v2, 0x09f);
    st.tgt = a; st.act_t = ACT_HIT - 1; W->cast.phase = CAST_BATCH_READY;
    check("avant le commit, l'effet tombe sur une victime, pas sur le lanceur",
          fx_victim() != a && (W->cast.mask >> fx_victim() & 1));
    check("...celle que le commit laissera dans st.tgt (la derniere du masque), donc le home du defile",
          fx_victim() == (v0 > v1 ? (v0 > v2 ? v0 : v2) : (v1 > v2 ? v1 : v2)));
    W->cast.phase = CAST_BATCH_APPLIED; st.tgt = v1;
    check("apres le commit, la victime presentee", fx_victim() == v1);
    W->cast.phase = CAST_BATCH_EMPTY; st.tgt = v2;
    check("une action sans salve garde sa cible", fx_victim() == v2);

    // A sole victim keeps the timeline it always had.
    stage(a, v0, v0, v0, 0x09f);
    W->cast.mask = (u16)(1u << v0);
    fx_parade_arm();
    check("une victime unique ne defile pas", W->area_impact.parade == 0);
    check("...et fx_parade_next ne fait rien", !fx_parade_next());

    // An ability with no entry in the index keeps the old staging too.
    stage(a, v0, v1, v2, 0x095);            // Heal: no entry
    fx_parade_arm();
    check("une abilite sans effet decode ne defile pas", W->area_impact.parade == 0);

    // CATALOG off: the layer is gone, and so is the parade.
    stage(a, v0, v1, v2, 0x09f);
    st.scenery |= SCENERY_NO_FX; fxb_for = 0xFFFF;
    fx_parade_arm();
    check("CATALOG off: pas de defile non plus", W->area_impact.parade == 0);
    st.scenery &= (u8)~SCENERY_NO_FX; fxb_for = 0xFFFF;

    // A new batch clears the cursor (batch_prepare.inc does it for real).
    W->area_impact.parade = 5;
    memset(&W->area_impact, 0, sizeof W->area_impact);
    check("une nouvelle salve repart sans curseur", W->area_impact.parade == 0);

    // THE DEAD ARE NOT SHOWN (3DS bug 4e10bc4e, 2026-12-17): Agrias' Stasis Sword played its
    // hit and a "Miss" over a KO body beside the archer it struck. The body stays prepared (a
    // miss: the rules and the draws are the source's) but is never presented. It is v0 here,
    // the mask's highest bit: the one the first wash and the commit's last st.tgt fall on.
    stage(a, v0, v1, v2, 0x09f);
    st.unit[v0].hp = 0;
    W->cast.victim[v0].hit = 0; W->cast.victim[v0].effect = AB_NULL; W->cast.victim[v0].amount = 0;
    W->area_impact.dead = area_dead(&W->cast);   // as batch_prepare leaves it
    check("le corps KO n'est pas montre, les vivants si", W->area_impact.dead == (u16)(1u << v0));
    st.tgt = a; W->cast.phase = CAST_BATCH_READY;
    check("avant le commit, l'effet tombe sur une victime vivante", fx_victim() == v1);
    // The real commit walks st.tgt over the mask, the body last: it must leave the
    // presentation on the last victim shown, with that victim's own result.
    st.tgt = a; st.action.phase = CTX_ROOT; st.action.root = st.action.actor = a;
    check("le commit de la salve passe", batch_commit(&W->cast) & 1);
    check("apres le commit, l'effet quitte le corps", st.tgt == v1 && fx_victim() == v1);
    for (i = 0; i < NUNIT; i++) hp0[i] = st.unit[i].hp;
    st.action.phase = CTX_IMPACT; st.mode = M_ACT; st.act_t = ACT_HIT;
    fx_parade_arm();
    check("...le defile part d'une victime vivante, avec son resultat",
          st.tgt == v1 && st.hit && st.dmg == W->cast.victim[v1].amount && W->area_impact.parade == (u8)(v1 + 1));
    n = 0;
    while (fx_parade_next() && n < FFT_CORE_UNIT_MAX) {
        check("...et ne presente jamais le corps", st.tgt != v0);
        seen[n++] = st.tgt; st.act_t = ACT_END;
    }
    check("...l'autre victime vivante passe, une fois", n == 1 && seen[0] == v2);
    W->area_impact.next = 0; W->area_impact.ready = 0;
    while (W->area_impact.next < NUNIT) area_number_prepare();
    check("aucun Miss au-dessus du corps, un nombre pour chaque vivant",
          W->area_impact.ready == (u16)((1u << v1) | (1u << v2)));
    for (i = 0; i < NABIL && abilities[i].kind != AB_REVIVE; i++) {}
    check("une resurrection existe", i < NABIL);
    if (i < NABIL) { W->cast.ability = i;
        check("...et elle montre le corps (son Miss compris)", area_dead(&W->cast) == 0); }
    for (i = 0; i < NUNIT; i++) check("...le defile n'a touche aucun PV", st.unit[i].hp == hp0[i]);

    // Dark Sword (a cast, its caster's gain in the same batch) then Night Sword (a plain one).
    for (i = 0; i < NUNIT; i++) if (st.unit[i].max_hp) st.unit[i].hp = st.unit[i].max_hp;
    stage(a, v1, v1, v1, 0x0a4);
    W->cast.phase = CAST_BATCH_READY; W->cast.victim[v1].effect = AB_MP_DAMAGE; W->cast.victim[v1].amount = 7;
    cast_return(&W->cast);
    check("Dark Sword rend au lanceur", W->cast.mask == (u16)((1u << v1) | (1u << a)));
    st.tgt = a; st.act_t = ACT_HIT; st.gain = 0; W->num_ok = 0; st.primary.reward = 0;
    st.action.phase = CTX_ROOT; st.action.root = st.action.actor = a; st.unit[a].mp = 0;
    batch_commit(&W->cast); fx_parade_arm(); st.act_t++;
    check("...son nombre est annonce, la victime presentee", W->num_ok & NUM_SELF && st.tgt == v1);
    paid_back("Dark Sword", a, v1);
    W->cast.phase = CAST_BATCH_EMPTY;
    st.unit[a].hp = 1; st.unit[v1].hp = st.unit[v1].max_hp;
    memset(&st.action, 0, sizeof st.action); st.action.phase = CTX_IDLE; st.primary.reward = 0;
    act_start(a, v1); st.abil = 0x0a5; st.effect_kind = AB_DAMAGE; st.hit = 1; st.dmg = 9; st.act_t = ACT_HIT - 1; fxb_for = 0xFFFF;
    st.scenery |= SCENERY_NO_FX;
    paid_back("Night Sword", a, v1);
    st.scenery &= (u8)~SCENERY_NO_FX; fxb_for = 0xFFFF;
    check("...et les PV sont rendus", st.unit[a].hp == 10);

    printf("fx-parade failures %u checks %u\n", failures, checks);
    return failures != 0;
}
