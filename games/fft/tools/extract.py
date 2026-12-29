#!/usr/bin/env python3
"""Gariland's battlefield from the local Final Fantasy Tactics disc -> map.h, tiles.bin and the four views
fftv0.bin .. fftv3.bin, ZX0-packed (lib/zx0pack.py: ~10 KB each from 52 KB), never committed.

usage: extract.py DISC.cue [preview.png]       (writes map.h, tiles.bin and fftv*.bin here)
map.h and tiles.bin (the Tile array, 12 bytes a tile, read from ffti: interface.py):
Reads MAP/MAP022.GNS (the map's resource records), assembles the mesh (mesh_blob: the
primary record, type 0x2E01, plus any chunk it leaves to a state record) and
decodes its terrain block (pointer at 0x68): x and z counts, then 2 levels x z x x tiles of
8 bytes (byte 0 & 0x3F surface, 2 height, 3 slope height & 0x1F | depth << 5, 4 slope type,
6 flags: bit 0 blocked). Only level 0 is used (Gariland's level 1 is empty). Format: the
FFT modding community (adamrt/fft_toolkit src/terrain.c), checked on this map (RE_NOTES.md).
Views: the same mesh's textured polygons (pointer at 0x40; texture MAP022.8, 256 x 1024 4-bit;
16 palettes at 0x44) drawn with a depth buffer in the game's projection (24 x 12 tiles, 6 px
per height unit, 4x supersampled), averaged to the TI's pixels and cut into 4 greys by
luminance (thresholds from the whole map). One view = the scene of fft.h (SC_BYTES x SC_H):
light plane, dark plane, then twice (the frontmost depth of each image byte, then the next
one) a plane of depths (the view diagonal u + v of the tile the pixels belong to) and a plane
of the masks of those pixels: a unit is behind them when its own diagonal is smaller (fft.c
cover()). Two depths per byte are exact for 97.5 % of the bytes (Gariland, all views).
The same pass gives each tile's top and four walls a shade for the rotation frames (tiles.bin):
the mean grey of its pixels over the four views, rounded.
"""
import functools, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '../../../.claude/skills/ti-port-ps1/scripts'))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '../../../lib'))
from psxiso import Disc, walk   # noqa: E402
import zx0pack                  # noqa: E402

MAP = 22                                         # Magic City Gariland


def edge(sl, shift):
    return (sl >> shift) & 3


def corners(h, st, sl):
    """Heights of the corners (x,z) (x+1,z) (x+1,z+1) (x,z+1). The slope byte holds four 2-bit
    edges, N S W E from the top bits (0 low, 1 half, 2 high); N is +z and E is +x (checked:
    every incline's high side meets the neighbour at h + st)."""
    if not sl:
        return [h] * 4
    n, s, w, e = edge(sl, 6), edge(sl, 4), edge(sl, 2), edge(sl, 0)
    ends = {(0, 0): (s, w), (1, 0): (s, e), (1, 1): (n, e), (0, 1): (n, w)}
    whole = 2 in (n, s, w, e)
    out = []
    for c in ((0, 0), (1, 0), (1, 1), (0, 1)):
        a, b = ends[c]
        high = (2 in (a, b)) if whole else (a == 1 and b == 1)
        out.append(h + st if high else h)
    return out


def disc_files(cue):
    disc = Disc(cue)
    root = disc.sector(16)[156:190]
    files = []
    walk(disc, struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0], '', files)
    return disc, {p: (lba, size) for p, lba, size in files}


def gns_records(disc, files):
    """(type, sector, size) of MAP022.GNS's records until the end record."""
    gns = disc.read(*files['MAP/MAP%03d.GNS' % MAP])
    out = []
    for i in range(0, len(gns) - 20, 20):
        t = struct.unpack('<H', gns[i + 4:i + 6])[0]
        if t == 0x3101:
            break
        out.append((t,) + struct.unpack('<II', gns[i + 8:i + 16]))
    return out


def mesh_blob(disc, files):
    """The map's mesh, with every chunk its primary record leaves empty filled in.

    FFT spreads one mesh over the map's GNS records: the primary (type 0x2E01, or the
    first 0x2F01 for the many maps that carry no 0x2E01) holds the day/clear state, and
    each later state record (0x2F01/0x3001, one per time and weather) fills only the
    header pointers it overrides, inheriting the rest. Entrance to Death City (map 53)
    is the one map that leans on this for its geometry: its primary mesh gives the
    texture palettes (0x44) and the terrain (0x68) but leaves the polygon pointer
    (0x40) at 0, and its 1062 polygons live in the next record. Read alone, that
    primary draws nothing at all and the whole map measures as empty.

    The donor record is appended whole and the pointer rebased onto the copy, so every
    reader downstream still works on a single blob. For the 93 other maps the primary
    carries all three chunks and the blob is that record's bytes, byte for byte.
    """
    recs = [r for r in gns_records(disc, files) if r[0] in (0x2E01, 0x2F01, 0x3001)]
    want = [t for t in (0x2E01, 0x2F01, 0x3001) if any(r[0] == t for r in recs)][0]
    first = next(i for i, r in enumerate(recs) if r[0] == want)
    mesh = bytearray(disc.read(*recs[first][1:]))
    for off in (0x40, 0x44, 0x68):                   # geometry, texture palettes, terrain
        if struct.unpack_from('<I', mesh, off)[0]:
            continue
        for r in recs[first + 1:]:
            donor = disc.read(*r[1:])
            p = struct.unpack_from('<I', donor, off)[0]
            if p:
                struct.pack_into('<I', mesh, off, len(mesh) + p)
                mesh += donor
                break
    return bytes(mesh)


# The maps whose animated meshes are drawn, stopped where the original starts them: the TI turns
# nothing (user 2026-12-28, the windmill). They are painted over the finished look (look.base's
# `still`), which they would otherwise re-quantise. The other maps ignore theirs.
STILL_PARTS = {73: 'gears', 103: 'sails'}


def still_parts(mesh, m=None):
    """The polygons of map m's animated parts (mesh header 0x90..0xAC), each at the pose of its first
    instruction's keyframe (battle_map_load_saved_state_record); [] for a map not in STILL_PARTS."""
    import math
    if (MAP if m is None else m) not in STILL_PARTS:
        return []
    keys = struct.unpack_from('<I', mesh, 0x8c)[0] + 8
    steps = keys + 0x80 * 0x50 + 8                   # each part's 16 instructions of 4 bytes
    out = []
    for i, p in enumerate(struct.unpack_from('<8I', mesh, 0x90)):
        first = mesh[steps + 64 * i]
        if not p or not first:
            continue
        rx, ry, rz, _, *move = struct.unpack_from('<7h', mesh, keys + (first - 1) * 0x50)
        turn = np.eye(3)
        for axis, a in enumerate((rx, ry, rz)):      # libgte RotMatrix: X x Y x Z
            c, s, r = math.cos(a * math.pi / 2048), math.sin(a * math.pi / 2048), np.eye(3)
            u, w = ((1, 2), (2, 0), (0, 1))[axis]
            r[u, u], r[u, w], r[w, u], r[w, w] = c, -s, s, c
            turn = turn @ r
        out += [(np.rint(v @ turn.T + move), *q) for v, *q in polygons(mesh, p)]
    return out


