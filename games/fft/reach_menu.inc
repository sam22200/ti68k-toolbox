// The spread runs in one call, or over several frames. `begin` starts it,
// `step` carries it a number of tiles at a time and applies the exclusions on
// the last one. The player's Move opening takes the spread path (the spread
// alone costs ~90k, which no opening frame can pay on top of the rings);
// every other site pays the whole thing at once (campaign/CORE_REACH_ARCHIVE.md).
static void reach_exclude(u8 who)
{
    u16 i;
    W->from_who = who + 1;
    for (i = 0; i < NUNIT; i++) {                 // can't stop on a unit (a crystal or a chest:
        const Unit *u = &st.unit[i]; u16 c;        // can, it is picked up)
        if (i == who || u->x >= MAP_W || u->z >= MAP_H) continue;
        c = UNIT_CELL(u);                          // computed once, not three times
        if (unit_at_cell((u8)c)) st.reach[c] = 0xFF;
    }
    // Nor on a tree (crossed only). Everything this loop needs is fixed for the
    // call and was read through `W` or rebuilt from the frame on all 256 tiles:
    // the walk byte, the height-water byte and `move_kind` itself (performance
    // KB: hoist what is read again, not what is walked).
    {
        const Tile *t = map_tiles;
        u8 *r = st.reach;
#ifdef FFT_CHAPTER
        const u8 *hw = W->hw;
        if (W->move_kind) {
            for (i = 0; i < MAP_N; i++, t++, hw++, r++)
                if (t->walk == 2 || (*hw & 64)) *r = 0xFF;
            return;
        }
#endif
        for (i = 0; i < MAP_N; i++, t++, r++)
            if (t->walk == 2) *r = 0xFF;
    }
}

// 1: nothing left to do (the unit cannot move, its reach is one tile).
u8 compute_reach_begin(u8 who)
{
#ifdef FFT_CHAPTER
    if(!unit_can_move(&st.unit[who])){
        hl_seq++;memset(st.reach,0xff,sizeof st.reach);st.reach[UNIT_CELL(&st.unit[who])]=0;
        W->from_who=0;return 1;
    }
#endif
    hl_seq++;
    W->from_who = 0;                              // the steps are partial until the last step
    {
        const Unit *un = &st.unit[who];
#if defined(FFT_CHAPTER) && !defined(FFT_MODULES)
        movement_ready(who);
#endif
        spread_start(who, (u8)(UNIT_CELL(un)), un->move, st.reach, bfs_from, 0, RT_NULL, 0);
    }
    W->upd_k += REACH_START_K;
    return 0;
}

// 1: the frontier is empty, the exclusions are applied, `st.reach` can be read.
u8 compute_reach_step(u8 who, u8 n)
{
    if (!spread_go(n)) return 0;
    reach_exclude(who);
    return 1;
}

void compute_reach(u8 who)
{
    if (compute_reach_begin(who)) return;
    while (!compute_reach_step(who, 255)) {}
}
