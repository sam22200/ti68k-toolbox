# The decision ledger: every user choice in the FFT Studios, to learn their taste

User's request (2026-12-20): « quand je soumets des décisions ou rip ou validations tu track
les décisions quelque part pour apprendre les choix et potentiellement faire derrière
toi-même les rip / choix automatiquement ». Their answers the same day:
- **how far « automatiquement » goes: propose + prepare.** Claude writes PROPOSED decisions
  with their evidence and may run apply + Rip + test on them (`ledger prepare`), apart from
  the approved build. The user approves every decision; nothing is approved, locked or
  shipped by the ledger;
- the ledger is **committed** (`games/fft/manifest/ledger.jsonl`, git's union merge in
  `.gitattributes`): it is shared by every worktree and survives them;
- **the map look first**, end to end;
- a default or a proposal left in force counts as a **weak yes** (a quarter of a choice),
  never enough alone for high confidence.

Code: `studio/ledger.py`; CLI: `fft-studio ledger`; tests: `studio/test_ledger.py`
(`make -C games/fft studio-test`). Not to be confused with `campaign/budget_ledger.json`
(the archive budget, which STUDIO_PLAN calls "the ledger").

## 1. What each Studio wrote before (inventory, 2026-12-20)

| Studio | Record (state) | Event log (local, per worktree) |
|---|---|---|
| Maps (8091) | `manifest/maps/NNN.json`: decisions with state, author, `previous`, 50 undo steps; the last offers only (`looks`, `fx_proposals`, the last duel) | `x/studio/events.jsonl`: decision, decision-state, undo, duel-vote (without its side), duel-won, progress, ship, notes, asks |
| Scenes (8093) | `manifest/scenes/SID.json`: view, trim, frame, staging | `x/studio/scenes/events.jsonl` |
| Sprites (8096) | `manifest/sprites/<person>.json` (local): pose verdicts, look, shifts, notes | `x/sprite-studio/events.jsonl` |
| Effects (8095) | none until E3 (`manifest/effects/<EID>.json`) | films and groups |

The rejected options, the duel sides, and the history outside the current worktree were
lost: the offers are overwritten by the next proposal, and the logs die with their
worktree.

## 2. The line

One JSON line per user act, written by `ledger.write()` and nothing else:

```json
{"schema": "FFT_LEDGER_1", "at": "2026-12-18T16:37:02-06:00", "build": "4999f35-dirty",
 "studio": "maps", "subject": "72", "key": "look", "act": "pick",
 "chosen": {"value": {"contrast": 0.95, "crisp": 0.5}, "name": "Contraste + murs éclairés"},
 "offered": [{"name": "...", "value": {...}, "source": "looks", "author": "claude"}, ...],
 "rejected": [1, 2, 3],
 "proposed_by": "claude",
 "previous": {"value": {...}, "state": "approved", "author": "user"},
 "words": "la pierre texturée",
 "context": {"surfaces": {...}, "kind": "story", "chapter": 1, "tags": [...], "indoor": false,
             "water": "still", "weather": "none", "night": false},
 "trail": 5, "via": "web", "source": "live"}
```

