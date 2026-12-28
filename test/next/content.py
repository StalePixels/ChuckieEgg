#!/usr/bin/env python3
"""content.py [FILE ...]: looks for bytes of the original in the NEX and in every file that git
would take. It stops with an error when it finds some.

It takes each run of 12 bytes of the tape that has at least 6 different values. Two ordinary
terms of English and of the Spectrum are allowed."""
import pathlib, subprocess, sys

TOP = pathlib.Path(__file__).resolve().parent.parent.parent
tape = (TOP / 'original/Chuckie Egg.tap').read_bytes()
N = 12
ALLOWED = b' instructions ', b' CAPS SHIFT '
seen = {}
for i in range(len(tape) - N):
    w = tape[i:i + N]
    if len(set(w)) >= 6 and not any(w.lower() in a.lower() for a in ALLOWED):
        seen.setdefault(w, i)
files = [pathlib.Path(f) for f in sys.argv[1:]]
if not files:
    out = subprocess.run(['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard'], cwd=TOP, capture_output=True, text=True).stdout
    files = [TOP / f for f in out.split('\0') if f and (TOP / f).is_file()] + sorted(TOP.glob('build/release/*.nex'))
bad = 0
for f in files:
    d = f.read_bytes()
    hits = [(i, seen[d[i:i + N]]) for i in range(len(d) - N) if d[i:i + N] in seen]
    if hits:
        bad += 1
        print(f, len(hits), 'runs, first at', hits[0][0], 'from the tape at', hits[0][1], d[hits[0][0]:hits[0][0] + N])
print(len(files), 'files,', bad, 'with bytes of the original')
sys.exit(bad > 0)