def polygons(mesh, p=None):
    """The primary mesh's triangles (p: another geometry chunk's): (3 x (x, y, z), 3 x (u, v) or None, palette, page);
    quads ABCD split into ABC and BDC (the PS1's order). Untextured polygons are black."""
    p = p or struct.unpack_from('<I', mesh, 0x40)[0]
    ntt, ntq, nut, nuq = struct.unpack_from('<4H', mesh, p)
    o = p + 8
    def verts(n, k):
        nonlocal o
        a = np.array(struct.unpack_from('<%dh' % (n * k * 3), mesh, o), float).reshape(n, k, 3)
        o += n * k * 6
        return a
    tt, tq, ut, uq = verts(ntt, 3), verts(ntq, 4), verts(nut, 3), verts(nuq, 4)
    o += (ntt * 3 + ntq * 4) * 6                     # normals
    out = []
    for v in tt:
        b = mesh[o:o + 10]; o += 10
        out.append((v, [(b[0], b[1]), (b[4], b[5]), (b[8], b[9])], b[2] & 15, b[6] & 3))
    for v in tq:
        b = mesh[o:o + 12]; o += 12
        uv = [(b[0], b[1]), (b[4], b[5]), (b[8], b[9]), (b[10], b[11])]
        out.append((v[[0, 1, 2]], [uv[0], uv[1], uv[2]], b[2] & 15, b[6] & 3))
        out.append((v[[1, 3, 2]], [uv[1], uv[3], uv[2]], b[2] & 15, b[6] & 3))
    for v in ut:
        out.append((v, None, 0, 0))
    for v in uq:
        out.append((v[[0, 1, 2]], None, 0, 0)); out.append((v[[1, 3, 2]], None, 0, 0))
    return out



