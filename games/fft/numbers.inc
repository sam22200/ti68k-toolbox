// Shared scalar number raster/presentation, also used by the area cache.
#include "status_label.h"
#ifdef FFT_CHAPTER
#include "stat_text.h"
#endif
// A CHIFFRE IS BLACK ON WHITE, A WORD IS WHITE ON BLACK.
//
// The plate over a victim says one of two different things. Either it is an
// AMOUNT -- the HP it lost or gained, the EXP and JP its attacker earned -- or
// it is an EVENT: Miss, Poison, Haste, Sleep, Stolen, Broken, Catch, Cured,
// Quick, and the MP that a drain moved. They were all drawn alike, black digits
// in a white rim, and a drain that showed "-48" and "-12MP" at once gave the eye
// nothing to tell them apart by.
//
// So the events take the inverted levels and read as a solid plate with white
// lettering, which is also what the original does with its own word plates. The
// rule is one line and it needs no storage: every branch of the text below that
// writes a WORD is a kind this predicate names, and the kind is as available at
// draw time as it was at raster time.
//
// `AB_DAMAGE`, `AB_HEAL` and the rewards are deliberately absent: those are the
// amounts, and they stay as they were.
#define NUM_IS_WORD(k) ( \
    (k)==AB_NULL||(k)==AB_MP_DAMAGE||(k)==AB_MP_HEAL||(k)==AB_STATUS|| \
    (k)==AB_CLEANSE||(k)==AB_CURE||(k)==AB_DEFEND||(k)==AB_QUICK||(k)==AB_GOLEM|| \
    (k)==AB_STEAL_EQUIP||(k)==AB_STEAL_GIL||(k)==AB_EQUIP_BREAK||(k)==AB_CATCH|| \
    (k)==AB_BREAK||(k)==AB_BRAVE||(k)==AB_FAITH||(k)==AB_SPEED|| \
    (k)==AB_HP_MP_HEAL||(k)==AB_HP_DAMAGE_MP_HEAL||(k)==AB_RAISE)
static void make_number(u8 k, const char *s)
{
    u32 *g = W->num[k][0], o = 0;
    u8 r, w = 32;
    for (r = 8; r < HUD_ROWS; r++) memset(HUD_L + r * RT_PBYTES, 0, 4);
    text_into((u16 *)HUD_L, (u16 *)HUD_D, 1, 8, s, C_BLACK);
    for (r = 0; r < 7; r++) {
        const u8 *b = HUD_L + (7 + r) * RT_PBYTES;
        g[r] = r && r < 6 ? (u32)b[0] << 24 | (u32)b[1] << 16 | (u32)b[2] << 8 | b[3] : 0;
        o |= g[r];
    }
    for (; w && !(o & 1); w--) o >>= 1;
    W->num_w[k] = w;
}

#if MOD_CORE || MOD_PART(MOD_AREA_UI)
#include "number_land.h"
// How a number is drawn: NUM_INV as a word (the digits go white and the halo that was white
// goes black: what tells an MP number from an HP one at a glance, a drain shows both at once),
// NUM_DIGITS an amount of HP or MP landing digit by digit (number_land.h; anything else rises
// whole), NUM_MP with its "MP", as wide as (NUM_MP >> 4), NUM_CRIT a critical's.
// A gain ('+') rises whole, except what an action gives its own user (NUM_FALL): it lands as a
// loss does, from above, so no digit crosses the marker over the unit's head.
#define NUM_INV 1
#define NUM_CRIT 2
#define NUM_FALL 4
#define NUM_DIGITS 0x40
#define NUM_MP 0xA0
// glyph `g`, `t` frames old, centred on x over the height y. The opaque area is the glyph
// grown by a pixel either way, so a word costs what an amount does.
static void number_show(const u32 *g, u8 width, u8 how, u8 t, s16 x, s16 y)
{
    u32 rows[NUM_TALL], mask[NUM_TALL], halo[NUM_TALL];
    RtSprite s;
    s.w = 32; s.h = NUM_ROWS;
    if (!(how & NUM_DIGITS) || (NUM_GAIN(g) && !(how & NUM_FALL))) y -= t < NUM_RISE ? t : NUM_RISE;
    else {
        y -= NUM_RISE;
        if (t < NUM_LANDED) {
            s16 top;
            s.h = number_land(rows, g, NUM_CELLS(width, (how & NUM_MP) >> 4), t, how & NUM_CRIT, &top);
            g = rows + NUM_FAR + top; y += top;
        }
    }
    number_rim(g, mask, halo, s.h);
    s.light = s.dark = how & NUM_INV ? halo : g; s.mask = mask;
    draw_sprite(x - ((width + 2) >> 1), y, &s);
}

