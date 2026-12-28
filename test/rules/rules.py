#!/usr/bin/env python3
"""rules.py [-k] [-t] [NAME ...]: plays src/rules beside the original.

Each scenario is a level and random keys. The original plays it in MAME and logs its
state, and host.c compares each step. -k uses the logs that are there. -t also writes
what each step did and how long it took in the original, for time.py.
CHUCKIE_ROMS is the folder of MAME's ROM sets."""
import concurrent.futures, os, pathlib, random, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
TOP = HERE.parent.parent
OUT = TOP / 'build/test'
TAPE = TOP / 'original/Chuckie Egg.tap'
STEPS = 3500

# scenes.txt has a name, a level from 0, and a number of eggs in each line. The keys come from the name's
# number and the kind of the scenario.
SCENES = {}
for l in open(HERE / 'scenes.txt'):
    n, level, eggs = l.split()
    SCENES[n] = (int(level), int(eggs), int(level) + {'l': 0, 'o': 100, 't': 200}[n[0]])


def script(seed):
    r = random.Random(seed)
    step, out, side = 1, ['1 '], '0'
    while step < STEPS:
        step += r.choice((8, 16, 30, 60, 100, 150))
        what = r.random()
        if what < .30:
            side = r.choice('90')
            keys = side
        elif what < .55:
            keys = side + 'Z'
        elif what < .62:
            keys = 'Z'
        elif what < .80:
            keys = '2' + r.choice(('', '9', '0'))
        elif what < .92:
            keys = 'W' + r.choice(('', '9', '0'))
        else:
            keys = ''
        out.append(f'{step} {keys}')
        if 'Z' in keys and r.random() < .7:
            step += 4
            out.append(f'{step} {keys.replace("Z", "")}')
    return '\n'.join(out) + '\n'


def run(name, keep, times):
    level, eggs, seed = SCENES[name]
    keys, log = OUT / f'{name}.keys', OUT / f'{name}.log'
    if not (keep and log.exists()):
        keys.write_text(script(seed))
        env = dict(os.environ, CHUCKIE_KEYS=str(keys), CHUCKIE_LOG=str(log), CHUCKIE_LEVEL=str(level),
                   CHUCKIE_EGGS=str(eggs), CHUCKIE_STEPS=str(STEPS))
        subprocess.run([str(HERE / 'original.sh')], env=env, stdout=subprocess.DEVNULL, check=False)
    a = [str(OUT / 'host'), str(TAPE), str(log), str(keys), str(level), str(eggs)]
    if times:
        a.append(str(OUT / f'{name}.times'))
    return name, subprocess.run(a, capture_output=True, text=True).stdout.strip()


def main():
    args = sys.argv[1:]
    keep, times = '-k' in args, '-t' in args
    names = [a for a in args if a[0] != '-'] or list(SCENES)
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(['cc', '-O1', '-Wall', '-fsanitize=address,undefined', '-DHOST', '-I', str(TOP / 'src/rules'),
                    str(HERE / 'host.c'), str(TOP / 'src/rules/rules.c'), '-o', str(OUT / 'host')], check=True)
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        for name, text in pool.map(lambda n: run(n, keep, times), names):
            print(f'{name}: {text}')
            bad += not text.startswith('same')
    sys.exit(bad > 0)


main()
