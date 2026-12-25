#!/usr/bin/env bash
# Makes the macOS release files from a finished Release build.
#
#   cmake --preset release
#   cmake --build --preset release
#   packaging/make_release.sh
#
# It writes to release/ : an installer (.pkg) with the VST3 and the app, a zip of each, and
# their checksums. The files are NOT signed with an Apple Developer ID or notarized, so macOS
# warns before opening them.
#
# Names are read from CMakeLists.txt and the version from the VERSION file.

set -euo pipefail

cd "$(dirname "$0")/.."

BUILD_DIR="${1:-Builds-release}"

cmake_value() { sed -n "s/^set($1 \"\(.*\)\")/\1/p" CMakeLists.txt | head -1; }

PROJECT_NAME="$(cmake_value PROJECT_NAME)"
PRODUCT_NAME="$(cmake_value PRODUCT_NAME)"
BUNDLE_ID="$(cmake_value BUNDLE_ID)"
VERSION="$(tr -d '[:space:]' < VERSION)"

ARTEFACTS="$BUILD_DIR/${PROJECT_NAME}_artefacts/Release"
VST3="$ARTEFACTS/VST3/$PRODUCT_NAME.vst3"
APP="$ARTEFACTS/Standalone/$PRODUCT_NAME.app"
NAME="${PROJECT_NAME}-${VERSION}-macOS"
OUT="release"

for bundle in "$VST3" "$APP"; do
    if [ ! -e "$bundle" ]; then
        echo "Missing: $bundle" >&2
        echo "Build the Release version first:  cmake --preset release && cmake --build --preset release" >&2
        exit 1
    fi
done

rm -rf "$OUT"
mkdir -p "$OUT"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

# Work on copies, laid out as they will be installed.
mkdir -p "$STAGE/root/Library/Audio/Plug-Ins/VST3" "$STAGE/root/Applications"
ditto "$VST3" "$STAGE/root/Library/Audio/Plug-Ins/VST3/$PRODUCT_NAME.vst3"
ditto "$APP" "$STAGE/root/Applications/$PRODUCT_NAME.app"

# An ad-hoc signature over the whole bundle: without it macOS may call a download "damaged".
for bundle in "$STAGE/root/Library/Audio/Plug-Ins/VST3/$PRODUCT_NAME.vst3" "$STAGE/root/Applications/$PRODUCT_NAME.app"; do
    codesign --force --deep --sign - "$bundle"
    codesign --verify --deep --strict "$bundle"
    echo "$(basename "$bundle"): $(lipo -archs "$bundle/Contents/MacOS/$PRODUCT_NAME")"
done

# ditto keeps the bundle structure intact (plain zip can break bundles).
ditto -c -k --keepParent "$STAGE/root/Library/Audio/Plug-Ins/VST3/$PRODUCT_NAME.vst3" "$OUT/$NAME-VST3.zip"
ditto -c -k --keepParent "$STAGE/root/Applications/$PRODUCT_NAME.app" "$OUT/$NAME-App.zip"

# Stop the installer from "updating" a copy of the app found elsewhere on the disk.
pkgbuild --analyze --root "$STAGE/root" "$STAGE/components.plist" > /dev/null
for index in 0 1; do
    /usr/libexec/PlistBuddy -c "Set :$index:BundleIsRelocatable false" "$STAGE/components.plist" 2> /dev/null || true
done

pkgbuild --identifier "$BUNDLE_ID.pkg" --version "$VERSION" --root "$STAGE/root" \
         --component-plist "$STAGE/components.plist" --install-location "/" "$OUT/$NAME.pkg" > /dev/null

(cd "$OUT" && shasum -a 256 -- *.pkg *.zip > SHA256SUMS.txt)

ls -lh "$OUT"
