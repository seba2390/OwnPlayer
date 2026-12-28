# Changelog

All notable changes to OwnPlayer are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.1.0] - 2026-12-28

The first public release, for macOS (Apple silicon) and Linux (x86-64).

### Added

- Library: scanning, search, browsing by artist, album, genre and year, favorites, and playlists,
  including smart ones that fill themselves by rules.
- Playback of FLAC, WAV and AIFF, and of MP3, M4A/AAC, Ogg and WMA through ffmpeg.
- Equalizer with ten bands, presets and your own settings.
- Covers, lyrics and artist biographies, found online or in your files.
- Sound map: which of your songs sound alike.
- Full-screen player with lyrics and three visualizers.
- Ten themes, which can follow the computer's light and dark mode.
- English and Danish.

### Known limits

- Some songs' lyrics are timed wrong at their source. **Earlier** and **Later** in the full-screen
  player move them.
- The macOS app is not notarized yet. Installing with Homebrew takes care of that.
