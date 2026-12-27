---
name: fft-studio
description: Drive the FFT map Studio (games/fft/studio, tools/bin/fft-studio), the client-server tool where the user (web client or 3DS) and Claude review and rip FFT battle maps for the TI - read and answer the user's notes, propose decisions (look, underside, kept views, water, weather and surface effects), tune and auto-rank the TI look, build a map's banks from its record, measure unit visibility, run Rip + test (a 6 v 6 battle on ti3ds-pc) and Livrer (ship the map into its chapter package), browse the 109-map rip catalogue and set rip states, push a map to the 3DS Studio and sync it, answer the clients' Claude requests (asks). Use when the user says they annotated a map in the Studio or on the 3DS, asks what the Studio says about a map or its traffic light, asks to rip, try or ship a map, or when a map decision, look or effect set has to be proposed, measured or built.
---

# fft-studio (maps, v1)

The Studio is how the user and Claude review an FFT map together
(`games/fft/STUDIO_PLAN.md` sections 4-6, phase P2). One server, three clients that
are interchangeable (what one does, the others see):

- **the user on the PC**: the web client, `fft-studio serve` (port 8091, on the LAN, under
  `/maps/`; the same server holds the sprite, scene and effect Studios, `studio/hub.py`):
  Preact + htm loaded from jsDelivr (pinned versions, no build step; the browser needs the
  internet on first load), three themes (Nuit, Ivoire, Contraste). Per orientation the PS1
  reference and the TI view side by side or under a wipe, with the preview units; the Look
  tab (style, contrast and brightness sliders previewed live, variants, Auto), Decisions,
  Notes; Build, undo/redo, unit visibility, "📱 3DS"; "Ensemble" shows the four PS1 views
  above the four TI ones. A click on a view pins a note, a stroke around something
  outlines a zone, "✎ Note générale" is about the whole map (typed or dictated: the mic
  needs https or localhost).
- **the user on the 3DS**: ti3ds's Studios command, then "Cartes", PS1 on the top screen and TI on
  the bottom one (`tools/ti3ds/src/studio_3ds.inc`; below).
- **Claude**: `tools/bin/fft-studio`, on the same records and functions
  (`games/fft/studio/mapstudio.py`). Nothing exists only in a client.

Both write `games/fft/manifest/maps/NNN.json` (`FFT_STUDIO_MAP_1`) and log every
change to `games/fft/x/studio/events.jsonl`. The client polls that log, so a reply
from Claude shows up on the user's page within two seconds.

## The loop

```sh
fft-studio maps                      # the lights: VERT / ORANGE / ROUGE, margin, open notes
fft-studio inventory                 # every census map not ripped yet: problem maps and why
fft-studio notes                     # what the user asked: '#id [open] ti:2 fix tile x,z: text'
fft-studio show 56                   # the verdict: each problem with its actions
fft-studio render 56 ti 2 x.png      # look only if the note is about the look
fft-studio reply 56 3 "Fait : ..." [--done]
fft-studio decide 56 underside drop --note "why"   # lands as PROPOSED
fft-studio measure 56 --underside drop             # numbers kept in the record
```

A note's states:
- `open`: Claude's turn.
- `answered`: the user's turn. A reply from Claude moves the note here.
- `open` again: the user replied.
- `done`: closed.

Answer every open note, even when the answer is "not possible, because...". The
user reads the answers on the page, not in the chat.

**The "Claude" buttons: requests to the open session** (user 2026-12-10: on the user's
plan, never API credits, so no server-side `claude -p`). Web: « 🤖 Claude » on an open
note, « 🤖 Toutes les notes à Claude » in the Notes tab, « 🤖 Looks par Claude » in the
Look tab (« ↻ Nouveaux looks par Claude » once some exist: the new ones replace them); 3DS:
« Claude » on a note and « Toutes à Claude » on the Notes page, « Demander à Claude » on
Look ▸ Proposés when none, « Refaire » when some (outbox type `ask`). `ms.ask(m, what, note)`
keeps the request in the record's `asks` (`note` / `notes` / `looks`; the same one twice
while it waits is one); the clients show « ⏳ demandée à Claude » / « ● à Claude »
(`asks.txt`). Nothing runs by itself: a Claude Code session the user left open watches

