// A chest taken, PARTY-owned in the native chapter (a crystal: crystal.inc): one of the things the
// dead unit wore, the party's when one of its own takes it.
#if MOD_CORE && defined(FFT_CHAPTER)
static void crystal_take(u8 obj);      // crystal.inc
#endif
void pick_up(u8 who, u8 obj)
{
    Unit *u = &st.unit[who], *o = &st.unit[obj];
#if MOD_CORE
    if (o->dc == DC_CRYSTAL) {          // (with modules the resident sends it to MOD_MASTERY)
#ifdef FFT_CHAPTER
        st.formula.actor = who; crystal_take(obj);
#else
        u->hp = u->max_hp; u->mp = u->max_mp;
        st.pick = 0xFF; o->dc = DC_GONE; o->x = 0xFF; st.mode = M_PICK; st.pick_t = 0;
#endif
        return;
    }
#endif
    st.abil=NO_ABIL; // a loot message supersedes any movement-benefit resource label
    {
        u8 k, n = 0, eq[EQ_N];
        for (k = 0; k < EQ_N; k++) { if (o->eq[k] != 0xFF) eq[n++] = o->eq[k]; o->eq[k] = 0xFF; }   // (lost with it: save.inc)
        if (!n) {                       // worn nothing (a monster): a Potion to a Phoenix Down,
            n = (u8)(240 + ((u32)rand15() * 13 >> 15));         // never an Elixir (245)
            eq[0] = n >= 245 ? (u8)(n + 1) : n; n = 1;
        }
        st.pick = eq[(u32)rand15() * n >> 15];
#ifdef FFT_CHAPTER
        if (unit_home_team(u) != TEAM_ENEMY && st.nfound < NUNIT) st.found[st.nfound++] = st.pick;   // the party's (save.inc)
#endif
    }
    o->dc = DC_GONE; o->x = 0xFF;
    st.mode = M_PICK; st.pick_t = 0;
}

