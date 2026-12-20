#!/usr/bin/env python3
"""Forced weather: the strength the disc imposes on a scenario (battle or scene), for the census.

The strength's kind and its TI effect are the map Studio's rule, one table for every Studio:
`studio/mapstudio.py` `weather_of` (2 rain, 3 storm, 4 strong storm, snow when the map's GNS
sets SNOW) and `FORCED_FX` (rain 77, storm 66b, snow 48: effects already coded,
fft-map-extraction references/weather.md). This file only reads what the scenario does.

OBSERVED (sources/fft_decomp):
- Strength = script variable 0x23 (battle.h BATTLE_WEATHER_*): 0 and 1 none, 2 rain, 3 storm,
  4 strong storm.
- A scenario starts with EVENT/ATTACK.OUT byte 3: weather in its low nibble, the map
  arrangement in its high one (attack_load_scenario_conditionals.c).
- An event changes it with opcode 0x3C WEATHER (u16): the id in bits 0-3, applied only when
  bits 8-11 are set (battle_script_process_pending_requests.c). BATTLE.BIN's table 0x801696e4
  maps ids 0-4 to clear, clear, light rain, rain, heavy rain: the strengths themselves.
"""

WEATHER_OPCODE = 0x3c


def applied(args):
    """The strength a WEATHER opcode's operand bytes apply, None when it applies nothing."""
    w = args[0] | args[1] << 8
    return w & 0xf if w & 0xf00 else None


def forced(scenario_byte3, event_ops):
    """The weather strength the disc forces on a scenario, None when nothing is forced.

    scenario_byte3: its ATTACK.OUT byte 3; event_ops: [(event, [(opcode, args), ...]), ...].
    The default is the strength it starts with; one that starts clear takes the strongest its
    script applies.
    """
    start = scenario_byte3 & 0xf
    changes = [(e, s) for e, ops in event_ops for op, a in ops
               if op == WEATHER_OPCODE and (s := applied(a)) is not None]
    strength = start if start >= 2 else max([s for _, s in changes] + [0])
    if strength < 2:
        return None
    return dict(strength=min(strength, 4), start=start, changes=[['%03X' % e, s] for e, s in changes])
