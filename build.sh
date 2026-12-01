#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 the bodhi authors
# Build bodhi with fm1-base (base/, a git submodule).
#   ./build.sh [--release X.Y] [--host | --web]
#   app/build/bodhi.fwsc        the firmware package (install: python3 base/tools/fm1_install.py app/build/bodhi.fwsc)
#   app/build/host/bodhi_host   with --host, the simulator (tests/run_tests.sh runs it)
# The toolchain: base/tools/setup_toolchain.sh --only jieli,ac79-sdk (pinned, into base/.toolchain), or set
#   JIELI_TOOLCHAIN  JieLi Linux toolchain
#   AC79_SDK         JieLi AC79 SDK checkout (the three files every package carries)
#   PYTHON           a Python with Pillow
set -e
cd "$(dirname "$0")"
PY="${PYTHON:-python3}"
[ -f base/tools/build.py ] || { echo "build.sh: no fm1-base in base/ (git submodule update --init --recursive)"; exit 1; }
"$PY" -c 'import PIL' 2>/dev/null || { echo "build.sh: $PY has no Pillow (pip3 install Pillow)"; exit 1; }
exec "$PY" base/tools/build.py app "$@"
