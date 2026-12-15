---
name: fft-studio
description: Drive the FFT map Studio (games/fft/studio, tools/bin/fft-studio) - read the user's notes on a map (web or 3DS), answer them, propose decisions (look, underside, orientations, water, weather...), tune and auto-rank the TI look, build a map's banks from its record, measure unit visibility, push a map to the 3DS Studio and sync it, render the PS1 reference and the TI view with units. Use when the user says they annotated a map in the Studio or on the 3DS, asks what the Studio says about a map, asks for its traffic light, or when a map decision has to be proposed, measured or built.
---

# fft-studio (maps, v1)

The Studio is how the user and Claude review an FFT map together
(`games/fft/STUDIO_PLAN.md` sections 4-6, phase P2). One server, three clients that
are interchangeable (what one does, the others see):

- **the user on the PC**: the web client, `fft-studio serve` (port 8091, on the LAN):
  Preact + htm loaded from jsDelivr (pinned versions, no build step; the browser needs the
  internet on first load), three themes (Nuit, Ivoire, Contraste). Per orientation the PS1
  reference and the TI view side by side or under a wipe, with the preview units; the Look
  tab (style, contrast and brightness sliders previewed live, variants, Auto), Decisions,
  Notes; Build, undo/redo, unit visibility, "📱 3DS"; "Ensemble" shows the four PS1 views
  above the four TI ones. A click on a view pins a note, a stroke around something
  outlines a zone, "✎ Note générale" is about the whole map (typed or dictated: the mic
  needs https or localhost).
- **the user on the 3DS**: ti3ds's "Studio cartes" mode, PS1 on the top screen and TI on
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
fft-studio asks --watch     # under Monitor (timeout max, re-armed): a line per new request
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

- `look.py`: Gariland's C2 recipe as knobs (style `c2`, `c2-light`, `flat`, `bank` for a
  shipped bank kept as is: Orbonne), percentiles, contrast, brightness, a grey offset per
  material (palette), `rim` (a black outline of 0-4 TI pixels on the background around
  the terrain alone -- trees, cacti and towers get none; unset, 2 px on a map without
  its underside and none otherwise, `--rim 0` removes it: no depth byte, no terrain
  pixel). The default
  look reproduces Gariland's banks pixel for pixel. `look.step(m, 'contrast+')` is one
  button press (the 3DS Look page and d-pad).
- **Proposed looks** (`look.propose`, the record's `looks`): Claude's candidates, offered
  without touching the look in force. The web client shows them as thumbnails above the
  variants (a click previews, "Proposer ce look" then proposes it); the console's Look page
  lists them under "Proposés (n)" (`looks.txt`: Voir previews on the console, Choisir sends
  `pick=N`, which approves that look whole). Name them by what they do, never reuse a name
  for other settings, and give the same settings one name everywhere.
- **The blind duel** (`duel.py`, user 2026-12-10): how the user chooses among the
  proposed looks. `fft-studio duel N start` draws ~12 rounds: every pair of the proposed
  looks, "C2 de base" among them (user 2026-12-10: always the fourth choice, the control), each pair on one or more kept views, same view
  on both sides, side and order random, names hidden (`duel.view`). Web: Look ▸ "Duel à
  l'aveugle" (← → vote, ↓ tie, Backspace undo); console: Look ▸ Proposés ▸ Duel ▶ (one
  look per screen, d-pad up/down vote, right tie, left undo; `duel.txt`, votes back
  as `type=duel`). Score = wins (tie half), ties broken by the tied ones' own rounds,
  then proposal order; the last vote adopts the winner as the look decision. Read the
  ranking (`fft-studio duel N reveal`) to learn what the user prefers before the next
  auto proposals.
- **Kept views** (decision `orientations`, user 2026-12-10: Fovoham keeps 2 and 3): decided
  before Validée and Rip + test -- web Vues « garder » per view, 3DS Décis. « Vues gardées »
  0-3 (outbox type `views`, `map.txt keep=`; never none). A view not kept is not shipped:
  the trial and `chapter_packages.py` accept a route without some `ff?vN`, and the battle
  engine's camera turns only between the views present (`fft.c view_next / view_turn`, the
  AI camera skips the others; `campaign/check_kept_views.c`, `make kept-views-test`).