def terrain(mesh, nx, nz):
    """Per tile and level: walkability and standable top, over BOTH terrain levels.

    walk 0 blocked, 1 ordinary, 2 crossed but never stopped on. FFT gives a walk-2
    tile the standing geometry's own height, not the ground's: Sweegy's trees are
    tiles of height 17-18 over ground near 4.

    Two things that flag does NOT say, both learned the hard way (c2-pipeline.md):

    - a tile with no second level carries eight zero bytes, and reading that as an
      ordinary tile of height 0 collapses the ground under everything. Map 3 has
      117 absent level-1 entries of 117, Chapel of Orbonne 116 of 140.
    - walk 2 is not decoration, it is "you cannot stop here", and you cannot stop
      on a WALL either. So a flagged tile is decoration when it RISES above the
      ordinary ground around it -- one level with the ground carries nothing, and
      Araguay flags two such tiles beside a trunk -- and when its 4-connected
      component among the rising ones is FREE-STANDING: a wall is the room's
      enclosure and runs along the map's edge, furniture stands in the middle.
      A single tile is always free-standing, since three of Araguay's five trees
      grow at the very edge of the map.

      That splits the Chapel of Orbonne's one 33-tile component spanning 13x10 on
      the border, and the Book Storage's 10x2 back wall, from the Book Storage's
      three 2x1 bookcases in the middle of the room and Sweegy's five lone trees.
    """
    p0 = struct.unpack('<I', mesh[0x68:0x6C])[0]
    n = nx * nz
    walk = [0] * n
    top = [None] * n
    flagged = {}
    for level in (0, 1):
        base = p0 + 2 + 8 * n * level
        for i in range(n):
            b = mesh[base + 8 * i:base + 8 * i + 8]
            if not any(b):            # this tile has no such level
                continue
            w = 0 if b[6] & 0x01 else 2 if b[6] & 0x02 else 1
            h = max(corners(b[2], b[3] & 0x1F, b[4] if (b[3] & 0x1F) else 0))
            if w == 2:
                flagged[(i % nx, i // nx)] = h
            elif w == 1 and (top[i] is None or h > top[i]):
                top[i] = h
                walk[i] = 1
    rising = {}
    for (x, z), h in flagged.items():
        near = [top[(z + dz) * nx + x + dx]
                for dz in (-1, 0, 1) for dx in (-1, 0, 1)
                if 0 <= x + dx < nx and 0 <= z + dz < nz
                and top[(z + dz) * nx + x + dx] is not None]
        if near and h > max(near):
            rising[(x, z)] = h
    props = []
    for comp in components(rising):
        edge = any(x in (0, nx - 1) or z in (0, nz - 1) for x, z in comp)
        if len(comp) > 1 and edge:
            continue                  # the room's own enclosure, not furniture
        props += [(x, z, rising[(x, z)]) for x, z in comp]
    return walk, top, props


def components(cells):
    """The 4-connected components of a set of (x, z) tiles."""
    seen, out = set(), []
    for c in cells:
        if c in seen:
            continue
        stack, comp = [c], []
        seen.add(c)
        while stack:
            x, z = stack.pop()
            comp.append((x, z))
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (x + dx, z + dz)
                if q in cells and q not in seen:
                    seen.add(q)
                    stack.append(q)
        out.append(comp)
    return out


def prop_polygons(polys, top, props, nx, nz, grow=0.75):
    """Every polygon standing over a decorative tile, trunk and overhanging canopy.

    Removing part of a prop saves nothing: the rest draws the same silhouette and no
    span moves (measured on Sweegy, 48 of 144 tree polygons removed changed the stream
    by zero bytes).

    The ground under the prop is kept: only geometry above the HIGHEST standable
    neighbour goes. FFT gives the prop tile the prop's own height, so the ground
    under it has to be guessed from around it, and the lowest neighbour guesses too
    low -- it took the ground out from under Sweegy's and Araguay's trees and left
    white holes in the floor. The highest neighbour leaves no stump on either. A
    hole that survives this is in the source: the Book Storage's floor under a
    bookcase has no polygon of its own, the object's base draws it.
    """
    out = []
    for x0, z0, _ in props:
        ground = [top[(z0 + dz) * nx + x0 + dx]
                  for dz in (-1, 0, 1) for dx in (-1, 0, 1)
                  if 0 <= x0 + dx < nx and 0 <= z0 + dz < nz
                  and top[(z0 + dz) * nx + x0 + dx] is not None]
        floor = max(ground) if ground else 0
        cx, cz = x0 + .5, z0 + .5
        for i, q in enumerate(polys):
            v = q[0]
            x, z = v[:, 0].mean() / 28, v[:, 2].mean() / 28
            if abs(x - cx) <= grow and abs(z - cz) <= grow and (-v[:, 1] / 12).max() > floor:
                out.append(i)
    return sorted(set(out))


def card_polygons(polys, tex, pal, clear=.05):
    """The decor cards: upright textured polygons with transparent texels (colour 0), FFT's
    way of drawing shrubs, cacti and foliage as crossed billboards -- Gariland's 32
    bushes (palette 7), Zeklaus's 64 cactus triangles (palette 9, page 2: the C2
    control's own), Sweegy's 176 leaves. Terrain textures are opaque, so the colour-0
    share of a polygon's UV triangle (a 45-point barycentric grid) separates them; a
    lone polygon of a palette and page is an opaque texture's stray edge, not a card.
    The C2 direction draws a 1 px white silhouette around them (look.outline_mask)."""
    t = np.linspace(0, 1, 9)
    a, b = np.meshgrid(t, t)
    inside = a + b <= 1
    a, b = a[inside], b[inside]
    c = 1 - a - b
    found = []
    for i, (v, uv, pl, pg) in enumerate(polys):
        if uv is None:
            continue
        uv = np.asarray(uv, float)
        U = np.clip((a * uv[0][0] + b * uv[1][0] + c * uv[2][0]).astype(int), 0, 255)
        V = np.clip((a * uv[0][1] + b * uv[1][1] + c * uv[2][1]).astype(int), 0, 255) + pg * 256
        if (pal[pl][tex[V, U]] == 0).mean() <= clear:
            continue
        p3 = np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1) / 28           # tiles, height in the same unit
        n = np.cross(p3[1] - p3[0], p3[2] - p3[0])
        if abs(n[2]) < .3 * (np.linalg.norm(n) or 1):        # upright: a card, not a grate
            found.append((i, pl, pg))
    groups = {}
    for i, pl, pg in found:
        groups.setdefault((pl, pg), []).append(i)
    return sorted(i for g in groups.values() if len(g) > 1 for i in g)


# FFT leaves the skirt under a map's terrain untextured, and polygons() draws an
# untextured polygon black. The PS1's camera never shows it; our four orientations
# do, and on a cliff map it fills the screen -- Zirekile Falls reads as 13,410
# pixels of black with its waterfall a sliver at the top. Dropping it is approved
# art direction (2026-11-25): it frees more depth than every crop put together
# (20 of 27 structural maps fit on it alone), and a large black mass is dead
# weight on a 160x100 four-grey LCD. The playable surface is untouched; what
# changes is that a map no longer sits on a solid block.
DROP_UNDERSIDE = True


# ...but the drop was a DEPTH remedy, and a map that never needed it kept paying
# for one (user 2026-11-26: "c'est quand meme plus joli avec"). These are the
# maps whose worst view stays under FFT_CORE_DEPTH_MAX with the skirt in place,
# measured by tools/underside_census.py on the shipping windows (this file's
# MAP_CROP and PROPS_DROPPED), so each line is a measurement, not a preference.
# Putting it back costs archive bytes and nothing else: the colour planes are raw
# and always SC_HMAX rows, so only the ZX0 depth grows -- 357 bytes on Gariland,
# 1,439 on Orbonne Monastery, 4,077 measured over the nine Chapter I maps.
# Quantisation does not move: views() already measures its percentiles on the
# full geometry (`quant_polys`), which is why the C2 treatment was reviewed
# against the picture WITH the skirt.
# 72 of the 109 maps of the depth census, every number measured. Deliberately
# absent among Chapter I's: Slums in Dorter 21,792, Fovoham Plains 19,480,
# Sweegy Woods 19,104, all over 18,520; the whole refused list is in the census
# output. Orbonne Monastery is in by 40 bytes and Gariland by 216, so re-run the
# census before changing either one's window or its props. Maps outside Chapter I
# are measured on the cheapest SC_HMAX window, not on an approved crop they do
# not have yet: re-measure a map when it is actually extracted.
KEEP_UNDERSIDE = {
    2, 4, 8, 9, 11, 13, 14, 18, 19, 20, 21, 22, 23, 24, 25, 27, 31, 34,
    35, 36, 37, 38, 40, 41, 43, 45, 46, 49, 52, 53, 55, 56, 57, 59, 60,
    63, 64, 65, 68, 69, 70, 71, 73, 75, 76, 77, 78, 79, 82, 84, 85, 86,
    89, 90, 91, 92, 93, 94, 96, 101, 102, 103, 104, 105, 106, 109,
    110, 111, 112, 113, 115,
}
# NOGIAS (107) left 2026-12-09: on extract.frame()'s whole canvas (its top 74 rows were
# clipped before) it is 400 bytes over with the skirt, 3,608 under without it.


# Scene crops the authoring pass has approved, as (rows, offset): keep `rows`
# scene rows starting `offset` rows below the view's FIRST LIT ROW -- the same
# reference `depth_budget` and `crop_review` use, not row 0 of the canvas.
#
# A map whose excess is terrain can only give up scene rows, and the two ends are
# not symmetric: above the scene the camera has CAM_MT = 39 virtual blank rows
# (camera_clamp.h), below it has none, so a row cut off the bottom takes ground a
# unit stands on. Each of these was reviewed on the picture
# (cosmetic_prop_review.py's sibling, crop_review.py) and approved 2026-11-25.
# Three cost nothing at all; three cost head rows and no ground. North Wall of
# Bethla is deliberately absent: it was the only one that would have lost ground,
# and FFT_CORE_DEPTH_MAX was raised 32 bytes for it instead.
#
# The offsets are on extract.frame()'s canvas (2026-12-09): the old one clipped a tall map
# above row 0, so these windows were reviewed without the rows that canvas never drew --
# each offset was moved by them (and by the 2-row rim above a map without its underside),
# the same pixels stay in every window. Where it grew a lot (Dorter Slums 26 -> 60, Yardow
# 10 -> 62, Orbonne's chapel 22 -> 74, Colliery 2F 21 -> 67), the window cuts more above
# than its comment says: re-review them in the Studio, which shows the whole map now.
MAP_CROP = {
    16:  (176, 33),   # Inside of Limberry Castle: 18,480, nothing lost
    26:  (195, 62),   # Weapon storage of Yardow: 18,404, nothing lost
    32:  (194, 60),   # Slums in Dorter: 18,480, 60 head rows of view 2 drawn from the archive (build.HEADS)
    62:  (180, 74),   # Chapel of Orbonne: 18,432, the empty vault above the room
    103: (202, 18),   # Windmill Shed: 14,296, the sails' 18 head rows of view 3 drawn from the archive (build.HEADS)
    88:  (198, 32),   # Finath River: 18,464, 6 head rows
    100: (164, 58),   # Public Cemetery: 18,472, 16 head rows
    # The five battle maps still over the cap once the underside goes (2026-12-09: the user
    # asked for them hard-coded, as Sweegy's tree; crop_review.py's windows, each map's ONE
    # dearest view decides for all four, no prop to give up). Reviewed again in the Studio.
    28:  (186, 8),    # Colliery 1F: 18,520, nothing clipped
    29:  (193, 67),   # Colliery 2F: 18,468, heads up to 47 rows above clipped (37 at full height)
    30:  (186, 38),   # Colliery 3F: 18,504, heads up to 12 rows above clipped (2 at full height)
    108: (159, 2),    # VOYAGE: 18,516, 38 ROWS OF GROUND LOST BELOW: a per-view crop would spare it
    114: (181, 2),    # END: 18,508, 4 rows of ground lost below
}

# What a crop costs a unit, for the Studio's concession line (crop_review.py's numbers).
MAP_CROP_COST = {
    28: 'rien de coupé',
    29: 'têtes coupées jusqu\'à 47 lignes au-dessus (37 sans recadrage)',
    30: 'têtes coupées jusqu\'à 12 lignes au-dessus (2 sans recadrage)',
    108: '38 lignes de sol perdues en bas : une unité au bord avant est coupée ; '
         'recadrer la seule vue 2 l\'éviterait',
    114: '4 lignes de sol perdues en bas',
}


# P1.1 (STUDIO_PLAN.md): a map's geometry decisions live in its Studio record
# (manifest/maps/NNN.json, FFT_STUDIO_MAP_1) once it has one, approved or locked by the
# user; a proposal changes nothing until approved. The three constants above are the legacy
# seed, still in force for a map without a record (and `fft-studio check` asserts the two
# shipped maps' records agree with them). OVERRIDE lets a measuring tool try a variant
# without touching either; USE_RECORDS = False restores the constants alone (a census of
# the legacy decisions).
RECORDS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'manifest', 'maps')
USE_RECORDS = True
OVERRIDE = {}                                   # (map, key): value, for measurements
_records = {}
SCENE_TRIM = None                               # map -> the trim of the scenes played on it, None for a
                                                # combat map: set by the map Studio (mapstudio.scene_trim)


