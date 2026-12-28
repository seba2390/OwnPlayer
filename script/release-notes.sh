#!/usr/bin/env bash
# Prints the GitHub release notes for a version: how to install it, then its section of
# CHANGELOG.md. Usage: script/release-notes.sh 0.1.0
set -euo pipefail
version="${1:?usage: script/release-notes.sh <version>}"
cd "$(dirname "$0")/.."
changes="$(awk -v heading="## [$version]" '
  index($0, heading) == 1 { on = 1; next }
  on && /^## / { exit }
  on' CHANGELOG.md)"
[[ -n "${changes//[[:space:]]/}" ]] || { echo "CHANGELOG.md has no section for $version" >&2; exit 1; }
cat <<NOTES
## Install

- **macOS 15 or later (Apple silicon):** \`brew install --cask seba2390/tap/ownplayer\`. The zip works too, but it isn't notarized yet, so allow its first launch with \`xattr -dr com.apple.quarantine /Applications/OwnPlayer.app\`.
- **Ubuntu 24.04, Debian 13 or later (x86-64):** download the \`.deb\` and run \`sudo apt install ./ownplayer_${version}_amd64.deb\`
- **Other Linux (x86-64, glibc 2.38 or later):** unpack the \`.tar.gz\` and run \`OwnPlayer-$version/bin/ownplayer\`. MP3, M4A, Ogg and WMA files need ffmpeg.

## What's new in $version
$changes
NOTES
