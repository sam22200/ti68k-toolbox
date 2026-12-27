#ifndef FFT_CORE_LIMITS_H
#define FFT_CORE_LIMITS_H
// Accepted TI port envelope,2026-10-24. Storage uses this cap; each FCD3
// encounter declares its actual count. Existing battles still contain eleven.
// See campaign/PORT_LIMITS.md before extending descriptors/arrays.
#include "../../runtime/core/rt.h"
#define FFT_CORE_UNIT_MAX 13
#define FFT_CORE_TILE_MAX 256U
#define FFT_CORE_AXIS_MAX 18
#define FFT_CORE_LAYER_MAX 2
// Validated color storage: 320x202 or 352x188, never the product352x202.
#define FFT_CORE_SCENE_MAX 16544U
// RAM of one view's unpacked ragged depth (extract.ragged_depth, fft.c vbuf), 2026-11-10:
// Orbonne 16,400..18,488, Gariland 16,968..18,304; a bigger view is refused when packaged
// (chapter_desc.py) and loaded (chapter_files.inc). Full planes would take 32,320.
//
// 2026-11-22: the envelope WAS 20,480, which reserved 1,992 bytes above the biggest view
// that exists. The battle is short of RAM on the Titanium (campaign/CORE_PACKAGES.md), so
// it is now the measured maximum itself. The contract is unchanged -- a bigger view is
// still refused, at packaging and at load -- it simply has no slack: raise this with the
// view that needs it, as a core change.
//
// 2026-11-25: raised 18,488 -> 18,520 for North Wall of Bethla Garrison (map 67), the one
// map of the census whose crop would have taken ground a unit stands on -- two rows of it,
// to save 32 bytes. The map measures 18,520 at its full 202 rows, so it now fits exactly,
// with no slack, which is the same footing as Orbonne's 8 bytes. The cost is 32 bytes of
// the battle's RAM, measured live against the worst case: the Zeklaus 13-unit diagnostic
// has 436 free (history/campaign/INSTALLED_RAM_ABI99.md), so 404 remain. Slums in Dorter, over by
// 408, was refused the same trade: it would have left 28. (Those are ABI99 figures; since
// 2026-12-14 a battle starts with 14,112 / 13,112 free at Orbonne / Gariland,
// campaign/RESIDENT_BUDGET.md; Zeklaus not re-measured.)
#define FFT_CORE_DEPTH_MAX 18520U
#define VIEW_HEAD 64                       // rows of scenery above a view's window (view_format.h)
// The companion image's block (campaign/COMPANION.md), reserved at battle start whatever its
// current size: tools/module.py refuses a bigger image, fft.c a bigger loaded one. Raise it
// with the image (a core change); the battle's RAM requirement counts it.
// 2026-11-22: was 5,376 against an image of 5,046, so it reserved 328 bytes nothing used.
// Like the depth envelope above, it is now the image itself plus its even-size pad.
// Bar/FSV8 migration (2026-11-22) adds94 image bytes:5046 ->5140.
// Reserve the measured image, +92 RAM bytes; retain all reviewed cache capacities.
// Town services/FSV9 (2026-11-23): measured graphics companion7264, +2124
// versus5140. It now also composes cached menus through its pinned252 entry.
// ABI97: graphics4128 and cold Save reader3542 share one4128-byte block.
// Saves3136 bytes versus7264; no play-time allocation or warm-frame switch.
// Preserve42 actor frames/depth18488.
// ABI98 adds four context bytes to each image: graphics4132, cold reader3546.
// The knockback moved in with the damage maths (fft.c, "THE DAMAGE MATHS"):
// 12,798 measured, then 12,810 once ABI100 added the effect image's three
// context entries.
//
// 2026-12-01: back to the measured image, as the paragraph above says to do.
// 13,312 was reserving 502 bytes nothing used, and the battle has under 1,888
// of program headroom (campaign/COMBAT_FX.md) -- heap and program eat the same
// hole, so 496 bytes here are 496 bytes of program. Also the floor for pool
// block 0, which a recorded program unpacks into: 9,510 at most, and 12,816
// clears it.
//
// 2026-12-02: 12,816 -> 9,512, and the reason is that ONE BLOCK WAS HOLDING TWO
// UNRELATED THINGS. The image carried the damage maths AND the wide monster
// bodies' renderer, and their sum is what the battle reserved: measured by
// recompiling the image amputated of each half, the renderer is 3,400 bytes and
// the maths 8,625. Split into MOD_COMPANION (9,412) and MOD_BODY (3,808), which
// share the block one at a time exactly as MOD_SAVE_READER (3,576) already did,
// the reservation is the LARGER and not the sum. The battle was 1,320 bytes
// short of starting on the Titanium; this gives 3,304 back.
//
// WHY 9,512 AND NOT THE 9,412 IMAGE. The block is also pool block 0, which a
// recorded combat-effect program unpacks into -- Holy is 9,337 today and the
// ceiling the exporter works to is 9,510 (campaign/COMBAT_FX.md). Sizing this
// to the image would quietly cap the effects at 9,412 instead, so it stays the
// larger of the two with its even pad. Raise it with whichever grows first.
#define FFT_CORE_COMPANION_MAX 9512U
typedef u8 CoreTileId;                  // compact node0..255, includes both floors
typedef u16 CoreTileCount;              // can represent count256 and loop endpoint
typedef struct { u8 x, z_layer; } CoreTilePosition; // z in bits0..4; layer in bit5
// Tile255 is valid. Absence belongs to an explicit state/validity flag or mask,
// never a reserved CoreTileId. Source (layer*256+y*width+x) is an OFFLINE address,
// not the compact runtime identity. Row offsets/topology are generated offline.
#endif