def legacy(m, key):
    """The constant's decision for map m, read from the module globals at call time (tools
    reassign them to measure)."""
    if key == 'underside':
        return 'keep' if m in KEEP_UNDERSIDE else 'drop'
    if key == 'crop':
        return list(MAP_CROP[m]) if m in MAP_CROP else None
    if key == 'props_dropped':
        return [list(t) for t in PROPS_DROPPED.get(m, [])]
    if key == 'trim':
        return SCENE_TRIM(m) if SCENE_TRIM else None     # combat maps: nothing trimmed (the Scene Studio's)
    raise KeyError(key)


def record_decision(m, key):
    """(found, value) of the record's decision in force, cached by file mtime."""
    path = os.path.join(RECORDS, '%03d.json' % m)
    try:
        stamp = os.stat(path).st_mtime_ns
    except FileNotFoundError:
        return False, None
    if _records.get(m, (None,))[0] != stamp:
        import json
        with open(path) as f:
            _records[m] = (stamp, json.load(f))
    import decision_rule
    return decision_rule.in_force(_records[m][1].get('decisions', {}).get(key))


def decision(m, key):
    """A geometry decision of map m: OVERRIDE, else its record, else the legacy constant."""
    if (m, key) in OVERRIDE:
        return OVERRIDE[(m, key)]
    if USE_RECORDS:
        found, value = record_decision(m, key)
        if found:
            return value
    return legacy(m, key)


def shipped_polygons(mesh, nx, nz, m=None):
    """The polygon set the views are built from: the source's, less this map's
    approved prop drops and, when DROP_UNDERSIDE, its untextured skirt.

    Every consumer must use this. isometric_style.prepare_iso() built its own set
    straight from polygons() and so kept the skirt after views() stopped drawing
    it, which made campaign_scenery.py's "depth/mask changed" assertion fire."""
    polys = polygons(mesh)
    drop = set(dropped_props(mesh, nx, nz, m))
    if DROP_UNDERSIDE and decision(MAP if m is None else m, 'underside') != 'keep':
        drop |= {i for i, q in enumerate(polys) if q[1] is None}
    drop |= trimmed(polys, nx, nz, decision(MAP if m is None else m, 'trim'))
    return [q for i, q in enumerate(polys) if i not in drop] if drop else polys


def trimmed(polys, nx, nz, trim, rot=None):
    """The polygons a scene map's trim drops (the Scene Studio, studio/SCENE_STUDIO.md): with
    trim = {view, walls, hmax}, the walls standing on the `walls` tile rows nearest view's
    camera (polygons more than one height unit tall, as the chapel's cutaway, opening_assets) and
    everything above height `hmax`. `walls` is one count for both camera sides or a pair
    [left, right] (the screen's left side is the view's u axis, its right side w): a wall on
    the row line itself is cut (the line in front of the actors). With "caps" (the Scene
    Studio's default crop, 2026-12-21; the shipped chapel has none, its picture byte for byte),
    whatever stands on those rows more than one unit above its tile's lowest polygon goes too:
    the flat tops of the cut walls, beams, sills and upper floors that stayed floating in
    mid-air (the user: Lesalia's wall tops, Lionel's black bars, Bethla's floor slabs), and so does
    what lies within one unit of `hmax`, a wall's top with no floor under it on its tile (00D: a
    black slab in front of Ramza by his father's bed, 2026-12-28); the floor stays. With "tops", those rows lose only what stands wholly above that height (the chapel's
    cornice, its walls whole up to the vault). With "lids", the flat tops painted with one single texel go: the black
    lids of a room's walls, unseen on the PS1's black, which an indoor scene would ring in grey (037). None (every combat map): nothing.

    A scene map in the map Studio has a cut per view and scene, {views: {rot: [trim or None]}}:
    view rot loses what all its scenes cut; without rot nothing goes (mapstudio.geometry keeps
    one polygon list for the four views)."""
    if trim and 'views' in trim:
        cuts = trim['views'].get(rot)
        return set.intersection(*[trimmed(polys, nx, nz, c) for c in cuts]) if cuts else set()
    if not trim:
        return set()
    rot, walls, hmax = trim.get('view', 0), trim.get('walls', 0), trim.get('hmax')
    wu, ww = walls if isinstance(walls, (list, tuple)) else (walls, walls)
    low = {}
    if (wu or ww) and trim.get('caps'):
        for v, *_ in polys:
            t = (int(v[:, 0].mean() / 28), int(v[:, 2].mean() / 28))
            low[t] = min(low.get(t, 1e9), (-v[:, 1] / 12).min())
    out = set()
    for i, q in enumerate(polys):
        v = q[0]
        x, z, h = v[:, 0].mean() / 28, v[:, 2].mean() / 28, -v[:, 1] / 12
        if hmax is not None and h.max() > hmax:
            out.add(i)
            continue
        if trim.get('lids') and h.min() > 1 and h.max() == h.min() and q[1] and len(set(map(tuple, q[1]))) == 1:
            out.add(i)
            continue
        if wu or ww:
            # the camera's side: the view's screen depth grows with u + w (opening_assets' table)
            u, w = ((x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x))[rot]
            near_u = wu and u > (nx if rot in (0, 2) else nz) - wu - .01
            near_w = ww and w > (nz if rot in (0, 2) else nx) - ww - .01
            if (near_u or near_w) and (h.max() - h.min() > 1 or low and h.min() > low[(int(x), int(z))] + 1
                                       or low and hmax is not None and h.min() >= hmax - 1
                                       or h.min() >= trim.get('tops', 1e9)):
                out.add(i)
    return out


def crop_window(m, lo, content):
    """(first row, rows) of this map's approved scene window, or the full content."""
    c = decision(m, 'crop')
    if not c:
        return lo, content
    rows, offset = c
    if offset + rows > content:
        raise ValueError('map %d: approved crop %d rows at +%d exceeds %d content rows'
                         % (m, rows, offset, content))
    return lo + offset, rows


# Props the authoring pass has approved dropping, as the tiles they stand on.
# A map over FFT_CORE_DEPTH_MAX whose excess is carried by free-standing scenery
# gives up the FEWEST props that clear it, never all of them: what a prop costs
# is whether it widens a row's span, so one inside the silhouette is free.
# Each line is a decision reviewed on the picture (cosmetic_prop_review.py
# --minimal) and measured by depth_budget.minimal_props(). Dropping these tiles'
# geometry is the only thing this does; no other map is touched.
# Once the underside goes, almost nothing else has to. Roof of Riovanes (24
# spare), Murond Holy Place (1,272) and Araguay Woods (2,160) keep every prop
# they had, so their entries are gone: the bell towers and all five trunks stay.
PROPS_DROPPED = {
    74: [(9, 10)],     # Sweegy Woods: its tallest tree alone, 19,000 -> 16,272 (2,216 spare)
}


