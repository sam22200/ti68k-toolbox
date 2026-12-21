"""The Studios' shared reporter, PC side: one report file the 3DS wrote (tools/ti3ds/src/
studio_rep.inc; the map Studio's notes too, studio_3ds.inc), checked and normalised for any Studio.

    {"type": "note", "kind": K, <subject>, "side": "ps1"|"ti", "x": X, "y": Y,
     "region": [[x, y], ...], <context>, "text": T, "from": "3ds"}

x/y/region are the picture's own pixels, x = -1 when the report is on the whole picture.
Each Studio keeps its own kinds (KINDS below) and its own record; this module only reads."""

KINDS = dict(
    scenes=dict(misplaced='mal placé', pose='mauvaise pose', sprite='mauvais sprite',
                timing='mauvais moment', text='texte', framing='cadrage', other='autre'),
    effects=dict(framing='mal cadré', small='trop petit', big='trop grand', unreadable='illisible',
                 timing='durée / rythme', missing='il manque un élément', sharing='partage à revoir',
                 other='autre'),
    maps=dict(fix='à corriger', question='question', idea='idée', darker='plus sombre', lighter='plus clair',
              water='eau', keep='à garder'),
    sprites=dict(greys='gris / contraste', outline='contour', cut='pixels coupés', face='yeux / visage',
                 pose='mauvaise pose', missing='pose manquante', timing='rythme', other='autre'),
)
BASE = {'type', 'kind', 'side', 'x', 'y', 'region', 'text', 'from'}


def read(o, studio, subject=()):
    """The report as dict(kind, side, x, y, region, text, context): point and region None
    when absent, context = every member the mode added beyond the subject."""
    if o.get('type') != 'note':
        raise ValueError('not a report: type %r' % o.get('type'))
    kind = o.get('kind') or 'other'
    if kind not in KINDS.get(studio, {kind: kind}):
        raise ValueError('%s: unknown kind %r' % (studio, kind))
    side = o.get('side')
    if side not in ('ps1', 'ti', 'both'):
        raise ValueError('side %r' % side)
    text = ' '.join(str(o.get('text') or '').split())
    if not text:
        raise ValueError('empty report')
    x, y = o.get('x'), o.get('y')
    point = isinstance(x, int) and isinstance(y, int) and x >= 0 and y >= 0
    region = o.get('region') if point else None
    if region is not None:
        if not (isinstance(region, list) and len(region) >= 3
                and all(isinstance(p, list) and len(p) == 2 and all(isinstance(v, int) for v in p) for p in region)):
            raise ValueError('region: three [x, y] points or more')
    context = {k: v for k, v in o.items() if k not in BASE and k not in subject}
    return dict(kind=kind, side=side, x=x if point else None, y=y if point else None,
                region=region, text=text, context=context)
