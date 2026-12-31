# Changelog

All notable changes to OwnPlayer are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.14.0] - 2026-12-31

### Added

- Import playlists from Spotify, Apple Music and YouTube Music with the arrow beside the plus at Playlists. You log in
  on a website in your browser, and OwnPlayer picks up the file it gives you.
- Songs of such a playlist that aren't in your library stay in it, in grey, and turn into real ones when you add them.
  "Export missing" saves them as CSV or text.

### Changed

- Timing lyrics on a Mac runs on the Neural Engine and is about six times as fast: a song of four minutes takes some
  3 seconds instead of 17, and about 200 MB of memory instead of 600. The first time, it prepares itself for a minute or
  two and uses another 620 MB of disk. Songs that aren't playing wait while the Mac runs on battery or is hot.
- Text fields have a proper blinking caret. The search field moves its text to the start and gets a clear edge while
  you type, and has a button that empties it.

## [0.13.0] - 2026-12-30

### Changed

- Timing lyrics in the background no longer makes a Mac hot. It runs on the efficiency cores with about a fortieth of
  the power, and at full speed only for the song whose lyrics are on screen. Going through a whole library takes
  longer that way.
- A song that plays takes about a quarter of the processor time it did, and timed lyrics a little over half.
- OwnPlayer does much less while its window is covered or hidden.
- Jumping to another place in a song takes about 10 ms instead of 55.
- Starting takes less than half the processor time. The sound map is kept as it was instead of being arranged at every
  start, so it is there at once.
- The built-in listening model is only read when a new song has to be heard, which leaves some memory free.

## [0.12.0] - 2026-12-30

### Changed

- "Back to library" in the full-screen player stands in the corner, in line with the cover, and the other
  buttons at the top are level with it.
- "Lyrics timing" is in the middle under the lyrics, and its panel opens above it.
- The glass and the words in the search field of "Artist news" are in its middle, as are the buttons of
  "Add to a playlist".
- A chosen song in a playlist no longer has arrows and a cross. Drag it to move it, and take it out with
  "Remove from playlist" under its three dots.
- The dots for dragging a song have more room around them.
- A click outside the equalizer closes it.

### Fixed

- Zooming to a song on the sound map is smooth. It was drawn only about ten times a second for much of the way,
  most of all when going from one song to the next.

## [0.11.0] - 2026-12-30

### Added

- Songs in a playlist can be dragged up and down to change their order. The others make room, the list
  rolls on at its ends, and Escape puts the song back.
- A magnifying glass in the search fields of the side panel and of "Artist news".
- Pointing at a release on an artist's page that isn't in the library shows the symbol for opening in the
  browser, on the covers of the discography and in the career timeline.
- A better model for the sound map, as an optional download of about 86 MB. The first time the map opens,
  a card asks whether to use it, and then shows how far the download and the listening are and how long
  is left. "How songs are compared" in Settings, under Library, switches between it and the built-in one.

### Changed

- Pressing a song on the sound map zooms in on it and all the songs it is linked to. The same goes for the
  songs in the card beside the map, the arrow keys and "Now playing".
- The equalizer is a pane of glass with the page blurred behind it on a Mac. Its sliders are wide and fill
  from the middle, up or down, and each profile shows a small picture of its sound.

## [0.10.0] - 2026-12-30

### Added

- An assistant can start a playlist with the new MCP tool `play_playlist`.
- While an assistant works, a see-through pill at the top of the window says what it is doing. It opens
  into the latest steps, with "Undo all".
- A button on the right edge of the window opens everything the assistant did, task by task, with album
  covers and artist photos and an undo for each change.
- The first time you open a playlist after an assistant changed it, new songs are marked and removed ones
  are crossed out, each with a button to take it out or put it back. A bar undoes or keeps all of it and
  goes away by itself.

### Changed

- Agent Mode is no longer in the side panel at the left. Its modes and permissions are in the new panel.
- OwnPlayer answers an assistant in short lines of text instead of JSON, without empty fields and
  repeated IDs, so a list of songs takes far fewer tokens.
- When an assistant starts a song, the reply says that it is starting instead of `"playing": false`,
  and the tool explains that playing without an ID only resumes the last song.
- A mouse wheel scrolls pages and song lists smoothly instead of in jumps. A trackpad scrolls as before.
- Built with Blood 0.0.28.

## [0.9.0] - 2026-12-29

### Added