def dropped_props(mesh, nx, nz, m=None):
    """Polygon indices this map's approved prop drops remove, [] for every other map."""
    tiles = [tuple(t) for t in decision(MAP if m is None else m, 'props_dropped')]
    if not tiles:
        return []
    _, top, props = terrain(mesh, nx, nz)
    by_tile = {(x, z): (x, z, h) for x, z, h in props}
    missing = [t for t in tiles if t not in by_tile]
    if missing:
        raise ValueError('map %d: no prop on tile(s) %s' % (MAP if m is None else m, missing))
    return prop_polygons(polygons(mesh), top, [by_tile[t] for t in tiles], nx, nz)


K = 4                                           # supersampling
SC_W, SC_OY, BG = 320, 64, 40.0                 # fft.h: SC_BYTES * 8, SC_OY; background marker
SOURCE_CAMERA = False                          # historical controls retain their archived views
SC_OY0 = SC_OY                                 # Gariland's: fft.h HU * MAXH + 4, MAXH 10

# The canvas a map's views are drawn on. fft.h places a view's top with Gariland's SC_OY
# (MAXH 10) and sizes it from the map's own height, so a tall map ran above row 0 -- 39 of
# the combat maps, up to 74 rows (Roof of Riovanes, Zirekile Falls 68: high ground units
# stand on) -- and a low wide one below its last row (Mandalia 26 rows of its front, Zeklaus
# and Zigolis 32). Every other map is framed on its real bounds, underside included: OY
# grows by what the top needs (the chapter's sc_top goes down by as much: s16, fft.c
# scene_y), SC_H by what the bottom needs. The two shipped maps keep their canvas, their
# banks' windows are on it (Orbonne's towers cut by approval, opening_assets.py).
FRAME_SHIPPED = (22, 56)


def frame(mesh, nx, nz, maxh, m=None):
    """(oy, sc_h): the scene y of view tile (0, 0) at height 0, and the canvas rows."""
    m = MAP if m is None else m
    oy, sc_h = SC_OY0, 6 * (nx + nz) + 6 * maxh + 8
    if m not in FRAME_SHIPPED:
        import map_budget
        b = map_budget.bounds(polygons(mesh) + still_parts(mesh, m), nx, nz)
        y0 = min(t[2] for t in b) - SC_OY + SC_OY0          # bounds() reads the global SC_OY
        y1 = max(t[3] for t in b) - SC_OY + SC_OY0
        oy += max(0, int(np.ceil(4 - y0)))
        sc_h = max(sc_h, int(np.ceil(y1)) + oy - SC_OY0 + 4)
    return oy, sc_h


# A map drawn without its underside gets a black rim of RIM_NO_UNDERSIDE TI pixels around
# its terrain instead (user 2026-12-09, 2 px picked over 3): it stops floating on the white,
# and the rim costs no depth byte (background, outside the coverage) and no terrain pixel.
# The terrain alone: a tree or a tower standing on the edge gets no rim of its own.
RIM_NO_UNDERSIDE = 2


def quant_polygons(mesh, textured=False):
    """The geometry the grey thresholds are measured on: the whole of it, skirt included
    (dropping it re-quantised Gariland: the roofs went black), or its textured polygons
    alone when that collapses them (quant_thresholds)."""
    polys = polygons(mesh)
    return [q for q in polys if q[1] is not None] if textured else polys


def quant_thresholds(measure, pcts=(25, 55, 82)):
    """The grey thresholds from measure(textured) -> (small, bg): on the whole geometry,
    unless they are not strictly increasing -- the black skirt over most of the view, as on
    Zirekile Falls (82 % of view 0: all three at 0, the terrain all white, in the views and
    the Studio alike, 2026-12-09) -- then on the textured polygons alone. Every map whose
    thresholds were sound keeps them, and so the look it was reviewed with."""
    small, bg = measure(False)
    q = np.percentile(small[~bg], pcts)
    if not (q[0] < q[1] < q[2]):
        small, bg = measure(True)
        q = np.percentile(small[~bg], pcts)
    return q


def ground_polygons(mesh, nx, nz, m=None, rot=None):
    """The terrain the rim follows: the source's polygons less every prop (terrain()'s
    decorative tiles: trees, cacti, towers) and, when dropped, the skirt."""
    polys = polygons(mesh)
    _, top, props = terrain(mesh, nx, nz)
    drop = set(prop_polygons(polys, top, props, nx, nz))
    if DROP_UNDERSIDE and decision(MAP if m is None else m, 'underside') != 'keep':
        drop |= {i for i, q in enumerate(polys) if q[1] is None}
    drop |= trimmed(polys, nx, nz, decision(MAP if m is None else m, 'trim'), rot)
    return [q for i, q in enumerate(polys) if i not in drop]


def rim(ground, bg, n):
    """The background pixels within n TI pixels of the terrain (4-connected steps: a clean
    stair on the 2:1 isometric edges, no blob at the corners)."""
    from scipy import ndimage
    return ndimage.binary_dilation(ground, ndimage.generate_binary_structure(2, 1), iterations=n) & bg


