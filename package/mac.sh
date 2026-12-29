#!/bin/sh
# Builds dist/OwnPlayer.app and dist/OwnPlayer-VERSION-macos-arm64.zip on a Mac with Apple silicon.
# SIGN names a Developer ID certificate; without it the app is signed for this Mac only, and others
# have to allow it in System Settings.
set -eu
cd "$(dirname "$0")/.."
version=$(sed -n 's/^ *version: "\(.*\)"/\1/p' package.blood)
app=dist/OwnPlayer.app
rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
blood pkg fetch
# The names of the functions stay in it, so that a crash report says where it was.
blood build --release --symbols -o "$app/Contents/MacOS/ownplayer"
# Only the names: the rest of what is kept for debuggers is three times the program.
strip -S "$app/Contents/MacOS/ownplayer"
sed "s/@VERSION@/$version/" package/Info.plist > "$app/Contents/Info.plist"
cp package/OwnPlayer.icns assets/clmr-mtt-v1.onnx "$app/Contents/Resources/"
docs=$app/Contents/Resources/licenses
mkdir -p "$docs"
toolchain=$(dirname "$(command -v blood)")/../default
cp LICENSE-MIT LICENSE-APACHE THIRD-PARTY-NOTICES.md assets/CLMR-LICENSE.txt "$docs/"
cp vendor/onnxruntime/LICENSE "$docs/onnxruntime-LICENSE.txt"
tail -n 60 vendor/miniaudio/miniaudio.h > "$docs/miniaudio-LICENSE.txt"
for text in LICENSE THIRD-PARTY-NOTICES.md UNICODE-LICENSE.txt; do cp "$toolchain/$text" "$docs/blood-$text"; done
if [ -n "${SIGN:-}" ]; then
    codesign --force --options runtime --entitlements "$(dirname "$0")/mac.entitlements" --timestamp --sign "$SIGN" "$app"
else
    codesign --force --sign - "$app"
fi
ditto -c -k --keepParent "$app" "dist/OwnPlayer-$version-macos-arm64.zip"
echo "dist/OwnPlayer-$version-macos-arm64.zip"
