# Changelog

All notable changes to OwnPlayer are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.2.0] - 2026-12-28

### Added

- Time every word on this computer: OwnPlayer can listen to your songs and find when each word of
  the lyrics is sung. It is off until you turn it on in Settings, under Online, and then downloads
  a speech model once, about 300 MB. Nothing leaves your computer.
- Two more lyrics sources, Unison and AMLL TTML DB. Each lyrics source has a switch of its own.
- Artist pages list a band's members.
- The word being sung fills in as it is sung, where the lyrics have a time for every word.
- Equalizer profiles of your own, to name, save and delete.
- Pointing at a song in the sound map brings it and its connections into focus and blurs the rest.
- Misspelled names and reissue years are corrected in the app. Your files are not changed, each
  correction has an Undo, and Settings, under Online, turns it off.
- A device button beside the volume chooses where music plays. Music pauses when headphones
  disconnect.
- A scrollbar in every list and page that scrolls.

### Changed

- The equalizer opens in a small window over the player instead of in Settings.
- Double-clicking a song beside the sound map plays it.
- Pointing at songs and menu items responds at once, and the waveform shows together with the
  song's title.
- Look-ups run side by side, take much less time and no longer wait for sites that don't answer.
- Scanning and look-ups show in one card at the top, with Skip and Stop.
- Songs show the year they first came out, not a reissue's.

### Fixed

- Long lines of lyrics no longer overlap in the full-screen player.

### Known limits

- When MusicBrainz stops answering, some years are looked up the next time OwnPlayer starts.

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
