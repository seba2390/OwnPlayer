# Contributing to OwnPlayer

Thanks for helping! Bug reports, ideas and pull requests are all welcome. Open an issue first for
anything large, so we can agree on the approach.

## Setup

Install the version of [Blood](https://github.com/anomalyco/blood) that `package.blood` pins
(0.0.28):

```bash
curl -fsSL https://blood-lang.org/install.sh | sh -s -- --version 0.0.28
```

- **macOS 15 or later, Apple silicon:** Xcode command line tools 16.3 or later.
- **Linux (x86-64):** Clang 19 or later, a Vulkan driver,
  [wgpu-native v29](https://github.com/gfx-rs/wgpu-native/releases) in `/usr/local`, and the
  development packages for Wayland, XCB, xkbcommon, FreeType, HarfBuzz and Fontconfig.
  [The CI setup](.github/actions/setup/action.yml) has the exact commands for Ubuntu 24.04.

Then:

```bash
blood pkg fetch                       # once
blood build --release -o ownplayer
./ownplayer
```

## Before you open a pull request

CI runs `./check.sh` on macOS and Linux: the type check, the linter and the tests. Please run it
first. Add or update tests for logic changes, and add user-visible changes to
[CHANGELOG.md](CHANGELOG.md).

`package/crash_test.sh` crashes a built OwnPlayer in several ways and checks the reports; CI runs it
too. To see the card yourself, start OwnPlayer with `OWNPLAYER_CRASH_TEST` set to `trap`, `abort` or
`freeze`, and then again without it.

Everything that isn't native Blood stays behind a small service with one adapter, so that it can be
replaced; see [docs/COMPONENTS.md](docs/COMPONENTS.md).

## Where things are

| Folder | Holds | May use |
|---|---|---|
| `core/` | Library, decoding, queue, transport, storage, workers, and the services adapters implement. No window. | The standard library, and the services it declares |
| `core/formats/` | Reading tags, finding the samples in WAV and AIFF, and playing FLAC from any place (`flac_stream`) | `core/track.blood`, `core/tape.blood` and Blood's `flac` package |
| `core/sound/` | What a song sounds like: cutting stretches out of it (`clips`), the neural network (`onnx`, `clmr`), the larger model that can be downloaded (`mel`, `finer`), the stored results (`features`) and the workers (`listen`) | `core/`, its services, ONNX Runtime through `native/listener.c` |
| `core/imports/` | Playlists from other services: reading their files (`sheet`), finding their songs in the library (`match`), the songs that aren't there (`missing`) and watching the Downloads folder (`arrivals`) | `core/`, Blood's `csv` and `xml` packages |
| `core/timing/` | Timing lyrics by listening: the model's service (`listener`), finding the words in what it hears (`path`, `timing`), its download, what is kept (`store`) and the worker | `core/`, ONNX Runtime through `native/listener.c`, Core ML through `native/neural.m` |
| `core/online/` | One file for each source, the order they are asked in (`gather`, `lyrics_sources`, `albums`), what is kept (`store`), an artist's releases each once and with their first year (`discography`), the short biography (`digest`), the years things first came out (`first`), what files have wrong (`fixes`), new and coming releases (`news`), which of several namesakes is meant (`ids`), and the two workers (`worker`), which look up albums, artists and lyrics side by side. `web` spaces out the requests and is the only door to the network | `core/`, Blood's `http` package |
| `core/updates/` | Looking for a newer OwnPlayer on GitHub (`release`), its changelog in parts (`notes`), putting it in the place of this one (`install`), and the worker. `OWNPLAYER_PRETEND_VERSION=0.5.0` makes the app take itself for an older one, to see the card | `core/`, `core/online/web.blood` |
| `core/map/` | Which songs are alike (`graph`), their groups (`communities`), where they go (`layout`) and the view onto them (`camera`) | The standard library |
| `app/map/` | The sound map's page and Similar songs | `core/`, `ui`, the rest of `app/` |
| `app/settings/` | The settings: what can be chosen and how it is kept (`prefs`), and one file for each tab | `core/`, `ui`, the rest of `app/` |
| `app/` | The window: state (`state`), what actions do (`update`), and one file for each part that is drawn | `core/`, `ui` |
| `adapters/` | Everything that isn't native Blood, one file each | The service it implements |
| `native/`, `vendor/` | The C behind `adapters/miniaudio.blood` and `adapters/onnx_runtime.blood`. `neural_parts.c` rewrites the lyrics model for Core ML, and `neural.m` runs it. | |
| `package/` | Icons and the scripts that make the Mac app and the Linux packages | |
| `measure.blood` | `--measure` | All of it |
| `options.blood` | The command line | The standard library |
| `main.blood` | The choice of adapters, the workers and the window's loop | All of it |

Tests sit beside the code they test, in `*_tests.blood`.

A song is opened in a worker, and then read and decoded from disk as it plays; `core/tape.blood` is what the player reads from. Unpacking MP3s and drawing the waveform happen in that worker too, and scanning has a worker of its own, so neither holds up the window or the other. How loud each song is (`core/loudness.blood`) is measured in one more worker, once the scan and the waveforms are done; `app/evenness.blood` decides the level each song is played at. The window's thread owns the database and keeps the sound card fed.

The sound map starts when its page is first opened, and has more workers of its own: up to eight listen to a song each, leaving two processors free, and one arranges the map. To change its look, see the constants and colours in `app/map/canvas.blood`; everything else comes from the theme.

[docs/COMPONENTS.md](docs/COMPONENTS.md) lists the parts that are not native Blood yet, and the limits.

## Languages

English and Danish. It speaks the computer's language when it knows it, and Settings can choose another; the change shows at once. In the code every text is written in English and asked for with `tr`, or with `put` and `count` when values or numbers go in it (`core/words.blood`). To add a language, copy `core/words/danish.blood`, translate its right side, and name it in the four functions at the top of `core/words.blood`. A test fails for every text that a language lacks, and for every text in the window that isn't asked for this way.

## Packages and releases

`package/mac.sh` makes `OwnPlayer.app` and a zip on an Apple silicon Mac, and `package/linux.sh`
makes a `.deb` and a `.tar.gz` on x86-64 Linux, all in `dist/`.

For maintainers: describe the changes under `## [Unreleased]` in `CHANGELOG.md`, commit, and run
`script/release.sh 0.8.0` on the branch with the changes (`--dry-run` only checks). It sets the
version, dates the changelog section, opens a pull request into `main` and turns on auto-merge.
GitHub does the rest: `tag-release.yml` tags the merge, and `release.yml` builds and checks the
packages, publishes the release and updates the Homebrew cask, which is edited in
`package/homebrew/ownplayer.rb`. If GitHub misses the merge, run Tag release by hand on `main`.

- **Settings.** `script/github-settings.sh` turns on auto-merge and the checks that `main` requires.
- **Retries.** A job that never got a machine is run again by `retry.yml`, up to 10 attempts in all,
  for CI and for releases. A job that ran and failed is left alone.
- **Build cache.** CI saves Blood's object files and the packages on `main`, and every CI run and
  release restores them. GitHub deletes caches that nobody used for a week, so CI also runs weekly.
- **Size.** `size.yml` fails a pull request with more than 10,000 new lines, unless it has the label
  `large change accepted`.

Every Sunday `blood-update.yml` looks for a newer Blood, and opens a pull request that moves to it.
To do the same by hand, install that version and run `script/update-blood.sh <version>`.
