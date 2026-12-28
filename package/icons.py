"""Draws the app icon's files from icon.svg: icon.png for Linux and OwnPlayer.icns for macOS.
Needs CairoSVG. Only run it after changing icon.svg; its results are kept beside it."""
import pathlib
import struct

import cairosvg

here = pathlib.Path(__file__).parent
SIZES = {b"ic11": 32, b"ic12": 64, b"ic07": 128, b"ic08": 256, b"ic09": 512, b"ic10": 1024}

pictures = {kind: cairosvg.svg2png(url=str(here / "icon.svg"), output_width=size, output_height=size) for kind, size in SIZES.items()}
(here / "icon.png").write_bytes(pictures[b"ic09"])
parts = b"".join(kind + struct.pack(">I", len(png) + 8) + png for kind, png in pictures.items())
(here / "OwnPlayer.icns").write_bytes(b"icns" + struct.pack(">I", len(parts) + 8) + parts)
