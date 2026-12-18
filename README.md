# HELIX

A free Max for Live audio effect by Transistor Labs: an emulation of the Lexicon Vortex audio
morphing processor running the unit's own firmware (version 1.1), on
[Lemus](https://github.com/lemus-dev/lemus)'s `lx-fx-v` emulation. Not affiliated with Lexicon.

The firmware ROM is not included: the device asks for `vortex_u5_v1.1.bin` (64 KB, SHA1
`c50543fbb67fc8406072f448a7a6b601ea63aa01`) once and keeps it in the user's application data folder
(`~/Library/Application Support/Transistor Labs/HELIX`, or `%APPDATA%\Transistor Labs\HELIX`).

## Layout

- `engine/`: the unit driven as a person at its panel would (knobs, buttons, the display read off the
  segments), its state for the Live set, the preset library. No Max.
- `source/helix~/`: the Max external.
- `device/helix_panel.js`: the panel (jsui), for the device and the detached window.
- `tools/make_device.py` writes `device/HELIX.amxd`; `tools/make_docs.py` the PDFs in `docs/`;
  `tools/preview.js` draws the panel without Max.
- `third_party/lemus/vortex/core/`: Lemus's Vortex core, from commit 60d0c5c of lemus-dev/lemus, with one function made portable to Microsoft's compiler (marked HELIX).

## Build

Tests: `cmake -S . -B build-tests -DHELIX_TESTS=ON && cmake --build build-tests && ./build-tests/engine_test [ROM folder]`,
and `node tests/panel_test.js`. The external: `git submodule update --init`, then
`cmake -S . -B build && cmake --build build --config Release`. Releases are built by the `Build`
workflow, started by hand with a tag.

## Licence

GNU Affero General Public License, version 3 (`LICENSE`). Lemus is AGPL-3.0; its ADSP-21xx core is a
port of MAME's (BSD-3-Clause, Aaron Giles).