def render(polys, tex, pal, rot, nx, nz, sc_h, return_depth=False, return_index=False, return_poly=False):
    """One view at K x the TI's pixels: luminance (BG outside the map), the view diagonal of
    the tile each pixel belongs to (-1 outside) and its face: world tile * 5 + 0 top, 1 +x,
    2 -x, 3 +z, 4 -z wall (-1 outside the grid). return_index adds each pixel's source
    colour, palette * 16 + index (-1 untextured or outside: the water's palettes); return_poly
    then each pixel's polygon, its index in polys (-1 outside)."""
    W, H = SC_W * K, sc_h * K
    lum = np.full((H, W), BG); diag = np.full((H, W), -1, np.int16); zb = np.full((H, W), -1e9)
    face = np.full((H, W), -1, np.int16); cidx = np.full((H, W), -1, np.int16)
    pid = np.full((H, W), -1, np.int32) if return_poly else None
    lpal = (pal & 31) * .299 + (pal >> 5 & 31) * .587 + (pal >> 10 & 31) * .114
    lpal = lpal * 255 / 31
    vh = nx if rot & 1 else nz
    cam = np.array([1.0, 1.0, 2 * 12 / 28])     # towards the camera in (u, v, height in tiles)
    for pi, (v, uv, pl, pg) in enumerate(polys):
        x, z, h = v[:, 0] / 28, v[:, 2] / 28, -v[:, 1] / 12
        u, w = [(x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x)][rot]
        sx = (u - w + vh) * 12 * K
        if SOURCE_CAMERA: sx = SC_W * K - sx
        sy = (SC_OY + (u + w) * 6 - h * 6) * K; d = u + w + 2 * h
        # the tile of a face: its centre pushed into the solid (a wall belongs to the tile
        # behind it, whose side it is)
        p3 = np.stack([u, w, h * 12 / 28], 1)
        n = np.cross(p3[1] - p3[0], p3[2] - p3[0])
        if np.dot(n, cam) < 0: n = -n
        n = n / (np.linalg.norm(n) or 1)
        c = p3.mean(0) - .05 * n
        ut, wt = int(np.floor(c[0])), int(np.floor(c[1]))
        td = ut + wt
        xt, zt = [(ut, wt), (wt, nz - 1 - ut), (nx - 1 - ut, nz - 1 - wt), (nx - 1 - wt, ut)][rot]
        fc = -1
        if 0 <= xt < nx and 0 <= zt < nz:
            f = 0
            if abs(n[2]) < .2:                         # a wall: its outward normal in the world
                dx, dz = [(n[0], n[1]), (n[1], -n[0]), (-n[0], -n[1]), (-n[1], n[0])][rot]
                f = (1 if dx > 0 else 2) if abs(dx) > abs(dz) else (3 if dz > 0 else 4)
            fc = (zt * nx + xt) * 5 + f
        x0, x1 = max(int(np.floor(sx.min())), 0), min(int(np.ceil(sx.max())) + 1, W)
        y0, y1 = max(int(np.floor(sy.min())), 0), min(int(np.ceil(sy.max())) + 1, H)
        if x0 >= x1 or y0 >= y1:
            continue
        X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5)
        (ax, bx, cx), (ay, by, cy) = sx, sy
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-9:
            continue
        l0 = ((by - cy) * (X - cx) + (cx - bx) * (Y - cy)) / den
        l1 = ((cy - ay) * (X - cx) + (ax - cx) * (Y - cy)) / den
        l2 = 1 - l0 - l1
        m = (l0 >= -1e-6) & (l1 >= -1e-6) & (l2 >= -1e-6)
        D = l0 * d[0] + l1 * d[1] + l2 * d[2]
        m &= D > zb[y0:y1, x0:x1]
        if uv is None:
            col = np.zeros(X.shape); ci = np.full(X.shape, -1)
        else:
            U = np.clip((l0 * uv[0][0] + l1 * uv[1][0] + l2 * uv[2][0]).astype(int), 0, 255)
            V = np.clip((l0 * uv[0][1] + l1 * uv[1][1] + l2 * uv[2][1]).astype(int), 0, 255) + pg * 256
            idx = tex[V, U]
            m &= pal[pl][idx] != 0                     # colour 0: transparent
            col = lpal[pl][idx]; ci = pl * 16 + idx
        zb[y0:y1, x0:x1][m] = D[m]; lum[y0:y1, x0:x1][m] = col[m]; diag[y0:y1, x0:x1][m] = td
        face[y0:y1, x0:x1][m] = fc; cidx[y0:y1, x0:x1][m] = ci[m]
        if return_poly: pid[y0:y1, x0:x1][m] = pi
    out = (lum, diag, face, zb) if return_depth else (lum, diag, face)
    out = out + (cidx,) if return_index else out
    return out + (pid,) if return_poly else out


def views(disc, files, nx, nz, maxh, preview=None, quantize=None, decorate=None):
    """Pack four views. An optional offline quantizer changes colours only;
    coverage/depth packing and the default Gariland conversion stay identical.
    """
    recs = gns_records(disc, files)
    tex_rec = next(r for r in recs if r[0] == 0x1701)              # the first: day, no weather
    t = np.frombuffer(disc.read(tex_rec[1], tex_rec[2]), np.uint8)
    tex = np.empty((1024, 256), np.uint8)
    tex[:, 0::2] = (t & 15).reshape(1024, 128); tex[:, 1::2] = (t >> 4).reshape(1024, 128)
    mesh = mesh_blob(disc, files)
    pal = np.array(struct.unpack_from('<256H', mesh, struct.unpack_from('<I', mesh, 0x44)[0])).reshape(16, 16)
    quant_polys = polygons(mesh)             # see the percentiles below
    polys = shipped_polygons(mesh, nx, nz)
    global SC_OY
    old_oy = SC_OY
    SC_OY, sc_h = frame(mesh, nx, nz, maxh)                        # fft.h SC_OY / SC_H, whole map
    rimmed = DROP_UNDERSIDE and decision(MAP, 'underside') != 'keep'
    ground = ground_polygons(mesh, nx, nz) if rimmed else None
    try:
        return _views(polys, quant_polys, ground, tex, pal, nx, nz, sc_h, preview, quantize, decorate)
    finally:
        SC_OY = old_oy


