# /// script
# requires-python = ">=3.11"
# dependencies = ["mcp==1.30.0"]
# ///
"""Run with uv run script/test_mcp.py /path/to/ownplayer. Uses an isolated library."""

import asyncio
import json
import os
import signal
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client


async def smoke(binary: str, root: Path, writable: bool):
    music = root / "music"
    music.mkdir()
    for title in ("Birch", "Maple"):
        with wave.open(str(music / f"{title}.wav"), "wb") as track:
            track.setparams((1, 2, 44100, 0, "NONE", ""))
            track.writeframes(bytes(88200))
    directory = root / "socket"
    grants = ["--allow-playlists", "--allow-library", "--allow-playback"] if writable else []
    options = ["--data", str(root / "data"), "--folder", str(music), "--silent",
               "--agent", str(directory), *grants, "--frames", "600"]
    # The writable run starts the player itself; in the other, `--mcp` has to start it.
    app = await asyncio.create_subprocess_exec(binary, *options) if writable else None
    try:
        for _ in range(100 if app else 0):
            if (directory / "player.sock").exists():
                break
            assert app.returncode is None, app.returncode
            await asyncio.sleep(.1)
        server = StdioServerParameters(command=binary, args=["--mcp", *options])
        async with stdio_client(server) as streams, ClientSession(*streams) as client:
            await client.initialize()
            tools = await client.list_tools()
            assert len(tools.tools) == 15, [t.name for t in tools.tools]

            async def call(tool, **args):
                result = await client.call_tool(tool, args)
                assert not result.isError, result.content
                return result.structuredContent

            await call("begin_task", label="Testing the library")
            for _ in range(30):
                page = await call("list_songs")
                if len(page["songs"]) == 2:
                    break
                await asyncio.sleep(.1)
            assert len(page["songs"]) == 2, page
            x, y = [s["id"] for s in page["songs"]]
            assert (await call("get_song", id=x))["id"] == x
            assert (await call("search_library", query="Birch"))["songs"]
            assert (await call("playback", action="status"))["playing"] is False
            for _ in range(20):
                similar = await call("similar_songs", id=x)
                if not similar["pending"]:
                    break
                await asyncio.sleep(.2)
            assert not similar["pending"], similar
            if not writable:
                for tool, args in [
                    ("set_favorite", {"id": x, "favorite": True}),
                    ("playback", {"action": "volume", "amount": 10}),
                    ("create_playlist", {"name": "Blocked", "songs": [x]}),
                    ("edit_metadata", {"id": x, "field": "title", "value": "Blocked"}),
                ]:
                    assert (await client.call_tool(tool, args)).isError
                assert not (await call("list_playlists"))["playlists"]
                await call("end_task")
                return
            assert (await call("set_favorite", id=x, favorite=True))["favorite"]
            assert (await call("edit_metadata", id=x, field="title", value="Oak"))["title"] == "Oak"
            assert (await call("playback", action="volume", amount=25))["volume"] == 25
            await call("playback", action="play", id=x)
            assert not (await call("find_duplicates", id=x))["songs"]
            await call("update_task", label="Making a playlist")
            # Exercise the player boundary directly. Invalid bytes must never become saved text.
            reader, writer = await asyncio.open_unix_connection(str(directory / "player.sock"))
            try:
                writer.write(b'{"tool":"create_playlist","name":"Bad\xff"}\n')
                await writer.drain()
                assert "error" in json.loads(await asyncio.wait_for(reader.read(), 5))
            finally:
                writer.close()
                await writer.wait_closed()
            preview = await call("create_playlist", name="Smoke", songs=[x, x, y], preview=True)
            assert preview["order"] == [x, y] and preview["skipped"] == [x]
            assert [change["song"] for change in preview["changes"]] == [x, y]
            assert not (await call("list_playlists"))["playlists"]
            made = await call("create_playlist", name="Smoke", songs=[x, y])
            pid = made["playlist"]["id"]
            listed = await call("get_playlist", id=pid)
            edited = await call("edit_playlist", id=pid, revision=listed["revision"],
                                changes=[{"action": "move", "song": y, "before": x}])
            assert edited["order"] == [y, x]
            assert edited["changes"] == [{"action": "move", "song": y, "before": x}]
            stale = await client.call_tool("edit_playlist", {
                "id": pid, "revision": listed["revision"], "name": "Too late", "changes": []
            })
            assert stale.isError
            assert (await call("list_playlists"))["playlists"][0]["count"] == 2
            await call("end_task")
    finally:
        if app and app.returncode is None:
            app.terminate()
            await app.wait()
        # A player that `--mcp` started outlives it; only the one with this run's folder is stopped.
        found = subprocess.run(["pgrep", "-f", str(directory)], capture_output=True, text=True).stdout
        for pid in found.split():
            if int(pid) != os.getpid():
                os.kill(int(pid), signal.SIGTERM)


if __name__ == "__main__":
    for writable in (False, True):
        with tempfile.TemporaryDirectory(dir="/tmp") as temp:
            asyncio.run(smoke(sys.argv[1], Path(temp), writable))
