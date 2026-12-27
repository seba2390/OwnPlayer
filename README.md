<p align="center">
  <img src="package/icon.png" width="128" alt="OwnPlayer logo">
</p>

<h1 align="center">OwnPlayer</h1>

<p align="center">
  A native player for the music you own, written in
  <a href="https://github.com/anomalyco/blood">Blood</a>.
</p>

<p align="center">
  <a href="https://github.com/seba2390/OwnPlayer/actions/workflows/ci.yml"><img src="https://github.com/seba2390/OwnPlayer/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/seba2390/OwnPlayer/releases"><img src="https://img.shields.io/github/v/release/seba2390/OwnPlayer" alt="Release"></a>
  <a href="#license"><img src="https://img.shields.io/badge/license-MIT%20OR%20Apache--2.0-blue" alt="License"></a>
</p>



Point OwnPlayer at your music folders. It scans them, fills in covers, lyrics and artist
biographies, and plays. There is no account, and your files are never changed.

- **Your formats.** FLAC, WAV and AIFF are decoded in Blood; MP3, M4A/AAC, Ogg and WMA through
  ffmpeg.
- **Sound map.** See which songs sound alike, worked out on your computer by a small neural network.
- **Playlists**, including smart ones that fill themselves by rules.
- **Equalizer** with ten bands, presets and your own settings.
- **Full-screen player** with lyrics and visualizers.
- **Ten themes**, light and dark.



## Install

- **macOS 15 or later (Apple silicon)** with [Homebrew](https://brew.sh):

  ```bash
  brew install --cask seba2390/tap/ownplayer
  ```

- **Ubuntu 24.04, Debian 13 or later (x86-64):** download the `.deb` from
  [Releases](https://github.com/seba2390/OwnPlayer/releases) and run
  `sudo apt install ./ownplayer_*_amd64.deb`.
- **Other Linux (x86-64, glibc 2.38 or later):** unpack the `.tar.gz` from Releases and run
  `bin/ownplayer`. It needs a Vulkan driver, and ffmpeg for MP3, M4A, Ogg and WMA.

Windows is planned. To build it yourself, see [CONTRIBUTING.md](CONTRIBUTING.md#setup).

## Privacy

To find covers, lyrics and biographies, OwnPlayer sends the names of artists, albums and songs, and
a song's length, to public services such as MusicBrainz, Wikipedia and LRCLIB. Each kind of lookup
has a switch in Settings → Library. [All the sources](docs/COMPONENTS.md#online-sources).

## Contributing

Issues and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md). Please report
security issues privately ([SECURITY.md](SECURITY.md)).

OwnPlayer is young, and so is Blood, which is early pre-alpha. Expect rough edges.

## License

Licensed under either of [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your option. Unless
you state otherwise, any contribution you submit is dual-licensed the same way. What OwnPlayer
includes from others is listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
