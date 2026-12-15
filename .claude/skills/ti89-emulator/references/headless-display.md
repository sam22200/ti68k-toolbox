# Running TiEmu without the desktop display (Xvfb)

- **Session without a desktop `DISPLAY`** (Minish, Titanium, 2026-10-08): do not drive the
  user's live KDE display `:1` (TiEmu opens over their windows, `ti-play` keys follow the
  focus, and its `fr` layout scrambled typed text: `minish(256)` arrived as `596938brmnc`).
  Use `Xvfb :99 -ac` (layout `us`, typing exact) and an empty file as `XAUTHORITY`. The
  `xdotool` shim this used to need is no longer one: `ti-key` and `ti-send` set the input
  focus directly, which is all XTEST wants (FFT, 2026-11-25). Without that, a headless
  display has no window manager, `_NET_ACTIVE_WINDOW` activation is refused, **`xdotool`
  still exits 0** so a `||` fallback never fires, and under `set -e` an unguarded
  `windowactivate` simply ended `ti-send`, leaving the chooser open with nothing sent.
  The container reaches the display over TCP: `--network host` and
  `DISPLAY=127.0.0.1:99`, since a bare `:99` is a Unix socket it cannot see. It also only
  sees paths **inside the mounted working directory**, so a file in a scratch directory is
  rejected by the chooser. Never start a KDE window manager there (it broke the desktop's
  Alt+Tab). Stop Xvfb by its PID.
- **Never use the GTK file chooser** (`ti-send`, `ti-emu save`) before typing on Xvfb: after
  it, TiEmu's alpha handling inverted (`minish()` typed as `596938bc`, letters as digits) and
  neither ALPHA clicks nor modifier releases fixed it; only a restart did.