def _views(polys, quant_polys, ground, tex, pal, nx, nz, sc_h, preview, quantize, decorate):
    out, q = [], None
    gsum, gcnt = np.zeros(nx * nz * 5), np.zeros(nx * nz * 5)
    for rot in range(4):
        rendered = render(polys, tex, pal, rot, nx, nz, sc_h, return_depth=decorate is not None)
        lum, diag, face = rendered[:3]
        small = lum.reshape(sc_h, K, SC_W, K).mean((1, 3))
        bg = (lum == BG).reshape(sc_h, K, SC_W, K).mean((1, 3)) > .5
        if quantize is None:
            if q is None:                                          # the whole map, view 0
                # The thresholds are percentiles of the view's own pixels, so
                # removing the underside would re-quantise the WHOLE map: on
                # Gariland the roofs went black. Measure them on the geometry
                # the approved C2 treatment was reviewed against, and let the
                # removal change only what is drawn.
                def measure(textured, rot=rot):
                    qp = [p for p in quant_polys if p[1] is not None] if textured else quant_polys
                    ql = render(qp, tex, pal, rot, nx, nz, sc_h)[0] if qp is not polys else lum
                    return (ql.reshape(sc_h, K, SC_W, K).mean((1, 3)),
                            (ql == BG).reshape(sc_h, K, SC_W, K).mean((1, 3)) > .5)
                q = quant_thresholds(measure)
            g = np.where(small > q[2], 0, np.where(small > q[1], 1, np.where(small > q[0], 2, 3)))
        else:
            g = quantize(small, bg)
        g[bg] = 0                                                  # white around the map (the user's pick over light grey)
        if decorate is not None:
            g = decorate(g, bg, rendered[3], rot, polys, tex, pal)
            g[bg] = 0
        if ground is not None:                                     # no underside: the rim
            gl = render(ground, tex, pal, rot, nx, nz, sc_h)[0]
            on = (gl != BG).reshape(sc_h, K, SC_W, K).mean((1, 3)) >= .5
            g[rim(on, bg, RIM_NO_UNDERSIDE)] = 3
        fc = face[K // 2::K, K // 2::K]                            # each face's mean grey
        seen = (fc >= 0) & ~bg
        gsum += np.bincount(fc[seen], g[seen], nx * nz * 5); gcnt += np.bincount(fc[seen], None, nx * nz * 5)
        d = diag[K // 2::K, K // 2::K]                             # each pixel's centre
        bits = 0x80 >> (np.arange(SC_W) & 7)
        def pack(a):
            return np.bitwise_or.reduceat(np.where(a, bits, 0), np.arange(0, SC_W, 8), axis=1).astype(np.uint8)
        layers = []
        for _ in range(2):                                         # the two frontmost depths
            thr = d.reshape(sc_h, SC_W // 8, 8).max(2)
            front = (d == np.repeat(thr, 8, 1)) & (d >= 0)
            layers += [np.maximum(thr, 0).astype(np.uint8), pack(front)]
            d = np.where(front, -1, d)
        out.append(b''.join(a.tobytes() for a in [pack(g & 1), pack(g >> 1)] + layers))
        if preview:
            from PIL import Image
            Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[g]).save(preview.replace('.png', '%d.png' % rot))
    # shades of the rotation frames (art.py turn_pat): the mean grey rounded, 0..3; a face never
    # seen takes its tile's seen walls, else its top
    shade = np.where(gcnt > 0, np.rint(gsum / np.maximum(gcnt, 1)), -1).reshape(nx * nz, 5)
    for t in shade:
        walls = t[1:][t[1:] >= 0]
        t[0] = t[0] if t[0] >= 0 else 3
        t[1:][t[1:] < 0] = np.rint(walls.mean()) if len(walls) else t[0]
    return out, shade.astype(int)


def rowxor_masks(raw):
    """The former chapter views (V2/V3): each occlusion mask row (planes 3 and 5) XORed with
    the row above before ZX0; ragged_depth() replaced them."""
    p = np.frombuffer(raw, np.uint8).reshape(6, -1, 40).copy()
    for k in (3, 5):
        p[k, 1:] ^= p[k, :-1].copy()
    return p.tobytes()


def unrowxor_masks(raw):
    """rowxor_masks() undone (the former V2/V3 banks, converted by view_split.py)."""
    p = np.frombuffer(raw, np.uint8).reshape(6, -1, 40).copy()
    for k in (3, 5):
        for y in range(1, p.shape[1]):
            p[k, y] ^= p[k, y - 1]
    return p.tobytes()


def ragged_depth(raw, row_bytes=40):
    """The depth/mask planes of a 6-plane view as a chapter view's depth stream, unpacked by
    fft.c depth_rows(): a 4-byte record per scene row (u16 0, filled with the row's offset by
    the decoder; u8 x0, u8 w: the even byte span holding the row's mask bits), then each of the
    four planes as its rows' spans one after the other, every mask byte XORed with the byte
    above where both rows' spans cover it (~6 KB less than XORed full rows after ZX0). Bytes
    outside the span are never read (their masks are zero): about half of a full view's RAM."""
    p = np.frombuffer(raw, np.uint8).reshape(6, -1, row_bytes)[2:]
    spans = []
    for y in range(p.shape[1]):
        nz = np.nonzero(p[1, y] | p[3, y])[0]
        x0 = int(nz[0]) & ~1 if len(nz) else 0
        spans.append((x0, ((int(nz[-1]) + 2) & ~1) - x0 if len(nz) else 0))
    out = [bytearray() for _ in range(4)]
    for y, (x0, w) in enumerate(spans):
        for k in range(4):
            seg = p[k, y, x0:x0 + w].copy()
            if k & 1 and y:
                px0, pw = spans[y - 1]
                lo, hi = max(x0, px0), min(x0 + w, px0 + pw)
                if lo < hi:
                    seg[lo - x0:hi - x0] ^= p[k, y - 1, lo:hi]
            out[k] += seg.tobytes()
    return b''.join(bytes((0, 0, x0, w)) for x0, w in spans) + b''.join(out)


def unragged_depth(stream, rows, row_bytes=40):
    """ragged_depth() back to four full planes (zero outside each row's span)."""
    p = np.zeros((4, rows, row_bytes), np.uint8)
    spans = [(stream[4 * y + 2], stream[4 * y + 3]) for y in range(rows)]
    plane = sum(w for _, w in spans)
    assert len(stream) == 4 * rows + 4 * plane, 'ragged depth stream size'
    for k in range(4):
        o = 4 * rows + k * plane
        for y, (x0, w) in enumerate(spans):
            p[k, y, x0:x0 + w] = np.frombuffer(stream[o:o + w], np.uint8)
            if k & 1 and y:
                px0, pw = spans[y - 1]
                lo, hi = max(x0, px0), min(x0 + w, px0 + pw)
                if lo < hi:
                    p[k, y, lo:hi] ^= p[k, y - 1, lo:hi]
            o += w
    return p.tobytes()


def view_bank(tag, colours, stroke, depth, row_bytes=40):
    """R4(40-byte rows)/R5(44): raw colors/mask, compressed ragged depth. Legacy callers
    supply R2/R3 ZX0 colour streams; normalize them before serialization."""
    if tag in (b'R2', b'R3'):
        colours = unzx0(colours)
        stroke = unzx0(stroke) if stroke else b''
    assert row_bytes in (40,44)
    assert len(colours) % (2*row_bytes) == 0 and (not stroke or 2*len(stroke) == len(colours))
    return ((b'R5' if row_bytes==44 else b'R4') + len(colours).to_bytes(2, 'big') + len(stroke).to_bytes(2, 'big')
            + len(depth).to_bytes(2, 'big') + colours + stroke + zx0pack.pack(depth))


def pack_view(raw):
    """R4 view: the two colour planes (copied straight into the scene buffer) and the
    ragged depth stream."""
    plane = len(raw) // 6
    return view_bank(b'R4', raw[:2 * plane], b'', ragged_depth(raw))


def archive_view(bank):
    """Convert a legacy bank losslessly, retaining depth stream and contour bytes.
    Already normalized input is byte-identical; no disc or artwork regeneration."""
    tail=b''
    if bank[-10:-6] in (b'FC01',b'FC02'):
        original,offset,count=struct.unpack('>3H',bank[-6:])
        tail=bank[offset:offset+count];bank=bank[:original]
    if bank[:2] in (b'R4',b'R5'):
        out=bank
    else:
        assert bank[:2] in (b'R2',b'R3'), 'not a ragged view'
        a,b=struct.unpack_from('>2H',bank,2)
        colours=unzx0(bank[8:8+a]);mask=unzx0(bank[8+a:8+a+b]) if b else b''
        assert len(colours)%80==0 and (not mask or 2*len(mask)==len(colours))
        out=b'R4'+struct.pack('>2H',len(colours),len(mask))+bank[6:8]+colours+mask+bank[8+a+b:]
    if tail:
        n=len(out);off=(n+1)&~1
        out+=bytes(off-n)+tail+b'FC02'+struct.pack('>3H',n,off,len(tail))
    assert len(out)<=65512, 'view plus AMS trailer exceeds a variable'
    return out


def unzx0(stream):
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'i'); dst = os.path.join(d, 'o')
        open(src, 'wb').write(stream)
        import subprocess
        subprocess.run([zx0pack.DZX0, '-f', src, dst], check=True, capture_output=True)
        return open(dst, 'rb').read()


# LZSA1 raw blocks (Emmanuel Marty's lzsa, lib/unpack68k.s lzsa1_asm): about twice as fast
# as ZX0 to decode on the 68000, ~14 % bigger (ti68k-performance.md).
LZSA = os.path.join(zx0pack.BIN, 'lzsa')


def _lzsa1(stream, *flags):
    import subprocess, tempfile
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'i'); dst = os.path.join(d, 'o')
        open(src, 'wb').write(stream)
        subprocess.run([LZSA, *flags, '-f', '1', '-r', src, dst], check=True, capture_output=True)
        return open(dst, 'rb').read()


