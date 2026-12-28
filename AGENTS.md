# ChuckieEgg

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/ChuckieEgg.nex`. `make release` builds `build/release/ChuckieEgg.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours. The tape has no loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `src/game.h` has the plan. `gfx/pictures.json`
gives out the pages of the original and its pictures, 48 to 55.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | start, clock, what the rules call | main memory |
| `src/rules/rules.c` | the rules of play | main memory |
| `src/sound.c` | beeper, tunes and speech on the DAC, and the copper's list | main memory |
| `src/send.c` | the sprites and the screen that shows, in the vertical blank | main memory |
| `src/keys.c` | half rows of the keyboard, and letters for a name | main memory |
| `src/view/view.c` | the two screens of Layer 2, cells, backgrounds, the text that moves | bank 23 |
| `src/view/play.c` | a level: picture, panel, cast | bank 23 |
| `src/view/front.c` | title, keys, messages, players, high scores | bank 23 |

`game_run` in `src/view/front.c` is the whole game. `docs/map.md` describes the original.

### Memory

After the start, MMU0 to MMU2 hold the original from 0x8214, so `ORIG(address)` is a pointer to a byte of it. No ROM is mapped and no file can be read. MMU3 is a window, `WIN`. The view takes MMU2 for a second window, `SRC`, and gives it back with `src_end()`: a text that is read through `ORIG` is wrong until then. The interrupt saves the slots that it changes, and needs MMU1 as it is, for the tunes.

The game changes the original in RAM where the original did: the table of scores, the keys of type 3, the numbers in the messages.

### Rules

- `src/rules/` changes the state and never draws. It has no hardware in it and compiles for the computer too. It tells the program what happened with the `on_` functions of `rules.h`.
- `game_t` has the variables of the original in its order. `test/rules/host.c`, `test/next/lockstep.py` and `test/next/play.lua` have the places too. Change them together.
- A comment that starts with `Fault` marks a mistake of the original that is here on purpose.
- The random numbers of the hens are two bits of each of the first 256 bytes of the Spectrum's ROM. They are a table in `rules.c`, because NextZXOS has a changed ROM.
- After a change, run the scenarios of `test/rules/rules.py` and `test/next/lockstep.py` that reach it.

### Time

`rules_run` goes on until the original would have needed the time of a video frame. `spent` counts it, in T-states, with the `T_` values at the top of `rules.c`. What is over goes to the next frame. So a slow step of the original is slow here too, and the speed is the same at 50 and 60 Hz. A video frame is 1/50 or 1/60 of a second: `frame_t`. `wait_t` waits for a time of the original in all the other screens.

The rules move a hen 4 pixels at a time, and the duck up to 5. `way_t` in `play.c` shows them on their way, so the picture is up to one move behind the rules.

### Picture

Two screens of Layer 2, at pages 18 and 62. A page is drawn on the hidden one and then shown. During play the program draws on the one that shows, only cells: digits, hats, and eggs that go away. `PAGE_SCENE` has the background without anything on it, for `cell_clear`.

Indexes of the palette of Layer 2: 0 to 62 for tiles, 63 the shadow of letters, 64 to 127 eight ramps of eight for letters, from `tools/art/common.py`. A letter has the first ramp, and `tile_put` adds the colour. 128 to 143 are the floor and the ladders and 144 to 223 the background: each scene has its own, three times, for the rounds of eight levels.

The sprites have a palette of their own. All pictures stay in the pattern RAM: 0 to 15 the player and the duck as in the original, 16 to 24 the hens, 25 the lift. Sprite 0 is the duck and is in front, 1 the player, 2 to 6 the hens, 7 and 8 the lifts.

`tools/art/all.sh` paints everything again and packs the backgrounds in `gfx/own/scenes.bin`. To look at the result, `sheet.py` puts the tiles and figures beside the original's and `levels.py` shows all eight levels, both in `build/`. An egg in the background of a level looks like one to collect, so there are none.

### Sound

A sound goes in a queue, and its length is part of the time of the rules. The interrupt makes a level for each video line and adds the speech, and the copper writes one to the DAC on each line.

A sentence is a list of numbers in the original. `tools/speech.py` makes a sound for each number, with a synthesiser of our own, and writes `gfx/own/speech.bin`. `speech.py say` writes a sentence to a WAV file.

`gfx/own/*.bin` go after the program in the NEX. The order and the sizes are in the `Makefile` and in `src/game.h`: `SPEECH_PAGES` and `SCENES_PAGES`.

### Release

`make release` has a lower limit for the register search than the framework's default, because the compile takes very long with it.

`test/next/content.py` looks for bytes of the original in the NEX and in the files for git. Run it before a release.
