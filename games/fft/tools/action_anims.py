#!/usr/bin/env python3
"""Which battle action makes a unit play which SEQ animation (Sprite Studio: "this pose only
appears for ability X"). An animation id is a SEQ script index // 2 (script = anim * 2 + facing).

usage: action_anims.py [--abilities] [--anim N] [--seq TYPE1]
       (default: every used animation with its uses, then Ramza's frames per animation and the
       TYPE1 scripts nobody selects)

API: abilities(), by_anim(), weapon_attack_anims(); frames(seq, anim) for a quick look.

How the attacker's animation is chosen (OBSERVED, sources/fft_decomp, BATTLE.BIN tables):
  - g_battle_ability_animation_data 0x80093e10, 0x1c6 x 3 bytes, indexed by ability id:
    charge_animation_set_id, attack_animation, text. attack_animation 0 = the weapon strike,
    1 = the item pose, anything else is the animation id itself
    (battle_unit_select_attack_animation_for_ability). SEQ ids 5..7 (RUKA, ARUTE, KANZEN)
    always play 0x2c instead; TYPE1 / TYPE3 (SEQ 0 / 1) read the table.
  - g_battle_ability_charge_animation_sets 0x80093de8, 20 x 2: [0] start, [1] hold.
    battle_action_execute_ability starts [1] (hold) for a charged ability, and for an
    immediate one when its set is non-zero; the Charging / Performing status idle replays [1]
    (battle_unit_set_animation_based_on_status); commence-attack replays [1]; then the
    pre-attack state plays [0] when the set is non-zero (nothing when [0] is 0), else STAND
    0x02 (battle_state_enter_pre_attack_animation); then the attack animation
    (battle_action_set_target_coords_and_attacker_anim). So a spell plays hold 0x2b, start
    0x2a, release 0x2c. In water two deep the hold becomes 0x09.
  - g_battle_weapon_attack_animations 0x80094364, 32 x 3 (0x800943c4 is the next symbol),
    one row per item type: [0] when the target's sprite centre is more than 11 px above the
    attacker's, [2] when 12+ below, else [1] (battle_unit_select_weapon_attack_animation).
    battle.h names these HIGH / LEVEL / LOW (0x40 SWING_HIGH ...); that file's own header
    comment says "(low, level, high)": the enum and the comparison agree, the comment is the
    odd one out (INTERPRETATION). Bows index the row by the shot arc instead (0 / 1 / 2 from
    battle_effect_get_bow_shot_angle); a Golem Guard / reflected target takes [0].
  - battle_unit_set_animation_for_item_abilities: an item on the user's own tile or an
    adjacent one plays HOLD_ITEM 0x39, otherwise THROW_ITEM 0x4c.
  - Reactions (ids 0x1a6..0x1c5): their row's attack animation plays when the reaction strikes
    (used_ability_id = last_attack_id in battle_action_set_damage_display_type_based_on_ability,
    then the non-acting branch of battle_action_set_target_coords_and_attacker_anim). Whether
    their charge set plays too is not shown by the code read: INTERPRETATION, left out.
  - Systemic animations (SYSTEMIC below): each with the decomp function that stores it.
Names: abilities and the first 64 skill sets from BATTLE.BIN's name lists
(management_data.names); skill-set contents from SCUS (battle.Disc.skillset: 176 human sets;
48 monster sets at 0x80065bc4, 5 bytes); animation names from battle.h's
battle_unit_animation_e, weapon classes from data.h's ITEM_TYPE_*, both parsed, not copied.
Not covered: event scripts (they can play any id), effect files moving the caster, monster
sheets' own uses of these ids.
"""
import argparse
import functools
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
ROOT = FFT.parents[1]
DECOMP = ROOT / 'sources/fft_decomp'
sys.path.insert(0, str(HERE))
import battle             # noqa: E402
import core_audit         # noqa: E402
import management_data    # noqa: E402

CHARGE_SETS, ABILITY_ANIMS, WEAPON_ANIMS = 0x80093de8, 0x80093e10, 0x80094364   # BATTLE.BIN
CHARGE_SET_COUNT, ABILITY_ANIM_COUNT, WEAPON_ROWS = 20, 0x1c6, 32
MONSTER_SETS, HUMAN_SET_COUNT, MONSTER_SET_COUNT = 0x80065bc4, 0xB0, 48            # SCUS
USE_WEAPON, USE_ITEM = 0, 1
STAND, HOLD_ITEM, THROW_ITEM = 0x02, 0x39, 0x4c
REACTIONS = range(0x1a6, 0x1c6)
OBS, INT = 'OBSERVED', 'INTERPRETATION'