// the target's from ACT_HIT (HP lost or healed, the status removed, Miss), then the EXP its
// user earned from ACT_HIT + GAIN_T ("LvUp" for a level up) and its JP from ACT_HIT + JP_T
// above the user. num_ok's high bits keep NUM_DIGITS and NUM_MP with the target's glyph
// (cleared with its bit 0).
// slot k's glyph over the unit i, `dy` rows lower.
static void __attribute__((noinline)) number_over(u8 i, u8 k, u8 how, u8 t, s16 dy)
{
    Feet f = unit_feet(st.rot, i);
    number_show(W->num[k][0], W->num_w[k], how, t, f.x - st.camx, f.y - st.camy - UNIT_FOOT - 6 + dy);
}
#ifdef FFT_CHAPTER
// What the action did to its own user (NUM_SELF, fft.h), after the target's number: the HP
// drained (an undead's burn instead: battle_formula_apply_hp_absorption.c), Damage Split's half,
// Wish's HP given. A gain has its '+', a loss none, as everywhere.
static void number_back(u8 t)
{
    if (W->num_ok & NUM_SELF) {
        char s[8];
        u8 wish = act_kind() == AB_WISH;
        s[0] = '+'; s[put_n(s, 1, wish ? st.self : st.dmg)] = 0;
        make_number(0, s + (wish || st.self & 32768U));      // weapon_freeze.inc: an undead's
        W->num_ok &= (u8)~NUM_SELF;
    }
    number_over(st.atk, 0, NUM_DIGITS | NUM_FALL, t, 0);
}
#endif
static void number_single(void)
{
    u8 t = (u8)(st.act_t - ACT_HIT), k = 0, ready = W->num_ok;
    char s[8];
    u8 kind = act_kind(), how = 0;
    if (st.gain && t >= JP_T) { k = 2; t -= JP_T; }
    else if (st.gain && t >= GAIN_T) { k = 1; t -= GAIN_T; }
    if (t >= (k ? GAIN_N : NUM_T)) return;
    if (!(W->num_ok & (1 << k))) {                 // one a frame (AMS text)
        u8 n = 0, move = 0;
        if (k == 2) { n = put_s(s, 0, "JP+"); n = put_n(s, n, st.jpg); }
        else if (k) {
            W->num_ok &= (u8)~4;                   // "Critical" had the JP's bit
            if (st.lvup) n = put_s(s, 0, "LvUp");
            else { n = put_s(s, 0, "EXP+"); n = put_n(s, n, st.gain); }
        } else if (!st.hit) n = put_s(s, 0, "Miss");
#ifdef FFT_CHAPTER
        else if(kind==AB_CATCH)n=put_s(s,0,"Catch");
        else if(st.abil==REACTION_GILGAME){n=put_s(s,0,"Gil+");n=put_n(s,n,st.dmg);}
        else if(reaction_stat(st.abil))n=put_s(s,0,"PA+1\0MA+1\0Sp+1"+5U*(u16)(st.abil-REACTION_PA_SAVE));
        else if(kind==AB_RAISE){n=put_s(s,0,"PA+");n=put_n(s,n,abilities[st.abil].y);}
        else if (kind == AB_STEAL_EXP) { n=put_s(s,0,"EXP-"); n=put_n(s,n,st.dmg); }
        else if (kind == AB_EQUIP_BREAK||kind==AB_STEAL_EQUIP||kind==AB_STEAL_GIL) n=put_s(s,0,kind==AB_EQUIP_BREAK?"Break":"Steal");
        else if (kind == AB_BREAK){n=put_s(s,0,st.abil==0x90?"PA-":st.abil==0x8f?"SP-":"MA-");n=put_n(s,n,abilities[st.abil].y);}
        else if (kind == AB_QUICK||kind==AB_GOLEM) n=put_s(s,0,kind==AB_GOLEM?"Golem":st.dmg>>8?"CT 0":"Quick");
        else if (kind == AB_STATUS) n=put_s(s,0,status_label(st.dmg));
        else if (kind == AB_CLEANSE) n=put_s(s,0,"Cured");
        else if (kind == AB_HP_MP_HEAL) n=put_s(s,0,"+HP/MP");
        else if (kind == AB_HP_DAMAGE_MP_HEAL) n=put_s(s,0,"-HP+MP");
        else if (kind == AB_MP_DAMAGE||kind==AB_MP_HEAL||(kind==AB_BREAK&&st.abil==0x8e)){move=NUM_DIGITS|NUM_MP;s[n++]=kind==AB_MP_HEAL?'+':'-';n=put_n(s,n,st.dmg);n=put_s(s,n,"MP");}
        else if (kind == AB_BRAVE||kind==AB_FAITH||kind==AB_SPEED)n=stat_text(s,kind,st.abil,st.dmg,0);
#endif
        else if (kind == AB_DEFEND) n = put_s(s, 0, st_names[0]);
        else if (kind == AB_CURE) {                // the first status removed
            while (!(st.dmg & (1 << n))) n++;
            n = put_s(s, 0, st_names[n]);
        } else {
            u16 amount=st.dmg;u8 healing=kind!=AB_DAMAGE;
#ifdef FFT_CHAPTER
            if((st.abil==NO_ABIL||(st.abil<512&&((abilities[st.abil].flags&AF_CHARGE)||magic_damage_formula(abilities[st.abil].formula))))&&(s16)amount<0){
                healing=!healing;amount=(u16)(0U-amount);
            }
#endif
            move = NUM_DIGITS;
            if (healing) s[n++] = '+';
            n = put_n(s, n, amount);
        }
        s[n] = 0;
        make_number(k, s);
        W->num_ok |= (u8)(1 << k | move);
    }
    if (k) t <<= 1;                         // reward rise follows the doubled display pace
    /* k is the reward slot: EXP and JP are amounts and never invert. A miss
       prints "Miss" whatever the kind says, so it is tested on its own. */
    if (!k) {
        how = W->num_ok & (NUM_DIGITS | NUM_MP);
        if (!st.hit || NUM_IS_WORD(kind)) how |= NUM_INV;
        if (st.crit) how |= NUM_CRIT;
    }
    number_over(k ? st.atk : st.tgt, k, how, t, 0);
    // A critical (3DS 4bc6af57) says so on a second line, a word. Its glyph borrows the
    // EXP slot, free until GAIN_T (after NUM_T), rastered the frame after the number
    // (one AMS text a frame); the JP's bit 2 marks it, and the EXP, drawn before the JP, clears it.
    if (!k && st.crit && st.hit) {
        if (W->num_ok & 4) number_over(st.tgt, 1, NUM_INV, t, 8);
        else if (ready & 1) { make_number(1, "Critical"); W->num_ok |= 4; }
    }
}

