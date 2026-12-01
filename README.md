# bodhi

Custom firmware for the **M-VAVE FM-1** that turns it into a chanting monk. The voice is a port of
[MonkSynth](https://github.com/JonET/monksynth)'s DSP, an open-source formant-wave-function (FOF) take on AudioNerdz's
Delay Lama. The firmware is built on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp).

![bodhi singing](app/docs/img/screen-playing.png)

**Status: early development.** It runs on the FM-1 and passes its tests in the simulator.

- One voice, last note wins, with glide. Key velocity and **key pressure**: pressure opens the vowel.
- Up to 4 unison monks with detune and head spread, vibrato, breath, an ADSR envelope, and the stereo echo.
- MonkSynth's six factory presets.
- MIDI in over USB and TRS (pitch bend moves the vowel, as in Delay Lama), and MIDI out over USB. USB audio.
- Works with the FM-1 screen reader.

How to play it: [app/docs/MANUAL.md](app/docs/MANUAL.md).

## Layout

| Path | What |
| --- | --- |
| `app/` | the firmware: `app.c` (controls, screen, render), `app.h`, `fm1.toml` (build settings), tests, manual |
| `app/dsp/monk/` | MonkSynth's DSP (MIT), adapted to the FM-1's memory and maths: [PORTING.md](app/dsp/monk/PORTING.md) |
| `base/` | fm1-base, a git submodule (with felucca-bsp in `base/bsp/`) |
| `build.sh`, `tests/run_tests.sh` | build and test |

## Build

    git clone --recurse-submodules https://github.com/aastaneh/bodhi && cd bodhi
    base/tools/setup_toolchain.sh --only jieli,ac79-sdk   # JieLi's toolchain and SDK files, pinned, into base/.toolchain
    ./build.sh                       # app/build/bodhi.fwsc
    ./build.sh --host                # app/build/host/bodhi_host, the simulator (needs only cc and Pillow)
    tests/run_tests.sh               # the DSP's unit tests, the app in the simulator, the update path

On Linux x86-64 the JieLi toolchain runs natively. On macOS, fm1-base's build runs it in a container. The build
needs Python 3 with Pillow.

## Install on an FM-1

Back up your FM-1 first. M-VAVE's updater restores the official firmware.

    python3 base/tools/fm1_install.py app/build/bodhi.fwsc

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Parts keep their own licences: see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners, and Delay Lama is AudioNerdz's. bodhi is not affiliated with or
endorsed by either of them.
