# Water and weather effects: the Effets tab, their prices, masks, proposals and categories

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

The console's Effets page (page 8) and its animation tiles are in `3ds-client.md`.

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
- **Cores** (user 2026-12-16): `effects.CORE` need open water. `effects.wide(m)` finds the
  wide tiles (inside a 2x2 of water) and their stretches, and `cores(m)` gives the map's
  capacity: 1 per stretch from 4 tiles, 2 from 16, 3 from 36. `core_ok` drops a
  `CORE_ONLY` effect from the pool on a map whose stretches are too small (the sun needs
  9), and `fxpick.pick(cores=)` caps the cores of a set. Details: `SURFACE_FX.md`
  "Wide water: the cores".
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
- The glints (`base`, « Reflets de base ») are a choice too: a water layer replaces them,
  and without one they can be taken off (decision `fx_base` False, user 2026-12-16: Vider
  takes them with the rest); `trial.route` then ships the DRY water block, `fx.txt` and
  the web follow `tds.base_on`.
- The preview of a choice is the engine's own film (`studio/fxprev.py`, `tools/ti3ds/src/
  fxfilm.c`): the console films it in its emulator from a ready state and a plan pushed
  once per map, the PC through ti3ds-pc (`3ds-client.md`, the Effets page).
- Masks (`effects.needs_mask`, user 2026-12-11; `history/campaign/WATER_MASK_DEPTH.md`): a surface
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
  `LIMIT` (the peak's 96.6k: the prices are measured in the battle, `fx-costs-check`):
  `effects.propose` refuses more.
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
- Excluded effects (user 2026-12-16, "marque les bien par carte"): `effects.excluded(m)`
  is exactly what the TI's battle-start draw and the proposals leave out on map m (a HARD
  contradiction -- narrow water, no falls, a current on still water, no sky --, `MAP_OFF`,
  or `DRAW_OFF`: on every map, 15 and the effects rated useless since 2026-12-16), with why.
  The draw weighs the ratings (top 4, medium or unrated 2, poor 1) and the map's own Effets
  picks (x4, where the user put them): `fxpick.RATE_W`, `PICKED_W`. The web selector strikes them out with a red `⛔ exclu ici : ...`
  and lists them at the top of their menu; the 3DS Effets page reads `EXCLU : ...` in its
  why field. Still selectable by hand. The orange `≠` stays for advice only.
- Falls (59c sheet, 59e ropes, both with the basin's foam): offered only on a map with fall
  tiles (`look.falls_tiles`, the hard condition `falls`), drawn from the map's own fall
  faces (a falls block in its descriptor, 9 KB on Zirekile), held while the camera moves
  (`PAN_HELD`), measured on Zirekile (`campaign/SURFACE_FX.md`).
- Random proposals (`effects.draw` / `redraw`, the web's and 3DS's buttons): change the
  weather (the next one the map has effects for), change the design (another seed, same
  weather), and "scroll" only (`ok`: baked or live; `degraded`: also lightened, never
  frozen). The state is the record's `fx_draw`. Every set the TI runs is "scroll dégradé"
  at best: a pan frame (~300k) leaves no room for two whole effects.
- The engine's own costs (`surface_data.h` `SURF_COSTS`, and `SURF_PAN_COSTS` while the camera
  pans) come from `TI_K` and `PAN_K`: change a price there, then `tools/surface_fx.py data
  surface_data.h`; `make -C campaign fx-costs-check` measures them against the engine.