- `act`: set (a value set directly), pick (one of the proposed looks or effect sets), duel
  (a blind duel's winner), duel-round (one vote: the two looks shown, the side kept),
  approve / lock / reject (a proposal answered), undo, progress (a rip state), ship and
  validate (a delivery, a map marked approved: `context.decisions` holds every decision in
  force and who set it), note / reply / ask (the user's words).
- `rejected` indexes `offered`. Overriding a proposal rejects it.
- Only the user's acts are lines; Claude's proposals appear as the `offered` / `previous`
  of the act that answers them. A no-op (the same value and state again: the 3DS re-sending
  its decisions) writes nothing.
- `via`: web (the server's POST handlers), 3ds (the sync's pulls) or cli. `build`:
  `git describe --always --dirty`. `source`: live or `backfill:<log>`.
- No Square data: ids, parameters and the user's words only.
- Where it goes: `ledger.where()` decides at every call: a Studio sandbox
  (`FFT_STUDIO_SANDBOX`, `FFT_SPRITE_SANDBOX`, `FFT_EFFECT_SANDBOX`), `FFT_LEDGER`, or beside the map records
  when a test moved them, never the committed file from a test.

The hooks: `mapstudio.decide` / `set_state` / `undo` / `annotate` / `reply`, `duel.vote` /
`adopt`, `effects.pick`, `catalog.set_progress`, `ship.ship`, `scenes.decide` /
`set_state` / `annotate`, `spritestudio.decide` / `approve` / `set_look` / `set_shift` /
`annotate`, `fxdecide.decide` / `approve` (the Effects Studio, `studio` 'effects', key
'verdict', only the user's own verdicts: Claude's proposals are not choices). Every hook
goes through `ledger.safe`, so a ledger error never breaks a decision.

## 3. Reading and learning

- `acts()` folds live tuning: a `set` following a set or pick on the same subject and key
  within 10 minutes replaces it (`trail` counts the moves, `first` keeps the start).
- `finals(studio, key)`: per subject, the last value the user left in force. Its weight:
  1 on a validated map (ripped, approved, shipped), ½ on a map still in progress, ¼ for a
  value someone else set that was left in force at a validation. Values the Studio no
  longer offers (water_tone `scales-light`, retired 2026-12-18) are skipped.
- `look_taste()`: per global look knob (style, contrast, brightness, colour, matter,
  crisp, light, shadow, relight, volumes, fold, seams, under, outline...; the per-map knobs
  offsets, elements, views and relight_view are left out), the weighted median, the share
  that agrees (within `TOL`), how often the user moved it off C2's default and which way,
  and the pairwise evidence: the chosen look against each rejected one (duel rounds, picks,
  rejected proposals, undos).
- `key_taste(studio, key)`: a categorical key's value per bucket (`BUCKET`: water_tone and
  fx_base by the water detected, fx_weather by the weather, sprite verdicts by Claude's
  reason: native30, cluster, converter, costume).
- Confidence: high when 4 or more full choices with 75 % agreement and none of the last
  10 against it, medium from 2 at 60 %, low otherwise.
- `predict_look(m)`: each knob of medium or high confidence at the median of the maps'
  final looks, weighted by their likeness to m (surfaces' mix, indoor, tags);
  `predict_key(...)` for the rest. `why_look()` writes the evidence in one French line.

## 4. Use

- `look.propose` orders Claude's looks by their distance to the prediction
  (`rank_looks`); `look.auto` breaks near-equal scores (within 0.01) the same way
  (`rank_auto`).
- `ledger.propose_map(m)` (`fft-studio ledger propose N`): the look when its prediction is
  medium or high and differs from the look in force (the map's own lighting kept), plus
  each `MAP_KEYS` key at high confidence. It writes them as PROPOSED decisions whose note
  starts with « Proposé d'après tes choix précédents » followed by the evidence, and puts
  the look first among the proposed looks (« Tes choix précédents »). A locked decision,
  or one the user set, is never touched. The web client tags such a proposal « d'après tes
  choix ». The 3DS shows the note on its proposals page.
- `ledger.prepare(m)` (`fft-studio ledger prepare N`): apply + Rip + test with the
  proposals in force (`mapstudio.PROPOSED`), into `x/studio/build-proposed` and
  `x/studio/trial-proposed`. The record's `built`, `trial` and rip state stay as they
  are; the result goes to the record's `prepared` and to the proposals' notes.
- When the user approves a ledger proposal, the line says `proposed_by: ledger`. Accepted
  and rejected counts per key are in the report.
- A whole pack at once: `studio/packprep.py propose II-A` (`current/studio.md`). The
  predicted look alone left Dorter at C2's default, washed out (1 to 5 % middle greys):
  `predict_look` drops contrast (43 % agreement) although the user lowered brightness
  every time they moved it (4 of 4). So the pack look starts from `look.auto`'s scores
  and the ledger judges each knob it moves: within `TOL` of the median, or the way the
  user moved it (3 moves to 1 at least).

## 5. History (backfill, 2026-12-20)

`fft-studio ledger backfill --maps LOG --scenes LOG --since ISO` (idempotent). It filled
the committed ledger from the only surviving map log (worktree
`fft-tiemu-performance-078f18`, 2026-12-09 .. 12-19) and the committed records: 380 lines,
135 choices after folding. It dropped:
- 1,480 3DS repeats;
- the smoke test before 2026-12-09 11:00;
- what pulls from a console on this PC applied (127.0.0.1: Claude's QA in Azahar; the
  scene log's two "user" decisions were that).

The duel votes of that period have no side in the log. Backfilled contexts are today's.
What it shows, matching the fft-studio skill's taste notes: on the 9 validated maps,
crisp raised on 6 and matter on 5, folds (volumes, fold) lowered on 4 each, contrast
moved on 7 (5 up). Water tone `light` on still water is high confidence.
