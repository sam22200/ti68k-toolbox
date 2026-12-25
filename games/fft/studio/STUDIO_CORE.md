# The Studios' shared core: plan and progress

The user approved this plan on 2026-12-20. The four Studios (maps, sprites, scenes, combat
effects) grew in parallel sessions. They now share one set of rules and will share one
server, one catalogue of items, one record core and one 3DS sync. On top of that, the
bridges let a scene list the views, animations and effects it needs, each with its rip
state.

The user's decisions:
- one server on port **8091**;
- **new Studio features frozen** until S5 (bug fixes still go in);
- the user's rip records **committed as they go**;
- **S1 first, then the bridges**.

One session does the steps one at a time. Each step is a small merge with its ti-card. The
golden must not move: that is the proof that no rip changed.

## Where it starts (main, 2026-12-20)

| | Maps | Sprites | Scenes | Combat effects |
|---|---|---|---|---|
| Server | `server.py` :8091 | `sprite_server.py` :8096 | `sceneserver.py` :8093 | `fxserver.py` :8095 |
| Records | `manifest/maps/NNN.json` | `manifest/sprites/<person>.json` | `manifest/scenes/SSS.json` | none yet |
| Decision states | proposed / approved / locked / rejected | proposed / approved | as maps | – |
| Notes / asks / undo | yes / yes / yes | notes (`by`) | notes | – |
| 3DS sync | 2 s loop, `sent.json` | 2 s loop, sha index | 3 s loop, started apart | push only |

What is duplicated:
- four HTTP servers;
- three job queues;
- three 3DS pull/push loops and three console outboxes;
- `now`/`event`/`decide`/`annotate` written per Studio.

Every Studio `.py` is an extractor input in `tools/golden_refresh.sh`, so a server-only fix
still triggers a reconstruction from the disc (nightly since 2026-12-21, `campaign/MERGE_GATE.md`).

## Steps

