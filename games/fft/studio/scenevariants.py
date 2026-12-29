"""The pictures the user chooses a story scene's look from (skill fft-visual-design): one sheet, a column per
line drawing (none, the edges, the edges and the objects ringed), a row per tone (scene_picture.TONES)."""
import json

import numpy as np

import scenepilot
import scenestudio as sc

TONES = ((None, 'Normal'), ('contrast', 'Contrasté'), ('light', 'Plus clair'), ('dark', 'Plus sombre'),
         ('relief', 'Lumières'))
LINES = ('1. Sans traits', '2. Traits', '3. Traits + objets (principaux et secondaires)')


WORDS = ('Colonnes : les traits',
         '1  Sans traits : le décor brut, comme sorti du disque.',
         '2  Traits : une ligne d\'un pixel sur les hauteurs et les silhouettes, comme les maps de combat.',
         '3  Traits + objets : en plus, un contour autour de chaque objet trouvé (gros meubles, puis petits).',
         '', 'Lignes : les tons',
         'A  Normal : le réglage habituel.',
         'B  Contrasté : plus de noir et plus de blanc, moins de gris.',
         'C  Plus clair : les sols et les murs montent d\'un ton.',
         'D  Plus sombre : une pièce peu éclairée ; seuls les endroits les plus clairs restent blancs.',
         'E  Lumières : ce qui est éclairé blanchit, ce qui est dans l\'ombre noircit, zone par zone.')


def setting(sid):
    """(view, trim, outline, window) a scene is drawn with: its stage's once it has one, else the record's."""
    for f in (sc.WORK / sid / 'ti-real/stage.json', sc.FFT / 'manifest/scenes/stages' / (sid + '.json')):
        if f.exists():
            s = json.loads(f.read_text())
            return s['view'], s['trim'], s['outline'], s['window']
    cut = scenepilot.CUT.get(sid, {})
    return (sc.value(sid, 'view'), sc.value(sid, 'trim') or cut.get('trim'),
            {**(sc.value(sid, 'outline') or {}), **cut.get('outline', {})} or None, sc.frame_value(sid))


def sheet(sid, out, zoom=3):
    """Writes the sheet; returns the names of the objects ringed in the third column."""
    import scene_picture as sp
    from PIL import Image, ImageDraw, ImageFont
    view, trim, was, w = setting(sid)
    was = was or {}
    base = sc.scene_picture(sid, view, trim=trim, outline=dict(was, edges=0))
    # the rows of the stage's picture that hold something, a screen at least: an opening scroll shows them all
    lo, hi = max(0, w['y']), min(len(base['grey']), w['y'] + w.get('h', 100))
    drawn = lo + np.flatnonzero(np.ptp(base['grey'][lo:hi, w['x']:w['x'] + 160], axis=1))
    y0, tall = min(drawn[0], hi - 100), max(100, drawn[-1] + 1 - drawn[0])
    crop = np.s_[y0:y0 + tall, w['x']:w['x'] + 160]
    objs = {o['key']: was.get('objects', {}).get(o['key'], sp.PROPOSED[o['level']]) for o in base['found'][1]}   # (None: left out)
    objs = {k: st for k, st in objs.items() if st}
    gone = {k: st for k, st in objs.items() if st == sp.REMOVE}
    lines = [dict(objects=gone), dict(was, edges=was.get('edges') or 1, objects=gone),
             dict(was, edges=was.get('edges') or 1, objects=objs)]
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 15)
    cw, ch, left = 160 * zoom + 12, tall * zoom + 12, 12
    im = Image.new('RGB', (left + 3 * cw, 34 + ch + len(TONES) * (ch + 24)), (245, 245, 240))
    d = ImageDraw.Draw(im)
    d.text((left, 8), 'PS1 (reconstruction), scène ' + sid.upper(), fill=0, font=font)
    im.paste(Image.fromarray(base['rgb'][crop]).resize((160 * zoom, tall * zoom), 0), (left, 30))
    for k, line in enumerate(WORDS):
        d.text((left + cw, 34 + 24 * k), line, fill=0, font=font)
    for r, (tone, name) in enumerate(TONES):
        for c, o in enumerate(lines):
            g = sc.scene_picture(sid, view, trim=trim, outline=dict(o, tone=tone))['grey'][crop]
            x, y = left + c * cw, 34 + ch + r * (ch + 24)
            d.text((x, y), '%s%d. %s, %s' % ('ABCDE'[r], c + 1, name, LINES[c][3:].lower()), fill=0, font=font)
            im.paste(Image.fromarray(sc.GREYS[g]).convert('RGB').resize((160 * zoom, tall * zoom), 0), (x, y + 20))
    im.save(out)
    return sorted(k for k in objs if k not in gone)
