#!/usr/bin/env python3
"""lockstep.py NAME ...: plays scenarios of test/rules/rules.py on an emulated Next, and compares
the state at each step with the log of the original. It needs the logs of rules.py.
-k compares the logs that are there."""
import concurrent.futures, os, statistics, sys
import next as nx

sys.path.insert(0, str(nx.TOP / 'test/rules'))
STEPS = int(os.environ.get('CHUCKIE_STEPS', '1500'))


def expected(line):
    """The bytes of game_t that the original's line has, and None for what it does not say."""
    f = line.split()
    s, a, o = bytes.fromhex(f[3]), bytes.fromhex(f[4]), bytes.fromhex(f[5])
    t, m = bytes.fromhex(f[6]), f[7]
    v = lambda x: o[1 + x - 0x3F]
    e = list(s[:4]) + [None] + list(a[:4]) + [None, a[5], o[0]] + [v(k) for k in range(0x3F, 0x4E)]
    lift = v(0x50)
    e += [lift] + ([v(0x51), v(0x54)] if lift != 255 else [None, None]) + [v(0x55), v(0x56)] + [v(0x57 + k) for k in range(20)]
    e += [v(0x6B), v(0x6C), v(0x6E), v(0x70)] + list(t)
    return e, m, int(f[2])


def one(name):
    log = nx.OUT / f'{name}.log'
    level, eggs = SCENES[name]
    out = nx.OUT / f'{name}.next'
    env = dict(CHUCKIE_MAP=str(nx.TOP / f'build/{nx.BUILD}/tmp/ChuckieEgg.map'), CHUCKIE_OUT=str(out), CHUCKIE_KEYS=str(nx.OUT / f'{name}.keys'),
               CHUCKIE_LEVEL=str(level), CHUCKIE_EGGS=str(eggs), CHUCKIE_STEPS=str(STEPS))
    if '-k' not in sys.argv:
        nx.run('lock-' + name, 'seconds 900', nx.TOP / 'test/next/lockstep.lua', env)
    theirs = [l for l in open(log) if l[0] == 'S']
    ours = open(out).read().split('\n')[:-1]
    took, orig = [], []
    for n, (a, b) in enumerate(zip(theirs, ours)):
        e, m, t = expected(a)
        f = b.split()
        g = bytes.fromhex(f[2])
        bad = [k for k in range(65) if e[k] is not None and e[k] != g[k]]
        if bad or m != f[3]:
            return f'{name}: DIFFERENT at step {n + 1}: ' + ', '.join(f'byte {k}: {e[k]:02x}, here {g[k]:02x}' for k in bad)
        took.append(int(f[1])), orig.append(t)
    n = len(took) - 1
    a = [y - x for x, y in zip(took, took[1:])]
    b = [(y - x) / 3.5 for x, y in zip(orig, orig[1:])]
    k = [i for i in range(n) if b[i] < 300000]
    return f'{name}: same, {n + 1} steps. A step takes {statistics.mean(b[i] for i in k) / 1000:.2f} ms in the original, {statistics.mean(a[i] for i in k) / 1000:.2f} ms here'


SCENES = {}
for l in open(nx.TOP / 'test/rules/scenes.txt'):
    n, level, eggs = l.split()
    SCENES[n] = (int(level), int(eggs))
if __name__ == '__main__':
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('CHUCKIE_JOBS', '3'))) as pool:
        for t in pool.map(one, [a for a in sys.argv[1:] if a != '-k']):
            print(t, flush=True)
