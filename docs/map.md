# The map of the original

`Chuckie Egg.tap`, 20575 bytes, for a 48K Spectrum. `tools/map/map.json` has every item with its place in the file. `python3 tools/map/check.py` decodes them all to `build/map/` and names the bytes that nothing uses.

## The tape

| Block | Data in the file | In memory | What |
|---|---|---|---|
| header | `3:17` | | a BASIC program that starts at line 10 |
| BASIC | `24:1640` | 0x5CCB | one line that calls 0x5EF3, and the loader with its own font and page |
| check | `1668:2` | 0x5C3D | the number 1. The main loop stops for ever without it |
| game | `1674:18900` | 0x8214 | everything else. It starts at 0xA410 |

An address of the game is at offset `address - 0x8214 + 1674`. Nothing is packed or scrambled. The tape has no loading picture: the loader draws a page of 32 by 24 characters, with instructions, and waits for a key when the game is in memory. A character below 0x5F comes from the ROM's font.

## Pictures

One bit for each pixel, top row first, set bits are ink.

| Address | What |
|---|---|
| 0x5CE3 | the loader's font, 8x8, from code 0x60 |
| 0x84F0 | the tiles and fonts of the game, 8x8, from code 0: scenery, words of the panel, capitals and digits, wide capitals (0x61), blocks for the big title, the small digits (0x9E), the cage (0xA8 to 0xB5), the hat (0xB6), the egg cursor (0xB7), words of the key table (0xB8) |
| 0x8DF0 | 16x16: the player to the right (4), to the left (4), the duck to the right (2) and left (2), nothing (1), the player on a ladder (4) |
| 0x9010 | 16x16: a hen to the left, right, on a ladder (2), left and right again, and eating to the left and right |

The original ORs a picture over the background, so there is no mask. Colours are attributes: codes 0 to 8 have theirs at 0x984F, all other codes are yellow. The player and the duck are yellow and the hens cyan, in whole cells. The lifts are two cells wide and 4 pixels high, all ink, from code.

A place is x from the left and y from the bottom of the screen, in pixels. The y of the player and the duck is their top row. The y of a hen is its bottom row.

## Texts

Texts are codes of tiles. The pages of the title (0x9630, 14 by 22) and the instructions (0x8390, 32 by 11, every second row) have their bottom row first. The table of scores (0x97AF) has 10 lines of 16: a name of 10 and 6 digits. `map.json` lists all the texts.

## Levels

Eight maps of 32 by 21 codes from 0xB3B0, bottom row first. Level n uses map n modulo 8, n from 0.

| Code | What |
|---|---|
| 0 | nothing |
| 1, 2 | the left and right half of a ladder |
| 3 | an egg. Each map has 12 |
| 4 | seed |
| 5 | floor |
| 9 and up | scenery: the cage |

Code 5 and all codes above it stop the player from the side. The cell under his feet is at row `y / 8 - 2`, column `x / 8 + 1`.

- **Hens**: 0x9470, 21 bytes for each map: the number of hens times 4, then x, y, state and 0 for each of 5.
- **Lifts**: 0x978B, 4 bytes for each map: the screen address of the first one, x, y. x is 0xFF without lifts. The second lift has the same x and starts at y = 0x43.

| Level, from 0 | Duck | Hens |
|---|---|---|
| 0 to 7 | in the cage | as in the table |
| 8 to 15 | hunts the player | none |
| 16 to 23 | hunts | as in the table |
| 24 and up | hunts | 5 |
| 32 and up | | faster |

## Time

The loop has no clock. A pass of it is short, and every 130th pass is a **step**, in which things move. The work in a pass makes it longer, so a step takes 45000 to 170000 T-states, 65000 on average. The times of the parts are at the top of `src/rules/rules.c`. `test/rules/time.py` fits them to logs of the original. They are for the memory of a 48K Spectrum with its contention. Moving a picture sideways in its cell is a large part: 1660 T-states for each pixel.

A sound stops the game while it lasts.

## A step

In this order. Each point can end the life.

1. CAPS SHIFT with H stops the game until S. CAPS SHIFT with A goes back to the title.
2. The bonus goes down by one every 50 steps, until it is 0. It shows with a 0 behind it.
3. Every 12 steps the duck moves.
4. Every 2 steps the lifts go up one pixel. At y = 0xA6 a lift starts again at 3. A player who is on a lift goes up too, and dies at y = 0xA5.
5. An egg or seed in the cell at x + 8, y - 8 goes to the player.
6. The time goes down by one every 10 steps. After 000 the life ends.
7. Every 3 steps (2 from level 32) one of five places for hens has its turn, one after the other, also a place without a hen.
8. On the ground: a jump, or a walk. Then the ladder.

A level starts with a bonus of `min(level + 1, 9)` hundred and a time of `9 - min(level / 16, 5)` hundred.

### The player

He starts at x = 0x64, y = 0x17. Left and right move him one pixel a step, from x = 1 to 0xEE. He stops at a solid cell beside his upper or lower half.

