# MonkSynth's DSP on the FM-1

The files here are MonkSynth's `dsp/` (MIT, Copyright (c) 2026 Jonathan Taylor, `LICENSE` beside them), taken from
<https://github.com/JonET/monksynth> at commit `114fab1b66df22ad95faadb2abd7477a43d5754b` (2026-10-16), with the
changes below. Each change is marked `FM-1 port` in the code. The tests in `tests/` are upstream's `cpp/tests/`, with
the changes they need noted the same way.

## Why

The FM-1 has 336 KB of pool RAM for large buffers, a single-precision FPU, and no libm or heap. Upstream sizes its
buffers for 192 kHz with 10 unison voices, and its delay line for 2 s at 48 kHz: over 2 MB in all.

## What changed

| | Upstream | Here |
| --- | --- | --- |
| Sample rates | 1 kHz to 768 kHz | 8 kHz to 48 kHz (others fall back to 44.1 kHz) |
| Grain tables (sine, formant splines, window, decay, aspiration) | a copy in each voice | one shared set, `monk_tables` (~42 KB), placed by `MONK_BIG` |
| Overlap buffer | 10240 floats, `%` to wrap | 2048 floats (a 512-sample block plus a 960-sample grain fits), a mask |
| Unison voices | 10 | 4 (`MONK_MAX_UNISON`). Vibrato phases are staggered as for 10, so voices 1-4 sound as before |
| Delay lines | 2 x 96000 floats | 2 x 32768 16-bit samples (`MONK_DELAY_SCALE` = 16 to full scale), saturating. The longest tap at 44.1 kHz (~0.8 s) is held at ~0.74 s: the top ~7% of the rate knob. (bodhi 0.1 had 36864, which fit it) |
| Scratch buffers | 4 x 8192 floats | 1 x 512 floats. The voices add into it, and the delay writes the output |
| Allocation | `monk_synth_new` (calloc) | `monk_synth_init` on the caller's memory. `monk_synth_new` remains unless `MONK_NO_MALLOC` |
| Maths | libm | `monk_math.h`: fm1-base's `fastmath.h` with `MONK_FASTMATH`, libm without it |
| `grain_period` | `powf` every sample | worked out only when its quantised table index changes |
| Vibrato rate | `powf` every sample | worked out in the setter |
| `compute_grain` | divisions every sample | one multiply per formant per sample, the same table indices up to rounding |
| When a grain is built | at every trigger (500+ times a second a voice at high notes) | only when what it is built from (vowel, head, breath) changed since the last one. The output is bit for bit the same. Rebuilding every time overran the FM-1's audio deadline from about C#6 with 4 voices (crackles; worse higher) |
| `monk_voice_process` | overwrites its output | adds to it (callers clear it first) |
| The drone (bodhi 0.2) | none | `MONK_DRONE_VOICES` (2) more voices with their own vowel, level and slow envelope, and the played voice's head, breath and vibrato: `monk_synth_set_drone`, `_drone_vowel`, `_drone_level`. They are mixed in before the echo |
| Pitch compensation (louder low notes) | applied after the echo, to the echoes as well | applied before it, to the played voices and to the drone each with its own pitch. CC7 and level stay after the echo. The echoes now keep the loudness they were sung with |

## How close it is

A fixed phrase was rendered at 44.1 kHz through upstream and through this port: notes, a vowel sweep and the echo,
with 1 and 4 voices. bodhi 0.1's port matched upstream to about 71 dB SNR (72 dB without the echo); from 0.2 the
echoes differ by design (the pitch compensation before the echo, its shorter longest time). The difference is the
grain's table indices rounding the other way now and then. Upstream's unit tests pass against the port with libm
and with fastmath (`tests/run.sh`).
