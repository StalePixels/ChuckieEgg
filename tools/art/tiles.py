#!/usr/bin/env python3
"""Paints the tiles and letters: art/tiles/*.png and art/loader/font.png."""
from common import *

E, S, C, H = (COMMON[k][0] for k in ('egg', 'seed', 'cage', 'hat'))


def ink(t, x, y):
    return 0 <= x < 8 and 0 <= y < 8 and t[y][x]


def letter(t, code):
    return [[64 + y if t[y][x] else SHADOW if ink(t, x - 1, y - 1) else CLEAR for x in range(8)] for y in range(8)]


def block(t, code):
    return [[64 + y if t[y][x] else CLEAR for x in range(8)] for y in range(8)]


def egg(t, code):
    """A ball of light: the nearer to the upper left, the lighter."""
    ys = [y for y in range(8) if any(t[y])]
    cy, h = (ys[0] + ys[-1]) / 2, (ys[-1] - ys[0] + 1) / 2
    out = []
    for y in range(8):
        row = []
        for x in range(8):
            d = ((x - 2.6) / 4.6) ** 2 + ((y - cy + h * .45) / (h * 1.55)) ** 2
            row.append(E + max(0, min(5, round(5.4 - 5.6 * d))) if t[y][x] else CLEAR)
        out.append(row)
    return out


def seed(t, code):
    return [[S + min(4, max(1, 6 - y + (x + y) % 3)) if t[y][x] else S if y > 5 and ink(t, x, y - 1) else CLEAR
             for x in range(8)] for y in range(8)]


def floor(t, code):
    """The three rows of ink are bricks: light on top, a face below, and joints."""
    out = [[CLEAR] * 8 for _ in range(8)]
    for y in (0, 2, 4):
        for x in range(8):
            top = {0: 7, 2: 5, 4: 4}[y]
            on = t[y][x]
            out[y][x] = FLOOR + (top if on else 2)
            out[y + 1][x] = FLOOR + (top - 2 if on and t[y][(x + 1) % 8] else top - 3 if on else 1)
    for x in range(8):
        out[6][x] = FLOOR
    return out


def ladder(t, code):
    out = []
    for y in range(8):
        row = []
        for x in range(8):
            rail = x in (2, 3) if code == 1 else x in (4, 5)
            if not t[y][x]:
                v = SHADOW if y == 5 and (x > 3 if code == 1 else x < 4) else CLEAR
            elif rail:
                v = LADDER + (6 if x in (2, 4) else 3)
            else:
                v = LADDER + (5 if y == 3 else 2)
            row.append(v)
        out.append(row)
    return out


def cage(t, code):
    return [[C + (4 if not ink(t, x - 1, y) and not ink(t, x, y - 1) else 3 if not ink(t, x - 1, y) else 2 if not ink(t, x + 1, y) else 1)
             if t[y][x] else CLEAR for x in range(8)] for y in range(8)]


def hat(t, code):
    row = {2: 3, 3: 4, 4: 2}
    return [[H + row.get(y, 1) if t[y][x] else H if y and ink(t, x, y - 1) else CLEAR for x in range(8)] for y in range(8)]


def painter(code):
    if code in (1, 2):
        return ladder
    if code == 3 or code == 0xB7:
        return egg
    if code == 4:
        return seed
    if code == 5:
        return floor
    if 0xA8 <= code <= 0xB5:
        return cage
    if code == 0xB6:
        return hat
    if 0x80 <= code <= 0x8E:
        return block
    return letter


def sheet(name, first, paint):
    b = original(name)
    out = []
    for n in range(len(b) // 8):
        out += paint(first + n)(b[8 * n:8 * n + 8], first + n)
    save(name, out, common_palette())


sheet('tiles/low', 0, painter)
sheet('tiles/high', 128, painter)
sheet('loader/font', 0x60, lambda c: block)
