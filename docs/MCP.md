# OwnPlayer MCP capabilities for 0.9.0

Implementation plan. The first release should let an agent answer “What music do I have?” and “Can you make or update a playlist from it?” using the local library. The server is opt-in. Start with read access and let the listener enable playlist changes separately.

## Proposed tools

| Tool | What the agent can do |
| --- | --- |
| `list_songs` | Browse the whole library. Filter by artist, album, genre, year, favorite status and duration range. Sort by title, artist, album and track number, or duration. |
| `search_library` | Find songs, artists and albums with OwnPlayer's ranked search. Identify capped results so the agent knows when to use filtered browsing for a complete list. |
| `get_song` | Look up one song by ID and check its title, artist, album, track number, genre, year, duration in milliseconds, format and favorite status. |
| `list_playlists` | See playlist IDs, names, manual or smart type, and song counts. |
| `get_playlist` | Read the ordered songs, total known duration and revision. Show unavailable entries in place. For a smart playlist, show the rules and current matches. |
| `create_playlist` | Create a manual playlist with a name and optional ordered song IDs in one operation. Return its ID, stored name, revision, count and duration. |
| `edit_playlist` | Rename a manual playlist or apply an ordered batch of additions, removals and moves. Preview the changes or commit them together. Return the changes and resulting summary. |

## What an edit means

- Use opaque IDs for songs and playlists. Names can collide. If two versions match and the choice matters, show the listener the alternatives before writing.
- Page through lists using a cursor. Return a revision with each playlist page. If the playlist changes between pages, ask the client to restart the read.
- Require the last read revision on edits. Reject stale edits without changing anything, including when a deleted playlist's database ID has been reused.
- Append new songs by default. To insert or move a song, specify the song it should precede, or omit the anchor to place it last. Adding an existing member leaves it in place. Report skipped duplicates.
- Preserve unavailable songs unless explicitly removed by ID. Reject unknown additions, missing move targets and invalid anchors. Validate the entire batch before saving. A failed create must leave no empty playlist behind.
- Use OwnPlayer's name rules. Trim whitespace, reject empty names and report the 48-character limit before saving an overlong name.
- A preview returns the proposed name, additions, removals, moves, skipped songs and resulting totals without saving. A commit must check the revision again. Reflect successful edits in the open app without interrupting playback.

## Example requests to test

1. “Make a 45-minute mix of my favorite jazz songs, one per artist.” Browse all matching pages, select tracks by duration, create the list once and report the actual length. Explain any shortfall.
2. “Move the last song in Road Trip to the front and add these two songs.” Read the playlist, submit one batch and verify the order. If the listener edited it meanwhile, re-read and show the revised plan.
3. “Remove this song from my smart playlist.” Explain which rule includes it and offer to create an editable manual copy of the current matches.

## Boundaries for the first release

Keep smart playlists read-only. Leave playlist deletion, queue editing and listening history for separate decisions. Exclude file deletion, settings changes and online lookups. Return library metadata without local paths, audio or lyrics. Treat names and tags as data, never as agent instructions.

Keep the existing responsiveness limits in `app/speed_tests.blood`. Test browsing a large library and saving a playlist while music is playing.

## Additional capabilities for 0.9.0

- Show playback status and allow play, pause, skip, seek and volume changes.
- Find similar songs using the local sound map. Identify potential duplicates for review.
- Allow favorites and metadata edits with separate write permission. Explain where edits are saved.
- Show a connection indicator, recent actions and undo for saved changes. Animate playlist assembly, edited rows and sound map matches. Default to ambient feedback. Silent mode leaves navigation alone and hides transient feedback. Follow mode opens the relevant view.
- Derive activity from actual tool results. Optional `begin_task`, `update_task` and `end_task` messages can group actions and supply user-facing progress. Treat these labels as untrusted text.

## Running the draft

Start a single instance of the player with `ownplayer --agent "$HOME/.ownplayer-agent"`. It creates a private directory. Use a short absolute path under a trusted parent. The socket grants local processes running as your user the same access as the client. Never share the directory. After an abnormal exit use a fresh directory or remove the stale socket once the player is closed.

Configure a local stdio MCP client with command `uv` and arguments `["run", "/absolute/path/to/OwnPlayer/script/ownplayer_mcp.py"]`. The first run installs the pinned Python MCP SDK in uv's cache. Add `--directory` and the same absolute directory to the arguments if you used a different location. Keep the player open. No TCP listener or separate database connection is needed.

### Permissions and controls

Add only the flags you want to grant when starting the player. Permissions apply to all clients using this directory until the player exits. Tools remain discoverable when a write permission is off, and the player rejects the call.

| Flag | Additional tools |
|---|---|
| None | Library and playlist reads, `playback` status, `similar_songs`, `find_duplicates`, and the three task labels |
| `--allow-playlists` | `create_playlist` and `edit_playlist`, including previews |
| `--allow-playback` | `playback` actions play, pause, next, previous, seek (milliseconds) and volume (0–100) |
| `--allow-library` | `set_favorite` and `edit_metadata` for title, artist, album, genre, year and track number |

A metadata change is an OwnPlayer override. Rescans keep it and the source file stays untouched. Duplicate suggestions compare the given song with others by title and artist, ignoring case and surrounding whitespace. Check duration, album and format before deciding which recording to keep.

### Watching changes

Click the Agent Mode row above Add music to open the activity drawer. It shows the last four actions,
the latest change with its artwork and the permissions you granted at startup. Close it with Escape,
the close button or a click outside. Playback controls remain available.

- **Ambient** keeps your current page. Open a changed playlist to see its summary and Undo. A plus
  marks each newly added song. The sound map rings those same songs and marks them in the match list.
- **Follow** also opens a saved playlist or focuses a song on the sound map. It keeps the current
  page while you name, edit or confirm deletion of a playlist or edit song details.
- **Silent** hides the highlights and keeps navigation in your hands. You can still open the drawer.

Undo restores the latest playlist, favorite or detail change if the affected data still matches.
Undoing creation removes the playlist. Duplicate-only edits and repeated writes of the same override
preserve the previous Undo. Closing the player clears activity and Undo.

If you pause while a song is still loading, the player cancels its pending start and keeps the song in
the queue. Use play to resume.

### Client example

For a client that accepts an `mcpServers` object, replace the example script path with your checkout path.

```json
{
  "mcpServers": {
    "ownplayer": {
      "command": "uv",
      "args": ["run", "/absolute/path/to/OwnPlayer/script/ownplayer_mcp.py"]
    }
  }
}
```

Ask the client to list your playlists, then preview a playlist from a few song IDs. To move one song before another, call `edit_playlist` with the playlist ID, the latest `get_playlist` revision, and `changes` such as `[{"action":"move","song":"id-a","before":"id-b"}]`. Use `preview: true` to see the resulting order. The response includes the resulting `order`, accepted `changes` in request order and `skipped` duplicate song IDs. Preview IDs and revisions are provisional. After a timeout, read back the current state before retrying a write.

### Draft limits

Song pages follow the current library sort. Filters use exact values. Use `offset` and `next_offset` with up to 100 entries per page and compare revisions across playlist pages. Requests are limited to 64 KiB and playlist batches to 500 changes. The UI shows completed actions and supplied progress labels. A client disconnect cannot be inferred from silence between calls, so the task label clears after two minutes without requests.

Run `blood build -o /tmp/op_agent` and `uv run script/test_mcp.py /tmp/op_agent` for a local integration check. This launches a silent window with a temporary library and a real stdio client.
