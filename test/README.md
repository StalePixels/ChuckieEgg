# Tests

The original runs in MAME's 48K Spectrum, and this game in its Next. Both give a log of their state at each step of the main loop, and the logs must be equal.

| Variable | |
|---|---|
| `CHUCKIE_ROMS` | the folder of MAME's ROM sets, with `spectrum` |
| `CHUCKIE_HARNESS` | the folder of pinesy-harness |
| `CHUCKIE_BUILD` | `release` or `debug`: the NEX for `test/next`. `release` is the default |
| `PINESY` | the emulator, for the original |

The tape must be in `original/`. Logs go to `build/test/`.

- `rules/rules.py [-k] [-t] [NAME ...]` compares `src/rules`, compiled for this computer, with the original. `rules/scenes.txt` has the scenarios: a level, a number of eggs, and keys that come from the name. `-k` uses the logs that are there. Name only the scenarios that you need.
- `rules/time.py` fits the `T_` values of `rules.c` to what `rules.py -t` writes. It needs numpy.
- `next/lockstep.py NAME ...` plays scenarios on the Next, with the logs of `rules.py`. It compares the state and the time of a step.
- `next/next.py NAME ...` runs the scenarios in it, which take snapshots.
- `next/play.lua` is the probe for a run with a plan of keys and changes. It logs the state and the time of each picture.

In the scenario `one39` the original runs into its ROM, so its log is short.
