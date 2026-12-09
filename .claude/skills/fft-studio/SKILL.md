---
name: fft-studio
description: Drive the FFT map Studio (games/fft/studio, tools/bin/fft-studio) - read the user's notes on a map, answer them, propose decisions (underside, orientations, water...), measure a variant's depth, render the PS1 reference and the TI view with units. Use when the user says they annotated a map in the Studio, asks what the Studio says about a map, asks for its traffic light, or when a map decision has to be proposed or measured.
---

# fft-studio (maps, v0)

The Studio is how the user and Claude review an FFT map together
(`games/fft/STUDIO_PLAN.md` sections 4-6, phase P2). One server, two clients:

- **the user**: the web client, `fft-studio serve` (port 8091, on the LAN). Each
  orientation shows the PS1 reference next to the shipped TI view, with the preview
  units. They click a view to pin a note, approve or reject a proposal, change a
  decision and launch a measure.
- **Claude**: `tools/bin/fft-studio`, on the same records and functions
  (`games/fft/studio/mapstudio.py`). Nothing exists only in the web client.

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

**Claude proposes, the user decides.** A decision Claude writes is `proposed`
until the user clicks Approve. A `locked` decision refuses Claude's proposals.
Never edit a record by hand to approve one.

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
  - water without a verdict;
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
- **TI**: the shipped bank itself (`campaign/data/ffgv*`, `opening/data/ffov*`),
  decoded from its LZSA1 bands. This is what the calculator reads, so the depth on
  the page is the real gate.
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

`make -C games/fft studio-test` (0.4 s, in the campaign `test` suite) covers the
record rules.

## v0 limits

- Only the shipped maps (56 Orbonne, 22 Gariland) open in the Studio's views. The other
  maps are in the catalogue only (census numbers, thumbnail, notes) until they are ripped
  (P4).
- Orbonne ships the opening's own pre-C2 quantiser (`opening_assets.battle_greys`, middle
  greys only), so it looks flat next to Gariland. STUDIO_PLAN P2 "The TI look" gives the
  numbers; its fix is a C2 rip.
- Decisions are recorded, but the extractor still reads `extract.py`'s constants.
  A new decision shows "not applied yet" until P1.1 moves them into the record.
- The PS1 side is static. Water, falls and windmill animation come in the next step.
- There is no try-in-game yet (the 6v6 battle on the map with its cycles, RAM and
  depth), the step after that.
- Water and weather decisions choose among looks already coded or approved (the shipped
  rain, glints, ropes): `fft-map-extraction`'s `references/weather.md`. Never invent a new
  look in the Studio without proposing it to the user first.
- There are no voice notes yet. The plan is SamWhispers through the 3DS gateway's
  `transcribe()`. A note also carries only its tile so far; the full text context
  planned for each note (material, height, grey, units) is not there yet. Both are in
  STUDIO_PLAN P2.
