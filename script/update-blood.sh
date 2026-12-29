#!/usr/bin/env bash
# Moves OwnPlayer to another version of Blood: script/update-blood.sh 0.0.26
# Changes the pin in package.blood, the version CONTRIBUTING.md names, and package.lock, and lets
# Blood rename what the new version calls something else. Needs that version of Blood on the PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
new=${1:?which version of Blood?}
[[ $new =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "not a version: $new" >&2; exit 1; }
old=$(sed -n 's/^ *toolchain: "\(.*\)"/\1/p' package.blood)
[[ $old =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "no pinned version in package.blood" >&2; exit 1; }

sed -i.bak "s/^\( *toolchain: \"\)$old\"/\1$new\"/" package.blood
sed -i.bak "s/(${old//./\\.})/($new)/; s/--version ${old//./\\.}\$/--version $new/" CONTRIBUTING.md
rm -f package.blood.bak CONTRIBUTING.md.bak

# Blood's own packages are locked to the tag of the pinned version.
blood pkg lock
# Its own migrations. They leave notes on what they can't change; `blood check` has the last word.
blood rewrite --from "$old" --to "$new" --apply --allow-dirty
blood pkg lock
