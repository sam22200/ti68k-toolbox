"""The eyes and the clothes of FFT's monsters on their wide body (user 2026-12-25).

Semi-automatic: a family's eye is pointed at once, on its standing drawing (VIEWS), and found again in
every other pose by the source pixels around it; no match (shut eyes, a back) draws nothing. The head is
one drawing moved about: the sampling grid slides by less than half a TI pixel so that its move is whole,
and neither the head nor its eye changes in the walk. What is drawn there is the family's own choice of
the user: a common drawing (STYLES) with a light ring, never against the outline, or a few cells made
for that head (its shading kept). Coordinates and greys only: the drawings stay on the disc.
studio_sprlook.inc draws the same on the console.
"""
from pathlib import Path

import numpy as np

FOUND = .85                     # share of the pixels around an eye that must be the same

# the common drawings, their rows from the front ('.' nothing): upright, slanted in black, in grey
STYLES = {'droit': ('30', '30'), 'noir': ('.3', '30'), 'gris': ('.2', '30')}

# sheet: views (front, back or a second head), each its drawings at=[(frame, x0, y0, x1, y1)], source pixels
# from the feet anchor, inclusive; the first is the standing one, the others are the poses that redraw the
# head. more: a view's other eyes. own: what the user chose, a STYLES key or the head's own cells, rows
# (x, y, greys) from its first eye's cell. No eye is drawn on BOM (today's kept, user), on KI (the tree); MOL's red bulbs have no pupil.
VIEWS = {
    'CYOKO': [dict(at=[(9, -9, -23, -9, -20)], own='droit'), dict(at=[(15, -13, -27, -13, -24)], own='droit')],
    'GOB': [dict(at=[(11, -4, -21, -4, -19)],
                 own=[(0, -1, '012'), (0, 0, '030'), (-1, 1, '1011'), (-1, 2, '001')])],
    'HYOU': [dict(at=[(2, -13, -15, -12, -14)], own='gris')],
    'IKA': [dict(at=[(11, 0, -24, 1, -23)], own=[(-1, 0, '122'), (-1, 1, '2302'), (-1, 2, '122')])],
    'SUKERU': [dict(at=[(11, -3, -24, -1, -23)], own=[(-1, 0, '0121'), (-1, 1, '0321'), (-1, 2, '0001')]),
               dict(at=[(15, -5, -24, -4, -23)], own=[(0, -1, '001'), (0, 0, '0221'), (-1, 1, '00321'), (0, 2, '01')])],
    'YUREI': [dict(at=[(2, -2, -14, -1, -14)], more=[(-6, -16, -5, -15)],      # two eyes in a V, a mouth under them
                   own=[(-3, -1, '20002'), (-3, 0, '03030'), (-3, 1, '00001'), (-3, 2, '0121'), (-2, 3, '0')])],
    'ARLI': [dict(at=[(2, -3, -5, -1, -4), (1, -3, -9, -1, -8)], own=[(-2, 0, '330')])],
    'TORI': [dict(at=[(2, 0, -28, 2, -27)], own='noir')],
    'URI': [dict(at=[(2, -1, -18, -1, -16), (1, -3, -17, -3, -15), (8, -2, -18, -2, -16), (9, 0, -17, 0, -15),
                     (5, 1, -16, 1, -14)], own=[(-2, 0, '1.30'), (-2, 1, '1130')])],               # and its snout
    'MINOTA': [dict(at=[(2, -11, -25, -9, -24)], own='noir')],
    'BEHI': [dict(at=[(2, -6, -16, -5, -15)], own='noir')],
    'DORA1': [dict(at=[(2, -13, -24, -12, -23)], own='noir')],
    'DORA2': [dict(at=[(2, -12, -19, -11, -18), (8, -12, -18, -11, -17), (9, -12, -20, -11, -19)], own=[]),
              dict(at=[(2, -4, -15, -3, -14)],                                 # its eyes as they are, the border of its heads
                   own=[(-1, -5, '20'), (-2, -4, '200'), (-3, -3, '200'), (-3, -2, '200'), (-4, -1, '200'), (-4, 0, '20'),
                        (-4, 1, '20')])],
    # the demons and the bosses (monster_appearance.BOSSES); Zalera looks down, no eye shows
    'KYUKU': [dict(at=[(2, -1, -31, -1, -31), (1, -1, -29, -1, -29), (17, -1, -31, -1, -31), (26, -1, -31, -1, -31),
                       (33, 3, -30, 3, -30)],
                  own=[(-1, -1, '330'), (0, 0, '30')])],
    'VERI': [dict(at=[(2, -5, -27, -2, -26)],
                 own=[(-2, -1, '31013'), (-2, 0, '13131'), (-2, 1, '11111')])],
    'DEMON': [dict(at=[(2, -2, -24, -1, -23)],
                  own=[(-3, -1, '33133'), (-3, 0, '03030'), (-3, 1, '00000')])],
    'HASYU': [dict(at=[(2, -10, -23, -8, -22)],
                  own=[(-1, -1, '330'), (-1, 0, '0301'), (-1, 1, '0011')])],
    'ADORA': [dict(at=[(2, -10, -15, -8, -13)],
                  own=[(-1, -1, '2331'), (-1, 0, '1031'), (-1, 1, '1111')])],
    'BIBUROS': [dict(at=[(2, -8, -16, -8, -16), (1, -9, -17, -9, -17), (29, -6, -22, -6, -22), (30, 0, -27, 0, -27)],
                    own=[(-1, -1, '330'), (-1, 0, '0301'), (-1, 1, '0011')])],
    'REZE_D': [dict(at=[(2, -15, -24, -13, -22)],
                   own=[(-1, -1, '331'), (-1, 0, '0301'), (-1, 1, '0000')])],
    'HEBI': [dict(at=[(2, -1, -26, 1, -24), (1, -1, -24, 1, -22), (25, 1, -26, 3, -24), (26, -3, -26, -1, -24)],
                 own=[(-3, -1, '33033'), (-3, 0, '03030'), (-3, 1, '10101')])],
    'TETSU': [dict(at=[(2, -6, -27, -6, -27), (1, -7, -24, -7, -24), (5, -5, -24, -5, -24)], more=[(-3, -25, -3, -25)],
                  own=[(-1, -1, '3333'), (-1, 0, '30333'), (-1, 1, '33303'), (-1, 2, '3333')])],
}
WHITE_RING = ('GOB', 'IKA', 'SUKERU', 'YUREI', 'URI')      # a light face: the ring is white, else light grey

