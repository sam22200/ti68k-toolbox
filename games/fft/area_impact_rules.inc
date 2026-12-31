// Shared pure presentation eligibility. A response never inherits the root FX.
static u8 area_impact_root(void)
{
    return st.mode==M_ACT&&W->cast.phase!=CAST_BATCH_EMPTY&&
        st.atk==W->cast.actor&&st.abil==W->cast.ability&&
        (st.action.phase!=CTX_IDLE&&st.action.phase!=CTX_DRAIN);
}
// The unit an effect falls on. A batch starts its action on the CASTER (batch_prepare:
// act_start(a,a)) and batch_commit only walks st.tgt over the victims at ACT_HIT, after the
// first wash, which plays before it: drawn, lit and framed on st.tgt, Agrias' Stasis Sword
// fell on Agrias (2026-12-04). Until the commit: the victim it will leave in st.tgt, the
// last of the mask, the one fx_parade_arm then keeps as home -- so the parade is unchanged.
// Out of line: three resident callers, and every byte of the core is a byte of heap.
// The dead are not presented: W->area_impact.dead (batch_prepare.inc, area_dead).
static u8 __attribute__((noinline)) fx_victim(void)
{
    const CastBatch *c=&W->cast;u16 m=c->mask&~W->area_impact.dead;u8 i=st.tgt;
    if(W->num_ok&NUM_BACK)return st.atk;
    if(i!=st.atk||!m||c->phase!=CAST_BATCH_READY||c->actor!=i)return i;
    for(i=15;!(m&0x8000);i--)m<<=1;     /* the shown victims' highest bit */
    return i;
}
static u8 area_impact_harm(u8 i)
{
    const CastVictim *v=&W->cast.victim[i];
    u8 kind=v->effect&EFFECT_KIND_MASK,harm=effect_damage(kind);
    if(!v->hit||kind==AB_NULL)return 0;
    if((s16)v->amount<0)harm=!harm;
    return harm&&v->amount!=0;
}
