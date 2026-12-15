# Tools for a PS1 study (once per machine): Ghidra, the pcsx_rearmed core and its VRAM/GPU-log patch, where discs and outputs live


- Ghidra in `tools/ghidra` (`ti-port-gb` §0; MIPS is built in, JDK ≥ 21; post-scripts are
  Jython because Ghidra 11.4 refuses Java scripts under JDK 25).
- The emulator core (local, not in git), built in about a minute:
  ```sh
  git clone --depth 1 https://github.com/libretro/pcsx_rearmed.git tools/pcsx_rearmed
  make -C tools/pcsx_rearmed -f Makefile.libretro -j20     # -> pcsx_rearmed_libretro.so
  ```
  Then expose the VRAM (libretro's `RETRO_MEMORY_VIDEO_RAM`, absent upstream) with our patch,
  needed by `psxrun.py --vram` for the art; the same patch logs every GP0 word the GPU
  executes, in order, with its packet address and the empty ordering-table entries
  (`retro_tiport_gplog_*`, read by `scripts/psxgpu.py`: a frame's real draw order, its
  primitives parsed and drawn again with the ordering-table entry of what is on top of each
  pixel):
  ```sh
  git -C tools/pcsx_rearmed apply ../../.claude/skills/ti-port-ps1/scripts/pcsx_vram.patch
  make -C tools/pcsx_rearmed -f Makefile.libretro -j20
  ```
  `psxrun.py` loads it with ctypes from `tools/pyenv` (Pillow for the pictures). No BIOS file:
  the core's HLE BIOS boots the disc (Alundra: verified to the first playable scene).
- Discs live in `roms/ps1/<game>/` (not in git: commercial). Everything generated from a disc
  (extracted files, decompiled code, dumps, states, screenshots) goes in `sources/<name>_ps1/`
  (not in git).