# sheet: (label, palette entries) of the materials a knob each makes lighter or darker (mat1, mat2, mat3)
GROUPS = {
    'GOB': [('Bonnet, tunique', (3, 4, 5)), ('Manches, jambes', (6, 7, 8)), ('Peau', (13, 14, 15))],
    'SUKERU': [('Cape', (8, 9, 10, 11)), ('Bras, jambes', (12, 13, 14, 15)), ('Crâne, côtes', (4, 5, 6, 7))],
    'IKA': [('Robe', (9, 10)), ('Bas de la robe', (11, 12, 13, 15)), ('Peau', (4, 5, 6))],
    'YUREI': [('Cape', (9, 10, 11, 12)), ('Peau', (3, 4, 5, 6, 7))],
    'KYUKU': [('Peau', (6, 7, 8)), ('Plis', (3, 4, 5)), ('Ombre', (13, 14, 15))],
    'VERI': [('Robe', (6, 7, 8, 9, 10)), ('Tête, cornes', (11, 12, 13, 14, 15)), ('Ceinture', (3, 4, 5))],
    'DEMON': [('Fourrure', (7, 8, 9, 10)), ('Peau', (3, 4, 5, 6)), ('Cornes, bras', (11, 12, 13, 14))],
    'ZARUE': [('Ailes, mains', (3, 4, 5, 6)), ('Peau', (7, 8, 9, 10, 11)), ('Os, sangle', (12, 13, 14, 15))],
    'HASYU': [('Robe', (3, 4, 5)), ('Peau', (7, 8, 9, 10, 11)), ('Crinière', (12, 13, 14, 15))],
    'ADORA': [('Écailles', (3, 4, 5, 6, 7)), ('Peau', (8, 9, 10, 11)), ('Cornes', (12, 13, 14, 15))],
    'BIBUROS': [('Corps', (3, 4, 5, 6, 7, 8)), ('Cornes, griffes', (10, 11, 12, 13)), ('Queue', (9, 14, 15))],
    'REZE_D': [('Corps', (3, 4, 5, 6, 7, 8, 9)), ('Ventre', (10, 11, 12, 13, 14))],
    'HEBI': [('Corps', (3, 4, 5, 6)), ('Feuillage', (7, 8, 9)), ('Serpent', (10, 11, 12, 13, 14, 15))],
    'TETSU': [('Armure claire', (2, 3)), ('Métal', (4, 5, 6, 7, 8)), ('Or', (10, 11, 12))],
    'ARUTE': [('Aile, cheveux', (3, 4, 5, 6, 7)), ('Tenue', (8, 9, 10, 11)), ('Peau', (12, 13, 14, 15))],
    'KANZEN': [('Os', (2, 3, 4, 5, 6, 7)), ('Tissu', (8, 9, 10, 11)), ('Ailes', (12, 13, 14, 15))],
}


def name_of(path):
    return Path(path).stem


def ring_of(name):
    return 0 if name in WHITE_RING else 1