- **Edge**: when x is not a multiple of 8, and the cell under him is empty or not floor or ladder, he slips: 4 steps on in his direction, then down.
- **Ladder**: when x is a multiple of 8 and the cell at y + 1 is the left half of a ladder, up takes him one pixel up a step. Down works the same with the cell two rows lower. On a ladder he is in the air no more, so he catches a ladder in a jump. He leaves it to the side when (y + 1) is a multiple of 8, the cells beside him are free, and the cell under them has a code from 1 to 8.
- **Jump**: sideways he moves one pixel a step, in the direction that he had at the start. At x = 1 and 0xEE he turns round. Up and down he moves one pixel after a number of passes. The first pixel takes 256. Then the number starts at 150 and grows by 10, to 250. Then 256 passes without a move, then 250, and 10 fewer for each pixel down, to 40 at the least. A slip starts to fall after 256 passes, then 240. At y = 0xA7 a jump stops.
- **Walls**: on the way down, a floor cell beside the cell under his feet turns him round.
- **Landing**: when (y + 1) is a multiple of 8 and the cell under his feet is floor, or half of a ladder with floor beside it. It also works on the way up.
- **Lift**: he lands when x is from the lift's x - 9 to x + 9 and y is 10 to 15 more than the lift's. He then stands 17 above it.
- Below y = 0x10 he dies.

### The hens

A hen has a state: 1 left, 2 right, 3 down, 4 up. Its turn moves it 4 pixels. Each turn, a hen or not, takes the next byte of the ROM from address 1 to 255 and 0, as the random number. It starts at 0 in each level.

- **Walking**, when x is a multiple of 8: seed in the next cell makes it eat, which takes this turn and the next one. State 7 and 8 are eating to the left and right. If the next cell of the floor is not floor or ladder, it turns round.
- After the move, when x is not a multiple of 8 and bit 0 of the random number is 0, it looks for a ladder: up first when bit 1 is 0, else down first.
- **Climbing**, when y is a multiple of 8: if the ladder ends it turns round. After the move, when y is a multiple of 8 and bit 0 is 0, it looks for floor: right first when bit 1 is 0, else left first.

A hen at x, y has the player at px, py when x - 8 < px <= x + 5 and y < py <= y + 28. The original compares at each move of the hen, and after each pixel that he goes up or down.

### The duck

It has a speed in x and in y, from -5 to 5. Each move changes each speed by one towards the player, then adds it. At x = 0 or 0xEE and at y = 0x14 or 0xA6 it turns round with speed 5. In the cage it is at 8, 0x98. It has the player when both distances are less than 8 or 9: px - 8 < x <= px + 8 and py - 9 < y <= py + 9.

### Points

| What | Points |
|---|---|
| egg | `100 * (min(level / 4, 9) + 1)` |
| seed | 50. It also stops the bonus and the time for up to 255 steps |
| what is left of the bonus | 10 for each 10, one after the other |

Each change of the digit for ten thousands gives a life. There are 5 lives. The panel has a hat for each life after this one, 6 at most.

### Faults that stay

- Only a jump ends a ride on a lift. A player who walks off it is still taken up one pixel every 2 steps.
- The bonus gives 10 points once more after it is 0.
- The key 1 also jumps with redefined keys, because only the first five are asked for.
- A hen at the right edge is compared with a place that is too far left.

When a hen starts to eat at a place where it touches the player, the original leaves its loop with a wrong stack and runs into the ROM. The new game takes a life there.

## The rest of the game

- **Title**: the page, the table of scores, a tune the first time, a sentence. A line of text moves at 33000 T-states a pixel. S starts, R asks for keys, I shows the instructions. There, 1, 2 and 3 choose the keys, and S works when the sentence is over.
- **Start**: 12 frames open from the middle, in the colours, then in black. The question for the number of players comes in from the right, at 20000 T-states a pixel, 232 pixels. A key from 1 to 4 lets it go out, 240 pixels.
- **Level**: with more players, the player and the level come in. The level shows with nobody in it for 2.2 seconds, with a sentence at the start.
- **Level complete**: 0.05 seconds for each ten of the bonus. A second later four frames open in four parts, and the number of the next level goes past.
- **Life lost**: a tune and a sentence, then half a second. A message when the time was the reason. Then the next player who has a life.
- **Last life**: the message for the end, with the number of the player when there are more.
- **High score**: a player with more points than a line of the table gets that line and types a name of 9 letters.

## Sound

- **The beeper routine**, 0x9CA4: L times on and off, 26 * H + 47 T-states together. Every sound of play uses it with these numbers:

| What | H | L | When |
|---|---|---|---|
| walk left, right | 0x28 | 5, 6 | x is a multiple of 4 |
| climb, down | 0x1E | 0x14, 0x15 | y is a multiple of 4 |
| time | 4 | 2 | each count |
| in the air | 255 - y | 1 | each step |
| after an egg or seed | n modulo 32 + 6 | 2 | n goes down from 255 by one every 16 passes. A sound for each fourth |
| bonus | 0x1E | 4 | each count |

- **Tunes**: 0xAE0C (title) and 0xAE6A (a life lost). Pairs: length in tenths of a second, semitones above middle C. A length of 0 ends it.
- **Speech**: the interrupt sends numbers to port 0x9F, where a Fuller Orator has its SP0256-AL2 speech chip. The table at 0xC8C8 has the address of each sentence. A sentence is pairs: frames to wait, then the number of a sound (allophone) of the chip, 0 to 63. A wait of 0xFF ends it. The game waits for the end of a sentence at the places in the list above, also without the box. A new sentence is lost while one is spoken. Three tables have eight sentences each, one of which is taken by the refresh register: at the start of a level (0xB15F), on a lift (0xA399) and for a life lost (0xABEA).

## Controls

| Type | Up | Down | Left | Right | Jump |
|---|---|---|---|---|---|
| 1 | 2 | W | 9 | 0 | Z, M |
| 2 | 7 | 6 | 5 | 8 | 4, 9 |
| 3 | Q | A | O | P | M, 1 |

0x8250 has them, 12 bytes for each type: the bits of a half row that are not the key, and the high byte of its port. Type 1 is on at the start. The original has no joystick.