| # | Step | Merge | State |
|---|---|---|---|
| S0 | The user's map records committed; the 8091 server runs from main | ship-gate (records are extractor inputs) | in progress |
| S1 | One rule for the value in force: `tools/decision_rule.py` | ship-gate, golden unchanged | done |
| S2 | Common catalogue `studio/items.py` (ids `map:091`, `view:091/2`, `char:ramza`, `anim:ramza/3`, `pose:ramza/32`, `fx:E025`, `surf:55`, `scene:001`; links; used in); web bridges: scene preconditions link out, the map sheet lists its scenes, deep links | Studio-only | done |
| S3 | One server on 8091 (`studio/hub.py`, a prefix per Studio), old ports redirect; the servers, 3DS bridges and `items.py` are no longer extractor inputs (`golden_refresh.sh`) | Studio-only | done |
| S4a | Common record core `studio/core.py`: one clock (local time with its offset), one atomic save, one event line `{at, studio, kind, …}` and stamp, used by the map, scene and sprite Studios | Studio-only | done |
| S4b | One note schema (`author`; the sprite notes' older `by` still read); the « 🤖 Claude » requests in the scene and sprite Studios, one `fft-studio asks --watch` for all | Studio-only | done |
| S4c | Undo and redo in the scene and sprite Studios (`core.parts` / `push_change` / `step`) | Studio-only | done |
| S5a | PC: one 3DS sync loop for the maps, sprites and scenes (`studio/sync3ds.py`, started by the hub), one sha-index pusher (`tds.push_index`) and one outbox reader (`tds.pull_outbox`) | Studio-only | done |
| S5b | Console: one outbox, `studio/out/`, for the maps, sprites and scenes (a `"studio"` member each); the PC still reads the older app's `spr/out` and `scn/out` | Studio-only, new .3dsx | done |
| S5c | Console: the map Studio's notes in the shared reporter's shape (side, rot, x/y/region); they stay pinned on the zoomed view (user 2026-12-20) | Studio-only, new .3dsx | done |
| S5d | A hub "À faire" list on the console: the notes Claude answered and the decisions it proposed, a tap opens the item (`studio/todo.py`) | Studio-only, new .3dsx | done |
| S6 | Combat effects: records, decisions and 3DS pull on the core; the shared reporter in the effects mode (it needs their records) | Studio-only, new .3dsx | |
| P1-M1 | Batch approval for the four Studios: `studio/batch.py`, `/batch/` on the hub (rip-tooling review P1, user 2026-12-22) | Studio-only | done |
| P1-M2 | Learning everywhere: persons' looks and scenes' crops predicted, the map auto score measured against the user's choices (`DECISION_LEDGER.md` § 6) | ledger.py, look.py: extractor inputs | done |
| P1-M3 | The chapter's worksite: `studio/chantier.py`, the hub's front page and the head of the console's « À faire » | Studio-only | done |
| P1-M4 | Pack I's budget allocator for the scene poses: `studio/allocator.py`, `/budget/` on the hub | Studio-only | done |

Rules for the whole project:
- No bulk rewrite of records. Each step is tested on a copy of the user's records.
- Claude proposes, the user decides.

## S1: the value in force

`tools/decision_rule.py` holds the one rule. A proposal changes nothing until the user
approves it, so the value in force is the one before it, kept in `previous`.

A proposal made over another proposal used to keep the first proposal as its `previous`.
The rule copies did not agree on that case:
- the map Studio (`mapstudio.decision`) and the scene picture showed the first proposal as
  in force;
- the extractor fell back to the legacy constant.

Now `decision_rule.previous` keeps the value in force before both proposals, and a
rejection restores it.

Readers that go through the rule:
- `mapstudio.decision`;
- `extract.record_decision`;
- `scene_picture.in_force` (so `scenes.value` too);
- `scene_staging`;
- `units.approved_look` (the look and the shifts);
- `sprite_kept.decisions`.

Writers: `mapstudio.decide` and `scenes.decide`. The sprite Studio stores no `previous`,
because Claude never overrides an approved verdict there.

On the day of the change, none of the user's live records held a proposal, so no rip moves.

## S2 and S3: ids, bridges, one server

`studio/items.py` gives every ripped thing one id and the page that opens it:

| Kind | Id | Page |
|---|---|---|
| map | `map:091` | `/maps/?map=91` |
| view | `view:091/2` | `/maps/?map=91&view=2` |
| person | `char:ramza` | `/sprites/?char=ramza` |
| pose | `pose:ramza/32` | `/sprites/?char=ramza&pose=32` |
| animation | `anim:ramza/3` | `/sprites/?char=ramza&anim=3` |
| scene | `scene:001` | `/scenes/?scene=001` |
| combat effect | `fx:E025` | `/effects/?fx=E025` |

`GET /api/items?id=…` answers on every Studio with the id, its link and where it is used:
- a map: the scenes played on it;
- a person: the scenes they appear in.

The scene preconditions carry an id and a link for the battle map, each character and each
pose.

`studio/hub.py` serves the four Studios on 8091, each under its prefix. The requests go to
each Studio's own handler, so their routes did not change; the pages use relative URLs.
`studio/scenes.py` became `scenestudio.py`, because `tools/scenes.py` took its place in a
single process.

The servers, the 3DS bridges and `items.py` stay out of the golden inputs, since no
generator imports them. A merge that touches only them therefore skips the reconstruction.

## S4a: the record core

`studio/core.py` holds the shared record functions; the map, scene and sprite Studios call it:
- `now`: the change time, local, to the second, with its UTC offset. The scene and sprite
  Studios had no offset before.
- `write_json`: a temporary file, then a rename, so a crash never leaves half a record. The
  sprite records used to be written in place.
- `event` and `stamp`: one line format `{at, studio, kind, …}` in each Studio's own log. The
  web clients still poll their own Studio's stamp.

The Effects Studio has no records of its own yet; S6 brings it onto the core.

## S4b: notes and requests to Claude everywhere

Every Studio now writes a note's and a reply's author as `author`. Sprite notes written before
S4b say `by`; `core.author` reads both. The note states follow one rule, `core.next_state`:
- Claude's reply makes a note `answered`;
- the user's reply opens it again;
- `done` closes it.

Requests to Claude work as in the map Studio, on a scene or a person:
- a « 🤖 Claude » button on an open note;
- « 🤖 Toutes les notes à Claude ».

Each Studio keeps its requests in the record's `asks` (`core.ask_add`, `core.ask_close`). A
reply from Claude closes the note's request, and closes 'notes' once no note is left open.
`fft-studio asks [--watch]` lists the requests of all three Studios together, oldest first:
- `ASK 091 #1 …` for a map;
- `ASK scènes 003 #1 …` for a scene;
- `ASK sprites ramza #2 …` for a person.

Claude answers with `fft-scenes reply` or `fft-sprites reply`.

## S4c: undo and redo everywhere

The scene and sprite Studios keep an undo stack of 50 steps, like the map Studio. A step
records the parts of the record it changed, as they were before and after:
- scenes: each decision; a view change also moves the trim's view, and that belongs to the
  same step;
- sprites: each pose's verdict and shift, each costume, each animation verdict with the
  poses it wrote, and the look.

The step is built from a copy taken before the change (`core.parts`) and the entries that
differ after it (`core.push_change`). `core.step` restores one, moving it to the other
stack. A new change empties the redo stack. The pages show ↶ and ↷ with their counts:
- scenes: `POST api/scenes/S/undo|redo`;
- sprites: `POST api/characters/KEY/undo|redo`.

The map Studio keeps its own step format (`key`, `before`, `after`), which the user's records
already hold.

## S5a: one 3DS loop on the PC

`studio/sync3ds.py` runs one loop for every Studio against the paired console: each turn,
the maps' round (`tds.sync_once`, the map open or the one the web client follows), the
sprites' (`sprite_tds.sync_once`) and the scenes' (`scenetds.sync_once`, pushed when a scene
record changed). `fft-studio serve --3ds` starts it once; `fft-studio sync`, `fft-sprites
sync` and `fft-scenes sync-3ds` run it for their Studio alone. The scene Studio's 3DS sync
used to be started apart: it now runs with the others.

- A console that does not answer raises `tds.Unreachable`: the turn stops, the loop waits
  (5 s at least) and reads every index from the console again when it is back.
- Any other failure is said once per Studio; that Studio is tried again on the next turn
  and the others go on.
- `tds.push_index(folder, files)`: only the files whose sha the console's `index.txt` does
  not hold, then the index, keys from earlier pushes kept. Sprites, scenes, the effects
  Studio (`studio/efx`) and the maps' effect animations (`studio/fx`) push through it.
  The map push keeps its own `sent.json`, which also says which map the console holds.
- `tds.pull_outbox(folder, apply)`: the console's requests oldest first, each applied then
  deleted; one that fails stays on the SD and is said.
- The combat effects have a loop of their own beside it (`fxtds.sync`, started by the hub since
  2026-12-25; before, a separate `fft-effects sync` nobody restarted: requests stayed on the SD).

`make -C games/fft studio-test` runs `studio/test_sync3ds.py` (a console in a dict).

## S5b: one outbox on the console

Every console mode writes its requests in `studio/out/`, with a `"studio"` member:
`"maps"` (file names start with the map number), `"sprites"` (`spr-`), `"scenes"`
(`scn-`); the shared reporter's files start with `rep-` and carry the mode's member in
their subject. `tds.pull_outbox(..., studio=NAME)` takes only that Studio's requests and
leaves the others; a request with no member, written by an older app, is the maps'. The
sprite and scene rounds still read `studio/spr/out` and `studio/scn/out` until every
console runs the new app.

On the console, leaving the map Studio drops only the maps' pending requests
(`ST_MINE`: a name starting with a digit), and its spinner counts only those.

Checked in Azahar (2026-12-20): a report sent from the Sprite Studio lands in
`studio/out/rep-*.json` with `"studio": "sprites"`; `make -C tools/ti3ds test` passes.
The effects mode gets the shared reporter with S6: its requests need records to land in.

## S5c: the map notes in the reporter's shape

The user chose (2026-12-20) to keep the map Studio's own note screen: its notes are pinned
on the zoomed, scrolled view, which the shared reporter's fitted picture cannot do. Only
the file changes: `"side"` and `"rot"` replace `"view": "ti:2"`, as `studio_rep.inc`
writes them. `tds` reads it through `reports.read` (kinds `maps`) and still reads an older
app's `view`.

## S5d: « À faire » on the console hub

`studio/todo.py` lists, per map, person or scene, the notes Claude answered and the
decisions it proposed (undo stacks and notes left out), newest first. The 3DS loop pushes
it as `studio/hub/todo.txt` after the Studios' rounds. The hub shows the four Studios on
one row and six rows of the list below (▲▼ scroll); a tap opens the item: a map's notes
page (or the map asked for, when the console holds another), a character, a scene's
player. `/studio?act=hubgo&i=N` does the same for QA. The effects join it with S6.

Checked in Azahar (2026-12-20): three rows drawn, the first opens Mina in the Sprite Studio.


## P1-M1: batch approval

The user's rule (2026-12-22): the proposals Claude is sure of are approved in a batch, on a
PS1 | TI contact sheet, once a sample drawn at random has been checked; the doubts are seen
one by one. `studio/batch.py` does it for the four Studios; `/batch/` on the hub
(`batchserver.py`, `web/batch.html`) is the user's page.

A batch is a record in `manifest/batches/bNNN.json`:
- `items`: each proposal with its id (`items.py`), Studio, subject, key, proposed value,
  confidence, why, and its two pictures (the Studios' own URLs). The `high` ones make the
  block; `medium` and `low` ones are doubts.
- `seed` and `sample`: the sample is `random.Random(seed).sample` over the block, at least
  3 or a tenth of it. `batch.replay` draws it again from the record alone; the page says
  whether it matches.
- `verdicts` and `state`:

| State | Meaning |
|---|---|
| sampling | the sample is being judged; the block button is closed |
| open | every sample item approved: « Valider le bloc » approves the rest |
| review | a sample item rejected: no block, every item one by one |
| doubts | the block approved; doubts left to judge one by one |
| closed | every item judged |

While the batch is sampling or open, a block item may also be rejected alone (« ✗ Exception »):
the block goes without it (`block.excepted`). An effect verdict that `fxfamily.propose`
inherited from its family head carries `family` and `rep` (read from its note), shown on its card.

A click on a card opens its detail: PS1 and TI side by side at 1:1 or ×3, never smoothed (a
map's look or kept views: all four), the proposed value and the why in full. « Studio ↗ »
opens the item in its Studio on the tab where it is corrected (`batch.studio_href`: maps
`?map=N&tab=look|fx|dec`, scenes `?scene=S&tab=map`, sprites `?char=K&pose=P`, effects
`?fx=E`); « Refuser et corriger » rejects it, then opens that page. A correction made there
leaves the proposal out of date (`pending`): no verdict on it, the block goes without it.
Each card and detail names its subject beside the id (`batch.name`: map:083 Zirekile
Falls, a scene's place, a person's name, an effect's name), read once per catalogue.

Each verdict goes through the Studio's own functions, so through `decision_rule`, undo and
the ledger, whose lines carry the batch id (`ledger.BATCH`):

| Studio | Approve | Reject |
|---|---|---|
| maps, scenes | `set_state(…, 'approved')` | `set_state(…, 'rejected')` (the value before comes back) |
| sprites: pose, costume, animation | `approve` / `decide_anim` | the other verdict (kept ↔ dropped), by the user |
| sprites: look | `set_look(by='user')` | `reject_look` (the proposal goes) |
| effects | `fxdecide.approve` | `fxdecide.reject` (no verdict again) |

A proposal that changed since the batch was made (no longer proposed, another value) is
skipped, never approved. Only the user judges: `judge` and `approve_block` refuse any other
author, and `fft-studio batch` only lists, makes and shows batches.

Confidence comes from the proposer: a decision's `confidence`, else
`batch.from_ledger` for the ledger's own map proposals (the prediction's confidence).
`make studio-test` runs `studio/test_batch.py` on sandbox copies.

## P1-M3: the chapter's worksite

`studio/chantier.py` lists every scene and battle of a chapter (Chapter I: 27) with what it
depends on, read from the Studios' records through `scenestudio.gates`:

| Element | Id | Its state comes from |
|---|---|---|
| a battle's map | `map:NNN` | the rip catalogue (approved or shipped = ok, ripped = the user's turn) |
| a scene's view, walls, frame | `scene:SSS#view` … | the Scene Studio's decisions (a default is not ok) |
| a character's look | `char:KEY` | the Sprite Studio's look (approved, proposed or `look_claude`) |
| a named character's portrait | `char:KEY#portrait` | its portrait decision; a portrait the core already ships (`tools/common_portraits.py`) counts as ok |
| a pose the scene plays | `pose:KEY/PID` | its verdict; a native30 battle frame counts as ok (always shipped) |
| a battle's combat effects | `fx:SSS` | frozen until the end of Chapter I: listed, never blocking |

A sheet or gesture the Sprite Studio cannot open yet is `unknown` (a tool is missing).

The queue holds every element not ok and not frozen, once, sorted by:
1. how many scenes it is the last missing element of (`unblocks`);
2. its weight, the sum of 1 / (missing elements) over the scenes that need it, so a scene
   close to ready weighs more;
3. how many scenes use it.

Each element says whose turn it is: `proposed` is the user's (validate), `todo` and
`unknown` are Claude's (propose, open the tool).

Where it shows:
- `/` on the hub is the worksite page, with the Studios on top (`/studios` keeps the plain
  list); `/api/chantier?chapter=1` serves it. `chantier.cached` computes again (~5 s) only
  when a sprite, scene or map record changed.
- The console's « À faire » (`todo.txt`) starts with the queue's first six rows that open in
  a Studio (`chantier.todo_rows`; same `studio\tkey\tlabel` format, no new `.3dsx`), then
  the answered notes and proposals as before.
- `fft-studio chantier [--chapter N]` prints it.

On 2026-12-22, Chapter I has 27 scenes and battles, none ready, and 634 missing elements:
1 for the user to validate (map 77) and 633 for Claude, mostly the scene poses beyond the
battle set, five unknown sheets, and the portraits of characters the core does not ship yet.
`make studio-test` runs `studio/test_chantier.py` on sandbox copies.

## P1-M4: pack I's budget allocator

The decision is the user's (2026-12-22): about 3/4 of Chapter I's scene-only poses are cut,
and the bytes they free stay in pack I's margin; nothing more goes to effects.
`studio/allocator.py` turns that into a line the user can move.

The poses are every Chapter I pose a scene plays that has no battle action and is not
native30. For each one, `rows()` takes from the Sprite Studio:
- its measured bytes (`spritestudio.cost`: LZSA1 plus its offset);
- how often Chapter I's scenes play it, and in how many scenes;
- its record hashes, so mirrors and repeats are pooled per person, as `common_actors`
  stores them.

This takes ~2.5 min, cached under the Sprite Studio's WORK until a sprite record or the
converter changes.

Ranking and the line:

| Step | Rule |
|---|---|
| value | appearances x who it is (main cast 3, secondary with battles 2, scenes only 1.5, jobs 1) x (1 + (scenes - 1) / 4) |
| rank | value per byte, best first |
| line | the number of ranked poses kept; Claude's is proposed at 25 % (`KEEP_SHARE`) |
| the user moves it | `/budget/` (a slider, then « Valider cette ligne »): approved, one decision-ledger line (studio `budget`, subject `pack1`, key `pose_line`); Claude never moves a line the user set |
| the user's verdicts | a verdict the user gave in the Sprite Studio beats the line |

Once the line is set, `fft-studio budget propose` writes it as Claude's PROPOSED pose
verdicts: kept above the line, dropped below, never over the user's. Poses within a tenth
of the ranking of the line are low confidence. `fft-studio batch new sprites` then puts the
far ones in a block and the near ones as doubts (`batch.from_ledger` asks
`allocator.confidence`).

The record is `manifest/allocator/pack1.json` (the line's decision, with its `previous`).
`fft-studio budget` prints the ranking around the line. `make studio-test` runs
`studio/test_allocator.py` on synthetic poses.