def lzsa1pack(data):
    return _lzsa1(data)


@functools.lru_cache(4096)
def _unlzsa1(stream):
    return _lzsa1(stream, '-d')


def unlzsa1(stream):
    return _unlzsa1(bytes(stream))             # (the same pose banks, thousands of times a scene)


def read_view(bank, row_bytes=None):
    """A chapter view bank -> (tag, colours, mask, four full depth/mask planes).
    Colours/mask are raw for R4 and ZX0 streams for legacy R2/R3. Ignore the contour tail."""
    if bank[-10:-6] in (b'FC01', b'FC02'):
        bank = bank[:int.from_bytes(bank[-6:-4], 'big')]
    assert bank[:2] in (b'R2', b'R3', b'R4', b'R5'), 'not a ragged chapter view'
    a, b, n = (int.from_bytes(bank[i:i + 2], 'big') for i in (2, 4, 6))
    if row_bytes is None:row_bytes=44 if bank[:2]==b'R5' else 40
    depth = unzx0(bank[8 + a + b:])
    assert len(depth) == n, 'depth size field'
    rows = (a if bank[:2] in (b'R4',b'R5') else len(unzx0(bank[8:8 + a]))) // (2 * row_bytes)
    return bank[:2], bank[8:8 + a], bank[8 + a:8 + a + b], unragged_depth(depth, rows, row_bytes)


# Banded colour planes (tools/band_views.py): the tag carries the codec and the
# row width, R6/R7 = ZX0 narrow/wide, RC/RD = LZSA1 by columns narrow/wide (before:
# R8/R9, LZSA1 bands over a ZX0 depth, and RA/RB, LZSA1 by rows until 2026-12-23).
BANDED_VIEWS = (b'R6', b'R7', b'R8', b'R9', b'RA', b'RB', b'RC', b'RD')

def view_info(bank, max_rows=202, color_max=16544, depth_max=18488):
    """Cold packaging counterpart of core_view_rows; no decompression required.
    `color_bytes` stays the RAW colour length, as the header and the engine read it."""
    banded=bank[:2] in BANDED_VIEWS
    if len(bank)<(13 if banded else 9) or not(banded or bank[:2] in (b'R4',b'R5')):
        raise ValueError('R4/R5 or banded R6-RD archive colors required')
    colors,mask,depth=struct.unpack_from('>3H',bank,2)
    stride=44 if bank[:2] in (b'R5',b'R7',b'R9',b'RB',b'RD') else 40
    rows,remainder=divmod(colors,2*stride)
    if banded:
        packed,=struct.unpack_from('>H',bank,8)
        if mask and bank[:2]==b'RC' and not mask&1 and mask+5120<=len(bank):
            mask=0                       # the rows above the window (band_views.with_head)
        if not packed or 10+packed>=len(bank) or mask:
            raise ValueError('Banded section leaves the bank, or a width mask remains')
    if (not rows or rows>max_rows or remainder or colors>color_max or
        (mask and mask!=colors//2) or depth<4*rows or depth>depth_max or depth&3 or
        (not banded and 8+colors+mask>=len(bank))):
        raise ValueError('View exceeds color/row/depth bounds or is truncated')
    return dict(rows=rows,row_bytes=stride,color_bytes=colors,depth_bytes=depth)


# The surfaces that get the battle's slow water glints (fft.c make_glints) -- decompilation
# map.h MAP_SURFACE_*: swamp, marsh, poisoned marsh, waterway, river, lake, sea, water plant.
# FFT's water is nearly always still, so every one of them gets it by default (user
# 2026-12-09); Gariland has only waterways (0x0E), its tile table is unchanged. Waterfalls
# (0x2D) are falls, not still water (WATERFALL.md).
STILL_WATER = (0x09, 0x0A, 0x0B, 0x0E, 0x0F, 0x10, 0x11, 0x24)
FALLS = (0x2D,)


def deep_pool(b):
    """A tile of water four or more units deep (surfaces 0x0E..0x11): nobody enters it, as
    Orbonne's pools in the opening (opening_assets.py) -- so its glints and surface layer sit
    on its surface (stand_water), not three units under the visible water (user 2026-12-18:
    "l'eau plate, elle est pas animée sur Orbonne")."""
    return 14 <= (b[0] & 63) <= 17 and b[3] >> 5 >= 4


def stand_water(b, walk):
    """(stand, water) of a terrain tile's 8 bytes `b` (Tile: the standing height in half units,
    1 on still water). Water nobody enters (walk 0: Orbonne's depth-four pools) has no wading
    floor: its stand is put depth - 1 units over the floor, so that stand + water, where the
    surface layer and the glints anchor (fft.c lower(), surface.inc), is its surface -- the
    floor alone left them three units under the visible water (user 2026-12-16: "on veut des
    effets d'eau pour ce genre de cases"). Walked water keeps its floor: the rules wade there."""
    h, st, sl = b[2], b[3] & 0x1F, b[4]
    wet = int((b[0] & 0x3F) in STILL_WATER)
    if wet and not walk:
        return 2 * (h + max(b[3] >> 5, 1) - 1), wet
    return 2 * h + (st if sl else 0), wet


def main():
    disc, files = disc_files(sys.argv[1])
    mesh = mesh_blob(disc, files)
    p = struct.unpack('<I', mesh[0x68:0x6C])[0]
    nx, nz = mesh[p], mesh[p + 1]
    tiles = []
    for i in range(nx * nz):
        b = mesh[p + 2 + 8 * i:p + 10 + 8 * i]
        surf, h, st, sl, flags = b[0] & 0x3F, b[2], b[3] & 0x1F, b[4], b[6]
        c = corners(h, st, sl if st else 0)
        # FFT's blocked bit (none at Gariland: its canals and chimneys are stood on, measured on the
        # original); an untargetable tile (its trees) is crossed, not stopped on: 2
        walk_ok = 0 if flags & 0x01 else 2 if flags & 0x02 else 1
        tiles.append((c, walk_ok, *stand_water(b, walk_ok)))
    maxh = max(max(c) for c, *_ in tiles)
    raw, shade = views(disc, files, nx, nz, maxh, sys.argv[2] if len(sys.argv) > 2 else None)
    f = open('map.h', 'w')
    def print(*a):
        f.write(' '.join(a) + '\n')
    print('// Generated by tools/extract.py from the local FFT disc (MAP%03d, Magic City Gariland):' % MAP)
    print('// never committed. Corners (x,z) (x+1,z) (x+1,z+1) (x,z+1) in height units, shades of the')
    print('// top and the +x -x +z -z walls (turn_pat), walkable (2: crossed only), standing height in half\n// units, water.')
    print('#define MAP_W %d\n#define MAP_H %d   // the tiles (Tile): tiles.bin, in ffti (interface.py)' % (nx, nz))
    f.close()
    open('tiles.bin', 'wb').write(bytes(v for i in range(nx * nz) for v in (*tiles[i][0], *shade[i], *tiles[i][1:])))
    from concurrent.futures import ThreadPoolExecutor             # the packer is slow: 4 at once
    with ThreadPoolExecutor(4) as ex:
        for r, data in enumerate(ex.map(zx0pack.pack, raw)):
            open('fftv%d.bin' % r, 'wb').write(data)


if __name__ == '__main__':
    main()
