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

## Where it plays

The button at the end of the play bar, beside the volume, chooses the speakers or headphones. **Same as the Mac** (or **Same as the system**) follows the computer's own choice. When headphones disconnect, the music pauses instead of going on in the speakers. If you chose them in OwnPlayer, they are used again once they are back, and the music waits for you to press Play. New Bluetooth devices are connected in the computer's own settings, which the button opens.

## What it corrects

"Corrections to song details", under Online in Settings, puts right what files have wrong. The corrections are kept in the app's library, and the files stay as they are. Settings lists each one with an Undo, and an undone one isn't made again. What you typed yourself always wins.

- **Spelling.** An artist or album that your library writes in two ways, by capitals or accents, gets the way at least two in three songs have. "(Explicit)" is taken off titles. Any other misspelling is corrected only if Deezer has the song under the other name at the same length, and MusicBrainz knows that name and not the file's.
- **Years.** A song gets the year its album first came out, by MusicBrainz, and not a reissue's. On compilations and soundtracks each song gets its own first year. A difference of one year is left alone, and so are a first year that the file itself names and albums named after their artist. A year that is yet to come counts as none.

Capitals are otherwise left alone, as many artists choose odd ones.

## Timing lyrics on this computer

Settings, under Online, has "Time every word on this computer". It downloads a small speech model once, 301 MB on a Mac, which then listens to the songs that have lyrics and finds when each word is sung, the playing song first. Nothing leaves the computer. On 26 songs, 16 of them Danish, 86 of 100 lines then started within 0.3 seconds of the voice, up from 40.

## Command line

`ownplayer --help` lists the options. For example:

```bash
ownplayer --folder ~/Music --theme fjord
ownplayer --play song.flac    # plays one file without a window
ownplayer --measure           # how long opening, searching and starting a song take here
```

## Files

The library is `ownplayer-blood/library.db` in your configuration folder (`~/.config` on macOS and
Linux), and decoded copies go in `ownplayer-blood` in your cache folder (`~/.cache`). `--data DIR`
keeps both in `DIR` instead. `OWNPLAYER_FFMPEG_PATH` and `OWNPLAYER_FFPROBE_PATH` choose another
ffmpeg, and `OWNPLAYER_MODEL` another place for the sound map's model.
