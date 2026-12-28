#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# ./build.sh [--release X.Y] [--rfm1]: the FM-1 build (Linux x86-64; JIELI_TOOLCHAIN and AC79_SDK set)
set -euo pipefail
cd "$(dirname "$0")"
exec python3 base/tools/build.py app "$@"
