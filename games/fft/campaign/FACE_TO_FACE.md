# Face-to-face split for distant speakers (chosen per scene, not implemented)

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

## Per scene: normal, face to face or Versus (2026-12-19)

The user, 2026-12-19: each scene's record in the Scene Studio carries a `staging` decision
(`studio/SCENE_STUDIO.md`), taken on the web or the 3DS: **normal** (today's single camera),
**face to face** (the split above) or **Versus**, "in the style of Advance Wars". This
supersedes the "not a per-battle VS screen" line above for the scenes the user picks, battle
dialogues included; nothing is built until the user approves the mock-ups.

Versus = the face-to-face split played as a clash: the halves slide in faster (~0.27 s) and
meet on a one-frame white flash, each camp's name and head count on a band across the top
(dark left, mid-grey right), a "VS" plate on the line; then the ordinary box, as face to face.

Cost against the 360k budget, **estimated** from the measured layout above, to be measured
under `ti-cycles` with the code:

| | face to face | Versus |
|---|---|---|
| slide frame (Orbonne, 11 units) | ~300-330k: view copy + junction ~120k, units ~16k each | the same + bands ~1k, two names ~10k, plate ~3k: ~315-345k |
| clash frames | - | two plane fills, ~15k |
| still frames | 0 (both planes settled) | 0 |
| RAM | no buffer (two windows of the resident scene) | the same |
| code (module image) | ~0.6-0.8 KB | +~0.3 KB (plate 104 bytes, bands, counts) |

Both fit the budget while sliding at Orbonne's 11 units; a scene with more units on screen
falls back to a slide without units, then draws them once still. Mock-up from the shipped
Orbonne opening filmed on the PC (the halves taken from its own frames, the box drawn over):
`x/studio/staging/staging-orbonne.gif` (local).


## The choice: face to face, per scene (2026-12-20)

The user, 2026-12-20, after the three mock-ups: face to face is the staging to build, and it
stays **an option a scene's record turns on**, never the default (`staging` = `normal` unless
the user picks `face`). Versus is not wanted. Two corrections to the first mock-up: no white
patches (the halves were cut from film frames, with blank bands where a frame had none), and
**each half centred on the characters who speak** in it.

So each half is the scene at **its own camera**, centred on its speakers' group (allies at
the gate: camera 140,22; Goltana knights: 150,70, scene pixels at Orbonne, rotation 2), the
units drawn with that camera; the halves glide from today's single camera to their own over
14 frames, each glide frame a full render, then the ordinary box. Nothing outside the scene
is ever shown, so no blank fill. Mock-up from the real PC engine, the camera forced per half
by a scratch patch (not committed): `x/studio/staging/face-orbonne.gif`, its script
`x/studio/staging/f2f_mock.py` (local).
