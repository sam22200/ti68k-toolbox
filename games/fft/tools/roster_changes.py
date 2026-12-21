#!/usr/bin/env python3
"""Who joins the party and who leaves it, per scenario, for the census: guests and recruits.

OBSERVED (sources/fft_decomp; the rules the game applies when an event or a battle ends):
- An ENTD unit's flags (entd_unit_t +0x01, unit.h unit_flags_e) carry two persistence
  controls and a loader: SAVE_FORMATION 0x01 (written back to a guest slot, 16..19),
  LOAD_FORMATION 0x08 (the unit IS the roster's unit of that sprite set,
  main_unit_init_job_data_from_entd) and JOIN_AFTER_EVENT 0x10.
- An event runs the party rules with opcode 0x78 DISPLAY_CONDITIONS 7
  (APPLY_POST_BATTLE_UNIT_CHANGES, require_condition_dispatch), on its own ENTD's units, in
  battles and scenes alike: require_party_save_battle_units_and_find_join_candidates:
  - a unit taken from a guest slot without SAVE_FORMATION is removed from the roster: the
    guest leaves (Gafgarion at Zirekile); with SAVE_FORMATION it is saved back, still a guest;
  - a unit not from the roster (or just removed from its guest slot), not Ramza (sprite set
    >= 4), ENTD unit id >= 4, with JOIN_AFTER_EVENT: with SAVE_FORMATION it is saved into a
    guest slot, silently; without, it is offered to the player (the recruit panel,
    require_apply_post_battle_unit_changes) and joins for good. A guest taken from the roster
    without SAVE_FORMATION but with JOIN_AFTER_EVENT thus becomes a member (Mustadio at Goug).
- CallFunction 0x01 JOIN_UNITS_SILENTLY (battle_script_join_units_silently) saves the
  JOIN_AFTER_EVENT units at once, without the panel (the academy's first party).
- Opcode 0x7A DISMISS_UNIT (u16 sprite set) removes that roster unit, its gear to the
  inventory (battle_ and world_script_dismiss_unit_event_instruction): Algus, Delita.
- The ENTD presence bits (team flags +0x18, 0xC0): neither leaves the unit out unless an
  AddUnit (opcode 0x45, ENTD unit id) brings it, in that event or an earlier one on the same
  ENTD (Goug's Mustadio: added in 0A7, saved by 0A8's rules).
NOT MODELLED: a party member removed by the battle itself (disabled at the end, the first
loop of the same function), Invitation, and the brave/faith departures.
"""

SAVE_FORMATION, LOAD_FORMATION, JOIN_AFTER_EVENT = 0x01, 0x08, 0x10
PRESENCE = 0xc0
DISMISS_UNIT, ADD_UNIT, CALL_FUNCTION, JOIN_UNITS_SILENTLY = 0x7a, 0x45, 0x43, 0x01
DISPLAY_CONDITIONS, UNIT_CHANGES = 0x78, 0x07
RAMZA_END = 0x04          # character identities 1..3 are Ramza's chapters


def who(name):
    """A character's name without its story variant: mustadio_guest, mustadio_join -> mustadio."""
    for tail in ('_guest', '_join', '_events', '_chapter_1', '_chapter_2_3', '_chapter_4'):
        if name.endswith(tail):
            return name[:-len(tail)]
    return name


def changes(events, party, names=None):
    """The roster changes of one scenario, in the order the game applies them.

    events: its events in order, [dict(event, entd, units, ops)]: units = the event's ENTD units,
    [dict(identity, flags, team, unit_id, source)], ops = its [(opcode, args)]; party:
    {identity: 'guest' | 'member'} before the scenario, updated in place.
    Returns [dict(change, identity, name, who, unit_id, panel, event, source)], change one of
    guest (joins as a guest), member (joins for good), guest-to-member, leaves (with `from`).
    """
    names = names or {}
    out = []

    def note(change, e, u, panel=False, frm=None):
        n = names.get(u['identity'], '0x%02x' % u['identity'])
        d = dict(change=change, identity=u['identity'], name=n, who=who(n), unit_id=u.get('unit_id'),
                 panel=panel, event='%03X' % e, source=u['source'])
        if frm:
            d['from'] = frm
        out.append(d)

    added, entd = set(), None
    for ev in events:
        e, ops = ev['event'], ev['ops']
        if ev.get('entd') != entd:                     # a unit added stays for the ENTD's events
            added, entd = set(), ev.get('entd')
        added |= {a[0] | a[1] << 8 for op, a in ops if op == ADD_UNIT}
        units = [u for u in ev['units'] if u['identity'] >= RAMZA_END
                 and (u['team'] & PRESENCE or u['unit_id'] in added)]   # on the field
        for op, a in ops:
            if op == DISPLAY_CONDITIONS and a[0] == UNIT_CHANGES:
                for u in units:
                    ident, fl = u['identity'], u['flags']
                    if fl & LOAD_FORMATION:
                        if ident >= 0x80 or party.get(ident) != 'guest' or fl & SAVE_FORMATION:
                            continue                   # a member, or a guest who stays one
                        if fl & JOIN_AFTER_EVENT and u['unit_id'] >= 4:
                            party[ident] = 'member'
                            note('guest-to-member', e, u, panel=True)
                        else:
                            party.pop(ident, None)
                            note('leaves', e, u, frm='guest')
                    elif fl & JOIN_AFTER_EVENT and u['unit_id'] >= 4 and party.get(ident) is None:
                        kind = 'guest' if fl & SAVE_FORMATION else 'member'
                        if ident < 0x80:               # generics are counted per unit, not per sheet
                            party[ident] = kind
                        note(kind, e, u, panel=kind == 'member')
            elif op == CALL_FUNCTION and a[0] == JOIN_UNITS_SILENTLY:
                for u in units:
                    ident, fl = u['identity'], u['flags']
                    if fl & JOIN_AFTER_EVENT and not fl & LOAD_FORMATION and party.get(ident) is None:
                        kind = 'guest' if fl & SAVE_FORMATION else 'member'
                        if ident < 0x80:
                            party[ident] = kind
                        note(kind, e, u)
            elif op == DISMISS_UNIT:
                ident = a[0] | a[1] << 8
                if ident in party:                     # the game finds nobody otherwise
                    note('leaves', e, dict(identity=ident, source='DismissUnit 0x%02x' % ident),
                         frm=party.pop(ident))
    return out
