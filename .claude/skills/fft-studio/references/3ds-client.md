# The 3DS client: sync, keys, pages, the Effets page, pushes, voice and QA in Azahar

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

## The 3DS client

```sh
fft-studio serve --3ds [--host IP:8089]   # web client + the one two-way 3DS loop (maps, sprites, scenes)
fft-studio sync [--once] [--map N]        # the sync alone
fft-studio push-3ds N | pull-3ds          # one push (pulls first) | one pull
fft-studio 3ds state|open|rot to=1|zoom z=1..4|pan dy=|tap x= y=|stroke pts=x,y;x,y;...|note text=...|side side=ps1|page p=0..8|ask map=N|decide key= state=|shot --shot DIR
```

The Studio is for the maps fought on (catalogue kinds story/random/both/optional,
`catalog.COMBAT`); scene-only maps are ripped by the Scene Studio. The console's Cartes page
has two tabs: Combats (`studio/maps.txt`) and Scènes (`studio/scenes.txt`, `tds.scenes_list`,
pushed with every map): a scene map touched shows its scenes on the top screen and asks the
PC for nothing (`state` gives `scene_maps` and `scenes_on`, -2 on the Combats tab).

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
That holds after the snapshot left too, until the PC answers with the same look (or 45 s,
another map, or a request that changes the look on the PC): a push still on the old
look no longer replaces what the user just set when they leave the Look page early
(`st_lp_flying` in `studio_3ds.inc`, 2026-12-16).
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
them together, START recentres); START recentres; A opens the Look page, always at zoom x1 (A on the Effets page does nothing), in three tabs, every
knob with the value it stands at beside its buttons, blue once off its rest (user 2026-12-27): **Base**
(contrast, brightness, wall shadows, colours, materials, style, undo/redo, the proposed looks), **Plus**
(aplats, light, underside, the elements' page, the water's tone and pace) and **Traits**, the user's most
used knobs spaced out, one button a choice with the one in force lit (`st_tr_row`; 6 px between rows do
nothing: a missed tap no longer moves the neighbour): material seams, Contour = the decor's white
silhouette and the map's edge, volumes and folds in one row, the lighting's scope (all views / this one),
PS1 / égal, the master view. Défaut = every knob back; each tap redraws the four TI views on the console at once, from
the views' look kits, then goes to the PC; its top screen shows the view in force large and the
three others small in the right column, X held shows the PS1 views instead (X swaps no
screens there), Y held the four views large, 2x2, x2 on their middle (user 2026-12-18; the
Effets page holds X and Y the same way), the circle pad
scrolls as on the picture, user 2026-12-16); the d-pad on the picture steps brightness (left/right) and contrast (up/down);
B goes back, clears the point or zone, then asks before quitting. Touch: a tap pins a
point, a stroke outlines a zone (kept open as drawn; the PC reads what it surrounds
plus the stroke itself), ✎ / 🎤 without either write a note on the whole map.
Pages: 0 picture, 1 Décis. (map sheet on the top screen: story, chapter, enemies, the
light and every concession, rip state, depth; proposals and rip state below), 2 Cartes
(the whole catalogue in campaign order), 3 Ensemble, 4 Notes (every note of the map with
its state), 5 Look, 6 Duel, 7 Résultat, 8 Effets.

