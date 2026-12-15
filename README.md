# bodhi

Custom firmware for the **M-VAVE FM-1** that turns it into a chanting monk. The voice is a port of
[MonkSynth](https://github.com/JonET/monksynth)'s DSP, an open-source formant-wave-function (FOF) take on AudioNerdz's
Delay Lama. The firmware is built on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp).

![bodhi singing over the drone, with MONASTARY's ritual page](app/docs/img/demo-poster.png)

https://github.com/user-attachments/assets/1b5fe98e-dc3b-408c-acce-bddd9bb90850

**Status: early development.** It runs on the FM-1 and passes its tests in the simulator.

**Install it from [The Firmware Hub](https://thefirmwarehub.com/#fw-bodhifm1)** in Chrome or Edge: connect the FM-1,
then press Install on bodhi's card.

- One voice, last note wins, with glide, and HOLD (SEL + PLAY). Key velocity and **key pressure**: pressure opens the
  vowel.
- **A drone** of monks behind him on the scale's root (alone, or with its fifth, fourth or octave), and **scale lock**:
  pentatonics, Japan's *in* and *yo*, ragas Bhairav, Malkauns, Yaman and Bhairavi, maqam Hijaz.
- **Ritual percussion**, synthesized: the *nga* drum, the *silnyen* cymbals and the *drilbu* bell, playing a
  monastery's gestures (cadences and accelerating rolls, not a grid), sparse under the chant. PLAY starts and stops the
  ceremony.
- Up to 4 unison monks with detune and head spread, vibrato, breath, an ADSR envelope, and the stereo echo.
- MonkSynth's six factory presets.
- MIDI in over USB and TRS (pitch bend moves the vowel, as in Delay Lama), and MIDI out over USB. USB audio.
- Works with the FM-1 screen reader.

How to play it: [app/docs/MANUAL.md](app/docs/MANUAL.md). How a release is tested on an FM-1, installing it and leaving it again:
[tests/HARDWARE.md](tests/HARDWARE.md).

## Layout

| Path | What |
| --- | --- |
| `app/` | the firmware: `app.c` (controls, screen, render), `app.h`, `fm1.toml` (build settings), tests, manual |
| `app/dsp/monk/` | MonkSynth's DSP (MIT), adapted to the FM-1's memory and maths: [PORTING.md](app/dsp/monk/PORTING.md) |
| `base/` | fm1-base, a git submodule (with felucca-bsp in `base/bsp/`) |
| `build.sh`, `tests/run_tests.sh` | build and test |
| `tools/splash.py` | draws the boot screen (बोधि, BODHI, the lotus) into `app/splash_img.h`: run it after changing it (Pillow with raqm, Noto Serif Devanagari) |

## Build

    git clone --recurse-submodules https://github.com/aastaneh/bodhi && cd bodhi
    base/tools/setup_toolchain.sh --only jieli,ac79-sdk   # JieLi's toolchain and SDK files, pinned, into base/.toolchain
    ./build.sh                       # app/build/bodhi.fwsc
    ./build.sh --host                # app/build/host/bodhi_host, the simulator (needs only cc and Pillow)
    tests/run_tests.sh               # the DSP's unit tests, the app in the simulator, the update path

On Linux x86-64 the JieLi toolchain runs natively. On macOS, fm1-base's build runs it in a container. The build
needs Python 3 with Pillow.

## Install on an FM-1

Back up your FM-1 first.

The easiest way is [The Firmware Hub](https://thefirmwarehub.com/#fw-bodhifm1): open it in Chrome or Edge, press
Connect FM-1, then Install on bodhi's card. Nothing to download.

Or install a release from the [releases page](https://github.com/aastaneh/bodhi/releases) from the command line,
with Python 3 and fm1-base's MIDI tools (`cd base && uv sync --frozen --group device`):

    base/.venv/bin/python base/tools/fm1_install.py --classic bodhi-X.Y.fwsc

Use `--classic`. fm1-base's faster install, which only sends the sectors that changed, stalls when bodhi is installed
over Felucca: the FM-1 stays in update mode. Running the same command with `--classic` finishes that update. The
same applies to fm1-base's web installer, so bodhi has no install page of its own yet.

If an install is cut off, the FM-1 waits in update mode: plug it in again and run the same command. With
m-bootloader, hold PLAY while switching on and choose MIDI MODE, or install with M-Flasher from DOWNLOAD MODE.
To go back, install another firmware from [The Firmware Hub](https://thefirmwarehub.com/), or M-VAVE's official
firmware with their updater.

### Saved data and other firmwares

bodhi keeps its settings in two 4 KiB flash sectors, at 0xDC000 and 0xFC000. It doesn't read projects, patterns or
samples that other firmwares saved, and it ignores whatever another firmware left in those two sectors, starting from
its defaults instead. Pressing SAVE in bodhi overwrites those two sectors, so another firmware's data stored there
is lost. Back up anything you want to keep before installing bodhi.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Parts keep their own licences: see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners, and Delay Lama is AudioNerdz's. bodhi is not affiliated with or
endorsed by either of them.
