#!/bin/sh
# SPDX-License-Identifier: MIT
# MonkSynth's DSP unit tests (from upstream cpp/tests/, adapted for the FM-1 port), built for this computer twice:
# with libm and with fm1-base's fastmath.h (MONK_FASTMATH, as the firmware is built).
#   app/dsp/monk/tests/run.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
dsp="$here/.."
base="$here/../../../../base"
out="${TMPDIR:-/tmp}/bodhi-monk-tests.$$"
mkdir -p "$out"
trap 'rm -rf "$out"' EXIT
for math in libm fastmath; do
    flags=""
    [ "$math" = fastmath ] && flags="-DMONK_FASTMATH -I$base/include"
    for t in voice synth delay; do
        ${CC:-cc} -std=gnu11 -O1 -ffp-contract=off -Wall -Wno-unused-function -I"$dsp" $flags \
            "$here/test_$t.c" "$dsp"/voice.c "$dsp"/synth.c "$dsp"/delay.c -lm -o "$out/test_$t"
        printf '%-9s ' "$math"
        "$out/test_$t"
    done
done
