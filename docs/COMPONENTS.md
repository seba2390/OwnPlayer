# Components and limits

## Not native Blood yet

Each sits behind a small service, and only `main.blood` names the adapter. To replace one, write a layer for the same service and name it there.

| Component | Used for | Service | Adapter | What would replace it |
|---|---|---|---|---|
| [miniaudio](https://miniaud.io) 0.11.23, C, vendored | Sound output | `AudioOut` in `core/output.blood` | `adapters/miniaudio.blood`, `native/audio_out.c` | A Blood library over CoreAudio, ALSA and WASAPI. Blood 0.0.25 has none. |
| `ffmpeg` and `ffprobe`, separate programs | Tags and samples of MP3, M4A/AAC, Ogg and WMA, and of WAV, FLAC and AIFF variants the Blood decoders turn down | `Foreign` in `core/media.blood` | `adapters/ffmpeg.blood` | Blood decoders, one format at a time. `Foreign.Missing` runs the app without ffmpeg. |
| `ffmpeg` again | Cutting the stretches the sound map listens to out of MP3, M4A/AAC, Ogg and WMA | `ForeignClips` in `core/sound/clips.blood` | `adapters/ffmpeg_clips.blood` | The same Blood decoders. `ForeignClips.Missing` runs the app without it, and those songs are compared by tags. |
| `curl`, a separate program | Lyrics from QQ Music, whose servers speak no TLS newer than 1.2; Blood's TLS speaks only 1.3 | `OldTls` in `core/online/web.blood` | `adapters/curl.blood` | QQ Music or Blood catching up. `OldTls.Missing` runs the app without it, and the other three lyrics sources stay. |
| `sqlite3`, a separate program that macOS comes with | Reading the first OwnPlayer's databases, which use full-text tables that Blood's SQLite can't open | `Earlier` in `core/earlier.blood` | `adapters/sqlite_program.blood` | Blood's own `sql.sqlite`, once it knows those tables. Without the program, only bringing in the earlier library is lost. |
| System folder dialog, Objective-C and C++ inside Blood's `ui.desktop` | Add folder on macOS and Windows | `FolderPicker` in `core/folders.blood` | `adapters/folder_dialog.blood` | A folder browser drawn with `ui`. Linux has no dialog, so the window asks for the path. |
| Trackpad pinches on macOS, from AppKit, C | Zooming the sound map with two fingers | `Pinch` in `core/pinch.blood` | `adapters/pinch.blood`, `native/pinch.c` | An input event of Blood's `ui`, which reports scrolling but not pinching. Without it, scrolling still zooms. |
| Language and dark mode of the computer: CoreFoundation on macOS, C, and `gsettings`, a separate program, on Linux | Speaking the computer's language, and changing between a light and a dark theme with it | `System` in `core/system.blood` | `adapters/system.blood`, `native/system.c` | An answer from Blood's `ui` about the system's appearance. Without it, language and theme are chosen in the settings. |
| Window, GPU and text code, C and Objective-C inside Blood's `ui` | Putting the window on screen | Blood's own `ui.WindowHost` | None here | Only Blood itself can replace this. The app's own drawing code is all Blood. |

The sound map's model file, `assets/clmr-mtt-v1.onnx`, is CLMR, under Apache 2.0, with its licence beside it. It is data, not code: Blood reads the file and runs the network itself. To use another model, write a layer for `Embedder` in `core/sound/embedder.blood` and name it in `main.blood`.

Native already: every other request to the web, reading their answers, lyrics, covers and rarer tags inside music files, the sound analysis, grouping and layout behind the sound map, scanning, WAV, FLAC and AIFF decoding, their tags, the queue, the transport, SQLite storage, the window's contents and the themes.

## Online sources

Artist photos and biographies, album covers, genres, years and lyrics. Once a new folder is read, a card asks which of them to download, and nothing is looked up before that. Each also has a switch in Settings, under Online. Lyrics come with a time for every word where LRCLIB or NetEase has it, and in the version most uploads agree on; Song info can move them earlier or later. Nothing is sent but the names of artists, albums and songs, and a song's length, with the app's name and, to Wikipedia, Wikidata, Wikimedia and MusicBrainz, this repository's address. The sources are Wikipedia, Wikidata, MusicBrainz, TheAudioDB, Deezer, iTunes, LRCLIB, NetEase, QQ Music and lyrics.ovh. Last.fm and Discogs join in when `OWNPLAYER_LASTFM_API_KEY` or `OWNPLAYER_DISCOGS_TOKEN` is set.

## Limits

- Songs play from disk a few seconds at a time, so length costs no memory. If the disk goes away, the song breaks off within seconds.
- MP3, M4A/AAC, Ogg and WMA are unpacked whole by ffmpeg before their first play, about 10 MB a minute on disk, so an hour-long one takes a moment to start the first time.
- Files with more than two channels are mixed down by ffmpeg.
- Blood's window has no screen reader support on Linux.
- Playback is not gapless: the next song is decoded when the last one ends.
- The macOS app is not notarized yet.
