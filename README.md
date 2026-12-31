<p align="center">
  <img src="package/icon.png" width="128" alt="OwnPlayer logo">
</p>

<h1 align="center">OwnPlayer</h1>

<p align="center">
  A native player for the music you own, written in
  <a href="https://github.com/anomalyco/blood">Blood</a>.
  <br>
  <a href="https://seba2390.github.io/OwnPlayer/"><b>Documentation</b></a>
</p>

<p align="center">
  <a href="https://github.com/seba2390/OwnPlayer/actions/workflows/ci.yml"><img src="https://github.com/seba2390/OwnPlayer/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/seba2390/OwnPlayer/releases"><img src="https://img.shields.io/github/v/release/seba2390/OwnPlayer" alt="Release"></a>
  <a href="https://seba2390.github.io/OwnPlayer/"><img src="https://img.shields.io/badge/docs-seba2390.github.io-1f6fd9" alt="Docs"></a>
  <a href="#license"><img src="https://img.shields.io/badge/license-MIT%20OR%20Apache--2.0-blue" alt="License"></a>
  <a href="https://bloodpkg.org/pkg/seba2390/ownplayer/"><img src="https://bloodpkg.org/badge/seba2390/ownplayer.svg" alt="BloodPkg"></a>
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/vinyl-albums.png">
  <img src="docs/screenshots/glacier-albums.png" alt="The albums page, with the playback bar below">
</picture>

Point OwnPlayer at your music folders. It scans them, fills in covers, lyrics and artist
biographies, and plays. There is no account, and your files are never changed. It uses about 100 MB
of memory while playing (measured on an M1 Pro), however long the song.

- **Your formats.** FLAC, WAV and AIFF are decoded in Blood; MP3, M4A/AAC, Ogg and WMA through
  ffmpeg.
- **Sound map.** See which songs sound alike, worked out on your computer by a small neural network.
- **Artist news** and **suggestions**: new releases by the artists in your library, and songs and
  artists you may like, worked out on your computer from what you play.
- **Playlists**, including smart ones that fill themselves by rules, and the ones you bring from
  Spotify, Apple Music or YouTube Music.
- **Equalizer** with ten bands, presets and your own profiles.
- **Full-screen player** with lyrics that follow the singing word by word, and visualizers. If you
  turn it on, a speech model on your computer times every word.
- **Ten themes** that can follow your computer's light and dark mode.
- **English and Danish.**
- **Agent Mode.** Let an AI assistant build playlists and play music for you, over MCP.

<table>
  <tr>
    <td width="33%" align="center" valign="top"><img src="docs/screenshots/vinyl-visualizer.png" alt="Full-screen player"><br><sub>Lyrics and visualizer</sub></td>
    <td width="33%" align="center" valign="top"><img src="docs/screenshots/glacier-map.png" alt="Sound map"><br><sub>Sound map</sub></td>
    <td width="33%" align="center" valign="top"><img src="docs/screenshots/glacier-themes.png" alt="Theme settings"><br><sub>Themes</sub></td>
  </tr>
</table>

<sub>The music and covers in the screenshots are made up.</sub>

## Install

- **macOS 15 or later (Apple silicon)** with [Homebrew](https://brew.sh):

  ```bash
  brew install --cask seba2390/tap/ownplayer
  ```

  <details>
  <summary>Without Homebrew</summary>

  Download the macOS zip from [Releases](https://github.com/seba2390/OwnPlayer/releases), unzip it
  and move `OwnPlayer.app` to Applications. The app isn't notarized by Apple yet, so macOS blocks
  its first launch. Allow it once with:

  ```bash
  xattr -dr com.apple.quarantine /Applications/OwnPlayer.app
  ```

  Songs in MP3, M4A, Ogg and WMA also need ffmpeg (`brew install ffmpeg`).

  </details>

- **Ubuntu 24.04, Debian 13 or later (x86-64):** download the `.deb` from
  [Releases](https://github.com/seba2390/OwnPlayer/releases) and run
  `sudo apt install ./ownplayer_*_amd64.deb`.
- **Other Linux (x86-64, glibc 2.38 or later):** unpack the `.tar.gz` from Releases and run
  `bin/ownplayer`. It needs a Vulkan driver, and ffmpeg for MP3, M4A, Ogg and WMA.

The [documentation](https://seba2390.github.io/OwnPlayer/) covers keyboard shortcuts, the command line and [Agent Mode](https://seba2390.github.io/OwnPlayer/MCP.html). Windows is planned. To build it yourself, see [CONTRIBUTING.md](CONTRIBUTING.md#setup).

## Privacy

OwnPlayer asks before it looks up covers, lyrics or biographies. If you say yes, it looks for artist
news and suggestions too. Each kind has a switch in Settings → Online. It sends the names of
artists, albums and songs, and a song's length, to public services such as MusicBrainz, Wikipedia
and LRCLIB. Wikipedia and MusicBrainz also get this repository's address, which they ask apps to
give. What you play, and how much, stays on your computer.
[All the sources](docs/COMPONENTS.md#online-sources).

## Contributing

Issues and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md). Please report
security issues privately ([SECURITY.md](SECURITY.md)).

OwnPlayer is young, and so is Blood, which is early pre-alpha. Expect rough edges.

## License

Licensed under either of [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your option. Unless
you state otherwise, any contribution you submit is dual-licensed the same way. What OwnPlayer
includes from others is listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
