#ifndef FFT_BRAVE_FAITH_H
#define FFT_BRAVE_FAITH_H
// After a won battle FFT settles each party member's Brave and Faith for good, warns the ones
// drifting toward an edge and sends away the ones past it (EVENT/REQUIRE.OUT:
// require_apply_permanent_brave_faith_changes_and_collect_warnings.c,
// require_party_find_low_brave_high_faith_departures.c, require_party_remove_low_brave_high_faith_units.c).
// On the settled values: Brave 6..15 warns, Faith 85..94 warns (both can); Brave below 6
// leaves, else Faith 95 or more leaves. The leaver's equipment goes with them: the source only
// clears the party slot (main_party_remove_unit), nothing returns to the bag. Ramza, guests
// and units only joining in this battle are exempt (formation slot >= 16, identities up to
// Ramza's chapter 4, ENTD ids below 4, no formation slot yet).
// One verdict serves the result pages (the notices, before the save) and the save (the
// departure, bf_send_away): it reads the settled value, which a settled unit keeps (save.inc
// resets the base to it), so the units who stay get the same answer after save_campaign.
enum { BF_WARN_BRAVE, BF_WARN_FAITH, BF_LEAVE_BRAVE, BF_LEAVE_FAITH, BF_KINDS };
#define BF_LEAVES ((1 << BF_LEAVE_BRAVE) | (1 << BF_LEAVE_FAITH))

// Source post-battle rule: keep one quarter of the net change, truncating
// signed changes toward zero. The original also resets the live value to it.
static u8 permanent_stat(u8 base,u8 current)
{
    return current>=base?(u8)(base+((u16)(current-base)>>2)):
                         (u8)(base-((u16)(base-current)>>2));
}

static u8 bf_verdict(u8 brave,u8 faith)
{
    u8 m=0;
    if((u8)(brave-6)<10)m|=1<<BF_WARN_BRAVE;
    if((u8)(faith-85)<10)m|=1<<BF_WARN_FAITH;
    if(brave<6)m|=1<<BF_LEAVE_BRAVE;
    else if(faith>=95)m|=1<<BF_LEAVE_FAITH;
    return m;
}

// The battle unit i's notices (bits of BF_*) for its settled Brave and Faith, 0 when the rule
// does not concern it: i is not a party member, is already lost (crystal, chest, gone), joins
// now, is Ramza or a guest. The caller checks that this battle keeps a party at all (bf_kept).
static u8 bf_unit(u8 i)
{
    const Unit *u=&st.unit[i];
    if(!unit_party_member(u)||DC_OBJ(u->dc)||(u->allegiance&ALLEGIANCE_INVITED)||i==U_RAMZA||W->guest_key[i])return 0;
    return bf_verdict(permanent_stat(W->permanent_base[i][0],u->brave),
                      permanent_stat(W->permanent_base[i][1],u->faith));
}
#define bf_kept() (CD(PARTY)&1||st.party_in)   // save.inc save_campaign: the party is saved
// Just before the save: the units leaving are marked gone (DC_GONE), which the save already
// takes out of the roster, equipment and all, on both of its paths (save.inc). Run by
// MOD_MASTERY in the modular build (fft.c save_campaign): MOD_SAVE, the zone's largest
// image, stays as it was. A repeated exit finds them gone: the same save, no notice.
static void bf_send_away(void)
{
    u8 i;
    if(!bf_kept())return;
    for(i=0;i<NUNIT;i++)if(bf_unit(i)&BF_LEAVES)st.unit[i].dc=DC_GONE;
}

// The source's order: every warning (unit by unit, Brave's before Faith's), then every
// departure. Skips *k notices and returns the next one's unit | kind << 5 (255: none left,
// *k then down by the notices there are: from 255, their count).
static u8 bf_next(u8 *k)
{
    u8 pass,i,n,m;
    if(!bf_kept())return 255;
    for(pass=0;pass<BF_KINDS;pass+=2)for(i=0;i<NUNIT;i++)
        for(m=(u8)(bf_unit(i)>>pass),n=pass;n<pass+2;n++,m>>=1)
            if(m&1&&!(*k)--)return (u8)(i|n<<5);
    return 255;
}
#endif
