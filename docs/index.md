# OwnPlayer

*A native player for the music you own, written in [Blood](https://github.com/anomalyco/blood).*

```{image} screenshots/glacier-albums.png
:alt: The albums page, with the playback bar below
:class: shot only-light
```

```{image} screenshots/vinyl-albums.png
:alt: The albums page, with the playback bar below
:class: shot only-dark
```

Point OwnPlayer at your music folders. It scans them, fills in covers, lyrics and artist
biographies, and plays. There is no account, and your files are never changed.

- **Your formats.** FLAC, WAV and AIFF are decoded in Blood; MP3, M4A/AAC, Ogg and WMA through
  ffmpeg.
- **Sound map.** See which songs sound alike, worked out on your computer by a small neural network.
- **Artist news** and **suggestions**, worked out on your computer from what you play.
- **Playlists**, including smart ones that fill themselves by rules, and
  [the ones you bring](USAGE.md#importing-playlists) from Spotify, Apple Music or YouTube Music.
- **Equalizer**, a **full-screen player** with lyrics timed word by word, and **ten themes**.
- **Agent Mode.** Let an AI assistant build playlists and play music for you, over
  [MCP](MCP.md).

## Install

**macOS 15 or later (Apple silicon)** with [Homebrew](https://brew.sh):

```bash
brew install --cask seba2390/tap/ownplayer
```

Or download the zip from [Releases](https://github.com/seba2390/OwnPlayer/releases), move
`OwnPlayer.app` to Applications and allow its first launch with
`xattr -dr com.apple.quarantine /Applications/OwnPlayer.app`. MP3, M4A, Ogg and WMA also need
ffmpeg (`brew install ffmpeg`).

**Ubuntu 24.04, Debian 13 or later (x86-64):** download the `.deb` from
[Releases](https://github.com/seba2390/OwnPlayer/releases) and run
`sudo apt install ./ownplayer_*_amd64.deb`. Other Linux (glibc 2.38 or later) can use the
`.tar.gz`, which needs a Vulkan driver and ffmpeg.

## Privacy

OwnPlayer asks before it looks up covers, lyrics or biographies, and each kind has a switch in
Settings → Online. It sends the names of artists, albums and songs to public services such as
MusicBrainz, Wikipedia and LRCLIB. What you play stays on your computer.
[All the sources](https://github.com/seba2390/OwnPlayer/blob/main/docs/COMPONENTS.md#online-sources).

```{toctree}
:hidden:

USAGE
MCP
```