- **Effets** (page 8, `studio_fx.inc`, user 2026-12-12; the page-0 bar's « Effets »): the
  catalogue as live tiles, 3x3 a page (d-pad left/right or the bottom row's ◀ ▶), tabs
  Motif (the baked pattern, `M` lines of fx.txt) / Eau / Duos / Météo / Claude (d-pad up/down). A tile plays the effect's own animation, its price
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
  « Vider » turns everything off, the glints too. « Reflets de base » (id `base`,
  `tds.BASE_FX`, E column 15 = 2; plain-water effects 1) are the map's glints: an effect
  drawn on plain water (`effects.GLINTLESS`: rings, rain, sparkles, steam...) takes them off
  in the engine (`SURF_NOGLINT`), so choosing one takes them off and tapping them on takes
  those off; otherwise a tap takes them off too and the map ships without glints
  (decision `fx_base` False, user 2026-12-16: `tds.fx_apply` reads `base` present or not,
  `trial.route` then ships the DRY water block). The main page's TI picture carries a
  reminder line of the effects in force and the glints' state (`st_fx_reminder`). The top
  screen shows **the whole TI view** (zoom 1, no notes) with the active effects listed
  beside a short budget bar, and lays on it **the stack drawn by the engine on this map**
  **filmed by the console's own emulator** (user 2026-12-16: the real TI engine, no HTTP
  stream): `fxfilm.c` loads the map's ready state (`studio/fxprev/NNN/ready.t3s`, the
  battle frozen by the KO pause `morph_mask`: no HUD, cursor or units), writes the choice's
  effects block into the archived descriptor, turns `State.rot`, puts the camera on each
  window of `plan.txt` and films 60 game frames per window, tick-aligned so the windows
  join without a seam; only the windows where the choice can draw are filmed (wet tiles,
  zone bits, spot cells). Lenalia: 1.3-2.2 s a view in Azahar (380-620 emulated frames,
  4 windows); the real console is not measured yet. `fxprev.push` (from `tds.fxprev_ask`)
  sends the state and the plan once per route (`x/fxprev/NNN/ti/`, ~40 s to build; the
  route is every decision in force but the effects: `map.txt`'s `fxkey=`, the plan's `key`,
  `fxprev.txt`'s third line. The console drops the films of another route and asks the PC
  again: before 2026-12-27 it filmed the battle it held, and Lenalia's water stayed grey
  after its scales were approved), the
  emulator's idle loop is skipped while filming (patch 0008, ~25 %). Without a plan
  (`st_fxl_off`) the console falls back on the PC's film: `studio/fxprev.fxa` then
  `fxprev.txt` = `MMM:rot:water:weather`, filmed by the same `fxfilm.c` on ti3ds-pc
  (`POST /fxfilm`, its `rch` trailer and `fxprev.txt`'s second line carry the camera's
  reach). A mirror (29, 29b, 29c) is always the PC's film: its views bake the shore's
  reflection, a route only the PC builds (`fxprev.route(m, mirror=True)`, `ti-miroir/`),
  and the console's state has none (its own film rippled plain water). A PC failure comes
  back as `fxprev.txt`'s second line `!why`: the badge turns red, "Rendu du moteur
  impossible : …"; while the PC works it counts the seconds, and a console film that fails
  says so in the status line. The film is the view's size; the bands the battle's camera never reaches
  (`fxprev.reach`, `/studio`'s `fxreach`) are greyed;
  65 / 65b draw only under a walking unit, so a still preview never shows them; the
  console lays it only for that key, the view's plain picture meanwhile, L / R turning it
  at once). Leaving the page
  sends the choice (outbox `fx`: `water` '1,24d',
  `weather` '38:low,52b'; `tds.fx_apply`, a chimney effect gets the town's roofs) and
  goes back to the main page, whose TI picture then plays the choice in force (the same
  film). Films are kept per view (`st_fxpc`, user 2026-12-18): a view filmed once comes back
  at once while the map and the choice stay the same, and once the view shown is filmed the
  console films the other kept views of that choice ahead (`st_fxl_ask` bg); another choice
  drops them. The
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
  step, undo/redo, rip state or map request in `studio/out/` (the Studios' one outbox: `"studio": "maps"`, file names starting with the map number; the sprites' `spr-`, the scenes' `scn-`, reports `rep-`); a pull applies them as the
  user's and deletes them. Notes go at once (no batch): a darker/lighter note changes the
  pictures while the user looks; the Notes page is the stack of what was sent and answered.
- A note's file has the shared reporter's shape (`"side"`, `"rot"`, x/y/region, S5c);
  the hub's « À faire » (`studio/hub/todo.txt`, `studio/todo.py`) lists the notes Claude
  answered and its proposals in every Studio, a tap opens the item (S5d).
- The sync loop keeps a map asked for during a round (the real console takes seconds a
  round; Azahar hid the race). A file the pull cannot apply is the loop stuck: the console
  re-sends it every round (the green download arrow every 5 s) and a Look change made
  meanwhile is reverted. So a Rip + test runs in a thread (a synchronous one held
  `trial.LOCK` and blocked the sync), an older app's water tone no longer offered is dropped,
  and a verdict on a water effect with no water decided no longer raises (076, 2026-12-18:
  "le PC prépare la map" forever). An error is logged once ("3ds HOST: ..."), then the
  loop goes quiet until it recovers: read the server log first.
- Voice: the console dictates through its paired gateway (`/v1/transcriptions`); the web
  client posts to `/api/transcribe`, which converts with ffmpeg and calls the gateway at
  `FFT_STUDIO_GATEWAY` (default `http://127.0.0.1:8790`).
- Claude drives each Studio of the console by `POST /studio?act=...` (`api.c`, one entry,
  `spr_api` then `studio_api`): the maps (`fft-studio 3ds ACT`), the sprites (`spr...` acts),
  the scenes (`act=scn&do=...`) and the effects (`efx...` acts, `studio_efx.inc` `efx_api`,
  2026-12-21: `fft-effects 3ds ACT [K=V ...] [--shot DIR]`, `fxtds.act`): `open`, `close`,
  `sel id=EID|i=N` (the list's cursor; the films load 0.25 s later, as on the console),
  `play [id=]` (the TI detail), `tap x= y=`, `key k=A|B|X|Y|L|R|LEFT|...`, `replay`,
  `slow [on=0|1]`, `var k=` (0 the film, k a variant), `verdict v=keep|drop|approve|ai|variants`
  or `v=share with=EID` (the decision panel's rows, written to `studio/efx/out/` as the user's
  taps would be: the sync applies them), `note text=` (the shared reporter, whole picture),
  `shot` (both screens; `--shot DIR` after any act), `state`; the share picker: `pick
  [sort=0..3]` (opens it from the detail), `psel id=EID|i=N`, `cmp [on=0|1]` (the chosen
  row's PS1 film beside the effect's, loaded at once), `legend [on=]`, `share` (A: the
  confirmation), `confirm [yes=0]` (writes the share, or cancels). Every answer is the state:
  `page` list|detail, `sub` decision|share|images|layers|tone|note, the effect (`id`,
  `name`, `filmed`, `loaded`), the films' `frame_ps`/`frames_ps`, `frame_ti`/`frames_ti`,
  `slow`, `variant`, `verdict`, `ai`, the share picker's `sort`, `layers`/`images`
  (ticked/kept, total), `tone`, `sent` and `pending` (requests the PC has not taken yet),
  `status` (the toast); in the picker also `pick_id`, `pick_name`, `pick_film`,
  `pick_planned`, `pick_light`, `pick_group`, `cmp` off|loading|ok|absent|unreadable,
  `cmp_frame`/`cmp_frames`, `legend`, `confirm`, `played` and `bank` (who would play whose
  bank); `layers_exact`: the ticked set has a film the PC made ahead (ID.cmb, played at
  once); `job` {state none|sent|computing|done|error, key, type, text; an `ask` stays
  computing through « Demandé à Claude » and « Claude y travaille »; a ton, layers or images
  request is computing as soon as the PC takes it}: the last request
  sent to the PC, as the console's strip says it; a refused act is `ok: false` with the
  toast's reason.
- QA in Azahar: point Azahar's `ti3ds.cfg` `gateway=` at a test gateway
  (`gateway.py --port 8791 --dir TMP`), never the user's real one, and restore it after;
  run the server with `FFT_STUDIO_SANDBOX` and `FFT_STUDIO_GATEWAY=http://127.0.0.1:8791`.
  When another session's Azahar runs, never `azahar.sh stop` (it kills every Azahar): run a
  private one instead, its own `XDG_DATA_HOME`/`XDG_CONFIG_HOME` (the shared home's config,
  `nand`, `sysdata` and OS image copied into a scratch dir), its own Xvfb display and
  `port=` in its `ti3ds.cfg` (`--host 127.0.0.1:PORT`); kill only its pid. The effects'
  pulls then go to `FFT_EFFECT_SANDBOX` records.
- What a push costs the PC (2026-12-27): the maps list takes each map's light from the rows
  kept on the disk (`mapstudio.lights`, `keep_row`), a stale one shown as last known while
  `studio/warm.py` (a process of its own, nice 19, started by the server only) makes it
  again with the views and kits; the effects' films are read again only when a film or a
  record changed (`fxtds.stamp`). Before, both were redone inside the server: 39 s for the
  first map asked after a start, 10 s of every 15 for the effects.
- The console gives a request's body 20 s of silence (`http.c BODY_QUIET_MS`; 5 s until
  2026-12-27 cut a 3 MB battle four times out of five on a poor Wi-Fi). "Connection reset
  by peer" during a push: `ping` the console first (40 % of the packets were lost).
