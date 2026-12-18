#ifndef FFT_STEP_PROFILE_H
#define FFT_STEP_PROFILE_H
// A walking step's rise and profile, from the path and the map's corners. Cold code: the
// campaign runs it once per path (path_menu.inc), the walk only reads the bytes (fft.c).
// The rise of walking step i where the two tiles meet, in half units: the far tile's edge
// facing back minus the near tile's edge facing it, each edge the sum of its two corners
// (x,z) (x+1,z) (x+1,z+1) (x,z+1). FFT compares these edges, not the tiles' centres
// (battle_move_update_walking_step_at_tile_edge): a gentle slope meeting its neighbour at the
// same height is walked whatever its centre (3DS report a43bd925, 2026-12-18: Ramza hopped
// twice down Orbonne's forecourt slope, 22 -> 20 -> 19 -> 16).
static s16 step_rise(u8 i)
{
    const u8 *a = map_tiles[PATH_CELL(i)].c, *b = map_tiles[PATH_CELL(i + 1)].c;
    s8 dx = (s8)(PATH_X(i + 1) - PATH_X(i)), dz = (s8)(PATH_Z(i + 1) - PATH_Z(i));
    if (dx > 0) return (s16)(b[0] + b[3]) - (s16)(a[1] + a[2]);
    if (dx < 0) return (s16)(b[1] + b[2]) - (s16)(a[0] + a[3]);
    if (dz > 0) return (s16)(b[0] + b[1]) - (s16)(a[2] + a[3]);
    return (s16)(b[2] + b[3]) - (s16)(a[0] + a[1]);
}

// Walking step i's profile (to path[i + 1]): bits 7-6 the kind -- 0 a walk, 1 a hop (FFT's hops,
// a rise of 2 half units or more at the edge, and jumps over a tile; a drop is walked off, as
// in FFT), 2 a direct move (a step to a tile that is NOT adjacent: Fly or Teleport, the only
// two that make one, movement_runtime.inc) -- and bits 5-0 a hop's peak over the straight line
// between the two stands, in pixels (3 a half unit): FFT steps up onto the higher tile, a world
// unit over it (battle_move_start_unit_climb_hop_step), so half the rise and one more; a rise
// of 8 half units or more is FFT's full jump, 24 world units over the landing; a jump over a
// tile keeps the old 8. The campaign makes it once per path (path_menu.inc: the walk reads
// W->path_step each frame, and the resident keeps no copy of this code).
static u8 step_profile(u8 i)
{
    s16 r, dx = (s16)PATH_X(i + 1) - PATH_X(i), dz = (s16)PATH_Z(i + 1) - PATH_Z(i);
    if (dx < 0) dx = -dx;
    if (dz < 0) dz = -dz;
    if (dx > 2 || dz > 2 || (dx && dz)) return 2 << 6; // (the old test, (u8)(d + 1) > 3, took
    if (dx == 2 || dz == 2) return 1 << 6 | 8;        // a leap towards +x or +z for a flight)
    if (!dx && !dz) return 0;                         // a failed Teleport stays
    r = step_rise(i);
    if (r < 2) return 0;
    r = r >= 8 ? (3 * r) / 2 + 12 : (3 * r) / 2 + 1;
    return (u8)(1 << 6 | (r > 63 ? 63 : r));
}
#endif
