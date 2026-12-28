#!/bin/sh
# original.sh: one run of the original in MAME's 48K Spectrum. original.lua has its variables.
# PINESY is the emulator, CHUCKIE_ROMS the folder of its ROM sets.
: "${PINESY:=/Applications/Pinesy.app/Contents/MacOS/Pinesy}"
: "${CHUCKIE_ROMS:?the folder that has the spectrum ROM set of MAME}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$here/../../build/test"
w=$(mktemp -d "$here/../../build/test/run.XXXXXX")
CHUCKIE_TAP="$here/../../original/Chuckie Egg.tap" SDL_VIDEODRIVER=dummy \
timeout -k 5 "${CHUCKIE_TIME:-55}" "$PINESY" -- spectrum -rompath "$CHUCKIE_ROMS" -video none -sound none -nothrottle \
 -skip_gameinfo -noplugins -autoboot_script "${CHUCKIE_LUA:-$here/original.lua}" -autoboot_delay 0 -cfg_directory "$w" -nvram_directory "$w" \
 -snapshot_directory "$w" > "$w/out" 2>&1
tail -3 "$w/out"; rm -r "$w"
