# GAME SFX

<img src="docs/play.png" width="180" alt="Playing a sound"> <img src="docs/editor.png" width="180" alt="The editor"> <img src="docs/card.png" width="180" alt="Drawing the wave"> <img src="docs/sequencer.png" width="180" alt="The sequencer">

Sound effects for video games on the M-VAVE FM-1, and a studio with a wave editor on the PC. Both run the same sound engine.

- `dist/studio.html`: the studio. Open it in Chrome or Edge; it needs no install and no internet.
- `dist/fm1.html`: the interactive FM-1 guide. The firmware on a virtual FM-1, every control labelled with what it does at that
  moment, and walkthroughs. Double-click it; it needs no install and no internet.
- `dist/cheatsheet.pdf` (and `.html`): the controls and every sound, two landscape pages to print.
- `dist/emu/`: the same firmware on fm1-base's plain emulator page. It needs a local web server: `python -m http.server 8377 --bind 127.0.0.1 --directory game-sfx/dist`, then <http://localhost:8377/emu/>.

## Studio

**Design**: pick a kind (32, in Arcade, Cyberpunk, Spells and Fantasy) or a factory sound (304). Mutate it, or change any of 36
settings on each of its three layers. A layer whose source is DRAWN WAVE plays the cycle you draw. "Save WAV" writes one file or a
ZIP of variations (44.1 kHz, 16-bit). "My sounds" live in the browser: back the library up to a file.

**Wave editor**: stack clips on a timeline (designed sounds, WAVs, recordings of the FM-1 over USB), move them, cut, fade, reverse,
repitch, crush, and save the mix.

## On the FM-1

| Where | Controls |
| --- | --- |
| Play | PRESETS or OCT: bank. White keys: a sound each; black: a bigger one. EDIT: change the sound just played |
| Editor | SELECT: page. KNOB 1-4: its settings. PRESETS: layer. ALGORITHM: source. FX: new sound. SEL / GLO: its kind / group. LFO: mutate. OCT- / OCT+: undo / redo. REC: layer on / off. SAVE twice, or SAVE and a white key: keep it (32 user slots) |
| Draw the wave (ENV) | SELECT: point. KNOB 1 height, 2 smooth / fold, 3 shape, 4 slide |
| SEQ | An 8-track, 16-step sequencer |

HOME shows the bank's key map, then the controls.

## Status

`dist/install.html` installs it from Chrome or Edge over USB MIDI (fm1-base's web installer with the package inside).
`dist/firmware/game-sfx.fwsc` is the FM-1 build; `dist/firmware/INSTALL.md` says how to back up, install and go back. It is made with
JieLi's compiler (`jieli-linux-toolchains-20260730.1`) and passes fm1-base's build checks: 306,344 B of code, 74,768 of 98,304 B
of RAM. The test build (FM-1_47800) runs on a real FM-1; its processor use there is not measured.

## Build and test

`FM1_BASE` names an [fm1-base](https://github.com/charlesvestal/fm1-base) checkout with its submodules, `ZIG` the Zig compiler,
`BUILD_DIR` a short path. `python tools/build.py` makes `dist/`; `tools/build.py install` makes `dist/install.html` from the package, `tools/build.py cheat` the cheat sheet. Tests: `node tests/sounds.mjs`, `tests/device.mjs`, `tests/guide.mjs`,
`tests/link.mjs`, `tests/install.mjs` (arguments at the top of each). On Windows fm1-base's `tools/gen_font.py` needs FriBiDi for Pillow.

The FM-1 build runs on Linux x86-64: `git submodule update --init --recursive`, then `./build.sh`, with `JIELI_TOOLCHAIN` and `AC79_SDK` set to what fm1-base's
`tools/setup_toolchain.sh` fetches, Pillow 13.0.0 and `libfribidi0`.

A tag `vX.Y` makes GitHub build, test, sign and publish that release (`.github/workflows/release.yml`). `fmhub.json` is GAME SFX's card on
[The Firmware Hub](https://thefirmwarehub.com/).

## Credits

Built on [BIG SCREEN SFX](https://github.com/pfkellogg/fm1-sfx) by Patrick Kellogg (MIT: the engine, 14 of the banks, the
sequencer) and [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). MIT licence; `THIRD-PARTY.md` lists every part.
