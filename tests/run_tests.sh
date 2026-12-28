#!/bin/sh
# SPDX-License-Identifier: MIT
# sh tests/run_tests.sh: the release's tests, on the package in app/build/ (./build.sh) and the browser builds made here
set -eu
cd "$(dirname "$0")/.."
export FM1_BASE="$PWD/base" ZIG="${ZIG:-$PWD/base/.toolchain/zig/zig}" BUILD_DIR="$PWD/build/web"
mkdir -p dist/firmware build/shots build/link
cp app/build/game-sfx.fwsc dist/firmware/game-sfx.fwsc
python3 tools/build.py studio emu
python3 tools/build.py install
node tests/sounds.mjs build/web/studio/studio.wasm
node tests/device.mjs dist/emu/app.wasm build/shots
node tests/guide.mjs dist/emu/app.wasm
node tests/link.mjs build/web/studio/studio.wasm dist/emu/app.wasm dist/studio.html build/link
node tests/install.mjs