```sh
fft-studio asks --watch     # under Monitor (timeout max, re-armed): a line per new request,
                            # maps, scenes (`ASK scènes 003 …`), sprites (`ASK sprites ramza …`:
                            # a note, or a look: fft-sprites look KEY KNOB=V... --propose)
                            # and effects (`ASK effets E019 …`: fft-effects claude-variants)
fft-studio asks [--all]     # what waits; --done MAP ID closes one by hand
```

and does the work as usual: `reply` (closes that note's request, and `notes` once the
map has no open note), `looks` (closes `looks`; take the top of `lightings`). A request
the answer cannot close (a note turned into a decision) gets `asks --done`.

**Claude proposes, the user decides.** A decision Claude writes is `proposed`
until the user clicks Approve. A `locked` decision refuses Claude's proposals.
Never edit a record by hand to approve one.

## The record drives the rip (P1.1)

`extract.decision(m, key)` is what the extractor reads for `underside`, `crop` and
`props_dropped`: `extract.OVERRIDE` > the record's decision when approved or locked (a
proposal leaves the value before it in force) > the legacy constants.
`underside_census.py` sets `USE_RECORDS = False` (a census of the constants).

```sh
fft-studio open 74                   # a catalogue map gets its record: it opens in the views
fft-studio look 22 --contrast .8 --offset 3:+1     # propose a TI look (previewed at once)
fft-studio look 22                   # no option: print the look in force, write nothing
fft-studio look 74 --rim 3           # the rim around the terrain, in TI px (0 = none)
fft-studio variants 22 --out v.png   # every style x contrast x brightness, scored, as a sheet
fft-studio auto 22                   # propose the best-scored look; read the sheet before trusting it
fft-studio looks 56 top3.json        # Claude's top 3 offered side by side ([{name, params, note}]), "C2 de base" always added last; --clear
fft-studio duel 56 start | reveal | clear   # the blind duel of those looks (+ C2 by default)
fft-studio effects 22                # the Eau / Météo effects priced on the map, the decisions, the proposals
fft-studio effects 22 --auto         # propose effects.auto's five sets; FILE = [{name, water, weather, note}]; --clear
fft-studio apply 22                  # the 4 banks from the decisions -> x/studio/build/022/
fft-studio trial 56 [--no-run]       # Rip + test: the real rip, packed, 6 v 6 on ti3ds-pc (~20 s)
fft-studio ship 77 | unship 77       # Livrer: the map into its chapter's package as a route (~1.5 min)
fft-studio decide 22 look '{...}' --answers 1,2   # a proposal answering notes 1, 2 (closed on approval)
fft-studio visibility 22 --png DIR   # per tile and view: unit hidden share, heads cut, floors
fft-studio undo 22 | redo 22         # the decision history (50 steps)
```

The details of each decision (proposed looks, the blind duel, kept views, notes, water
animation, defaults, pictos, sandbox QA) are in `references/decisions.md`; Rip + test and
Livrer (`trial`, `ship`, `unship`) in `references/trial-and-ship.md`; every look knob in
`references/look-knobs.md`.

## Hard rules

- Claude proposes, the user decides: never approve, lock or hand-edit a record.
- Answer every open note on the Studio (the user reads the page, not the chat).
- Judge a look by "What a TI look must do" below, at 1:1 beside the PS1 view.
- Never invent a water, weather or effect look: choose among the coded or approved ones,
  or propose a new one to the user first (`references/effects.md`).
- `apply` never writes a shipped bank; shipping is `fft-studio ship` (Livrer), and a ship
  is committed only after a ti-card and the user's OK (`references/trial-and-ship.md`).
