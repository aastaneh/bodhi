#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 the bodhi authors
# bodhi's tests: MonkSynth's DSP unit tests (with libm and with fastmath.h, as the firmware), the whole app in
# fm1-base's simulator (app/tests/basic.txt: keys, pressure, pages, presets, MIDI, saving, the screen reader;
# app/tests/scale.txt: scale lock and the drone; app/tests/ritual.txt: the percussion), and the
# update path against bodhi's package when one is built (./build.sh first). Screenshots and sound in app/build/host.
# fm1-base's own tests: base/tests/run_tests.sh.
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
PY="${PYTHON:-python3}"
B=app/build
OUT=$B/tests
FAIL=0
mkdir -p "$OUT"
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
run monk-dsp sh app/dsp/monk/tests/run.sh
run host-build sh build.sh --host
run host-basic $B/host/bodhi_host app/tests/basic.txt $B/host
run host-scale $B/host/bodhi_host app/tests/scale.txt $B/host
run host-ritual $B/host/bodhi_host app/tests/ritual.txt $B/host
if [ -f $B/bodhi.fwsc ]; then
    run ota-entry sh -c "$CC -w -o $OUT/ota_test base/tests/ota_test.c && $OUT/ota_test $B/bodhi.fwsc"
    run update-loader sh -c "head -c 100000 $B/bodhi.bin > $OUT/old_app.bin && \
        $PY base/tools/fm1pkg_make.py $OUT/old_app.bin $B/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -w -o $OUT/ldr_test base/tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc $B/bodhi.fwsc"
else
    echo "  skip update path (no $B/bodhi.fwsc: ./build.sh)"
fi
exit $FAIL
