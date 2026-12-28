# Chuckie Egg Enhancer

A mod for the ZX Spectrum Next of the 1983 Spectrum game Chuckie Egg, by A&F Software, with 256-colour pictures, a painted background for each level, hardware sprites and speech. The rules, the levels and the pace are those of the original. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/sunset.png" width="256" height="192" alt="Level 3: a farm at sunset, with lifts"> <img src="docs/screenshots/henhouse.png" width="256" height="192" alt="Level 1: up the ladder, towards a hen"> <img src="docs/screenshots/night.png" width="256" height="192" alt="Level 22: the duck hunts the player at night">

Collect the twelve eggs of each hen-house. The hens walk the floors and climb the ladders, and a touch costs a life. So does a fall off the bottom, and so does the end of the time. From level 9, the duck is out of its cage.

## Get the game

The game is on SPUN, the Next's package manager: [Chuckie Egg Enhancer](https://spun.nextbestnetwork.com/catalogue/fzb0he). On a Next with SPUN:

```
.spun get fzb0he
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/fzb0he/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/chuckie_egg](https://www.stalepixels.com/dev/spooge/chuckie_egg/).

## Start it

Open `ChuckieEgg.nex` in the NextZXOS Browser. The first run downloads the original tape image through the Next's WiFi and saves it as `Chuckie Egg.tap`, beside the NEX. Later runs need no network. You can also put the file there yourself. It must be 20575 bytes with CRC32 `D6B661F3`. The program checks it at each start, and never writes over a file that is on the card.

## Play

A key leaves the first page. On the title, S starts a game for one to four players, I shows the instructions, and R asks for keys of your own.

| Keys | Up | Down | Left | Right | Jump |
|---|---|---|---|---|---|
| 1 | 2 | W | 9 | 0 | Z or M |
| 2, the cursor keys | 7 | 6 | 5 | 8 | 4 or 9 |
| 3, or your own | Q | A | O | P | M or 1 |

1, 2 and 3 choose the keys on the page with the instructions. The first line is on at the start.

| Key | |
|---|---|
| CAPS SHIFT and H | hold. S goes on |
| CAPS SHIFT and A | back to the title |

- An egg is 100 points, and more on later levels.
- Seed is 50 points, and stops the time and the bonus for a while. The hens eat it too.
- What is left of the bonus goes to your score.
- Each 10000 points give a life.
- Lifts take you up. Get off before the top.

The original speaks, but only with a Fuller Orator, a speech box of 1983. Here you hear its sentences on every Next, with a voice of our own.

## Build

You need git, GNU make, Python 3.9 or later, and Docker with `z88dk/z88dk:latest`.

```
git submodule update --init
make            build/debug/ChuckieEgg.nex
make release    build/release/ChuckieEgg.nex
```

The build does not need the tape. The tools that make the pictures do, in `original/`, and they need Pillow. `tools/speech.py` needs numpy.

`game.cfg` has the settings of the start-up. [docs/map.md](docs/map.md) describes the original, and [AGENTS.md](AGENTS.md) this program.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
