#!/usr/bin/env python3
"""sound.py LEVELS OUT.wav: turns the log of play.lua (CHUCKIE_SOUND=1 with next.py) into a WAV."""
import sys, wave
import numpy as np
rows = [l.split() for l in open(sys.argv[1]) if len(l.split()) == 2]
start = [float(t) for t, _ in rows[:100]]             # in the tune: a frame each
RATE = round(len(rows[0][1]) / 2 * 99 / (start[99] - start[0]))
out = np.full(int((float(rows[-1][0]) + 1) * RATE), 128, np.int32)
for t, d in rows:
    b = np.frombuffer(bytes.fromhex(d), np.uint8)
    n = int(float(t) * RATE)
    out[n:n + len(b)] = b[:len(out) - n]
print(len(rows), 'frames with sound, levels', out.min(), 'to', out.max())
with wave.open(sys.argv[2], 'wb') as f:
    f.setparams((1, 2, RATE, 0, 'NONE', ''))
    f.writeframes(((out - 128) * 250).astype('<i2').tobytes())
