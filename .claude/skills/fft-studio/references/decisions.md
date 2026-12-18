# Map decisions in detail: the look knobs in brief, proposed looks, the blind duel, kept views, notes, water animation, defaults

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

Context: the precedence rule and the commands are in `../SKILL.md`, "The record drives the rip (P1.1)". Rip + test and Livrer are in `trial-and-ship.md`.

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
  light grey, dark = dark grey; glints white on every tone. **No underlayer** (user
  2026-12-18: "les cases d'eau ... remplacées exclusivement par des effets d'eau"): the
  water tiles show their flat grey and the water effects, never the PS1 texture; `texture`
  and the scales were retired (a record holding one reads as the seed). **A baked bottom**
  is the other choice (user 2026-12-18): `water_tone` galets, dalles, sable, paves or
  mosaique (`bottoms.py`, the same pattern on every map, drawn into the views at rip time:
  0 cycles, +100-500 bytes a view), in light and dark grey only -- white and black stay the
  effects' ("sans blanc": 072's effects 43-73 % -> 73-80 % visible). Choosing one starts
  `fxsee` in the background (`fft-studio fxsee N` by hand, ~15 s a kept view after the
  route's rebuild): every water effect the draw may pick is filmed over the baked view, and
  one keeping under half of the pixels it shows on flat water leaves the map's draw
  (`effects.unsuited`), marked "masqué par le fond (NN % visible)" in the selector, still
  selectable by hand; `rec['fxsee']` counts only while its tone holds. The stones and sand
  the PS1 paints inside a water tile are not water (`look.water_stones`: a hue two sectors
  from the water's own, patches of 4+ px; Fovoham 476 px a view): the look renders them.
  The battle's water plane still covers whole tiles, so white effects cross them unseen on
  white sand. The retired scales were one constant tile (user 2026-12-11:
  "exactly Lenalia's, a constant"): `look.SCALES`, 12 rows x 24 columns on canvas
  coordinates, Lenalia's water in its approved look (view 1) folded on its lattice (6 rows,
  12 columns) by majority, 31 % scales; the clients hold the same 12 integers
  (lookkit.js `SCALES`, lookkit.h `lk_scales`). It replaced "every grey darker than white
  is a scale": Gariland's look leaves its water 70 % light grey, so its scales covered
  everything and read as flat light water. Web: a tone row and a pace row; console: a
  tone button that cycles claire/sombre and a lente/rapide button (`type=water` `TONE/PACE`).
  `look.water_surface`, baked into the TI banks by `build.planes` (the battle only adds
  glints) and drawn by the three water functions. A new map starts light and still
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