- **Rip + test** (`trial.py`, user 2026-12-10), once the map is validated: web
  Décisions ▸ "Essai TI" (`POST /api/maps/N/trial`, a job), console Décis. ▸ "Rip + test"
  (`type=trial`, run by the pull; `trial.txt` = headline, date, then `trial.report`'s rows
  `level TAB label TAB value`, said when the date changes; its line opens the console's
  Résultat page, the web shows the same rows in Décisions and in the catalogue's sheet),
  CLI `fft-studio trial N`. It builds the views the map keeps from the record, writes a chapter
  descriptor (FCD5: 6 v 6 on the map's free tiles, its weather, the water block from the
  engine's own `water_dump`) into the free route prefix `z` (`t` is ffti's), packs it
  against the built core, then on ti3ds-pc: the battle starts, AI on both sides for 20 s,
  one F5 per kept view read back from `State__rot`, each the next kept view (waits for
  rot to settle: the layout has no turn field), heap floor 128, no stalled turn, no AMS error. It records
  `rec['trial']` (`lines`, `headline`, sizes against `PACK1_INVENTORY.md`, the native
  animations played and the ones the battle cannot play yet) and moves a todo/wip map to
  ripped. One trial at a time (`trial.LOCK`). Natively the TI battle plays only the slow
  white glints (`water=still`) and the 24-drop rain; the surface's tone is baked into the
  banks (`build.planes`), so only rapid water and falls are flagged as missing.
- **Livrer** (`ship.py`, user 2026-12-11: "un bouton sur la 3DS qui intègre une carte au
  paquet du chapitre"), once Rip + test passed and the map is ripped/approved: console
  Décis. ▸ 4th button of the bottom row, pressed twice (its label is the state: Livrer ★ /
  Confirmer ? / Livraison… / Livrée ★ / Relivrer ✕; `type=ship`, run in a thread by the
  pull; `ship.txt` = `state TAB headline` then `ship.report`'s rows, shown first on the
  Résultat page, said when it ends); web Décisions ▸ "Livraison" (`POST /api/maps/N/ship`
  or `unship`, a job, behind `trial.LOCK`); CLI `fft-studio ship|unship N`. A shipped map
  is a ROUTE of its chapter: the next band from 3 (1 Orbonne, 2 Gariland) and the first
  prefix of `dhjklnquvxy` whose `ff{p}*` namespace is free, kept for good in
  `campaign/packages/shipped.json`; its banks `ff{p}v0..3 a i d` in `campaign/data` by
  `trial.route` (the trial's code, `record=False`: PROVISIONAL 6 v 6 on Gariland's actors,
  the packer aliases `ff{p}a` to `ffga`); `campaign/shipped.mk` (generated, committed,
  included by the Makefile) remakes them from the committed record (`ship.py banks N`, 10 s,
  byte-identical), so `make from-iso` has them; the chapter spec gains the route and
  variables; a map that is a field of its chapter (catalog fields, `shop_assets.FIELD_NAMES`)
  becomes that field's random battle (`shop_assets.field_doors` reads shipped.json: the
  three formation doors take its door, several maps in turn) -- live once the world map
  shows the field (`world_assets.STORY`: Lenalia does not yet). Then `make packages`,
  `manifest/golden.json` updated for the banks and `ffsh`, progress `shipped` (seeded from
  shipped.json on a fresh clone). Any failure restores every file. Measured on 077
  (2026-12-11): 83 s, chapter +45.7 KB, door 300 played on ti3ds-pc (`fftbat(300)`: 12
  units, 20 s of AI, no stall, no AMS error, ~23 fps like Gariland); unship restored the
  spec and golden.json exactly. `check_package_routing.py` checks the routing mechanism on
  the hand-wired routes only (its cases remap to band 3). **Commit a ship** (records rule:
  the map's record is committed at shipping) with `shipped.json`, `shipped.mk`, the spec and
  `golden.json`, after a ti-card and the user's OK; the FFT guard applies (chapter data).
- Answered notes: a proposal made with `answers` closes those notes ("Validé (look).") when
  the user approves or locks it; closed notes keep no lasso on either client. A proposed
  look shows "Avant | après" (web) / an Après-Avant button (console, from `props.txt`'s
  5th column, the look's wire) before it is approved. On the console's Décis. page a
  proposal that changes the picture (a look, `water`, `water_tone`) puts the TI view on
  the top screen (user 2026-12-10: see a decision before deciding), banner "Avant : en
  vigueur" / "Après : KEY proposé", the water playing; leaving the page or deciding ends
  the preview (`st_prop_show` / `st_prop_off`).
- Water animation (Look page, both clients): claire/sombre x lente/rapide = the decisions
  `water` (still/rapid) and `water_tone` (light/dark), set together (console `type=water`,
  `dark/rapid`; shown only when `map.txt` `wtiles=` > 0). **The surface is one flat grey
  whatever the look gives the PS1 texture** (user 2026-12-10: "gris clair avec des vagues
  blanches", a constant; Orbonne's look made it white, so the glints vanished): light =
  light grey, dark = dark grey, `scales-light` / `scales-dark` (« Écailles claires /
  foncées », user 2026-12-10 from Lenalia's water: white with light-grey scales, light
  grey with dark-grey scales), `texture` = the look's own greys (the shipped maps' seed);
  glints white on every tone. **The scales are one constant tile** (user 2026-12-11:
  "exactly Lenalia's, a constant"): `look.SCALES`, 12 rows x 24 columns on canvas
  coordinates, Lenalia's water in its approved look (view 1) folded on its lattice (6 rows,
  12 columns) by majority, 31 % scales; the clients hold the same 12 integers
  (lookkit.js `SCALES`, lookkit.h `lk_scales`). It replaced "every grey darker than white
  is a scale": Gariland's look leaves its water 70 % light grey, so its scales covered
  everything and read as flat light water. Web: a tone row and a pace row; console: a
  tone button that cycles and a lente/rapide button (`type=water` `TONE/PACE`).
  `look.water_surface`, baked into the TI banks by `build.planes` (the battle only adds
  glints) and drawn by the three water functions. A new map starts scales-light and still
  (the seed, followed by every « approved art » record; tds' fallback too).
- Defaults (user 2026-12-10): `volumes` = + plis and the decor outline on, on every map
  (shipped ones too), and the seams `water-half` (« Eau + 50 % »): every lookset, every
  look Claude proposes and "C2 de base" carry them unless set.
- The map list's pictos (web tiles and the console's Cartes page, `catalog.flags`,
  `maps.txt` 6th field L/P/T/X/R): ✎ en cours, ⚑ à revoir (`rejected`, the console's and
  web's "À revoir"), ⚒ rippée, ✓ validée, ★ livrée, ✦ looks proposed (filled with a count:
  decisions waiting), TI✓ / TI✗ the last Rip + test.
- The proposed look in force (`look.current_name`): marked "✓ en vigueur" in Proposés,
  named on the web map header and Look tab, the catalogue sheet, the console's top
  screen ("Look : « … »") and its Look pages' last line; "réglé à la main" otherwise.
- Notes have three shapes: a point (x, y), a zone (`region`, its context lists the
  materials by share, the tiles and the units inside) and the whole map (x = y = None).
- A note of kind `darker` / `lighter` moves its material one grey step at once (an
  approved look decision, undoable) and the Studio answers it: the material under the
  point, the zone's biggest one, or the whole map's brightness for a general note. A 3DS note's words choose
  its kind (`note_kind`: "trop blanc" darkens), the web client's popover too.
- `apply` never writes a shipped bank. Gariland built from its record equals its shipped
  banks byte for byte (less view 0's contour tail): a difference is a decision, not the
  builder. Shipping stays the map's make and the battle guard.
- QA without touching the real records: `FFT_STUDIO_SANDBOX=DIR` puts records, progress
  and events under DIR (copied on first use); the catalogue and thumbnails stay real.

## Water and weather effects (user 2026-12-11)

The web client's **Effets** tab: two menus and a proposals menu, all in `studio/effects.py`.
They are the reviewed GIFs (`x/studio-review/water10`, `x/studio-review/terrain`, local), all
drawn on the TI by `MOD_SURF` (`campaign/SURFACE_FX.md`) and priced by its measures on
Gariland (`TI_K`, steady frames, `x/surf-bench`; `measured` True). None comes from the disc.
On the calculator `MOD_SURF` is a base and each effect's code a part copied in at battle
start (`SURFACE_FX.md` "Base and parts"): the light `fx-ti` gives the base's and the chosen
effects' parts' RAM (`fxpick.parts()`, read from the last build), and the RAM decides at
battle start which of the draw's effects come in (`check_fx_limits.py --each` measures each
one at the limits).
- **Eau** (`fx_water`, effect ids) and **Météo** (`fx_weather`, `{id, zone}` with zone
  all / low / high, or `{id, tiles}` for chimney smoke): the terrain effects are weather,
  and they are placed in a zone, not spread everywhere. The Météo menu also holds the
  battle's `weather` decision, and 77 "Pluie droite", which is rain.inc as an effect.
  - A forced rain (the scenario's or the Settings') draws 77 first.
  - A storm draws 66b first, and snow draws 48 first.
  - 66b and 77 never go together. 74 (slanted splashes) was removed on 2026-12-15.
- The cost: an 'area' effect scales by the map's water (or zone ground) in the worst
  160x100 window of its four views against the bench's reference screen; a 'fixed' one is
  a particle count; a 'spot' one is per chimney. The shipped glints are not counted: the
  measured battle (`COMBAT_FX.md`) already pays them.
- Masks (`effects.needs_mask`, user 2026-12-11; `campaign/WATER_MASK_DEPTH.md`): a surface
  effect ('area', not baked, not `WHOLE`) reads a mask, `'water'` or `'zone'`. Water and its
  shore are drawn in battle from the tile table and the view's depth (~4.9 KB of RAM for the
  window, 0 KB of archive, refreshed on camera moves at 130k a frame). A zone (low ground,
  heights, all the ground) is rebuilt from the same depth once the camera stops (user
  2026-12-12: 280-490k a window, ~2.6 KB of RAM, 0 KB of archive), frozen while it scrolls.
  Both freeze during a spell. Neither costs archive, so the client warns only of the one
  risk left (user 2026-12-12): zone rows are framed in dashed orange with a
  `❄ gelé au scroll` badge, and the budget lists the chosen ones as frozen while scrolling;
  water rows carry no badge. Particle effects (positions listed offline, like the shipped
  glints), baked ones and the far rows need none.
- The light: above 96.6k free at the peak, an orange **WARNING** with a button that removes
  the dearest effect; above 160k (the mean's), red.
- Gusts (`RARE`: 42 golden dust every 30 s to 1 min, 45 sand wind every 1 to 3 min, user
  2026-12-11): full price at the peak while they blow, their share of the time in the mean.
  41 (morning light), 52 (big smoke) and the lit windows (53, 53b) were removed; 47b/47c
  are the wind with three trails, doubled or single; 52b, the only town effect, is smoke all
  in light checkerboard, nothing solid.
- Proposals: `✨ 5 propositions` (`effects.auto`) or `🤖 Effets par Claude` (web, or the
  3DS Effets page's Claude tab: ask `effects`; answer with five sets, `fft-studio effects N FILE`). Every proposal must cost at most
  `LIMIT` (the peak's 96.6k less 20 % for the estimate): `effects.propose` refuses more.
  Place the weather where it means something (mist in the hollows or on the heights, smoke
  on roofs, lit windows at night in cities) and check the chimney tiles on the view.
  Propose water in twos and threes whenever they fit (user 2026-12-12): the engine draws
  in catalogue order, so one baked bottom (2, 4, 8, 30, free) or one surface, then point
  sprites (24d, 28d, 9c, 15b, 25). `effects.WATER_SETS` holds the reviewed sets (Étang,
  Miroir habité, Fond clair et vif, Mare profonde, Miroir et ronds, Sous-bois, leaves first
  on a wood); `auto` proposes a set whole or not at all. A new set gets a mock-up first:
  `x/studio-review/water10/combos.py MAP ROT X0 Y0 OUT` (local, like water10.py).
- Categories (user 2026-12-12): `effects.CAT` gives every effect its places (water, still,
  marsh, town, cemetery, indoor...), weathers, light and slot (bottom / surface / point /
  sky / wall); `effects.pool(m, weather, scroll)` is a map's pool. `SKY_SETS` are the
  weather sets (Ciel de beau temps, Ville au vent, Automne, Château aux torches, Marche au
  vent, Port sous la pluie); `effects.combos()` lists both kinds with their categories and
  scroll level, without the sets the TI cannot run (`COMBO_MEASURED` 'none': the image over
  `MOD_ZONE`, or an effect that never fits beside the other).
- Falls (59c sheet, 59e ropes, both with the basin's foam): offered only on a map with fall
  tiles (`look.falls_tiles`, the hard condition `falls`), drawn from the map's own fall
  faces (a falls block in its descriptor, 9 KB on Zirekile), held while the camera moves
  (`PAN_HELD`), measured on Zirekile (`campaign/SURFACE_FX.md`).
- Random proposals (`effects.draw` / `redraw`, the web's and 3DS's buttons): change the
  weather (the next one the map has effects for), change the design (another seed, same
  weather), and "scroll" only (`ok`: baked or live; `degraded`: also lightened, never
  frozen). The state is the record's `fx_draw`. Every set the TI runs is "scroll dégradé"
  at best: a pan frame (~300k) leaves no room for two whole effects.
- The engine's own costs (`surface_data.h` `SURF_COSTS`) come from `TI_K`: change a price
  there, then `tools/surface_fx.py data surface_data.h`.

## The 3DS client

```sh
fft-studio serve --3ds [--host IP:8089]   # web client + the two-way 3DS sync thread
fft-studio sync [--once] [--map N]        # the sync alone
fft-studio push-3ds N | pull-3ds          # one push (pulls first) | one pull
fft-studio 3ds state|open|rot to=1|zoom z=1..4|pan dy=|tap x= y=|stroke pts=x,y;x,y;...|note text=...|side side=ps1|page p=0..8|ask map=N|decide key= state=|shot --shot DIR
```

The Studio is for the maps fought on (catalogue kinds story/random/both/optional,
`catalog.COMBAT`); scene-only maps wait for a Scene Studio (STUDIO_PLAN.md P5) and stay
out of the console's list and the web client's default filter.

The console's Studio opens on the map list unless the map left open is "en cours". Picking
a map asks the PC, which serves it at its next sync round (a spinner shows every request
the PC has not answered yet: a map, a look step, a decision, a rip state; after 45 s
without an answer it stops and says the PC is silent; quitting the Studio drops every
waiting request but the notes, and the look taps not sent yet). A Look tap the console
draws itself is not sent: the look's state goes once a minute after the first tap, and only
when it differs from the PC's (`type=lookset`, `lookkit_wire` = `look.wire`, read back by
`look.from_wire`; `look.snapshot` saves it as one decision, one undo). Any other request
(undo, a map asked for, a note, "▲ Envoyer au PC"…) sends the pending state first, so the
order holds, and a push from the PC meanwhile keeps the console's look and TI pictures.
Taps the PC must compute (a non-default palette, a pick) are still grouped by the second
(`look.step` takes 'contrast+,contrast+,brightness-': one decision, one undo).
Every Look knob is computed on the console (and in the browser) from the views' kits;
the PC only saves it: the bottom corner shows a ▲ while a request waits and a ▼ while the
PC writes files, and says what only for an important wait (a map prepared, Rip + test) or
one longer than 3 s. The Cartes page has "▲ Envoyer au PC" (the look's state and the queued taps go now) and
"▼ Recevoir du PC" (`type=refresh`: the map re-sent whole) with the last times of each.
Only undo/redo, Auto, Variantes and the duel need the PC. Keys (the
Studio screen pauses the calculator): circle pad scrolls (x1, whenever either picture is
taller than its screen) or pans (zoomed), with a magnetic stop on the middle of the map; C-stick up/down zooms x1 to
x4 around the middle of the view (Y cycles); L/R turn the view (L forward, R back); ZL/ZR ask for the
previous/next map of the catalogue; X swaps the screens (the bottom picture is the side a
note is about); SELECT shows the whole map (four PS1 views on top, four TI below, a touch
opens one; X swaps them, C-stick/Y zoom all eight on one centre, the circle pad pans
them together, START recentres); START recentres; A opens the Look page (contrast,
brightness, wall shadows, colours, materials, style, Contour = the decor's white silhouette, Défaut =
every knob back, undo/redo; each tap redraws the four TI views on the console at once, from
the views' look kits, then goes to the PC); the d-pad on the picture steps brightness (left/right) and contrast (up/down);
B goes back, clears the point or zone, then asks before quitting. Touch: a tap pins a
point, a stroke outlines a zone (kept open as drawn; the PC reads what it surrounds
plus the stroke itself), ✎ / 🎤 without either write a note on the whole map.
Pages: 0 picture, 1 Décis. (map sheet on the top screen: story, chapter, enemies, the
light and every concession, rip state, depth; proposals and rip state below), 2 Cartes
(the whole catalogue in campaign order), 3 Ensemble, 4 Notes (every note of the map with
its state), 5 Look, 6 Duel, 7 Résultat, 8 Effets.

- **Effets** (page 8, `studio_fx.inc`, user 2026-12-12; the page-0 bar's « Effets »): the
  catalogue as live tiles, 3x3 a page (d-pad left/right or the bottom row's ◀ ▶), tabs
  Eau / Duos / Météo / Claude (d-pad up/down). A tile plays the effect's own animation, its price
  on this map (top right), its scroll state (❄ held, ◐ lightened, ✓ live, · baked) and
  name. **Cohérents first** (user 2026-12-14: "torches + braseros" on Gariland): each list
  shows the effects and duos the map's categories suit (fx.txt `E` lines' `ok` column:
  `effects.pool` with the map's own light; `C` lines: all ids suit), the bottom row's
  « Cohérents / Tout » button adds the rest, named in the warning colour. **In the user's
  rating order** (`effects.RATED`, E column 16 / C column 9): top, moyen, not rated, bof,
  inutile, each tile tagged but the not-rated ones; the web follows `catalogue()`'s order.
  **One tap on, one off** (no focus step): a zone effect starts on its default zone (`dz`:
  the weather's own, else sol), then bas, haut, off, skipping the zones the budget left cannot
  pay; an unchosen tile shows the price and the zone a tap gives. A green border marks the
  chosen ones. A tile with no zone within the budget is greyed (« budget ») and refused.
  « Vider » turns everything off. « Reflets de base » (id `base`, `tds.BASE_FX`, E column 15
  = 2; layers 1) are the map's glints: on exactly when no water layer is chosen (a layer
  replaces them in the engine, `SURF_LAYER`); tapping them takes the layers off. The top
  screen shows **the whole TI view** (zoom 1, no notes) with the active effects listed
  beside a short budget bar, and lays on it **the stack drawn by the engine on this map**
  (`studio/fxprev.py`: outbox `fxprev` with `water`, `weather` and the view as `text`, 0.6 s
  after the last tap or a view turn; `tds.fxprev_ask` films it in a thread, the newest ask
  wins, and puts `studio/fxprev.fxa` then `fxprev.txt` = `MMM:rot:water:weather` and the
  place `0 0`; `fxprev.overlay` films the engine's camera at every window covering the view
  (`fxprev.windows`: cursor tiles chosen once per view, cached in `x/fxprev/NNN/winR.json`,
  5-6 windows) and lays each film's pixels, where they differ from that window's bare
  battle, on the whole picture, so the film is picture-sized (the console takes up to
  400x256, `FX_PREV_W`/`FX_PREV_H`; the tile films stay 160x100); 65 / 65b draw only under
  a walking unit, so a still preview never shows them;
  the console lays it only for that key, the view's plain picture meanwhile, L / R turning
  it at once; a map's first film builds its route, ~14 s, then ~1 s). Leaving the page
  sends the choice (outbox `fx`: `water` '1,24d',
  `weather` '38:low,52b'; `tds.fx_apply`, a chimney effect gets the town's roofs) and
  goes back to the main page, whose TI picture then plays the choice in force (the same
  film, asked again for each view). The
  Claude tab lists `fx_proposals` (Voir: chosen on the page; Choisir: outbox `fxpick`,
  `effects.pick`) and asks `effects` (« Demander à Claude » / « Refaire »): answer with
  five sets, `fft-studio effects N FILE`. The Duos tab shows `effects.combos()` as tiles
  of their own (the water and weather sets the TI can run, 27; fx.txt `C` lines, their price
  summed on this map): a tap sets the water (or the weather) to that set, the other menu left
  alone; tapped again when on, that menu off.
- The animations: `studio/fxtiles.py` turns each review GIF (x/studio-review, local) into
  `x/studio-review/fxa/ID.fxa` (160x100 in four greys, every frame XOR'd with the last and
  run-length coded: 853 KB for all 60, 12-17 KB a duo), pushed once to `studio/fx/` (`tds.push_fx`, an
  `index.txt` of shas; the same for every map). A duo's file is its ids joined
  (`fxtiles.set_id`: `28d-24d.fxa`), drawn on Lenalia's view 2 like the single effects by
  `x/studio-review/water10/combos.py 77 2 147 68 x/studio-review/water10/combos`. A
  weather set's file is filmed from the game itself on Gariland
  (`check_capacity_render.py --film`, `x/studio-review/terrain/combos/film.sh`). The duos no
  GIF drew are filmed by the engine on map 77 (`fxprev.py --duos`, cropped where the film
  differs from the same battle without effects); a baked effect (2, 4, 8, 30) draws nothing
  there, as in the game. The GIF tiles show no zone: the engine's preview does. `fx.txt` (`tds.fx_text`) carries the prices,
  states and sets per map.

- A push writes the eight pictures (RGB565 "T3TH", ~1 MB a map) and five text files to
  the SD through `PUT /fs/studio/...`, `sent.json` last of all records what the console
  holds, then `POST /studio?act=open`. The sync re-sends only what changed: a note
  re-sends `notes.txt` (bytes), a look change the four TI pictures. The open map reloads
  in place (view, zoom and centre kept); the Studio screen never opens by itself unless a
  map was asked for (web "📱 3DS", the console's Décis. > Cartes page).
- The console writes one JSON file per note (point, zone or whole map), decision, look
  step, undo/redo, rip state or map request in `studio/out/`; a pull applies them as the
  user's and deletes them. Notes go at once (no batch): a darker/lighter note changes the
  pictures while the user looks; the Notes page is the stack of what was sent and answered.
- The sync loop keeps a map asked for during a round (the real console takes seconds a
  round; Azahar hid the race).
- Voice: the console dictates through its paired gateway (`/v1/transcriptions`); the web
  client posts to `/api/transcribe`, which converts with ffmpeg and calls the gateway at
  `FFT_STUDIO_GATEWAY` (default `http://127.0.0.1:8790`).
- QA in Azahar: point Azahar's `ti3ds.cfg` `gateway=` at a test gateway
  (`gateway.py --port 8791 --dir TMP`), never the user's real one, and restore it after;
  run the server with `FFT_STUDIO_SANDBOX` and `FFT_STUDIO_GATEWAY=http://127.0.0.1:8791`.

## The rip catalogue

The page opens on the catalogue: all 109 maps by TI pack. Each has a thumbnail, a
nickname, its rip state, an effort estimate and tags. Filters cover pack, chapter, kind
(story, random, both, scenes, optional), tags, state, light and effort. A detail panel holds
the story sentence, the battles with their enemies, the random encounters, the light and the
map's history. `studio/catalog.py` has three files:

- `manifest/maps/catalog.json`: **built** (`fft-studio catalog --build`, 2 s, needs the disc
  and `sources/fft_decomp` for the names). It holds the census battles and fields, each ENTD's
  enemies, the weather and night per battle, the tile surfaces and the animation table. The
  surfaces and animations give the automatic tags: water, falls, snow, roofs, marsh, forest,
  desert, bridge, lava, graves, machines, animated, rain, storm, night.
- `manifest/maps/notes.json`: **yours**. Each map has a nickname, the tags the disc cannot
  tell (town, castle, interior, church, plain, mountain, ruins, mine) and one sentence of
  story. When a map's story or look is better known, fix its note here.
- `manifest/maps/progress.json`: the rip state. Set it as the work moves:
  `fft-studio progress N wip`, then `ripped` when its banks exist, `approved` on the user's
  OK, `shipped` when it is in a package.

```sh
fft-studio next                      # what to rip next (a map in progress, else Pack I in order)
fft-studio catalog --pack I          # the pack's maps: state, light, effort, tags
fft-studio catalog --tag cascade --all
fft-studio history 83                # that map's changes
fft-studio catalog --thumbs          # missing thumbnails (local, x/studio/thumbs)
```

Each view has a loupe: PS1 and TI side by side, x2 to x8, scrolling together. It is
where the user judges a texture.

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

- Orbonne ships the opening's own pre-C2 quantiser (`opening_assets.battle_greys`, middle
  greys only), so it looks flat next to Gariland; its look is `bank`. A C2 look on it
  re-rips it (`apply` refuses `bank`).
- Weather and night are recorded and flagged (snow and night are not coded on the TI).
- The PS1 side is static. Water, falls and windmill animation come in the next step.
- There is no try-in-game yet (the 6v6 battle on the map with its cycles, RAM and
  depth), the step after that.
- Water and weather decisions choose among looks already coded or approved (the shipped
  rain, glints, ropes): `fft-map-extraction`'s `references/weather.md`. Never invent a new
  look in the Studio without proposing it to the user first.
- **The look is computed where it is shown** (user 2026-12-09). `look.kit(m, rot)` holds
  every per-pixel input of a look (exact float luminance and saturation, background, wall,
  water, ledge, decor-outline flags, palette, rim distance, the map's thresholds; a shipped
  map's bank on the window); `look.render` / `render_bank` turn it into greys, and so do
  `web/lookkit.js` (the page: a slider redraws in ~20 ms, `GET /api/maps/N/kit/R.bin`)
  and `tools/ti3ds/src/lookkit.h` (the console: `studio/lk-R.bin` pushed with the map,
  ~80 KB a view, re-sent only when the geometry or the units change; `map.txt` carries the
  look in force and the map's starting one as `look.wire` lines). Same arithmetic in the
  same order, float64 throughout: `make -C games/fft lookkit-test` (~8 s warm, gcc + node)
  checks the browser and the console against `ms.picture` on ~135 looks, pixel for pixel.
  Only a look with other percentiles than 25/55/82 still needs the PC. On the console,
  `fft-studio 3ds lookcheck` computes each of a set of looks THERE (`act=lookhash`:
  nothing sent, its pictures restored) and compares the four TI views' hashes with the PC's:
  QA without a screenshot. Any change to `look.render` goes to all three.
- Look's **outline** knob (`--outline`; 3DS « Contour », web « Contour décor »
  Auto / Oui / Non): the C2 direction's 1 px white silhouette around the decor cards --
  upright textured polygons with transparent texels (`extract.card_polygons`: Gariland's two
  bushes, Zeklaus's cacti, Sweegy's and the plains' foliage; none in a mine), painted only
  over what lies behind the card (`look.outline_mask`), after the ledges. Auto = on, on
  every map (user 2026-12-10).
- Look's **colour** knob (`--colour`, -2..2; 3DS « Couleurs », web slider) folds the source's
  saturation into the grey before quantising: + darkens vivid colours and lightens pale
  ones (a quarter of the 25-82 spread a step), so two materials of one brightness split
  (Dorter's brown wood from its plaster: +1 moves ~24 % of the terrain pixels). Where
  saturation follows brightness it acts like contrast. The walls' `--shadow` knob is
  separate (walls only).
- Look's **matter** knob (`--matter`, 0..1 by quarters, default 0; 3DS « Matières », web
  slider): FFT paints doors, windows, timber frames, drapes and roof tiles INTO each tile's
  texture (on the walls too: the vertical content the playable-surface data never names),
  and a 16-colour palette holds its materials as ramps of one hue. So a texel's material is
  its palette and hue group (`look.ramps`: greys apart, eight hue sectors), a TI pixel's the
  one most of its samples show (`base()['mat']`; 12-25 a map). Grouping by polygon or by
  texture rectangle does not work: every tile has its own patch (Gariland: 307 groups).
  `look.materials(m)` pushes apart, map-wide (the four views agree), the mean luminances of
  materials that touch until they lie half the 25-82 spread apart; the knob moves each
  pixel `M + (1 - s/2)(v - M) + s(T - M)` before the colour fold: the grain calmed, the
  mean moved to its target. Measured 2026-12-09: Dorter's timber splits from its paving,
  Sweegy's trees from the grass, Gariland's roofs go solid dark and its doors stand out
  (its west grass turns black at 0.5); a cliff of one material (Nelveska) barely moves.
  In the kit (v2: u16 materials in the header, mean/target tables and a u8 material plane).
- Look's **under** knob (user 2026-12-11: "the underside must be black"): the untextured
  skirt under the terrain (`extract.shipped_polygons`' `q[1] is None`, kept by the map's
  `underside` decision) painted one grey whatever its colours, 0 absent (the background's
  white), 1 light, 2 dark, **3 black, the default on every map**; before the ledges, so
  the C2's white ledge lines still part the terrain from it. Kit bit 128 (no version
  change), the wire's 21st field (20 still read), step `under=N`; web « Dessous »
  Absent / Gris clair / Gris foncé / Noir, 3DS Look « Plus » button « sous : noir » beside
  « Régler ▶ » (cycles noir → foncé → clair → absent). Lenalia: 8,659 px of dark grey
  turned black. The bank style keeps its shipped bank.
- Look's **relight** knob (`--relight` 0..1, default .5; web « Éclairage », 3DS Look « Plus »
  « Éclairage », steps of .25; kit v6): the PS1 lights every wall facing (`face % 5`, 1-4)
  from one fixed direction, so in the views showing the facings turned from it view 0's
  thresholds put the walls in black (Murond 50, views 1-2: 69/78 % of wall pixels black).
  `look.relight_tables(m)`, over the four views' walls: each facing's 101 percentiles and the
  two brightest facings' pooled ones (the target); a facing under `RELIGHT_MIN` pixels is left
  alone. Each wall pixel moves `relight` of the way to its percentile's value in the target
  (`look.relit`, after the colour fold, before the cut): at .5 Murond falls to 46/44 %, view 0
  unchanged. The kit carries a u8 facing plane and the 5x101 f64 tables; the clients repeat
  `relit` (binary search, the last entry at or below v) to the bit (`test_lookkit.py` 50/2).
  It changes Gariland's C2 preview too (its shaded walls lighter), not its shipped banks.
- The **master view** (`--relight-view -1|0..3`, default -1 = by facing; web « Vue
  maîtresse », 3DS Look « Plus » button « vue — / vue N », step `master=N`; kit v7): every
  view's walls facing the screen's left / right take that view's left / right walls' greys
  (`look.master_tables(m)`: per view and side the 101 percentiles, -1 under `RELIGHT_MIN`;
  marks bits 16 / 32 the side of every wall pixel), `relight` of the way. The lighting then
  turns with the camera (a wall changes grey when the view turns). Murond, view 0 master at
  100 %: 23/23/15/30 % black walls (by facing at 50 %: 23/46/44/40).
- **A view's own lighting** (user 2026-12-11): knob `views={'R': {relight, relight_view}}`,
  R = '0'..'3'; a view listed there draws with its pair, the others with the look's
  (`render` reads the kit's `rot`: `look.kit` sets it, web `kitFor` and the 3DS `st_kit[r]`
  too, -1 = none). Steps `relight@R+` / `-` (from the look's values on the first one),
  `master@R=N`, `common@R` (back to the look's). Wire: a 20th field `R:relight:view,...`
  (19 still read). Web: « Éclairage de » toutes / vue 0-3 (● = has its own, the shown view
  bold, « ↺ commun »), the Éclairage slider and Vue maîtresse then act on it. 3DS Look
  « Plus »: the lighting row's mode button « Toutes N % » / « Vue R ● N % » (the view on
  screen), « ✕ » gives it back; − PS1 / + égal / master then step that view. Auto and
  `lightings` choose it too (below).
- **Auto picks the lighting first**: `look.lightings(m)` (CLI `fft-studio lightings N`, ~13 s
  cold) tries by facing 0/50/100 % and each master view at 50/100 % with the other knobs in
  force, ranked by the mean share of black wall pixels over the four views (the user's rule
  2026-12-10: fewest black walls wins; ties the gentler); `auto` then ranks the styles with
  that lighting. Murond: view 0 at 100 %; Zeklaus: by facing at 100 %. **Per view**
  (user 2026-12-11, `look.per_view`): each view's best of the same nine candidates is read off
  the same table (a view draws with its own pair alone); a view that beats the common best by
  `VIEW_GAIN` (2 points of black walls) or more keeps its own pair in `views`, and that
  lighting heads the list (CLI: « … ; vue R : … »). Measured 2026-12-11 with the looks in
  force: only Lenalia (77) gains (view 2, 28.6 -> 26.3 %); Murond, Zeklaus, 56 and 85 stay
  common, a master view already evens their four views. **Looks Claude
  proposes** (`fft-studio looks`) take the top of `lightings` too, `views` included, unless
  the user asked otherwise.
- Four more PS1-side transforms, off by default, computed locally like the rest (kit v3:
  each pixel's commonest sample in the pair table, a u8 marks plane; 3DS Look page « Plus »):
  `--crisp` 0..1 (towards the commonest of a pixel's 16 samples: flat texture areas kept),
  `--light` -2..2 (a side light by the wall's screen side, `look._wall_side`; our PS1 render
  has none; untextured skirts excluded), `--seams off|all|water|water-half` (the darker side
  of material borders one grey darker; `water` on the wet tiles only (user 2026-12-10: the
  water always reads better with them); `water-half`, the default (user 2026-12-10), adds
  the others at 50 %, one seam pixel in two on a canvas checkerboard; `all` is noisy on busy textures:
  Nelveska, Sweegy; web « Traits matières » Sans / Eau / Eau + 50 % / Partout, 3DS Look ▸
  Plus cycles them), `--features off|contour|fill|dark|light|contrast` (every wall element; contour keeps the
  rip with a black edge inside and a white ring outside, as the sprites' outline; fill
  paints a door black, a window dark grey in a white frame, timber black on light plaster;
  dark / light one grey darker / lighter; contrast its greys to white or black) and
  `--element P3=fill` or `--element C=off` (one element's, or a whole kind's, own
  treatment; `auto` drops it; the look's `elements` {name: treatment}, an element's own
  over its kind's over the features knob).
  Detection, `look._wall_features` on the K x K supersampled render: a facade is a run of
  wall turned one way, its ground the lightest colour covering a sixth of it; a region 48
  RGB apart from it (not the material: Gariland's plaster and door wood share one ramp)
  splits into timber (what a 1.5-pixel opening removes, one element per facade) and masses:
  a door column by column where the mass rises from the facade's foot and stops in the
  plaster, a window where the facade surrounds it. `look.elements(m)` names them once for
  the four views (same kind + a shared polygon = the same element): P1.. doors, F1..
  windows, C1.. timber; `fft-studio elements N` lists them. The kit (v4) carries each
  view's element plane, edge mark and ring, so the web client and the 3DS apply the
  treatments locally. The names show only in Look's sub-menu (web: Éléments ▸ Un par un,
  labels and edges over the PS1 view; 3DS: Look ▸ Plus ▸ Éléments, the PS1 view on top):
  a target -- every element, all P / F / C, or the elements picked (touched on the PS1
  view or in the list, several at once) -- then a treatment: advanced, per map
  (user 2026-12-09).
  Measured 2026-12-09: Gariland 60 elements (18 P, 7 F, 35 C), its gable doors and side
  windows found. A census of 20 maps (towns, castles, churches, interiors, nature): doors
  and windows read on the towns and churches; the timber (C) is noise on stone masonry
  (castles, St. Murond, the book storage: joints) and on cliffs and rocks (Zeklaus,
  Mandalia), so `C=off` or a pick of real elements is the answer there. Global contrast, brightness or
  saturation on the PS1 picture would add nothing: four greys are three thresholds, and
  moving the image or the thresholds is the same (the existing knobs).
- `--volumes off|sil|folds` (the look's `volumes` 0/1/2; web: Volumes, 3DS: Look ▸ Plus ▸
  Volumes · plis, its left button cycles): the scene's 3D read where the greys lose it. `look._breaks`
  marks, from each TI pixel's centre-sample polygon and depth, a silhouette (two
  neighbours a tile or more apart in depth: a roof before the street below) and a fold
  (two faces whose normals' |cos| < 0.8: a wall corner, a rock's facets); render's last
  step (`look._volumes`, on the window only) puts a 1 px line on the farther pixel where
  both took one grey, black on light and white on dark like the ledges, a break fused
  along most of its run drawn whole (gaps of 4 px bridged), no lone pixel. No line on the
  untextured skirt, on any decor card (crossed billboards: a cypress's middle, a cactus's
  edges -- the outline knob draws their silhouette; user 2026-12-10) nor inside a piece
  thin against the background (4 px of it both sides: a spire's ornament). The kit (v5)
  carries the breaks as one byte a pixel; it works on every map with no setting. Measured
  2026-12-10 with folds: +18 to +170 archive bytes a view on Gariland, St. Murond and
  Mandalia, no depth byte; the user's verdict: « silhouettes + plis, c'est très bien ».
  `--fold 1|2|3` (the look's `fold`, default 3; web: Plis, 3DS: the row's right button):
  how far a fold's line moves from the grey it fused into, 1 or 2 greys or full; a
  silhouette's stays full. Mandalia's rocks are two thirds folds (974 of 1422 added px)
  in long runs, so neither a stricter angle (|cos| < .3 still kept 1111 of 1702 px) nor a
  length filter thins them: a softer fold does (user 2026-12-10, « trop d'arêtes »).
  The auto mode (`look.grid`) tries volumes 0/1/2 too (81 variants, 0.8 s warm): the
  score already ranks 2 > 1 > 0 on every map tried; `fold` stays the record's.
  `fft-studio look N` reads the look; any change to `look.render` goes to all three.
- Every view opens **centred** (user 2026-12-09): the game anchors maps to the canvas's
  right edge (Nelveska: 80 white px on the left), so the web client slides each picture by
  `verdict.shift[rot]` (`mapstudio.centre_shift`, a CSS translate: clicks, zones and pins
  keep the picture's own coordinates) and the 3DS by `st_ox[rot]` (from the PS1 picture's
  drawn columns, the console's state `shift`).
- Water starts as **still** (the battle's slow glints) on every map with a wet tile:
  `extract.STILL_WATER` (waterway, river, lake, sea, swamp, marsh, poisoned marsh, water
  plant; Gariland has only waterways, so its tile table is unchanged), waterfalls noted for
  a falls choice (user 2026-12-09: FFT's water is nearly always still). The disc's cycled
  palettes count as water only when half their view-0 pixels lie on wet tiles
  (`water_palettes`: torches and the Chapel's glass stay dry); on a map not shipped the look
  keeps them at the plain greys. An untouched seed follows the detection; a user's choice stays.
- **The water plays over the TI view** (user 2026-12-10), as the `water` and `water_tone`
  decisions say: `look.water_frame` (`draw_glints`' dashes, a phase every 8 TI frames,
  rapid 4, static frozen; white glints over the flat surface of `water_surface`;
  falls adds WATERFALL.md's ropes on the falling faces, kit bit 64), the same arithmetic in
  `web/lookkit.js` `water` (a transparent canvas over the picture, "eau animée" under it)
  and `lookkit.h` `lookkit_water` (the console redraws the TI view's screen per phase,
  `map.txt` `water=` / `watertone=`). `lookkit-test` checks seven frames per case.
- Visibility uses the Studio's per-pixel tile diagonal, not the engine's two-depth cover.
- 3DS dictation needs the console's `gateway=` on the PC's current address
  (`ti-3ds config gateway=http://<PC IP>:8790`): a DHCP change silently breaks it.
