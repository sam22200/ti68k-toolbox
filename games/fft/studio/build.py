"""`fft-studio apply N`: a map's four chapter banks built from its record's decisions, the
same format the calculator reads (RA: LZSA1 colour bands of 16 rows, LZSA1 ragged depth),
into x/studio/build/NNN/ -- never over a shipped bank. Shipping one stays the map's make and
the battle guard, with the user's OK.

What it proves on the way: Gariland built from its record is byte for byte its shipped
banks (view 0 less the archived contour tail contour_assets.py attaches), so a build
that differs differs because a decision changed, not the builder.

The build is the 'built' mark the verdict reads: each decision whose value equals the
build's is `built`; a shipped map's decision whose value is not the bank's is orange until
it ships.
"""
import hashlib
import json
from concurrent.futures import ThreadPoolExecutor

import numpy as np

import bottoms
import look
import mapstudio as ms
extract = ms.extract
OUT = ms.WORK / 'build'
REV = np.array([int('{:08b}'.format(i)[::-1], 2) for i in range(256)], np.uint8)


BOTTOM = None      # the same for the baked bottoms (bottoms.py): the water effects previewed
MIRROR = None      # fxprev's override (a preview's own choice); None: the map's fx_water decision


def mirrored(m):
    """True when the views bake the shore's reflection (effects.MIRRORS, look.water_mirror)."""
    import effects
    return effects.mirrored(ms.decision(m, 'fx_water')) if MIRROR is None else MIRROR


def painted(m, rot, params):
    """(grey, view): view rot's greys on its window as the bank holds them, the water baked."""
    v = look.view(m, rot, params)
    top, rows = v['top'], v['rows']
    wet = look.kit(m, rot)['drawn']['water'][top:top + rows]   # the water's surface baked: the battle only adds glints
    g = look.water_surface(v['grey'].copy(), wet, ms.decision(m, 'water_tone'),
                           look.water_scale(top, rows, wet.shape[1]))
    bottoms.paint(g, wet, ms.decision(m, 'fx_water') or () if BOTTOM is None else BOTTOM, top)
    if mirrored(m):                                   # a mirror chosen: the shore baked in the water
        look.water_mirror(g, wet)
    return g, v


def canvas_picture(m, rot):
    """View rot's greys on the map's whole canvas (320 wide, tile (0, 0) at h 0 on row
    ms.geometry(m)['oy']), under the look in force: the bank's own pixels on its window, the
    same recipe on the rows the battle cuts. The story scenes played on m show it
    (scenestudio.scene_picture)."""
    params = look.normal(ms.decision(m, 'look'))
    g, v = painted(m, rot, params)
    out = np.zeros((ms.geometry(m)['sc_h'], extract.SC_W), np.uint8) if params['style'] == 'bank' \
        else look.grey(m, rot, params)[0].copy()
    out[v['top']:v['top'] + v['rows']] = g
    return out


