# The 3DS client: sync, keys, pages, the Effets page, pushes, voice and QA in Azahar

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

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
them together, START recentres); START recentres; A opens the Look page (contrast,
brightness, wall shadows, colours, materials, style, Contour = the decor's white silhouette, Défaut =
every knob back, undo/redo; each tap redraws the four TI views on the console at once, from
the views' look kits, then goes to the PC; its top screen shows the view in force large and the
three others small in the right column, Y held shows the PS1 views instead, the circle pad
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
