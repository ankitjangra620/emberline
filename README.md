# Emberline

A VST3 audio plugin (and standalone app): JUCE and C++ for the sound, React for the window.
Based on the [Pamplejuce](https://github.com/sudara/pamplejuce) template (MIT, see LICENSE-Pamplejuce).

Emberline switches between your mix and a reference song at matched loudness. Put it last on your
master channel, load a song, play your mix for 10 seconds, press Match and flip between the two.

- Four song slots (WAV, AIFF, FLAC), each with its own loop
- Loudness matching by ITU-R BS.1770, with boosts kept below -1 dBFS, and a Lock
- Stereo, mono, mid and side listening; a free loop, or follow the project with a nudge
- Your mix is untouched when you hear it in Stereo, and offline exports contain only your mix

See [the design draft](docs/reference-plugin-design.md) for how it is put together.
The code is in `source/reference/` and `ui/src/reference/`.

## Download (macOS)

Get the installer (`.pkg`) from the [latest release](../../releases/latest). It installs the VST3
plugin and the standalone app. See the release notes for how to open an unsigned download.

## Build

Needs CMake 3.25+, Ninja, a C++23 compiler and Node 18+.

```bash
git submodule update --init --recursive
cmake --workflow --preset debug     # configure, build and test
```

To make the release files (universal, unsigned):

```bash
cmake --preset release && cmake --build --preset release
packaging/make_release.sh
```

The build also installs the plugin for your DAW (macOS: `~/Library/Audio/Plug-Ins/VST3`).
Rescan plugins in the DAW if it does not appear.

## Run it without music software

```bash
open Builds/Emberline_artefacts/Debug/Standalone/Emberline.app
```

The app takes your mix from an audio input, chosen under **Options**. The input starts muted to
prevent feedback. To compare a mix playing on the same Mac, route it in with a loopback device.

## Work on the UI

```bash
cd ui && npm run dev                # http://localhost:5173, with a demo song
```

A Debug build loads that dev server instead of its built-in page when the DAW is started with
`PLUGIN_UI_URL=http://localhost:5173`.

## Before releasing

- Set your company name, bundle ID and the two four-character plugin codes in `CMakeLists.txt`.
  Do not change the codes after release: DAW projects store them.
- Only macOS has been built so far. A GitHub workflow builds and checks it.
- To release: update `VERSION` and `packaging/RELEASE_NOTES.md`, then push a tag such as `v0.0.1`.

## Licence

Emberline is free software under the [GNU AGPLv3](LICENSE). It is built with
[JUCE](https://juce.com), used under the AGPLv3.
