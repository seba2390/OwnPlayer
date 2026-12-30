# Agent Mode

Agent Mode lets an AI assistant on your computer browse your library, build playlists and control
playback through the [Model Context Protocol](https://modelcontextprotocol.io) (MCP). It is off
unless a client starts it, read only unless you allow more, and nothing leaves your computer
except what the assistant itself sends.

## Connect a client

Add OwnPlayer as a stdio MCP server. For clients that take an `mcpServers` object:

```json
{
  "mcpServers": {
    "ownplayer": {
      "command": "/Applications/OwnPlayer.app/Contents/MacOS/ownplayer",
      "args": ["--mcp", "--allow-playlists"]
    }
  }
}
```

On Linux the command is `ownplayer`. When the client connects, OwnPlayer opens in Agent Mode if it
isn't already. If you have it open without Agent Mode, close it first: only one OwnPlayer can use the
library at a time.

`--mcp` and the player share `~/.ownplayer-agent`, a folder only you can read. Anything running as
your user can reach the player through it, with the permissions below. `--agent DIR` chooses another
folder, which must be private and have a short path.

## Permissions

Without flags the assistant can only read. Each flag allows more until the player closes:

| Flag | Allows |
|---|---|
| None | Reading songs, playlists and playback status, similar songs and possible duplicates |
| `--allow-playlists` | Creating and editing playlists. Smart playlists stay read only |
| `--allow-playback` | Starting songs and playlists, pause, next, previous, seek and volume |
| `--allow-library` | Favorites, and titles, artists, albums, genres, years and track numbers |

Song details are changed in OwnPlayer's library, never in your files. The assistant can't delete
anything, and paths, audio and lyrics are never shared.

## Tools

| Tool | Does |
|---|---|
| `list_songs`, `search_library`, `get_song` | Browse and search, 100 songs a page at most |
| `list_playlists`, `get_playlist` | Read playlists in order, with a revision for editing |
| `create_playlist`, `edit_playlist` | Add, remove and move songs in one batch. `preview: true` shows the result without saving |
| `playback` | Status, or play, pause, next, previous, seek (ms) and volume (0–100) |
| `play_playlist` | Start a playlist from its first song and queue the rest |
| `similar_songs`, `find_duplicates` | Neighbors on the sound map, and songs with the same title and artist |
| `set_favorite`, `edit_metadata` | Change a song |
| `begin_task`, `update_task`, `end_task` | Show what the assistant is doing |

Replies are short text to save tokens. Songs come one to a line as `ID | title | artist`, with IDs cut to eight
characters; `get_song` has the album, year and the rest. Playing a song by its ID plays only that song.

An edit must name the revision it read. If the playlist changed since, nothing is saved and the
assistant reads it again.

## Watching and undoing

Click **Agent Mode** above Add music to see what the assistant did, the latest change and the
permissions. The modes choose how much you see:

- **Ambient** marks new songs in playlists and on the sound map, and keeps your page.
- **Follow** also opens the playlist or the place on the map the assistant works on.
- **Silent** shows nothing until you open the panel.

**Undo** takes back the latest change if nobody has changed the same thing since. A task label clears
after two minutes without requests. Closing OwnPlayer ends the session.
