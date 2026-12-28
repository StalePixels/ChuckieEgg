#!/usr/bin/env python3
"""Makes the 64 sounds of speech that the original's sentences are made of.

The original sends numbers from 0 to 63 to a speech chip, one for each sound (allophone) of
English. This program is a synthesiser of our own for them: a pulse or noise goes through
three resonators, whose frequencies are those of the sound. Nothing here comes from the
chip or from the tape.

usage: speech.py                 writes gfx/own/speech.bin
       speech.py say OUT.wav N@FRAMES ...   a sentence, to listen to
speech.bin has 64 records of page, offset and length (5 bytes), then the samples: signed,
one for each video line, 15600 in a second."""
import pathlib, struct, sys, wave
import numpy as np

TOP = pathlib.Path(__file__).resolve().parent.parent
RATE = 15600
PITCH = 112

# vowels and glides: ms, loudness, formants at the start and at the end
V = {
    5: (180, 1, (560, 840, 2400), (300, 2100, 2700)), 6: (150, 1, (740, 1180, 2500), (320, 2050, 2700)),
    7: (110, 1, (540, 1830, 2500), (530, 1800, 2500)), 12: (110, 1, (390, 1990, 2550), (390, 1950, 2550)),
    15: (110, .9, (600, 1200, 2450), (590, 1220, 2450)), 19: (140, .95, (300, 2200, 2950), (270, 2300, 3000)),
    20: (150, 1, (500, 1850, 2550), (310, 2200, 2800)), 22: (130, .95, (330, 1100, 2250), (300, 870, 2250)),
    23: (140, 1, (590, 860, 2450), (570, 840, 2450)), 24: (140, 1, (740, 1100, 2450), (730, 1090, 2450)),
    26: (140, 1, (680, 1730, 2450), (660, 1700, 2450)), 30: (120, .95, (440, 1030, 2250), (440, 1020, 2250)),
    31: (140, .95, (310, 900, 2250), (290, 830, 2250)), 32: (170, 1, (740, 1250, 2500), (400, 850, 2350)),
    53: (150, 1, (530, 900, 2400), (350, 780, 2350)),
    14: (100, .75, (320, 1050, 1500), (420, 1250, 1750)), 39: (100, .75, (330, 1100, 1550), (450, 1300, 1800)),
    51: (140, .95, (480, 1330, 1680), (470, 1320, 1660)), 52: (150, .95, (480, 1330, 1680), (460, 1300, 1640)),
    47: (180, .95, (560, 1750, 2350), (450, 1400, 1700)), 58: (180, 1, (540, 830, 2350), (440, 1200, 1700)),
    59: (180, 1, (720, 1100, 2400), (480, 1300, 1700)), 60: (180, .95, (320, 2150, 2800), (440, 1400, 1700)),
    45: (110, .75, (340, 1050, 2700), (400, 1150, 2650)), 62: (150, .85, (480, 950, 2600), (400, 850, 2700)),
    46: (110, .75, (290, 620, 2150), (400, 800, 2250)), 25: (90, .75, (280, 2250, 3000), (350, 2050, 2800)),
    49: (110, .75, (270, 2300, 3050), (350, 2050, 2800)),
}
# nasals: ms, formants
N = {11: (120, (270, 1500, 2550)), 56: (120, (270, 1550, 2600)), 16: (130, (260, 1000, 2250)), 44: (120, (280, 2000, 2600))}
# hisses: ms, centre, width, loudness of the noise, loudness of the voice
F = {
    37: (130, 2700, 1200, .55, 0), 38: (120, 2600, 1100, .35, .35), 40: (110, 4500, 5000, .22, 0),
    29: (110, 5200, 5000, .18, 0), 55: (120, 5900, 1700, .5, 0), 43: (120, 5800, 1700, .32, .4),
    35: (100, 4000, 5000, .1, .5), 18: (90, 4500, 5000, .08, .5), 54: (90, 4500, 5000, .08, .5),
}
H = {27: (90, (500, 1500, 2500)), 57: (100, (500, 1500, 2500)), 48: (110, (350, 800, 2300))}
# stops: silence in ms, then centre and width of the burst, its ms, breath in ms, 1 with voice
S = {
    8: (45, 1800, 900, 22, 35, 0), 41: (45, 1900, 900, 24, 45, 0), 42: (45, 2300, 1000, 22, 35, 0),
    9: (50, 900, 1200, 12, 45, 0), 13: (45, 4300, 2600, 18, 40, 0), 17: (45, 4300, 2600, 16, 12, 0),
    28: (45, 800, 1200, 8, 0, 1), 63: (35, 800, 1200, 8, 0, 1), 21: (45, 3600, 2400, 12, 0, 1), 33: (40, 3600, 2400, 12, 0, 1),
    34: (45, 1900, 1000, 16, 0, 1), 36: (40, 1700, 1000, 16, 0, 1), 61: (35, 1700, 1000, 14, 0, 1),
    50: (45, 2900, 1500, 75, 0, 0), 10: (40, 2800, 1500, 60, 0, 1),
}
rng = np.random.default_rng(1983)


