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
