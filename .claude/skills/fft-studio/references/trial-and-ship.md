# Rip + test and Livrer: trying a map in the real game, then shipping it into its chapter

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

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
  prefix of `dhjklnquvxy13` whose `ff{p}*` namespace is free, kept for good in
  `campaign/packages/shipped.json`; its banks `ff{p}v0..3 a i d` in `campaign/data` by
  `trial.route` (the trial's code, `record=False`: PROVISIONAL 6 v 6 on Gariland's actors,
  the packer aliases `ff{p}a` to `ffga`); `campaign/shipped.mk` (generated, committed,
  included by the Makefile) remakes them from the committed record (`ship.py banks N`, 10 s,
  byte-identical), so `make from-iso` has them; the chapter spec gains the route and
  variables (packed into one FRP1 container `ff{p}r0`, ~20 bytes of battle heap per
  variable: `CORE_PACKAGES.md`); a map that is a field of its chapter (catalog fields, `shop_assets.FIELD_NAMES`)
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
