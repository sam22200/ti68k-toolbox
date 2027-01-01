// Knockback, and the fall it does or does not cost (fft.c moved it out of the
// resident: 349 instructions for a 4 % critical, and the damage maths it sits
// beside already live in the companion image. campaign/COMPANION.md).
// Does this unit's own movement make it FLY? Read the same way everything else
// reads a movement capability: the job's three innate bytes plus whatever it
// has equipped, through `core_movement_config`, which answers kind 0 for Fly
// (ability 507, the only kind that also sets `jump` to 31).
//
// The Frog and Chicken exception comes out for free and is not special-cased
// here: `core_movement_config` clears the Fly bit when the status carries
// either, which is exactly what `battle_formula_calculate_knockback` does.
#ifdef FFT_CHAPTER
static u8 unit_flies(u8 i)
{
    const Unit *u = &st.unit[i];
    MoveConfig c;
    u8 f[3];
    cj_movement(common, u->job, st.movement[i], f);
    core_movement_config(&c, f, u->jump, core_status_current(&u->statuses, 2));
    return (u8)(c.kind == 0);
}
#endif

static void knockback(u8 a, u8 t)
{
    Unit *ua = &st.unit[a], *ut = &st.unit[t];
    s16 dx = (s16)ut->x - ua->x, dz = (s16)ut->z - ua->z, kx = ut->x, kz = ut->z;
    const Tile *s = &map_tiles[UNIT_CELL(ut)], *n;
    u16 cell,drop=0;u8 source_bound=0;
    if (st.dmg >= ut->hp || (!dx && !dz)) return;
#ifdef FFT_CHAPTER
    if (t == U_RAMZA || (ut->status_flags & STATUS_IMMORTAL)) return;   // never pushed
#endif
    if ((dx < 0 ? -dx : dx) > (dz < 0 ? -dz : dz)) kx += dx > 0 ? 1 : -1;
    else kz += dz > 0 ? 1 : -1;
#ifdef FFT_CHAPTER
    if(W->surface) {
        u8 side,selected;const u8 *src,*dst;
        if((u16)kx>=MAP_W||(u16)kz>=MAP_H)return;
        side=kx>ut->x?0:kx<ut->x?2:kz>ut->z?6:4;
        src=W->surface+((u16)(W->grid_row[ut->z]+ut->x)<<3)+4*node_layer(UNIT_CELL(ut));
        dst=W->surface+((u16)(W->grid_row[kz]+kx)<<3);
        selected=W->surface_flags&(SURFACE_ROOM|SURFACE_GRID_UPPER)?knock_layer(src,dst,side,&drop):knock_lower(src,dst,side,&drop);
        if(!selected||dst[4*selected-3]>2)return;   // water (its high bits) or a slope of 3
        cell=node_at(kx,kz,(u8)(selected-1));source_bound=1;
    } else
#endif
    {
        cell=node_at(kx,kz,node_layer(UNIT_CELL(ut)));
        if(cell>=MAP_N)cell=node_at(kx,kz,0);
    }
    n=cell<MAP_N?&map_tiles[cell]:RT_NULL;
    if (n && n->walk == 1 && (source_bound||(!n->water&&n->stand<=s->stand)) && !unit_at_cell((u8)cell)) {
        s16 fall = (source_bound?(s16)(drop>>1):(s16)((s->stand-n->stand)>>1)) - ut->jump;
        st.push = 1; st.kx = (u8)kx; st.kz = (u8)kz;
#ifdef FFT_CHAPTER
        st.push_cell=(u8)cell;
#endif
        // A FLYING target does not fall: it is pushed through the air and lands.
        // `battle_formula_calculate_knockback` sets NO_FALL_DAMAGE on a target
        // whose effective movement is Fly, and FALL_DAMAGE on it when it is a
        // Frog or a Chicken -- which `unit_flies` already answers, because the
        // status takes the capability away.
#ifdef FFT_CHAPTER
        if (fall > 0 && unit_flies(t)) fall = 0;
#endif
        if (fall > 0) st.dmg += (u16)((u32)fall * ut->max_hp / 10);
        if (st.dmg > 999) st.dmg = 999;
    }
}

