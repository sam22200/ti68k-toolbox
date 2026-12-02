void compute_reach(u8 who)
{
    u16 i;
#ifdef FFT_CHAPTER
    if(!unit_can_move(&st.unit[who])){
        hl_seq++;memset(st.reach,0xff,sizeof st.reach);st.reach[UNIT_CELL(&st.unit[who])]=0;
        W->from_who=0;return;
    }
#endif
    hl_seq++;
    bfs(who, bfs_from);                           // the steps kept for make_path
    W->from_who = who + 1;
    W->upd_k += REACH_K;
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
