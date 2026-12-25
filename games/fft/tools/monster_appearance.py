"""One readable appearance per ordinary monster family, chosen for four greys.

User decision2026-11-14: all three jobs share the selected body and portrait;
retain their actual job names, stats, abilities, offspring and save identities.
These are visual choices after inspecting the three native-size conversions,
not a luminance-score winner. Keep this policy shared by later art builders.
"""
import functools
import json
import os
from pathlib import Path

BODY = 'FMB1'                 # the mark of a look tuned on a monster's wide body (Sprite Studio)


@functools.lru_cache(maxsize=None)
def _looks(folder):
    import decision_rule
    out = {}
    for f in sorted(folder.glob('*.json')) if folder.is_dir() else []:
        rec = json.loads(f.read_text())
        look = rec.get('look') or {}
        if look.get('body') == BODY and decision_rule.in_force(look)[0]:
            out.update((name, dict(decision_rule.value(look) or {})) for name in rec.get('sheets') or [])
    return out


def approved_look(path):
    """The look the user approved for the family drawn from sheet `path` (BATTLE/<name>.SPR),
    {} without one. A look without the BODY mark was tuned on the human converter (the
    Skeleton's, 2026-12-20) and never reaches a wide body."""
    folder = os.environ.get('FFT_SPRITE_RECORDS') or Path(__file__).resolve().parents[1] / 'manifest/sprites'
    return _looks(Path(folder)).get(Path(path).stem, {})


REPRESENTATIVE_JOBS = (
    94,   # Chocobo: light face/chest, visible eye; avoid the black silhouette
    97,   # Goblin: separated face, hand and tunic
    100,  # Bomb: bright flame/body against its dark lower rim
    104,  # Panther: Cuar's white flank separates the legs and face
    106,  # Squid: Pisco Demon's light face and front tentacle
    109,  # Skeleton: bright skull against dark body
    112,  # Ghost: Ghoul's light sleeves separate the hands
    116,  # Eyeball: Ahriman's bright eye against its dark lower body
    119,  # Bird: Steel Hawk's light wing against its dark body
    123,  # Pig: Wildbow's white face/body keeps the eye and feet dark
    124,  # Tree: Woodman's light crown separates the dark face and trunk
    128,  # Bull: Minitaurus's white horn/chest separate the limbs
    131,  # Morbol: Ochu's light mouth separates the dark tentacles
    133,  # Behemoth: readable light face/portrait; avoid the dark King portrait
    136,  # Dragon: light belly separates the wings and legs
    141,  # Hydra: Tiamat's light necks keep all three dark faces readable
)


# The demons and the bosses (Chapters II-IV), sheets on a monster's SHP that no ordinary job wears:
# opened in the Sprite Studio only, no bank holds them yet. {sheet: scale in thousandths, None for
# the families' rule}: Altima's two forms are giants, their tallest pose just holds in the 40 rows.
# DAMI is left out: a test card, no job and no scene uses it.
BOSSES = {'KYUKU': None, 'VERI': None, 'ZARUE': None, 'HASYU': None, 'ADORA': None, 'DEMON': None,
          'BIBUROS': None, 'HEBI': None, 'TETSU': None, 'REZE_D': None, 'ARUTE': 400, 'KANZEN': 325}


def appearance_job(job):
    if not 94 <= job < 142:
        raise ValueError('not an ordinary monster job')
    return REPRESENTATIVE_JOBS[(job-94)//3]
