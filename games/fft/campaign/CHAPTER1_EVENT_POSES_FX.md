# Chapter I: event poses and missing combat effects (census, 2026-12-11)

What Chapter I's scenes and battles need beyond what `BUDGET_LEDGER.md` prices: the
characters' **event poses** outside the 30 battle poses per body, and the **combat effects**
not shipped yet. Census made by a side session from `sources/fft_decomp` and the disc; no
bank, ledger or code was changed. Its scripts live outside git (side-session notes folder
`event-poses-fx-scripts/`: `event_poses.py`, `banks.py`, `dedupe.py`, `dupnative.py`,
`perchar.py`, `seqdump.py`, `fx.py`; run with `tools/pyenv`).

**Result: 244,947 bytes, which alone fill 101.2 % of the ledger's 242,000-byte "not yet
measured" line. Pack I's margin falls from 421,434 to 176,487 bytes.**

## 1. Event poses: 100,947 bytes

### How a scene pose reaches the screen (OBSERVED in the decompilation)

- The event opcodes UnitAnim `0x11`, WalkToAnim `0x79` and UnitAnimRotate `0x8c` carry an
  animation id.
- **id < 500**: SEQ index `id * 2 + facing` in the body's own SEQ (TYPE1/TYPE3), frames
  below `0xd2` from its own SHP (`battle_gfx_update_and_animate_unit_wep_eff.c`,
  `select_unit_shp_frame.c`). Event id 2 is the walk-by-sixteenth table: frames 1, 2, 3, 7,
  8, the directional stands.
- **id 500..599 / 600..**: an animation of EVTCHR slot 0 / 1; frames from `0xd2` on come
  from that bank. LoadEvtchr `0x58 (slot, bank)` loads `0x7800` bytes at `bank * 0x7800` of
  `EVENT/EVTCHR.BIN` (64 SEQ pointers, `0x400` SEQ, 40 SHP frames, `0x1e0`, `0x200` CLUT,
  a 256 x 200 4bpp image).
- **The special scene poses (Teta's greeting, Ovelia, Alma kneeling and crying...) are EVTCHR
  frames, not battle-sheet frames.** The ledger's actor line counts the battle set only
  (60 bodies x 30 poses); the census lists 26 EVTCHR banks, but no rate applied to them.

### Measured on the 90 Chapter I events (`census/chapter-01.json`)

| Part | Frames | Bytes (161 per frame) |
|---|---:|---:|
| EVTCHR frames shown (26 banks: 617, **601 distinct** after mirror pooling) | 601 | 96,761 |
| Battle-sheet frames outside the 30 poses, played by events (ids < 500) | 26 | 4,186 |
| **Total** | **627** | **100,947** |

- No EVTCHR frame is shared by two bodies; one of 617 equals a battle frame of the same body.
- EVTCHR frames per body: Delita I 111, male knight 96, Algus 71, Ramza I 69, Alma 44,
  Wiegraf 36, Teta 36 (5,796 bytes), female knight 23, Zalbag 23, Ovelia 19, Dycedarg 19,
  Delita II 14, thief 9, the rest under 6.
- Battle-sheet extras: Algus 8, Zalbag 6, male knight 4, Agrias 2, female knight 2, thief 2,
  chocobo 2.
- **Upper variant**: 77 EVTCHR frames are wider than 27 source pixels (the TI's 16-pixel
  record at 0.6 scale). If each takes two records: **113,344 bytes**.
- **Not counted**: the directional stands (frames 1, 2, 3, 7, 8) of 28 bodies, 140 frames,
  22,540 bytes. Today's scenes substitute the battle idle pose for them.

## 2. Combat effects not shipped: 144,000 bytes

Superseded: the ledger's `effect` rate is 6,000 bytes and the plan is 30 nominal + 20
secondary + 20 optional effects (`BUDGET_LEDGER.md`, `EFFECT_PLAN.md`); kept as the
2026-12-11 record.

- Chapter I's ability sets, counted whole (`chapter_audit.json`: 42 sets, 155 actions):
  137 have an effect file (`g_battle_effect_ability_ids`, `BATTLE.BIN` `0x801b63f0`);
  16 ship today (`effects.json`).
- **121 abilities, 120 distinct effect files missing**: White Magic 14, Black Magic 14,
  Time Magic 10, Item 14, Punch Art 8, Steal 8, Sword Spirit 4, Guts 3, Basic Skill 2,
  Holy Magic 2, monsters 42.
- 120 x 1,200 (ledger rate `effect`) = **144,000 bytes**. At the measured mean of today's
  12 recorded programs (961 bytes + 12 bytes of index): 116,760 bytes.
- The archive plan (`history/campaign/CHAPTER1_ARCHIVE_PLAN.md`) carried 75 programs / 90,000 bytes: 45
  programs and 54,000 bytes short. No list of those 75 was found.
- **The rate is too low (user, 2026-12-11): an effect weighs 5-7 KB, not 1,200 bytes.**
  The ledger's `effect` rate and the 961-byte mean cover the recorded program alone. At
  5-7 KB the 120 missing effects take **600,000-840,000 bytes**, more than Pack I's whole
  421,434-byte margin; after the event poses (100,947) about 320 KB is left, i.e. 45-64
  effects, before the rest of the pending line. The figures below use the old rate.
- **The plan is 50 to 75 ripped effects, not the 120 missing (user, 2026-12-11)**: at
  5-7 KB, 250,000-525,000 bytes. Against the ~320 KB left after the event poses, 50 fit
  (250-350 KB); 75 fit only near 4.3 KB each. The ledger's `effect` rate (1,200) is still
  the recorded-program figure and should become 5-7 KB.
- **Upper variant**: add the sets the player can reach in Chapter I (Summoner, Mediator,
  Oracle, Geomancer, Lancer): 172 files, **206,400 bytes**. `chapter_audit` reads
  first-tier formations only.

## 3. The ledger

Superseded: the event poses are a ledger line (100,947), and Pack I's measured margin is
198,882 bytes, 180,000 earmarked for the 30 nominal effects, 18,882 free
(`BUDGET_LEDGER.md`, `EFFECT_PLAN.md`); kept as the 2026-12-11 record.

- The two lines together: 244,947 bytes, **101.2 %** of the 242,000-byte pending line. That
  line must still hold the choreography scripts, encounters/objectives/deployment, the cold
  text reader and the C2 map delta. Only its "ten optional effects" envelope (40-80 KB,
  HANDOVER 2026-11-24) overlaps the effects.

| Pack I margin (today 421,434 bytes) | Bytes |
|---|---:|
| Both lines added on top of the pending line | **176,487** |
| Crediting the 80 KB optional-effects envelope | 256,487 |
| Upper variants (wide frames doubled, player-reachable sets) | 101,690 |

Proposed `budget_ledger.json` lines (Chapter I; not applied):

```json
{"name": "event poses: 601 EVTCHR frames + 26 sheet frames beyond native30", "estimate": 100947, "measured": null, "source": "EVTCHR census 2026-12-11, 627 x frame"},
{"name": "combat effects not yet shipped: 120 effect files", "estimate": 144000, "measured": null, "source": "chapter1-audit sets x g_battle_effect_ability_ids, 120 x effect"}
```