- Agent Mode lets an AI assistant browse your music, build playlists and play songs over MCP, with
  separate permissions for playlists, playback and song details. `ownplayer --mcp` is the server
  itself, and opens the player when a client connects. Open the activity drawer to see permissions
  and undo the last change. New playlist additions are marked in the song list and on the sound map.
  See [the setup guide](https://seba2390.github.io/OwnPlayer/MCP.html).
- A documentation site at [seba2390.github.io/OwnPlayer](https://seba2390.github.io/OwnPlayer/).

## [0.8.0] - 2026-12-29

### Security

- Sizes in miniaudio, the sound library OwnPlayer comes with, are worked out with room to spare, so
  they can't overflow. GitHub's code scanning pointed them out.

### Changed

- Releases are tagged, built and published by GitHub once their pull request is merged, and builds
  that got no machine start again by themselves.

## [0.7.0] - 2026-12-29

### Added

- OwnPlayer looks for a newer version when it opens. If there is one, a card shows what is new, and
  one click downloads and installs it. The switch is in Settings, under About.
- After a crash or a freeze, the next start says what went wrong and opens a filled in report on
  GitHub. Nothing is sent by itself. Settings, under About, has "Report a problem" and the log.

### Changed

- The lines under Suggested for you and Artist news shimmer while a new list is made and while
  releases are looked up.

## [0.6.0] - 2026-12-29

### Added

- A preview shows its waveform while it plays. A click on it jumps.
- A search in Artist news, for titles and artists.
- Searching marks the letters that match, in the library and in Artist news.
- An info button in the bar at the top says what is being looked up.

### Changed

- Covers and artist photos are there as soon as a page opens.
- Look-ups that start by themselves begin with the bar at the top collapsed. Pointing at it says how
  far they are.
- The list in Artist news has no headings over it.
- The message that a preview can't be played goes away by itself.

### Fixed

- Previews no longer stop after the first one when Deezer refuses a picture. Apple is asked when
  Deezer has no preview.

## [0.5.0] - 2026-12-29

### Added

- Artist news: what the artists in your library have released lately, and what is coming up. Sort it
  by date, artist, title, type or how much you play the artist, show one type only, and choose
  between covers and a list.
- Suggested for you: songs and artists you don't have, chosen on your computer from your library and
  what you listened to that week, each with a reason. There is a new list every Monday, or when you
  ask for one.
- A click on a release or a suggestion searches for it on YouTube, in your browser. A symbol and the
  text under the pointer say so.
- 30-second previews of news and suggestions, from Deezer.
- Songs play equally loud. An album played in order keeps its own quiet and loud songs. The switch
  is in Settings, under Sound.
- Names on every button in the lower panel when the pointer is on them.

### Changed

- The order of albums is picked from a menu.
- One slow site no longer holds up the look-ups. First years from MusicBrainz are filled in
  afterwards.
- Every site is asked less, and a site that refuses is left alone for a while. What is missing is
  looked up later by itself.
- The bar at the top closes by itself a few seconds after everything is looked up.
- Stop closes that bar at once.
- The queue is opened from the lower panel only.

## [0.4.0] - 2026-12-28

### Added

- A band's biography lists its members, with what they play and when, current members first.
- Status lines shimmer while something is being looked up or loaded. "Less movement" in Settings
  turns that into a slow fade.

### Changed

- Every artist has one entry. A song by several artists is on the page of each, and each name in a
  credit is a link of its own.

### Fixed

- Details about an artist that were cut short are asked for again when the page is opened later.
- Pointing at songs on a large sound map is faster, both up close and from afar.

### Known limits

- What band members play comes mostly from MusicBrainz, so while it is busy a band may show only
  names.

## [0.3.0] - 2026-12-28

### Added

- Three new visualizers, Silk, Peaks and Bloom, in place of the old ones.
- A menu behind the three dots on songs and albums, with an editor for the details of one song or a
  whole album.
- Artist pages have a discography with covers and a career timeline, with links to each part at the
  top.
- A panel for the timing of lyrics, with the download's progress and a slider to move the lyrics.
- A button at the top right switches between light and dark.

### Changed

- Glacier and Vinyl are the standard themes, and OwnPlayer follows the computer's light or dark mode.
- Songs that are hard to follow light up only the lines that were heard.
- The sound map keeps everything but the picked song and its connections blurred, and draws faster.
- Biographies are shorter, and buttons in song rows say what they do when pointed at.
- The card with the progress of look-ups folds into a small button.

### Fixed

- A card with a scrollbar could stop the window from taking clicks.

### Known limits

- When MusicBrainz is busy, Deezer fills in the discography and may list an extra edition as an album.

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