- Any change to `look.render` goes to all three implementations (Python, `web/lookkit.js`,
  `lookkit.h`) and passes `make -C games/fft lookkit-test` (`references/look-knobs.md`).
- QA never touches the real records or the user's gateway (`FFT_STUDIO_SANDBOX=DIR`, an Azahar test
  gateway: `references/3ds-client.md`); tests never read them: `studio/testkit.seed`, one pinned commit.
- Say "reconstruction" whenever you show the PS1 side (it is unlit, not a capture).

## The decision ledger (learn the user's taste)

Every user act in every Studio is a line of `games/fft/manifest/ledger.jsonl`
(`studio/ledger.py`, `studio/DECISION_LEDGER.md`): approve, reject, pick, duel votes, undo,
rip states, deliveries, notes. Before proposing looks or keys for a map, read what it says:

```sh
fft-studio ledger                  # preferences per key, confidence, evidence
fft-studio ledger predict N        # the predicted look and keys for map N, and why
fft-studio ledger propose N        # the confident ones as PROPOSED decisions (note: « Proposé d'après tes choix précédents »)
fft-studio ledger prepare N        # apply + Rip + test with the proposals in force, apart from the approved build
```

The user's limit (2026-12-20): propose + prepare only. Never approve, lock or ship from
the ledger; the user decides each one. A new decision path calls `ledger.write` (through
`ledger.safe`), never its own file. Commit the ledger with the records it explains.

## The chapter's worksite: what to do next

`fft-studio chantier` (or `/` on the hub) lists what each Chapter I scene and battle still
needs, the queue sorted by what unblocks the most (`studio/chantier.py`, `STUDIO_CORE.md`
§ P1-M3). Rows marked « à proposer » are Claude's: start there when asked what to rip next.

Predictions (`DECISION_LEDGER.md` § 6): `ledger sprites|scenes --propose`, then `batch new`;
the map auto score ranks the user's choices at chance (`ledger weights`): trust their eye.
Pack I's scene poses: `fft-studio budget` (cut line, `/budget/`), then `budget propose`.

## Batches: many sure proposals, one gesture of the user

