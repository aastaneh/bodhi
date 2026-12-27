# Testing a release on an FM-1

The Firmware Hub runs no tests of its own: a release is listed only once it has been installed on a real FM-1, from
M-VAVE's official V15 and from another custom firmware, and then left again for each. These are the steps. Commands
are run from `base/`, with fm1-base's MIDI tools (`uv sync --frozen --group device`). The FM-1 is connected over USB.

    I() { .venv/bin/python tools/fm1_install.py "$1" --classic --yes; }
    info() { .venv/bin/python tools/fm1_install.py --info; }
    screen() { .venv/bin/python tools/fm1_remote.py tap "$1" wait 400 screen; }

Always install with `--classic` (the fast install stalls over some firmwares: see the README).

Test the package that will be released: `./build.sh --release X.Y` builds `app/build/bodhi-X.Y.fwsc`, and the
release's `.fwsc` has been byte-identical to it every time (compare them after the release). The other packages:

- **V15:** M-VAVE's official firmware, `sdk/firmware/FM-1_015.fwsc` in
  [m-vave/fm1_open](https://github.com/m-vave/fm1_open). It is the same file as the hub's "Back to official V15".
- **Another custom firmware:** for example a [Deviant](https://github.com/aastaneh/deviant) release, its SHA-256
  checked against the release's `SHA256SUMS`.

Before you start, change something you will recognise in bodhi (a preset, TEMPO, ROOT) and press SAVE. Then:

| # | Step | Command | Pass when |
|---|---|---|---|
| 0 | Boot the package in fm1-emu | `FM1_BENCH_KEYS= fm1-live --fwsc bodhi-X.Y.fwsc --shot 300 --lcd-only`, then `--shot 2500` | the splash (बोधि, BODHI, the lotus), then the monk and the drone monks (an empty `FM1_BENCH_KEYS`: its default script presses PLAY and a key) |
| 1 | Leave to another custom firmware | `I deviant-X.Y.fwsc`, then `info` | it runs, under its own identity |
| 2 | Install from another custom firmware | `I bodhi-X.Y.fwsc`, then `info`, `screen REC`, `screen LFO` | `FM-1_1081XXYYZZ` on port `BODHI FM-1`; the saved settings are still there |
| 3 | Leave to official V15 | `I FM-1_015.fwsc`, then `info` | `FM-1_015` on port `FM-1`; V15 starts |
| 4 | Install from official V15 | `I bodhi-X.Y.fwsc`, then `info` | `FM-1_1081XXYYZZ` runs |
| 5 | An interrupted update | `I bodhi-X.Y.fwsc`; kill it (or pull the cable) while it writes; `info`, then `I bodhi-X.Y.fwsc` again | `info` shows `ota-FM-1_900 [update loader (update not finished)]`, the second install finishes the write, and bodhi runs |

For an upgrade, also install the previous release, save something, install this one, and check it is kept.

By hand: the splash and power-on (silent with MASTER down; the drone swells, the ritual comes in softly at ~3 s), PLAY
(the ceremony; held, silence), SEL + PLAY (HOLD), the patterns, SAVE and a power cycle, no crackles with MONASTARY,
4 monks and ROLLS, and that plugging the FM-1 into a computer doesn't take over its sound output.

When you submit, tell the hub that the USB port is named `BODHI FM-1`.

## v0.5 (2026-12-14)

All of the above passed on an FM-1 (with m-bootloader 2.4), from Linux, with `bodhi-0.5.fwsc` built locally:
- Upgrade: the v0.4 release's own `.fwsc` from GitHub, JAMYANG saved with TEMPO 90 and ROOT F#, then 0.5: kept.
- Step 0 in fm1-emu 0.5.1.
- Steps 1–4 went bodhi 0.5 → Deviant 0.6 (the release's `.fwsc`) → bodhi → V15 → bodhi.
- Step 5 was cut off at 13 % of the write by killing the installer; the FM-1 waited in update mode, and the second
  install finished it.
- The saved settings survived the round trips through Deviant and through V15, and the cut-off update.
- The checks by hand passed with the same package.

## v0.5.1 (2026-12-27)

The steps above passed on the same FM-1, from Linux, with `bodhi-0.5.1.fwsc` built locally:
- Upgrade: the v0.5 release's own `.fwsc` from GitHub, D.LEVEL changed to 36 and saved, then 0.5.1: kept (with
  JAMYANG, TEMPO 90 and ROOT F#).
- Step 0 in fm1-emu 0.6.0: the splash at 300 ms, the monks and the drone at 2.5 s.
- Steps 1–4 went bodhi 0.5.1 → Deviant 0.6 (the release's `.fwsc`, its SHA-256 checked) → bodhi → V15 → bodhi.
- Step 5 was cut off at 11 % of the write by killing the installer; the FM-1 waited in update mode, and the second
  install finished it.
- The saved settings survived the round trips through Deviant and through V15, and the cut-off update.
- The audio load, measured on the FM-1 with a build that reports it (`plat_cpu_pct`): 24 % → 19.5 % with the drone
  and the ritual, 27.5 % → 22 % with a key held, 12 % → 5 % quiet, against 0.5; no xruns in either.