class Heads:
    """A family's heads: at(canvas, scale) = (px, py, eyes) of one pose, the grid's slide in
    thousandths of a TI pixel and each eye as (2x, 2y of its centre in source pixels, columns pushed in, its view)."""

    def __init__(self, name, spr, shp):
        self.name, self.spr, self.shp = name_of(name), spr, shp
        self.views, self.groups, self.ring = VIEWS.get(self.name, ()), [g for _, g in GROUPS.get(self.name, ())], ring_of(self.name)
        self._ref, self._push = {}, {}

    def frame(self, f):
        import monster_ko_review as mk
        if f not in self._ref:
            spr = self.spr
            if f >= int.from_bytes(self.shp[4:6], 'little'):       # the attack half, unpacked as the original does
                import units
                spr = spr[:512] + units.attack_pixels(spr) + spr[0x8200:0x9200] + bytes(24 * 128)
            self._ref[f] = mk.compose(spr, mk.shape(self.shp, f))
        return self._ref[f]

    def _find(self, canvas, view):
        """(dx, dy) of the pose's head from the view's first drawing, None when it is not there."""
        best = None
        for f, x0, y0, x1, y1 in view['at']:
            t = self.frame(f)[95 + y0:98 + y1, 63 + x0:66 + x1]          # the eye and the pixels around
            s = (np.lib.stride_tricks.sliding_window_view(canvas, t.shape) == t).mean((2, 3))
            y, x = np.unravel_index(s.argmax(), s.shape)
            if s[y, x] >= FOUND and (best is None or s[y, x] > best[0]):
                best = s[y, x], int(x) - 63 - view['at'][0][1], int(y) - 95 - view['at'][0][2]
        return best and best[1:]

    def _pushed(self, view, box, scale):
        """Columns between the eye's own place and the first that leaves a cell before the outline."""
        key = box, scale
        if key not in self._push:
            from monster_formation_review import thumbnail
            m = thumbnail(self.frame(view['at'][0][0]), self.spr, 0, scale_milli=scale, width=64, height=64,
                          feet=(32, 44), outline=False)[0] >= 0
            inner = m.copy()
            inner[1:-1, 1:-1] &= m[:-2, 1:-1] & m[2:, 1:-1] & m[1:-1, :-2] & m[1:-1, 2:]
            x, y = cell(box[0] + box[2] + 1, box[1] + box[3] + 1, scale, 0, 0)
            x, y, n = x + 32, y + 44, 0
            while n < 3 and not inner[y:y + 2, x + n - 1:x + n + 1].all() and inner[y:y + 2, x + n + 1].all():
                n += 1
            self._push[key] = n
        return self._push[key]

    def at(self, canvas, scale):
        slide, eyes = None, []
        for v, view in enumerate(VIEWS.get(self.name, ())):
            d = self._find(canvas, view)
            if d is None:
                continue
            if slide is None:                      # the head's move, whole
                slide = [(2 * n * scale + 1000) // 2000 * 1000 - n * scale for n in d]
            for box in [tuple(view['at'][0][1:])] + view.get('more', []):
                eyes.append((box[0] + box[2] + 1 + 2 * d[0], box[1] + box[3] + 1 + 2 * d[1], self._pushed(view, box, scale), v))
        return (*(slide or (0, 0)), eyes)


def cell(x2, y2, scale, px, py):
    """The TI cell, from the feet, of the upper pixel of an eye centred there."""
    return (x2 * scale + 2 * px) // 2000, (y2 * scale - 1000 + 2 * py) // 2000


def draw(gray, mask, edge, eyes, scale, px, py, feet, look, ring, views):
    """The eyes on a body's greys, in place; the outline is never touched."""
    ring = ring if look['m_ring'] < 0 else look['m_ring']
    free = mask & ~edge
    cells, halo = [], []
    for n, (x2, y2, push, v) in enumerate(eyes):
        x, y = cell(x2, y2, scale, px, py)
        x, y = x + feet[0] + look['m_dx'], y + feet[1] + look['m_dy']
        own = look['m_style'] if look['m_style'] in STYLES else views[v]['own']
        if isinstance(own, str):
            rows = [(push, r, t) for r, t in enumerate(STYLES[own])]
        elif n and eyes[n - 1][3] == v:            # a head's own cells hold all its eyes
            continue
        else:
            rows = own
        at = [(y + r, x + c + i, int(g)) for c, r, t in rows for i, g in enumerate(t) if g != '.']
        cells += at
        if isinstance(own, str):                          # the ring: beside its cells, not by their corners
            halo += [(r + i, c + j) for r, c, _ in at for i, j in ((0, 0), (-1, 0), (1, 0), (0, -1), (0, 1))]
    inside = lambda r, c: 0 <= r < gray.shape[0] and 0 <= c < gray.shape[1] and free[r, c]
    for r, c in halo:                              # every ring first: one never wipes another eye
        if inside(r, c):
            gray[r, c] = min(gray[r, c], ring)
    for r, c, g in cells:
        if inside(r, c):
            gray[r, c] = g
