# The rip catalogue: its three files, the filters, the rip states and the loupe

Part of the `fft-studio` skill (`../SKILL.md`); moved here verbatim from it on 2026-12-15.

## The rip catalogue

The page opens on the catalogue: all 109 maps by TI pack. Each has a thumbnail, a
nickname, its rip state, an effort estimate and tags. Filters cover pack, chapter, kind
(story, random, both, optional), tags, state, light and effort. A detail panel holds
the story sentence, the battles with their enemies, the random encounters, the light and the
map's history. The scene-only maps (kind `scene`, 31 maps, 48 scenes) have their own menu,
**Scènes** beside Catalogue and Studio (user 2026-12-21; `catalog.scene_maps`,
`GET /api/scene-maps`): thumbnail, chapter and the scenes played there, each a link to the
Scene Studio, before any rip. The 4 `other` maps no scene uses stay out. `studio/catalog.py` has three files:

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
