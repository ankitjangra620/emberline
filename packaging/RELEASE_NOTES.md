First test release of Emberline: compare your mix with reference songs at matched loudness.

**macOS only** (Apple Silicon and Intel). This is an early version; it has had little testing in real music software.

## Install
Download the `.pkg`. It installs:
- the VST3 plugin in `/Library/Audio/Plug-Ins/VST3`
- the Emberline app in `/Applications`

The files are not signed with an Apple Developer ID, so macOS blocks them at first. Try to open the installer, then go to **System Settings > Privacy & Security** and choose **Open Anyway**.

Only install it if you trust the source. `SHA256SUMS.txt` lets you check the download.

## Use
Put Emberline last on your master channel, load a song, play your mix for 10 seconds, press Match, then switch between My Mix and Reference. GarageBand cannot load VST3 plugins.

## Licence
GNU AGPLv3. The source for this release is in this repository at the release tag (with submodules).