#ifdef FFT_CHAPTER
static u8 area_number_prepare(void);
#endif
static void numbers_draw(void)
{
#ifdef FFT_CHAPTER
    u8 t=(u8)(st.act_t-ACT_HIT),back=0;
    if(W->num_ok&(NUM_SELF|NUM_BACK)&&st.act_t>=BACK_T&&!st.gain){
        W->num_ok|=NUM_BACK;
        W->area_impact.parade=0;             // the caster paid back, not struck in its turn
        W->area_impact.centre=MAP_N;         // the camera leaves the cast's centre for them
        if(st.act_t<SELF_T)return;
        t-=SELF_T-ACT_HIT;back=EFFECT_RETURN;
    }
    if(area_impact_root()&&(!st.gain||st.act_t<ACT_HIT+GAIN_T)){
        AreaImpact *q=&W->area_impact;u8 i;
        if(W->cast.phase!=CAST_BATCH_APPLIED||t>=NUM_T)return;
        if(q->next<=NUNIT)area_number_prepare();
        for(i=0;i<NUNIT;i++)if(W->cast.mask&q->ready&((u16)1<<i)){
            if((W->cast.victim[i].effect&EFFECT_RETURN)!=back)continue;
            // During a parade the victims are presented one at a time, so only
            // the one the cursor names has a number to show -- the others have
            // had theirs or are still waiting (fx_play.inc). Zero means no
            // parade, and then every number rises together as it always did.
            if(q->parade&&i!=(u8)(q->parade-1))continue;
            Feet f=unit_feet(st.rot,i);s16 x=f.x-st.camx;
            s16 y=f.y-st.camy-UNIT_FOOT-6;
            {
                const CastVictim *cv=&W->cast.victim[i];
                u8 ck=cv->effect&EFFECT_KIND_MASK,how=NUM_DIGITS;
                if(!cv->hit)how=NUM_INV;
                else if(ck==AB_MP_DAMAGE||ck==AB_MP_HEAL)how=NUM_INV|NUM_DIGITS|NUM_MP;
                else if(NUM_IS_WORD(ck))how=NUM_INV;
                if(back)how|=NUM_FALL;
                number_show(q->glyph[i],q->width[i],how,t,x,y);
            }
            // the second line: Oil, or the added status once it holds (none on the KO'd or
            // the immune: the commit set nothing)
            if(q->oil_ready&&W->cast.victim[i].hit&&(q->oil_status
                ?(W->cast.victim[i].effect&EFFECT_STATUS)&&(W->cast.victim[i].effect&EFFECT_KIND_MASK)!=AB_STATUS
                 &&(core_status_current(&st.unit[i].statuses,(u8)(q->oil_status>>8))&(u8)q->oil_status)
                :(W->cast.victim[i].effect&EFFECT_OIL)))
                number_show(q->oil,q->oil_width,0,t,x,y+8);
        }
        if(back)W->num_ok&=(u8)~NUM_SELF;
        return;
    }
    if(back){number_back(t);return;}
#endif
    number_single();
}

#endif
#if defined(FFT_CHAPTER) && (MOD_CORE || MOD_PART(MOD_AREA_UI))
#include "area_number_prepare.inc"
#endif