When Claude holds many proposals it is sure of (a person's poses, a set of map looks),
it makes a batch instead of asking one by one (`studio/batch.py`, `STUDIO_CORE.md` § P1-M1):

```sh
fft-studio batch new sprites --subject ramza    # the pending proposals: sure ones in the block, the rest doubts
fft-studio batch                                # the batches, their state and seed
fft-studio batch show b003                      # items, sample, verdicts; the draw replayed from the seed
```

A proposal is sure when its decision carries `confidence: high` (the proposer writes it)
or the ledger made it with a high prediction. The user judges on `/batch/`: the random
sample first (its seed is in the record), then « Valider le bloc » (a block item rejected
alone before it is an exception; a card's detail zooms it and links its Studio); a rejected sample item closes the block. Never judge a batch yourself: `batch.judge` and `batch.approve_block`
refuse any author but the user, and the CLI has no verdict command. Code that proposes in
bulk (the Sprite Studio's poses) builds entries with `batch.entry(...)` and calls
`batch.create`, never its own batch screen.

## For X, read references/Y.md

| For | Read |
|---|---|
| a proposed look, the blind duel, kept views, note shapes, darker/lighter notes, water animation decisions, the defaults, the map pictos, sandbox QA | `references/decisions.md` |
| Rip + test (`fft-studio trial`) and Livrer (`fft-studio ship` / `unship`) | `references/trial-and-ship.md` |
| the Eau / Météo effects, their prices, masks, gusts, proposals, categories, falls | `references/effects.md` |
| a water effect that looks wrong, the ones redrawn and what is left | `references/water-rework.md` |
| the 3DS: sync, keys, pages, the Effets page and its tiles, pushes, voice, Azahar QA | `references/3ds-client.md` |
| the catalogue's files (`catalog.json`, `notes.json`, `progress.json`) and filters | `references/catalogue.md` |
| how a look is computed (the kit), every knob (outline, colour, matter, under, relight, master view, per-view lighting, crisp, light, seams, features, elements, volumes, fold), auto lighting, centring, still water | `references/look-knobs.md` |
| the plan behind the Studio (phases, try-in-game, the scene automaton, the ledger) | `games/fft/STUDIO_PLAN.md`, sections 4-6 and P2 |
| ripping a story scene, the method and the user's rules | skill `fft-scenes` |
| story scenes: the Scene Studio (a scene-only map's look is set in the map Studio, from its Scènes list; `fft-scenes`, port 8093: one view ripped and trimmed, PS1 film vs TI film on one timeline, notes) | `games/fft/studio/SCENE_STUDIO.md` |

## The 3DS client

```sh
fft-studio serve --3ds [--host IP:8089]   # web client + the one two-way 3DS loop (maps, sprites, scenes)
fft-studio sync [--once] [--map N]        # the sync alone
fft-studio push-3ds N | pull-3ds          # one push (pulls first) | one pull
fft-studio 3ds state|open|rot to=1|zoom z=1..4|pan dy=|tap x= y=|stroke pts=x,y;x,y;...|note text=...|side side=ps1|page p=0..8|ask map=N|decide key= state=|shot --shot DIR
fft-effects 3ds state|open|sel id=|play [id=]|tap x= y=|key k=X|replay|slow|var k=|verdict v=keep|note text=...|pick|psel id=|cmp|legend|share|confirm|close|shot [--shot DIR]   # the « Studio effets »
fft-effects combos [ID ...] [--most 6]   # every layer combination filmed ahead (≤6 layers, resumable, under systemd-run): Couches plays them at once
fft-effects renders [ID ...]             # every filmed effect's decoder render kept (x/studio/renders): a console Ton in ~3 s
```

Scope, the console's pages and keys, the Effets page: `references/3ds-client.md`.

## The rip catalogue

All 109 maps by TI pack, with thumbnail, nickname, rip state, effort and tags; its three
files and the filters: `references/catalogue.md`. Set the rip state as the work moves:
`fft-studio progress N wip`, `ripped`, `approved` (the user's OK), `shipped`.

```sh
fft-studio next                      # what to rip next (a map in progress, else Pack I in order)
fft-studio catalog --pack I          # the pack's maps: state, light, effort, tags
fft-studio catalog --tag cascade --all
fft-studio history 83                # that map's changes
fft-studio catalog --thumbs          # missing thumbnails (local, x/studio/thumbs)
```

## The light

- **Red**: the map does not fit. Today that means a view over
  `FFT_CORE_DEPTH_MAX` (a RAM cap) or over `SC_HMAX` rows. The actions are the
  `fft-map-extraction` remedies, in that skill's order.
- **Orange**: the map fits, with a risk, a concession or an open doubt:
  - depth margin under 512 bytes (Orbonne 32, Gariland 216: re-measure before
    touching the crop, the props or the underside);
  - a bank that differs from the golden;
  - water without a verdict (rare: every wet map starts as still water, below);
  - a proposal waiting for the user;
  - an approved decision the extractor does not apply yet;
  - an open note;
  - a concession the map ships with (a crop, a dropped underside, dropped props).
- **Green**: fits with room, nothing open.
- The page and `show` start with the **result**, one line per light. Green: "everything
  passes on this version". Orange: it passes, with the risks and concessions listed. Red:
  we must act.
- **Info** lines (a measured variant, Claude's answers to read) do not change the
  light.

## What the pictures are

- **PS1**: the disc's own colours through `extract.render`
  (`cosmetic_prop_review.colour_view`). It is an unlit **reconstruction**, not a
  capture. Say so whenever you show one.
- **TI**: the four greys of the decisions in force (`look.view`), or of a look being
  previewed (`?look=` on the picture). For a shipped map the "Livrée" switch shows the
  shipped bank itself (`campaign/data/ffgv*`, `opening/data/ffov*`), decoded from its
  LZSA1 bands: what the calculator reads, so its depth is the real gate. Any other map's
  depth is the preview's until `apply` builds it.
- **Units**: the record's roster. Orbonne comes from `manifest/opening-units.json`,
  Gariland from `battle.h`. On the PS1 side they are the original's sprites in colour: the
  sheet from the actor table and the palette from the ENTD record (`ps1_look`). On the TI
  side they are the shipped TI frames. They are drawn with the engine's projection (`fft.c`
  `scene_x` / `scene_y`, source-handed) and cut by the per-pixel tile diagonal: an
  approximation of the engine's two-depth cover, not the engine.

`fft-studio check` (or `make -C games/fft studio-check`, about 20 s cold) proves
three things the pictures rely on:
- each view's source coverage matches the shipped bank's depth masks (over 99.6 %
  on all 8 views), which catches a mirror or window error;
- every bank equals the golden;
- the record's legacy decisions equal `extract.py`'s constants.

`make -C games/fft studio-test` (0.8 s, in the campaign `test` suite) covers the
record rules, P1.1's precedence, undo/redo, look validation, darker/lighter notes and the
3DS bridge against a console held in memory (what a push writes, what a second one leaves
out, what a pull applies and deletes, a map asked for, zones and general notes, look steps
and undo, a map asked for during a sync round).

## What a TI look must do (user 2026-12-10)

Judge every look, proposal and auto ranking against these, in this order:
1. **Readable on the TI**: 160x100, four greys, a small low-contrast LCD. A look is
   seen at 1:1 on the calculator, never zoomed: judge it at that scale too.
2. **Strong contrast**: use the four greys, no washed-out map of light greys.
3. **Materials stand apart**: two neighbouring materials (stone and roof, grass and
   path, wood and wall) must not take one grey. Sort by material first: that is
   what carries a map's essence at four greys.
4. **Objects stand apart, no fusion**: a tower, a rock, a tree, a roof must not melt
   into what is behind it (the volumes knob's silhouettes, the decor outline).
5. **Keep the map's essence**: what makes the PS1 map recognisable (Orbonne's grey
   stone and dark roofs, Mandalia's rocks in grass) must still read. A busier picture
   is not a better one: lines and dither that a player does not need are noise.
The scores (`look.scores`) measure 2-4 only roughly (`materials`, `specks`, `edges`);
the eye decides on side-by-side pictures at 1:1 and 3x, with the PS1 view next to them.

- Taste notes (user 2026-12-10, Orbonne duel): plain C2 with full folds ("C2 + volumes",
  `volumes 2`, fold 3) reads as fused and loses too much information; the favourites keep
  the stone's texture (crisp 1, matter .5, seams) with folds of 1-2 greys.

## Limits

- Orbonne (56) and Gariland (22) are hand-wired routes: their views come from their
  committed records' approved look (`tools/record_views.py`, 2026-12-18), so a look decided
  for them reaches the game at the next `make` once the record is committed (ti-card and
  the user's OK first); `ship` is for new routes only. A record back on look `bank` is
  refused (`apply` and `record_views` alike).
- Weather and night are recorded and flagged; on the TI both are surface effects from the
  pool (snow is the forced effect 48, night the Settings' Moment row: `campaign/SURFACE_FX.md`).
- The PS1 side is static. Water, falls and windmill animation come in the next step.
- Try-in-game is `fft-studio trial` (`references/trial-and-ship.md`).
- Water and weather decisions choose among looks already coded or approved (the shipped
  rain, glints, ropes): `fft-map-extraction`'s `references/weather.md`. Never invent a new
  look in the Studio without proposing it to the user first.
- Visibility uses the Studio's per-pixel tile diagonal, not the engine's two-depth cover.
- 3DS dictation needs the console's `gateway=` on the PC's current address
  (`ti-3ds config gateway=http://<PC IP>:8790`): a DHCP change silently breaks it.
