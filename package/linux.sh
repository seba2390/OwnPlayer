#!/bin/sh
# Builds dist/ownplayer_VERSION_amd64.deb and dist/OwnPlayer-VERSION-linux-x86_64.tar.gz.
# wgpu-native comes along, because Linux systems don't have it. WGPU names its library file.
set -eu
cd "$(dirname "$0")/.."
version=$(sed -n 's/^ *version: "\(.*\)"/\1/p' package.blood)
wgpu=${WGPU:-/usr/local/lib/libwgpu_native.so}
tree=dist/deb
rm -rf "$tree"
mkdir -p "$tree/DEBIAN" "$tree/usr/bin" "$tree/usr/lib/ownplayer/assets" "$tree/usr/share/applications" "$tree/usr/share/icons/hicolor/512x512/apps"
blood pkg fetch
# The names of the functions stay in it, so that a crash report says where it was.
blood build --release --symbols -o "$tree/usr/lib/ownplayer/ownplayer"
# Only the names: the rest of what is kept for debuggers is three times the program.
strip --strip-debug "$tree/usr/lib/ownplayer/ownplayer"
cp "$wgpu" "$tree/usr/lib/ownplayer/libwgpu_native.so"
cp assets/*.onnx "$tree/usr/lib/ownplayer/assets/"
cp package/ownplayer.desktop "$tree/usr/share/applications/"
cp package/icon.png "$tree/usr/share/icons/hicolor/512x512/apps/ownplayer.png"
docs=$tree/usr/share/doc/ownplayer
mkdir -p "$docs"
toolchain=$(dirname "$(command -v blood)")/../default
cp LICENSE-MIT LICENSE-APACHE THIRD-PARTY-NOTICES.md assets/CLMR-LICENSE.txt "$docs/"
cp vendor/onnxruntime/LICENSE "$docs/onnxruntime-LICENSE.txt"
tail -n 60 vendor/miniaudio/miniaudio.h > "$docs/miniaudio-LICENSE.txt"
for text in LICENSE THIRD-PARTY-NOTICES.md UNICODE-LICENSE.txt; do cp "$toolchain/$text" "$docs/blood-$text"; done
cp package/licenses/wgpu-native.txt "$docs/"
cat > "$tree/usr/bin/ownplayer" <<'RUN'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")/../lib/ownplayer
LD_LIBRARY_PATH="$here${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" exec "$here/ownplayer" "$@"
RUN
chmod 755 "$tree/usr/bin/ownplayer" "$tree/usr/lib/ownplayer/ownplayer"
cat > "$tree/DEBIAN/control" <<CONTROL
Package: ownplayer
Version: $version
Architecture: amd64
Maintainer: OwnPlayer <noreply@users.noreply.github.com>
Section: sound
Priority: optional
Depends: libc6, libwayland-client0, libxkbcommon0, libxcb1, libxcb-randr0, libharfbuzz0b, libfontconfig1, libfreetype6, libstdc++6, libvulkan1
Recommends: ffmpeg, curl, bzip2, mesa-vulkan-drivers
Description: A player for the music you own
 Scans your folders, fills in covers, lyrics and biographies, and plays, with an
 equalizer, smart playlists and a map of which songs sound alike.
CONTROL
dpkg-deb --root-owner-group --build "$tree" "dist/ownplayer_${version}_amd64.deb"
tar -C "$tree" --transform "s,^usr,OwnPlayer-$version," -czf "dist/OwnPlayer-$version-linux-x86_64.tar.gz" usr
rm -rf "$tree"
ls -1 dist