# (anim id, use, label, decomp function that stores it). Ability-table uses are added by by_anim().
SYSTEMIC = [
    (0x02, 'pre-attack pause (ability without charge set)', OBS, 'battle_state_enter_pre_attack_animation'),
    (0x02, 'stop / petrify / cursed idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x02, 'hit reaction without damage or healing, miss without dodge', OBS,
     'battle_unit_set_target_animation_from_attack_type'),
    (0x03, 'idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x03, 'frog / chicken transformation', OBS, 'battle_unit_update_animation_for_status_changes'),
    (0x04, 'haste idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x05, 'slow idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x06, 'idle (flying sheets)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x07, 'haste idle (flying sheets)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x08, 'slow idle (flying sheets)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x09, 'idle / walk / hit / charge in water 2+ deep; crystal', OBS,
     'battle_unit_set_animation_based_on_status, battle_unit_set_idle_animation_for_movement'),
    (0x0a, 'haste idle or fast walk in water 2+ deep', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x0b, 'slow idle or slow walk in water 2+ deep', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x0c, 'walk step', OBS, 'battle_unit_set_idle_animation_for_movement (from battle_move_start_unit_step)'),
    (0x0d, 'walk step, walk speed >= 0x3000 (fast)', OBS, 'battle_unit_set_idle_animation_for_movement'),
    (0x0e, 'walk step, walk speed < 0x1401 (slow)', OBS, 'battle_unit_set_idle_animation_for_movement'),
    (0x12, 'fly step (flying sheets)', OBS, 'battle_move_start_fly_step'),
    (0x15, 'treasure chest', OBS, 'battle_gfx_apply_status_spritesheet_change'),
    (0x16, 'Mime turn', OBS, 'battle_state_enter_status_execute'),
    (0x17, 'Defend status idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x18, 'dodge (miss with the dodge flag)', OBS, 'battle_unit_set_target_animation_from_attack_type'),
    (0x19, 'hit reaction (HP/MP damage)', OBS, 'battle_unit_set_target_animation_from_attack_type'),
    (0x1a, 'dead (lying)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x1b, 'healed (HP/MP healing), Blade Grasp / Finger Guard / Catch', OBS,
     'battle_unit_set_target_animation_from_attack_type'),
    (0x1b, 'crystal pickup (no ability learnt)', OBS, 'battle_move_start_next_post_movement_step'),
    (0x1c, 'level up (shallow ground)', OBS, 'battle_unit_set_level_up_animation'),
    (0x1d, 'level up (water 1 deep, or a rider)', OBS, 'battle_unit_set_level_up_animation'),
    (0x1e, 'move: jump of 2+ tiles', OBS, 'battle_move_start_unit_jump_step'),
    (0x1f, 'move: fall', OBS, 'battle_move_update_path_step'),
    (0x20, 'move: land after a jump / fall / knockback', OBS, 'battle_move_finish_unit_step_at_tile_edge'),
    (0x21, 'status bit 0 idle (unnamed status)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x23, 'move: climb', OBS, 'battle_move_start_unit_step_at_climb_speed'),
    (0x24, 'sleep idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x24, 'critical HP idle (kneel; sheets below RUKA)', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x25, 'confusion idle', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x2c, 'every ability of RUKA / ARUTE / KANZEN sheets', OBS, 'battle_unit_select_attack_animation_for_ability'),
    (0x30, 'move: short hop', OBS, 'battle_move_start_unit_jump_step'),
    (0x31, 'move: short hop (alternate)', OBS, 'battle_move_start_unit_jump_step'),
    (0x32, 'riding a chocobo', OBS, 'battle_unit_set_animation_based_on_status'),
    (0x33, 'found a hidden item', OBS, 'battle_move_start_next_post_movement_step'),
    (0x34, 'death (Dead status added)', OBS, 'battle_unit_update_animation_for_status_changes'),
    (0x35, 'revive (Dead status removed)', OBS, 'battle_unit_update_animation_for_status_changes'),
    (0x39, 'crystal pickup (ability learnt)', OBS, 'battle_move_start_next_post_movement_step'),
    (0x3c, 'teleport', OBS, 'battle_move_start_teleport_animation'),
    (0x58, 'weapon / shield guard, attacker 12+ higher', OBS, 'battle_unit_set_target_animation_from_attack_type'),
    (0x59, 'weapon / shield guard, level', OBS, 'battle_unit_set_target_animation_from_attack_type'),
    (0x5a, 'weapon / shield guard, attacker 12+ lower', OBS, 'battle_unit_set_target_animation_from_attack_type'),
    (0x75, 'Jump status added (event mode)', OBS, 'battle_unit_update_animation_for_status_changes'),
    (0x76, 'Jump status removed (event mode)', OBS, 'battle_unit_update_animation_for_status_changes'),
]
# The attacker's recoil when its strike is guarded (battle_unit_set_attacker_animation_for_shield_block).
BLOCKED = {0x3d: 0x5e, 0x3e: 0x5f, 0x3f: 0x60, 0x40: 0x5b, 0x41: 0x5c, 0x42: 0x5d,
           0x4d: 0x61, 0x4e: 0x62, 0x4f: 0x63}


def _enum(path, pattern):
    if not path.exists():
        return {}
    return {int(v, 16): k for k, v in re.findall(pattern, path.read_text())}


@functools.lru_cache(None)
def anim_names():
    """{anim id: battle.h name} (battle_unit_animation_e, without the prefix)."""
    return _enum(DECOMP / 'include/fft/battle.h', r'BATTLE_UNIT_ANIMATION_(\w+)\s*=\s*(0x[0-9a-fA-F]+)')


@functools.lru_cache(None)
def weapon_classes():
    """{item type: 'sword', ...} from data.h's ITEM_TYPE_*."""
    names = _enum(DECOMP / 'include/fft/data.h', r'ITEM_TYPE_(?!FLAG_)(\w+)\s*=\s*(0x[0-9a-fA-F]+)')
    return {k: v.lower().replace('_', ' ') for k, v in names.items() if v != 'COUNT'}


@functools.lru_cache(None)
def _disc():
    d = battle.Disc(str(core_audit.DEFAULT_DISC))
    at = lambda addr, n: d.bat[addr - battle.BAT:addr - battle.BAT + n]   # noqa: E731
    cs = at(CHARGE_SETS, 2 * CHARGE_SET_COUNT)
    ab = at(ABILITY_ANIMS, 3 * ABILITY_ANIM_COUNT)
    wp = at(WEAPON_ANIMS, 3 * WEAPON_ROWS)
    abil = management_data.names(d.bat, management_data.ABILITY_NAMES, 512)
    setn = management_data.names(d.bat, management_data.SET_NAMES, 64)
    sets = {k: [a for a in d.skillset(k) if a] for k in range(HUMAN_SET_COUNT)}
    mon = d.at(MONSTER_SETS, 5 * MONSTER_SET_COUNT)
    for k in range(MONSTER_SET_COUNT):
        b = mon[5 * k:5 * k + 5]
        sets[HUMAN_SET_COUNT + k] = [a for a in (b[1 + i] | (0x100 if b[0] & 0x80 >> i else 0)
                                                 for i in range(4)) if a]
    return dict(charge=[tuple(cs[i:i + 2]) for i in range(0, len(cs), 2)],
                rows=[tuple(ab[i:i + 3]) for i in range(0, len(ab), 3)],
                weapons=[tuple(wp[i:i + 3]) for i in range(0, len(wp), 3)],
                abil=abil, setn=setn, sets=sets)


def _set_name(k):
    n = _disc()['setn']
    if k < len(n) and n[k]:
        return n[k]
    return ('monster set 0x%02X' if k >= HUMAN_SET_COUNT else 'set 0x%02X') % k


def weapon_attack_anims():
    """{weapon class: [high, level, low]} (OBSERVED table; bows: the three shot arcs)."""
    cls = weapon_classes()
    return {cls.get(t, 'type 0x%02X' % t): list(r) for t, r in enumerate(_disc()['weapons']) if any(r)}


def _strike_anims():
    return sorted({a for r in weapon_attack_anims().values() for a in r})


def abilities():
    """Every named ability of the animation table, with what its user plays, in order."""
    D = _disc()
    member = defaultdict(list)
    for k, lst in D['sets'].items():
        for a in lst:
            if k not in member[a]:
                member[a].append(k)
    out = []
    for i, (cset, att, _text) in enumerate(D['rows']):
        name = 'Attack' if i == 0 else D['abil'][i]
        if not name.strip():
            continue
        start, hold = D['charge'][cset] if cset < len(D['charge']) else (0, 0)
        ks = member.get(i, [])
        human = [k for k in ks if k < HUMAN_SET_COUNT]
        label = 'Attack' if i == 0 else ', '.join(dict.fromkeys(_set_name(k) for k in (human or ks))) or (
            'reaction' if i in REACTIONS else '')
        if i == 0 or att == USE_WEAPON:
            action, what = _strike_anims(), 'weapon strike (weapon_attack_anims)'
        elif att == USE_ITEM:
            action, what = [HOLD_ITEM, THROW_ITEM], 'item: 0x39 adjacent / self, 0x4c farther'
        else:
            action, what = [att], 'action 0x%02x' % att
        if i == 0:
            seq, note = action, 'the Attack command: ' + what + '; an elemental gun (0x4a..0x4c) does too'
        elif i in REACTIONS:
            seq = action
            note = 'reaction: %s; charge set %d (%02x, %02x) not shown to play (INTERPRETATION)' % (
                what, cset, start, hold)
        else:
            pre = ([hold] if cset and hold else []) + ([start] if cset and start else [])
            seq = pre + [a for a in action if a not in pre]
            note = ('charge set %d: hold %02x, start %02x; %s' % (cset, hold, start, what) if cset
                    else 'no charge set (pre-attack STAND 0x02); ' + what)
        out.append(dict(id=i, name=name, skillset=label, animations=seq, note=note,
                        label=INT if i in REACTIONS else OBS, sets=ks,
                        monster_only=bool(ks) and not human,
                        hold=hold if cset and i not in REACTIONS else 0,
                        start=start if cset and i not in REACTIONS else 0, action=action))
    return out


def by_anim(human_only=True):
    """{anim id: {name, uses, labels}} for every animation with a known use; `labels` runs in
    step with `uses`. human_only drops abilities found only in monster skill sets."""
    names = anim_names()
    res = defaultdict(lambda: dict(uses=[], labels=[]))

    def add(a, use, label):
        if use not in res[a]['uses']:
            res[a]['uses'].append(use)
            res[a]['labels'].append(label)

    abl = [r for r in abilities() if not (human_only and r['monster_only'])]
    # Group by role, then by the ability's first skill set: a whole set reads as one line.
    primary = {r['id']: r['skillset'].split(', ')[0] for r in abl}
    size = defaultdict(int)
    for r in abl:
        size[primary[r['id']]] += 1
    roles = defaultdict(lambda: defaultdict(list))
    for r in abl:
        if r['id'] == 0:
            continue
        for a in ([r['hold']] if r['hold'] else []):
            roles[(a, 'charge hold')][primary[r['id']]].append(r)
        for a in ([r['start']] if r['start'] else []):
            roles[(a, 'cast start')][primary[r['id']]].append(r)
        role = 'weapon strike' if r['action'] == _strike_anims() else 'action'
        for a in r['action']:
            roles[(a, role)][primary[r['id']]].append(r)
    for (a, role), groups in sorted(roles.items()):
        if role == 'weapon strike':     # one line: these follow the Attack rows below
            parts = ['%s (all %d)' % (s, len(rs)) if len(rs) == size[s] and len(rs) > 1
                     else ', '.join('%s (%s)' % (r['name'], s or '-') for r in rs) for s, rs in groups.items()]
            add(a, 'same pose as Attack with that weapon: ' + ', '.join(parts), OBS)
            continue
        for s, rs in groups.items():
            lab = INT if all(r['label'] == INT for r in rs) else OBS
            if len(rs) == size[s] and len(rs) > 1:
                add(a, '%s (all %d, %s)' % (s or '-', len(rs), role), lab)
            else:
                for r in rs:
                    add(a, '%s (%s, %s)' % (r['name'], s or '-', role), lab)
    by = defaultdict(list)
    for cls, row in weapon_attack_anims().items():
        tags = ('arc behind', 'arc side', 'arc ahead') if cls == 'bow' else ('high', 'level', 'low')
        for a, tag in zip(row, tags):
            by[(a, tag)].append(cls)
    for (a, tag), cls in sorted(by.items()):
        add(a, 'Attack %s (%s)' % (tag, ', '.join(cls)), OBS)
    for a, b in BLOCKED.items():
        add(b, 'attack guarded: recoil of %s' % (names.get(a, '0x%02x' % a).lower()), OBS)
    for a, use, label, _src in SYSTEMIC:
        add(a, use, label)
    return {a: dict(name=names.get(a), **res[a]) for a in sorted(res)}


def frames(seq, anim):
    """The frames script anim*2 shows (spritestudio.timeline), and how it ends."""
    sys.path.insert(0, str(FFT / 'studio'))
    import spritestudio
    t = spritestudio.timeline(seq, anim * 2)
    return [s['frame'] for s in t['steps']], t['end']


# The gesture each animation plays on the TI (skill fft-unit-gestures; fft.c GK_*). An animation
# that is not here keeps the raised arms (C8: the wind-up, then the blow frame).
GK = dict(CAST=0, SWAY=1, SWAY_ONCE=2, STEAL=3, CROUCH=4, SEAL=5, HALF=6, STRIKE=7, FIST=8,
          SPELL=10, SUMMON=11, RUIN=12, DASH=13)     # 9 is fft.c's: a weapon that aims
LIGHTS = {1: 'SPELL', 2: 'SUMMON'}              # charge sets with lights round the caster (fx_charge.inc)
GESTURE = {0x28: 'SWAY', 0x56: 'SWAY', 0x57: 'SWAY', 0x6c: 'SWAY', 0x66: 'SWAY_ONCE', 0x69: 'SWAY_ONCE',
           0x71: 'STEAL', 0x72: 'STEAL', 0x16: 'CROUCH', 0x6d: 'SEAL', 0x22: 'HALF',
           0x3e: 'FIST', 0x41: 'FIST', 0x4c: 'FIST', 0x67: 'FIST', 0x68: 'FIST', 0x6a: 'DASH'}
GESTURE_ABILITIES = 454                         # Attack 0 .. the last reaction


def gesture_table():
    """Two abilities a byte, the even one in the high half: each ability's gesture."""
    kinds = bytearray(GESTURE_ABILITIES)
    rows = _disc()['rows']
    for r in abilities():
        if r['id'] < GESTURE_ABILITIES and r['action']:
            kind = 'STRIKE' if len(r['action']) > 3 else GESTURE.get(r['action'][0], 'CAST')
            light = LIGHTS.get(rows[r['id']][0]) if r['id'] and r['id'] not in REACTIONS else None
            if light:
                kind = 'RUIN' if kind == 'STRIKE' else {'CAST': light}[kind]
            kinds[r['id']] = GK[kind]
    return bytes(kinds[i] << 4 | kinds[i + 1] for i in range(0, GESTURE_ABILITIES, 2))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--abilities', action='store_true', help='list abilities with their animations')
    ap.add_argument('--anim', type=lambda s: int(s, 0), help='one animation id')
    ap.add_argument('--seq', default='TYPE1')
    a = ap.parse_args()
    if a.abilities:
        for r in abilities():
            print('%03x %-16s %-22s %s  %s%s' % (r['id'], r['name'], r['skillset'][:22],
                  ' '.join('%02x' % x for x in r['animations']), r['note'],
                  '  [monster]' if r['monster_only'] else ''))
        return
    table = by_anim()
    for anim, e in table.items():
        if a.anim is not None and anim != a.anim:
            continue
        f, end = frames(a.seq, anim)
        print('0x%02x %-28s %s frames %s (%s)' % (anim, e['name'] or '-', a.seq, f[:16], end))
        for u, lab in zip(e['uses'], e['labels']):
            print('       %s%s' % (u, '' if lab == OBS else '  [INTERPRETATION]'))
    if a.anim is None:
        sys.path.insert(0, str(FFT / 'studio'))
        import spritestudio
        offs, pay = spritestudio._seq(a.seq)
        unused = [i for i in range(len(offs) // 2) if 0 <= offs[2 * i] < len(pay) and i not in table]
        print('%s scripts with no known use: %s' % (a.seq, ' '.join('%02x' % i for i in unused)))
        print('weapon rows:', weapon_attack_anims())


if __name__ == '__main__':
    main()
