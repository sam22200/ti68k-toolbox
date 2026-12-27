# How a TI look is computed: the kit shared by the PC, the web and the 3DS, every look knob, auto lighting, centring and water

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

These bullets were the second half of the skill's "Limits" section.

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
- Look's **edge** knob (user 2026-12-27, Lenalia): the map's outer edge, its four sides, is
  one solid line on every look (`look._border`: one answer a tile side); 0, the default on
  every map, draws none where the border tile is water, 1 draws it there too. The wire's
  26th field, step `edge=N`, `--edge`; web « Bord de la map », 3DS Look ▸ Traits « bord ». The
  kit carries those pixels after `q_top` (`shore`); a client older than the field draws the
  default. With 1, the animated water of the preview and of the battle still paints over the
  front sides' line.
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
- **Auto picks the lighting first**: `look.lightings(m)` (CLI `fft-studio lightings N`)
  tries by facing 0 % and by facing or each master view at 25/50/75/100 % with the other
  knobs in force, ranked by the mean fit to the user's greys over the four views
  (`look.fit`, below; ties the gentler); `auto` then ranks the styles with that lighting.
  Until 2026-12-22 the rank was the fewest black walls (user 2026-12-10): it chose 100 %
  on six of chapter II's eleven maps and washed their walls out (23 % black, 30 % white,
  against the user's 32 % and 22 %: « beaucoup trop fades »). **Per view** (user
  2026-12-11, `look.per_view`): each view's best of the same candidates is read off the same
  table (a view draws with its own pair alone); a view that beats the common best by
  `VIEW_GAIN` (.02 of fit) or more keeps its own pair in `views`, and that lighting heads
  the list (CLI: « … ; vue R : … »). **Looks Claude proposes** (`fft-studio looks`) take
  the top of `lightings` too, `views` included, unless the user asked otherwise.
- **The user's greys** (2026-12-22): `look.TARGET0`, the four greys' shares on the terrain
  less the underside, floors and walls apart, and the mean tone, over the user's twelve
  approved looks (floors 19/26/27/28 % black/dark/light/white, walls 32/26/20/22, tone 1.45
  on 0 white .. 3 black); `ledger.look_target()` reads `look_target.json` beside the ledger
  instead once `fft-studio ledger target --adopt` measured their final looks again.
  `look.fit(m, rot, p)`: the L1 distance of a view's floor and wall shares to the target
  plus `TONE_W` x its tone gap, so the four views of a map land on one tone.
  `look.calibrate(m, base)` is the user's recipe fitted to it (« C2, traits matières +50 %,
  silhouette ou plein, un tout petit peu de noir ») under the four rules of the b004 duel
  (below): style c2, seams 3, volumes 1 or 2 with fold 3, `thresholds` 1 or 0 (1 on a tie:
  the water keeps the plain thresholds, so Zigolis' swamp fits .47 without the underside
  against .27 with it), contrast .45-1.15, brightness -2..+1, shadow -1/0, ONE lighting of
  `LIGHTINGS` for every view (never a view's own: it turned a material from black to light
  grey between two views, Zaland 35's coherence .75 -> .39 without it), unify 0-1, blocks
  0-3 where the map has natural ground, trees 1 where it has trees; base's other knobs kept.
  It minimises `look.assess`: the views' mean `fit` + .5 x coherence (each material's grey
  spread over the views, weighted by its smallest count) + 2 x the natural tops' speckle
  outside .15 +- .03 (the user's approved looks: .14-.29, the desert .144) + the detail
  term (a built wall material's darkest fifth, its joints and timber, must stay one grey
  under its lighter half: Zaland's ramparts lost their joints at 4 % black). A coordinate
  search (lighting x unify, blocks x volumes, contrast x brightness x shadow x thresholds,
  twice): 1-3 minutes a map. The pack proposals use it (`packprep`, whose confidence reads
  `fit` alone); `auto` and the web button do not (too slow).
- **The rules of the b004 duel** (user 2026-12-22; kit v8: f64 matV per material and a u8
  ground kind plane after `master`; the wire's 23rd-25th fields, 22 still read; web Look
  « Ton commun », « Sol en blocs », « Arbres »; `fft-studio look --unify --blocks --trees`):
  - `unify` 0..1: each material's mean in this view (`matV`) moved towards its four views'
    (`matM`), after crisp, before matter: one material, one tone whatever the camera.
  - `blocks` 0-3: natural ground (`look.NATURAL`, the decomp's `map.h` MAP_SURFACE_*
    from each tile's surface, `_grain` 1: natural, sand, stalactite, grassland, thicket,
    snow, rocky cliff, gravel, wasteland, lava rocks, salt, ivy, moss) in blocks: a box
    blur of radius 1-3 over its tops and over its sides apart (a cliff never bleeds into
    the grass), before the cut, then one majority vote on the cut greys (5 of 8 neighbours,
    the darkest on a tie); no seam line on it. Paving, built walls, wood and roofs keep
    their texture.
  - `trees` 0|1: each tree material (surface 0x1e, `_grain` 2) one grey, its target.
    Map 80's trunks are not tree tiles (0x3f): only the crowns.
- **The thresholds knob** (`thresholds` 0|1, 2026-12-22; web « Seuils » Tout / Sans dessous):
  0 the four greys' thresholds measured on view 0's whole geometry (every look before it,
  their review kept), 1 on its textured polygons alone, the underside left out
  (`look.thresholds(m, pcts, 1)`). The skirt is black luminance: at 18 % of view 0 it pulls
  the black threshold from 31 to 1, past 25 % to 0, and the terrain goes white (Dorter, 38 %
  of underside: 53 % white). The kit carries both sets: `q` in the header, `q_top` as three
  f64 after the zlib stream (no version change, an older client stops at the stream's end;
  the web then asks the PC for the picture); the wire's 22nd field (21 still read, and a
  console snapshot without it keeps the PC's value).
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
