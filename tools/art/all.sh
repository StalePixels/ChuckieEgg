#!/bin/sh
# Paints everything again, and makes the masks and the palettes. It needs Pillow, Docker
# and the original tape.
set -e
cd "$(dirname "$0")/../.."
mkdir -p build gfx/own
for f in tiles cast scenes; do python3 -B tools/art/$f.py; done
tools/masks.py palette common art/tiles/low.png
tools/masks.py palette level art/tiles/low.png
tools/masks.py palette cast art/cast/player.png
tools/masks.py make
tools/masks.py check
