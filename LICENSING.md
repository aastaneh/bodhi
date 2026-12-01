# bodhi licensing

bodhi as a whole is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text
in `LICENSE`). If you distribute it, or firmware made from it, you must also give your recipients its complete
corresponding source under the same licence. That includes the submodules and the vendored DSP below.

| What | Licence | Where |
| --- | --- | --- |
| bodhi's own code: `app/` (except below), `build.sh`, `tests/` | GPL-3.0-only | `LICENSE` |
| MonkSynth's DSP, adapted for the FM-1: `app/dsp/monk/` (the `.c` and `.h` files, `tests/`, `monk_math.h`) | MIT, Copyright (c) 2026 Jonathan Taylor (the port's changes also MIT) | `app/dsp/monk/LICENSE`, `LICENSES/MIT-MonkSynth.txt` |
| fm1-base: `base/` (a git submodule) | MPL-2.0, per file | `base/LICENSE`, `LICENSES/MPL-2.0.txt` |
| felucca-bsp: `base/bsp/` (fm1-base's submodule) | MPL-2.0, per file | `base/bsp/LICENSE` |
| `app/app.c`, `app/app.h`: started from fm1-base's template (MPL-2.0, Copyright (C) 2026 Charles Vestal) and mostly rewritten | GPL-3.0-only for bodhi's code. The parts that came from the template (the message, text and screen-reader helpers, the key and button loops) remain available under MPL-2.0 too, as MPL-2.0 section 3.3 requires | `LICENSES/MPL-2.0.txt` |
| Three JieLi AC79 SDK files that go into every package (`uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`) | Apache-2.0 | `LICENSES/Apache-2.0.txt` |

MPL-2.0 files may be part of a GPL work (they carry no "Incompatible With Secondary Licenses" notice). They stay
MPL-2.0 file by file: changes to them are published under MPL-2.0.
