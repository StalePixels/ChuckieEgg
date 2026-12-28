#!/usr/bin/env python3
"""Fits the T_ times of src/rules/rules.c to the logs of rules.py -t. Needs numpy."""
import glob, pathlib
import numpy as np
np.seterr(all="ignore")
OUT = pathlib.Path(__file__).resolve().parent.parent.parent / 'build/test'
NAMES = 'PASS AIR PLAYER CLIMB CLIMB_LOOK NONE DUCK LIFT HEN COUNT SCORE NONE AIR_UP SHIFT'.split()
rows = [list(map(int, l.split())) for f in glob.glob(str(OUT / '*.times')) for l in open(f)]
a = np.array([r for r in rows if r[1] == 130 and r[0] < 400000], float)
took, parts, ours = a[:, 0], a[:, 1:15], a[:, 17]
# the sounds have an exact time: ours without the parts
import re
src = (OUT.parent.parent / 'src/rules/rules.c').read_text()
now = {k: int(v) for k, v in re.findall(r'#define T_(\w+) (\d+)', src)}
now['NONE'] = 0
now['AIR'] = now['PASS_AIR'] - now['PASS']
have = parts @ np.array([now[n] for n in NAMES], float)
beeps = ours - have
use = [i for i, n in enumerate(NAMES) if n != 'NONE']
x, *_ = np.linalg.lstsq(parts[:, use], took - beeps, rcond=None)
left = took - beeps - parts[:, use] @ x
for i, v in zip(use, x):
    print(f'{NAMES[i]:12} {v:9.0f}   now {now[NAMES[i]]}')
for i in np.argsort(-abs(left))[:6]:
    print('far off:', int(left[i]), a[i].astype(int))
print(f'{len(a)} steps, mean {took.mean():.0f}, error: rms {left.std():.0f}, largest {abs(left).max():.0f}; now: mean {(ours - took).mean():.0f}, rms {(ours - took).std():.0f}')
