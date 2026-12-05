# Third-party FFT tools: what they could bring (P0.5, 2026-12-04)

Audit for `STUDIO_PLAN.md` (the map/scene Studio and the deterministic extractor). Read
through `gh` and the projects' sources and READMEs on 2026-12-04; anything marked
"from file names" was not read line by line. Our own readers (map mesh, textures, terrain,
sprites, effects, event text) and the byte-exact decompilation `sources/fft_decomp` remain
the authority.

| Project | Licence | Stack | Activity | Reads | Export / headless | Value for us |
|---|---|---|---|---|---|---|
| Ganesha (JustinMarshall98/Ganesha) | GPL-3.0 | Python 2 + Panda3D, vendored DLLs | dormant, last push 2021-09 | GNS, mesh, textures, resources, palettes, lighting | edits/saves maps, ACT palettes; GUI, OpenGL | low: superseded by GaneshaDX and libfft |
| GaneshaDX (Garmichael/GaneshaDx) | GPL-3.0 | C#, MonoGame, ImGui | active, v0.97.1, 2026-08 | GNS records, polygons, palettes, terrain (surface, height, depth, slope, pass-through/impassable/unselectable flags), texture/palette/UV/mesh animations | GLB export, edits/saves maps; desktop GUI only | high **as a format reference**; code not reusable (GPL) |
| libfft (adamrt/libfft) | BSD-2-Clause | single-header C11, ~4,500 lines | archived, last push 2026-04 | map states, mesh header, textures/CLUTs, lighting, terrain (incl. `auto_cam_dir`), scenarios, 491 event files, ~130 event opcodes with parameter sizes, text codes, the BIN file table | headless, offline, pinned to the US BIN (SCUS-94221) | high: **the only permissive one**; a cross-check of our readers, reusable with its notice |
| FFT Map Viewer (mmatyas.github.io/fft/mapviewer) | none stated | browser page | page only, no source repository found | MAP000..MAP125 with time/brightness/arrangement variants from a BIN | no export | low: a visual oracle only; no reuse (all rights reserved) |
| ffhacktics-event-support (equinox-and-solstice) | CC BY-NC 4.0 | VS Code extension (grammar, snippets, instruction JSONC) | last push 2024-07 | event instruction names, parameters, descriptions; reads no game data | editor aid, no parser | medium as **reading material**; not shippable (non-commercial) |
| TIC Event Toolkit (skeewirt/TIC) | - | - | URL returns 404 | - | - | not found. The same author's `fft-tic-reference` (CC-BY-4.0) documents the 2025 remaster, not the PS1 build |

## Consequences for the plan

- **Map Studio (P2)**: no third-party parser replaces ours. Diff our terrain, map-state,
  mesh-header, CLUT and lighting reads against libfft as a test oracle; read GaneshaDX as
  the specification of the animation instruction sets and terrain bit fields (not yet
  checked: whether it exposes per-polygon visibility/cover flags -- `Polygon.cs`,
  `PolygonRenderingProperties.cs`). The spec's "extend GaneshaDX" option is ruled out
  for code reuse by its GPL-3.0 licence and its C# desktop-only stack; the Studio stays
  on our Python pipeline (`STUDIO_PLAN.md` section 3).
- **Scene player (P5)**: libfft's event parser and opcode table are the cross-check for our
  event reader; camera opcode semantics and the ~20 unknown opcodes come from
  `fft_decomp`. ffhacktics-event-support may be read for names, never copied.
- **Licences**: libfft code may be reused keeping its BSD-2 notice; GPL and CC BY-NC
  projects are read for facts only, our implementation written independently, and cited.