def planes(m, rot, params):
    """The six planes of view rot on its window, source-handed: two colour planes from the
    look, then the two frontmost depths and their masks of each 8-pixel byte (extract.views)
    mirrored as campaign_scenery.chapter_planes mirrors Gariland's."""
    g, v = painted(m, rot, params)
    d = look.base(m, rot)['diag']                    # unmirrored, as extract.views packs it
    h = d.shape[0]
    bits = 0x80 >> (np.arange(extract.SC_W) & 7)

    def pack(a):
        return np.bitwise_or.reduceat(np.where(a, bits, 0), np.arange(0, extract.SC_W, 8), axis=1).astype(np.uint8)
    layers = []
    for _ in range(2):
        thr = d.reshape(h, extract.SC_W // 8, 8).max(2)
        front = (d == np.repeat(thr, 8, 1)) & (d >= 0)
        layers += [np.maximum(thr, 0).astype(np.uint8), pack(front)]
        d = np.where(front, -1, d)
    depth = np.stack(layers)[:, :, ::-1].copy()      # mirrored bytes ...
    depth[1] = REV[depth[1]]                          # ... and the masks' bits
    depth[3] = REV[depth[3]]
    top, rows = v['top'], v['rows']
    colour = np.stack([np.packbits(g & 1, axis=1), np.packbits(g >> 1, axis=1)])
    return np.concatenate([colour, depth[:, top:top + rows]]).astype(np.uint8), v


# Views whose bank also holds the scenery its window cuts above (band_views.with_head): Dorter's
# high roof, 60 rows of view 2, and a corner of view 1; the windmill's sails, 18 rows of view 3.
HEADS = {32: (1, 2), 103: (3,)}


def bank(m, rot, params):
    import band_views
    raw, v = planes(m, rot, params)
    r4 = extract.pack_view(raw.tobytes())
    out = band_views.band_view(r4, 'lzsa1')
    if rot in HEADS.get(m, ()):
        k = look.kit(m, rot)                         # (its lines on every row: render draws them on the window)
        g = look.render(dict(k, top=0, rows=len(k['small'])), params,
                        look.thresholds(m, params['percentiles'], params['thresholds']))[0]
        lit = look.base(m, rot)['diag'][:, ::-1] >= 0
        g = np.where(lit, g, 0)
        # (a pale roof against the white screen gets its edge in black: rot 2's highest)
        top = lit[1:-1] & (g[1:-1] < 2) & (g[2:] < 2) & ~lit[:-2]
        g[1:-1][top] = 3
        out = band_views.with_head(out, g[:v['top']])
    return out, v


def strip_tail(data):
    if data[-10:-6] in (b'FC01', b'FC02'):
        return data[:int.from_bytes(data[-6:-4], 'big')]
    return data


def apply(m, author='claude', record=True):
    """Build the four banks from the decisions in force; record what was built (record False:
    the record untouched, a shipped map's banks rebuilt by make, studio/ship.py)."""
    rec = ms.record(m)
    params = look.normal(ms.decision(m, 'look'))
    if params['style'] == 'bank':
        raise ValueError('map %d: its look is the shipped bank (opening_assets); choose a C2 look to '
                         're-rip it (fft-studio decide %d look \'{"style": "c2"}\')' % (m, m))
    keep = ms.decision(m, 'orientations')
    out = OUT / ('%03d' % m)
    out.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(4) as ex:
        built = list(ex.map(lambda r: bank(m, r, params), range(4)))
    views = []
    for rot, (data, v) in enumerate(built):
        (out / ('v%d.bin' % rot)).write_bytes(data)
        same = None
        if m in ms.SHIPPED:
            same = strip_tail(ms.bank_path(m, rot).read_bytes()) == data
        views.append(dict(view=rot, bytes=len(data), depth=v['depth'], rows=v['rows'],
                          sha256=hashlib.sha256(data).hexdigest(), same_as_shipped=same,
                          kept=rot in keep))
    decided = {k: ms.decision(m, k) for k in ms.DECISIONS}
    # the chapter's scene window in the game's frame (fft.h SC_OY = HU * MAXH + 4 - SC_TOP,
    # MAXH 10: canvas row 64 is tile (0, 0) at h 0); the Studio's canvas may start higher
    # for a tall map (ms.geometry oy), so its window top is moved back into that frame
    top, rows = look.window(m)
    scene = dict(sc_top=top - (ms.geometry(m)['oy'] - ms.extract.SC_OY), sc_h=rows)
    info = dict(at=ms.now(), author=author, scene=scene, decisions=decided, dir=str(out.relative_to(ms.ROOT)) if out.is_relative_to(ms.ROOT) else str(out),
                depth=[x['depth'] for x in views], bytes=[x['bytes'] for x in views],
                codec='RC', worst=max(x['depth'] for x in views if x['kept']),
                spare=ms.DEPTH_MAX - max(x['depth'] for x in views if x['kept']),
                archive=sum(x['bytes'] for x in views if x['kept']),
                same_as_shipped=[x['same_as_shipped'] for x in views], views=views)
    (out / 'build.json').write_text(json.dumps(info, indent=1, ensure_ascii=False) + '\n')
    if not record:
        return info
    with ms._lock:
        rec = ms.record(m)
        rec['built'] = {k: v for k, v in info.items() if k != 'views'}
        ms.save(rec)
    ms.event('apply', map=m, author=author, depth=info['depth'], archive=info['archive'],
             same_as_shipped=info['same_as_shipped'])
    return info


def decode(m, rot):
    """A built view decoded (grey, cover, depth), the same decoder as the shipped banks."""
    return ms.decode_bank((OUT / ('%03d' % m) / ('v%d.bin' % rot)).read_bytes())
