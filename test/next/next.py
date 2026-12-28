#!/usr/bin/env python3
"""next.py NAME ...: runs the program on an emulated Next with the pinesy harness.

Each scenario in the table below has a plan for play.lua, with times from the first page of
the program. CHUCKIE_HARNESS is the folder of pinesy-harness, CHUCKIE_BUILD the build
(release)."""
import concurrent.futures, os, pathlib, re, subprocess, sys

TOP = pathlib.Path(__file__).resolve().parent.parent.parent
OUT = TOP / 'build/test'
BUILD = os.environ.get('CHUCKIE_BUILD', 'release')

TITLE = '0.3 keys S\n0.6 keys \n1.0 keys S\n9.5 keys \n11.5 keys 1\n12 keys \n'      # to the first level, at about 14.3

# name: (plan for play.lua, seconds from the first page, times of the snapshots)
SCENES = {
    'first': (TITLE + '18 keys 9\n18.4 keys 9Z\n18.6 keys 9\n19 keys 0\n', 21, (0.2, 4, 9.7, 10.3, 11.4, 15, 18.5, 20)),
    'instructions': ('0.3 keys S\n0.6 keys \n9 keys I\n9.2 keys \n12 keys 2\n12.2 keys \n', 15, (11, 14)),
    'redefine': ('0.3 keys S\n0.6 keys \n9 keys R\n9.2 keys \n10 keys P\n10.2 keys \n11 keys L\n11.2 keys \n12 keys L\n12.2 keys \n'
                 '12.6 keys Z\n12.8 keys \n13.2 keys X\n13.4 keys \n13.8 keys M\n14 keys \n', 16, (10.5, 15)),
}
for n in range(1, 9):
    SCENES[f'level{n}'] = (TITLE + f'8 all {n - 1}\n', 18, (17,))
    SCENES[f'level{n + 8}'] = (TITLE + f'8 all {n + 7}\n', 18, (17,))
    SCENES[f'level{n + 16}'] = (TITLE + f'8 all {n + 15}\n', 18, (17,))
# five hens at the higher speed, the duck, two lifts, and jumps with speech
SCENES['worst'] = (TITLE + '8 all 37\n16.7 keys 0Z\n', 24, (18, 19))
# scenes for the screenshots
SCENES['shot1'] = (TITLE + '17 keys 92\n17.6 keys 2\n', 20.5, (18.4, 19, 19.6, 20.2))
SCENES['shot3'] = (TITLE + '8 all 2\n17 keys 0Z\n17.5 keys 0\n18 keys \n', 19, (17.2, 17.35, 17.5, 17.7))
SCENES['shot22'] = (TITLE + '8 all 21\n17 keys 0Z\n17.5 keys 0\n17.8 keys \n', 20, (17.2, 17.4, 17.6, 18.5))
# one egg, at the left of the start: the end of a level
SCENES['complete'] = (TITLE + '8 eggs 1\n17.2 keys 9\n20 keys \n', 29, (19.5, 20.5, 21.2, 21.7, 22.3, 24, 26.5, 28.5))
# level 2 with one life, and a walk into the gap: the end of a game. Then a name for the table
SCENES['over'] = (TITLE + '8 all 1\n8 lives 1\n16.8 set g 57 1\n16.8 set g 54 1\n17.2 keys 9\n19 keys \n34 keys D\n34.2 keys \n35.5 keys $\n35.7 keys \n', 41, (18, 26, 29.5, 33, 35, 40))
SCENES['two'] = (TITLE.replace('keys 1', 'keys 2') + '8 all 1\n8 lives 2\n19.2 keys 9\n21 keys \n', 36, (13, 14, 18, 30, 34))


def run(name, lines, probe=None, env=None, quick=True, tape=True):
    OUT.mkdir(parents=True, exist_ok=True)
    scn = OUT / f'{name}.scn'
    scn.write_text(f'put {TOP}/build/{BUILD}/ChuckieEgg.nex /chuckie/chuckie.nex\n' +
                   (f'put {TOP}/original/egg.tap /chuckie/egg.tap\n' if tape else '') + 'autostart .cd "/chuckie"\n' +
                   ('autostart MOVE "egg.tap" TO "Chuckie Egg.tap"\n' if tape else '') + 'autostart .nexload chuckie.nex\ntimeout 1500\n' +
                   ('no-network\n' if tape else 'live cdn.nextbestnetwork.com\n') +
                   ('mame -nothrottle\n' if quick else '') + lines + '\n')
    link = TOP / 'original/egg.tap'
    if not link.exists():
        link.write_bytes((TOP / 'original/Chuckie Egg.tap').read_bytes())
    e = dict(os.environ, PINESY_HARNESS_RUNS=str(TOP / 'build/runs'), **(env or {}))
    if probe:
        e['PINESY_HARNESS_PROBE'] = str(probe)
    r = subprocess.run([os.environ['CHUCKIE_HARNESS'] + '/run.py', str(scn)], env=e, capture_output=True, text=True)
    return TOP / 'build/runs' / name / 'latest', r


def symbols():
    out = {}
    for l in open(TOP / f'build/{BUILD}/tmp/ChuckieEgg.map'):
        m = re.match(r'_(\w+)\s+= \$([0-9A-F]+) ;', l)
        if m:
            out[m[1]] = int(m[2], 16)
    return out


START = 11.0                    # seconds from the start of the machine to the first page, at the most


def play(name, sixty=False):
    """Runs a scenario. Returns the folder with the snapshots and the log of play.lua."""
    if name == 'download':      # no tape on the card: at real speed, from the server
        where, r = run(name, 'seconds 45\nsnap 12 16 20 25 30 44', quick=False, tape=False)
        return where, '', r
    plan, seconds, snaps = SCENES[name]
    out = OUT / f'{name}.play'
    env = dict(CHUCKIE_MAP=str(TOP / f'build/{BUILD}/tmp/ChuckieEgg.map'), CHUCKIE_OUT=str(out), CHUCKIE_PLAN=plan + f'{seconds} end',
               CHUCKIE_SNAPS=' '.join(map(str, snaps)), CHUCKIE_60='1' if sixty else '0')
    if os.environ.get('CHUCKIE_SOUND'):
        env['CHUCKIE_LEVELS'] = str(OUT / f'{name}.levels')
    where, r = run(name, f'seconds {START + seconds + 5}', TOP / 'test/next/play.lua', env)
    return where, out, r


if __name__ == '__main__':
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('CHUCKIE_JOBS', '3'))) as pool:
        for n, (where, out, r) in zip(sys.argv[1:], pool.map(lambda n: play(n, '60' in os.environ.get('CHUCKIE_HZ', '')), sys.argv[1:])):
            print(n, where, out, r.returncode if r.returncode else '')
