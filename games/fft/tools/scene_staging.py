"""A story scene's dialogue staging on the TI, as its Scene Studio record decides it
(manifest/scenes/SSS.json, `staging`, committed when the scene ships; studio/scenes.py).

'normal' (the default: one camera) or 'face': the scene's battle-map dialogues face to face,
the screen split between the two camps (mapbeats.inc MS_FACE, campaign/FACE_TO_FACE.md).
Never the default: only a record whose decision in force is 'face' turns it on. A sequence
whose actors the beats place (MS_PLACED) keeps one camera.
"""
import json
from pathlib import Path

MS_PLACED, MS_FACE = 4, 16
RECORDS = Path(__file__).resolve().parent.parent / 'manifest' / 'scenes'


def _in_force(d):
    """A decision's value in force: a proposal leaves the previous value in force."""
    if d.get('state') == 'proposed':
        return (d.get('previous') or {}).get('value')
    return d.get('value')


def face_events(records=RECORDS):
    """The events of every committed scene staged face to face."""
    out = set()
    for p in sorted(Path(records).glob('*.json')):
        rec = json.loads(p.read_text())
        if _in_force(rec['decisions'].get('staging') or {}) == 'face':
            out.update(rec['events'])
    return out


def flags(event, flags, faces=None):
    """A map sequence's MS_* flags with MS_FACE when its event's scene is staged face to face."""
    faces = face_events() if faces is None else faces
    return flags | MS_FACE if event in faces and not flags & MS_PLACED else flags