def resonate(x, f, width):
    """One resonator with a gain of 1 at 0 Hz. f can change from sample to sample."""
    f = np.broadcast_to(f, x.shape)
    r = np.exp(-np.pi * width / RATE)
    c = -r * r
    b = 2 * r * np.cos(2 * np.pi * f / RATE)
    a = 1 - b - c
    y = np.zeros(len(x))
    y1 = y2 = 0.
    for n in range(len(x)):
        y0 = a[n] * x[n] + b[n] * y1 + c * y2
        y[n] = y0
        y1, y2 = y0, y1
    return y


def band(x, f, width):
    y = resonate(x, min(f, 7000), width)
    y = np.diff(np.concatenate(([0.], y)))
    return y / (np.abs(y).max() + 1e-9)


def samples(ms):
    return int(ms * RATE / 1000)


def pulses(n):
    """The voice: a soft pulse for each period."""
    p = RATE / PITCH
    at = np.arange(n) % p / p
    g = np.where(at < .45, .5 - .5 * np.cos(np.pi * at / .45), np.where(at < .6, np.cos(np.pi / 2 * (at - .45) / .15), 0))
    return np.diff(np.concatenate(([0.], g))) * 9 + rng.normal(0, .02, n)


def throat(x, start, end, widths=(70, 100, 160)):
    k = np.clip((np.arange(len(x)) / len(x) - .2) / .6, 0, 1)
    for a, b, w in zip(start, end, widths):
        x = resonate(x, a + (b - a) * k, w)
    x = resonate(x, 3500, 260)
    return x / (np.abs(x).max() + 1e-9)


def edges(x, up=8, down=14):
    x = x.copy()
    u, d = min(samples(up), len(x) // 2), min(samples(down), len(x) // 2)
    x[:u] *= np.linspace(0, 1, u)
    x[-d:] *= np.linspace(1, 0, d)
    return x


def allophone(n):
    if n < 5:
        return np.zeros(0)
    if n in V:
        ms, loud, a, b = V[n]
        return edges(throat(pulses(samples(ms)), a, b) * loud)
    if n in N:
        ms, f = N[n]
        x = throat(pulses(samples(ms)), f, f, (60, 300, 300))
        return edges(x * .6)
    if n in H:
        ms, f = H[n]
        return edges(throat(rng.normal(0, 1, samples(ms)), f, f, (200, 200, 250)) * (.35 if n != 48 else .3), 20, 20)
    if n in F:
        ms, f, w, hiss, voice = F[n]
        x = band(rng.normal(0, 1, samples(ms)), f, w) * hiss
        if voice:
            x = x + throat(pulses(samples(ms)), (250, 1500, 2500), (300, 1400, 2500)) * voice
        return edges(x, 18, 18)
    gap, f, w, ms, breath, voice = S[n]
    quiet = np.zeros(samples(gap))
    if voice:
        quiet = throat(pulses(samples(gap)), (200, 900, 2300), (220, 1000, 2300), (60, 300, 300)) * .25
    burst = band(rng.normal(0, 1, samples(ms)), f, w) * .6 * np.linspace(1, .3, samples(ms))
    x = np.concatenate((edges(quiet, 5, 5), burst))
    if breath:
        x = np.concatenate((x, throat(rng.normal(0, 1, samples(breath)), (500, 1500, 2500), (500, 1500, 2500), (200, 200, 250)) * np.linspace(.3, .05, samples(breath))))
    return edges(x, 1, 6)


def main():
    all_ = [np.clip(np.round(allophone(n) * 60), -63, 63).astype(np.int8) for n in range(64)]
    if sys.argv[1:2] == ['say']:
        out = np.zeros(0)
        for w in sys.argv[3:]:
            n, t = map(int, w.split('@'))
            piece = np.zeros(t * RATE // 50)
            s = all_[n][:len(piece)]
            piece[:len(s)] = s
            out = np.concatenate((out, piece))
        with wave.open(sys.argv[2], 'wb') as f:
            f.setparams((1, 2, RATE, 0, 'NONE', ''))
            f.writeframes((out * 400).astype('<i2').tobytes())
        return
    at, head, body = 64 * 5, b'', b''
    for s in all_:
        head += struct.pack('<BHH', at >> 13, at & 8191, len(s))
        body += s.tobytes()
        at += len(s)
    out = head + body
    out += bytes(-len(out) % 8192)
    (TOP / 'gfx/own/speech.bin').write_bytes(out)
    print(len(out) // 8192, 'pages')


main()
