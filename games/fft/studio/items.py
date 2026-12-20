"""The Studios' common catalogue (STUDIO_CORE.md, step S2): one id for every thing the user
rips, the Studio page that opens it, its state, and the bridges between Studios (what a
scene needs, where a map or a character is used).

    map:091          a battle map (map Studio, manifest/maps/091.json)
    view:091/2       one of its four orientations
    surf:55          a map surface effect (effects.py)
    char:ramza       a person (Sprite Studio, manifest/sprites/ramza.json)
    pose:ramza/32    a pose of that person ('E3:12' for an EVTCHR bank's frame)
    anim:ramza/3     an animation of that person
    scene:001        a story scene (Scene Studio, manifest/scenes/001.json)
    fx:E025          a combat effect (Effects Studio)

Pure reads of the Studios' records: nothing here writes.
"""
from urllib.parse import quote

# the Studio that opens each kind: its prefix on the one Studio server (hub.py, S3)
PORT = 8091
PREFIX = dict(map='maps', view='maps', surf='maps', char='sprites', pose='sprites', anim='sprites',
              scene='scenes', fx='effects')
KINDS = tuple(PREFIX)


def ident(kind, *parts):
    """The id of a thing: ident('map', 91) = 'map:091', ident('pose', 'ramza', 32) = 'pose:ramza/32'."""
    if kind not in PREFIX:
        raise ValueError('unknown kind %r (%s)' % (kind, ', '.join(KINDS)))
    parts = list(parts)
    if kind in ('map', 'view'):
        parts[0] = '%03d' % int(parts[0])
    elif kind == 'scene':
        parts[0] = str(parts[0]).lower().zfill(3)
    return '%s:%s' % (kind, '/'.join(str(p) for p in parts))


def parse(item):
    """(kind, parts) of an id; a map number comes back as an int."""
    kind, _, rest = item.partition(':')
    if kind not in PREFIX or not rest:
        raise ValueError('not a Studio id: %r' % item)
    parts = rest.split('/')
    if kind in ('map', 'view'):
        parts[0] = int(parts[0])
        if kind == 'view':
            parts[1] = int(parts[1])
    return kind, parts


def link(item):
    """(port, path) of the Studio page that opens the thing: the web client prepends
    http://<its host>."""
    kind, p = parse(item)
    q = {'map': lambda: 'map=%d' % p[0],
         'view': lambda: 'map=%d&view=%d' % (p[0], p[1]),
         'surf': lambda: 'fx=%s' % quote(p[0]),
         'char': lambda: 'char=%s' % quote(p[0]),
         'pose': lambda: 'char=%s&pose=%s' % (quote(p[0]), quote(p[1])),
         'anim': lambda: 'char=%s&anim=%s' % (quote(p[0]), quote(p[1])),
         'scene': lambda: 'scene=%s' % quote(p[0]),
         'fx': lambda: 'fx=%s' % quote(p[0])}[kind]()
    return PORT, '/%s/?%s' % (PREFIX[kind], q)


def ref(item, **fields):
    """An id with its link, as the web clients take it: {id, port, path, **fields}."""
    port, path = link(item)
    return dict(fields, id=item, port=port, path=path)


def scenes_on_map(m):
    """The story scenes played on map m: [ref(scene)], from the Scene Studio's catalogue."""
    import scenestudio
    return [ref(ident('scene', s['scene']), name=s['name'], kind=s['kind'])
            for s in scenestudio.catalogue() if s.get('map') == m]


def scenes_of_person(key):
    """The story scenes a person plays in, from the Sprite Studio's census of the event
    scripts: [ref(scene)], one per scenario."""
    import spritestudio as ss
    seen = {}
    for u in ss._scene_uses():
        if u.get('sheet') is None or ss.extra(u) or ss._owner(u['sheet']) != key:
            continue
        sid = u['scenario'].lower()
        seen.setdefault(sid, ref(ident('scene', sid), scenario=u['scenario']))
    return [seen[k] for k in sorted(seen)]


def api(item):
    """GET /api/items?id=ITEM on every Studio server: the id, its link and where it is used."""
    parse(item)
    return ref(item, used_in=used_in(item))


def used_in(item):
    """Where a thing is used, across Studios: [ref]."""
    kind, p = parse(item)
    if kind in ('map', 'view'):
        return scenes_on_map(p[0])
    if kind in ('char', 'pose', 'anim'):
        return scenes_of_person(p[0])
    return []
