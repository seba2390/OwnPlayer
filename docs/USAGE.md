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
