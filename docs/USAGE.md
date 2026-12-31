# Using OwnPlayer

## Keys

| Key | Does |
|---|---|
| Space | Play or pause |
| Up, Down, Page Up, Page Down, Enter | Choose a song and play it |
| On the sound map: Right or Down, Left or Up, Enter, Escape | Step to the closest linked song, to the least alike, play it, let go |
| On the sound map: + and -, 0 | Zoom, show the whole map. Scrolling, and pinching on a Mac, zoom too |
| Cmd+F (Ctrl+F) | Search |
| Cmd+Left, Cmd+Right (Ctrl) | Previous, next |
| Option+Left, Option+Right (Alt), or Cmd+[, Cmd+] (Ctrl) | Back, forward |
| Cmd+comma (Ctrl+comma) | Settings |

## Changing song details

Point at a song and press the three dots at its right: **Edit metadata** opens a card for that song, and **Edit the whole album** one for its album. Albums have the same dots, on their covers, in the list and beside Play on an open one. On an album's card, album, artist, genre and year go for every song at once, and each song's number and title can be changed below. Where the songs differ, for example in artist, they stay as they are until you type something. The changes are kept in the app's library, the files stay as they are, and **Undo changes** takes them back.

## Where it plays

The button at the end of the play bar, beside the volume, chooses the speakers or headphones. **Same as the Mac** (or **Same as the system**) follows the computer's own choice. When headphones disconnect, the music pauses instead of going on in the speakers. If you chose them in OwnPlayer, they are used again once they are back, and the music waits for you to press Play. New Bluetooth devices are connected in the computer's own settings, which the button opens.

## What it corrects

"Corrections to song details", under Online in Settings, puts right what files have wrong. The corrections are kept in the app's library, and the files stay as they are. Settings lists each one with an Undo, and an undone one isn't made again. What you typed yourself always wins.

- **Spelling.** An artist or album that your library writes in two ways, by capitals or accents, gets the way at least two in three songs have. "(Explicit)" is taken off titles. Any other misspelling is corrected only if Deezer has the song under the other name at the same length, and MusicBrainz knows that name and not the file's.
- **Years.** A song gets the year its album first came out, by MusicBrainz, and not a reissue's. On compilations and soundtracks each song gets its own first year. A difference of one year is left alone, and so are a first year that the file itself names and albums named after their artist. A year that is yet to come counts as none.

Capitals are otherwise left alone, as many artists choose odd ones.

## Importing playlists

The arrow beside the plus at Playlists brings a playlist from Spotify, Apple Music or YouTube Music. Each opens a website in your browser that hands over the playlist as a file, where you log in; OwnPlayer never sees the login. While the card is open, it takes any playlist file that arrives in your Downloads folder. "Choose a file" takes one from anywhere else: CSV, text, or the XML file that the Music app on a Mac saves under File, Library, Export Playlist.

| From | Website |
|---|---|
| Spotify | [Exportify](https://exportify.net) |
| Apple Music, YouTube Music | [Tune My Music](https://www.tunemymusic.com), free for up to 500 songs. Choose the service, then "Export to file" and CSV. |

These websites are run by others, and their own terms apply.

The playlist has all its songs in their order. Those that aren't in your library are grey, and take their place by themselves once you add them. The dots beside one find it in a shop or take it off the list. "Export missing", at the top of the playlist, saves the grey ones as CSV or text.

## Timing lyrics on this computer

The button under the lyrics in the full-screen player opens a panel that moves the words earlier or later, and has every word timed on this computer; the second is also in Settings, under Online. It downloads a small speech model once, 301 MB on a Mac, which then listens to the songs that have lyrics and finds when each word is sung, the playing song first. Nothing leaves the computer. On 26 songs, 16 of them Danish, 86 of 100 lines then started within 0.3 seconds of the voice, up from 40. On a Mac the Neural Engine does the work. It prepares itself for a minute or two the first time, which takes another 620 MB of disk. After that a song takes some 3 seconds, and songs that aren't playing wait while the Mac runs on battery or is hot.

## Command line

`ownplayer --help` lists the options. For example:

```bash
ownplayer --folder ~/Music --theme fjord
ownplayer --play song.flac    # plays one file without a window
ownplayer --measure           # how long opening, searching and starting a song take here
```

## Files

The library is `ownplayer-blood/library.db` in your configuration folder (`~/.config` on macOS and
Linux), and decoded copies and small copies of covers and photos go in `ownplayer-blood` in your
cache folder (`~/.cache`), where they can be thrown away at any time. `--data DIR`
keeps both in `DIR` instead. `OWNPLAYER_FFMPEG_PATH` and `OWNPLAYER_FFPROBE_PATH` choose another
ffmpeg, and `OWNPLAYER_MODEL` another place for the sound map's model.

## When something goes wrong

If OwnPlayer crashes or stops answering, it says so the next time it starts, with what went wrong
and a button that opens a filled in report on GitHub. You read it and press Submit; nothing is sent
by itself. "Report a problem" in the settings, under About, does the same for everything else.

The log is `logs/ownplayer.log` beside the library, and the reports are in `crashes`. Neither has
your home folder's name or any keys in it. "Keep a log" under About turns the log off.
