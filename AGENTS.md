This is a Blood package (`package.blood` + `.blood` files).
Run `blood guide` for syntax/laws, `blood guide std` for typed stdlib signatures, and `blood guide list` for all topics.
Run `blood check` and `blood test` after edits (both auto-sync disk).
The app has to answer at once: `app/speed_tests.blood` holds limits for hovering, page changes, playing and searching. Never raise a limit to make a change fit.
Release only when the user asks: put what changed under `## [Unreleased]` in `CHANGELOG.md`, commit, and run `script/release.sh <version>`. The merge, tag, builds, GitHub release and Homebrew update then happen on GitHub; never tag or publish by hand.
