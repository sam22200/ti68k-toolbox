# Face-to-face split for distant speakers (decided, not implemented)

User decision, 2026-12-06 (QA report item E4). On 160x100 a dialogue between two camps, or two
characters far apart, shows only one of them: at Orbonne's gate Agrias speaks to the Goltana
knights while only the allies fit on the screen. When a scripted dialogue needs both, the screen
splits along a slightly oblique line (about 14 px of tilt over the height) and each half shows
its own speaker or camp from the same map. The halves slide in from the sides, then the ordinary
dialogue box (`opening_dialog_draw`) is drawn over the split.

- **Where:** cinematic / scripted scenes only, for now. The scene data decides when (the event
  extraction, A1/A3), never every battle start. Mid-battle dialogues between distant characters
  may use it later.
- **Not:** a per-battle VS screen. The VS variant (unit counts, a "VS" plate) is kept as an idea
  for the victory-condition screen and is not to be built for now.
- **Look:** no counts, no plate; the line is white | black | white, 3 px, full height, under the
  dialogue box. Each camp is framed in the band above the box.

## Cost (measured layout, estimated cycles)

- **RAM: no buffer.** During a battle the whole scene of the current orientation is decoded
  (colour planes up to `FFT_CORE_SCENE_MAX`, 16,544 bytes; Orbonne 320x192). Both halves are two
  windows of that scene, composed row by row straight into the hidden planes (`copy_view` with a
  per-row split word). The code (~0.6-0.8 KB) belongs in a module image: Orbonne starts with
  286 bytes of resident heap (`ram_baseline.json`).
- **Cycles:** the slide (~0.5 s) costs one view copy plus the junction (~120k) and the units
  each drawn with its own half's camera (~16k each at Orbonne): ~300-330k a frame for 11 units. Once still, the
  picture costs nothing (both planes settled); the typewriter costs what it costs today.
- **Units at the line:** each camp is framed at least 8 px off the line and the right half's
  units are drawn after the left half's; a scene whose camps cannot be framed so uses a pan.

Mock-ups (PC, real engine and dialogue): `x/prop/e4-face-a-face.gif` and the kept VS idea
`x/prop/e4-ecran-vs.gif` in `games/fft/campaign/`, local captures.
