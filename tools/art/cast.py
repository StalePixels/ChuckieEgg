#!/usr/bin/env python3
"""Paints the player, the duck and the hens: art/cast/*.png."""
from common import *

P, N, D = (CAST[k][0] for k in ('player', 'hen', 'duck'))


def look(t):
    """For each pixel: None outside, 'line' in a gap that the ink closes in, else its
    light from 0 to 3, for a sun at the upper left."""
    w = len(t[0])
    out = [[None] * w for _ in t]
    seen, todo = set(), [(x, y) for x in range(-1, w + 1) for y in (-1, 16)] + [(x, y) for y in range(16) for x in (-1, w)]
    while todo:
        x, y = todo.pop()
        if (x, y) in seen or not (-1 <= x <= w and -1 <= y <= 16) or (0 <= x < w and 0 <= y < 16 and t[y][x]):
            continue
        seen.add((x, y))
        todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    at = lambda x, y: 0 <= x < w and 0 <= y < 16 and t[y][x]
    for y in range(16):
        for x in range(w):
            if t[y][x]:
                v = 2
                if not at(x, y - 1) or not at(x - 1, y):
                    v = 3
                if not at(x, y + 1) or not at(x + 1, y):
                    v -= 1
                if not at(x, y + 1) and not at(x + 1, y):
                    v = 0
                out[y][x] = v
            elif (x, y) not in seen:
                out[y][x] = 'line'
    return out


def ramp(first, n):
    return lambda v: first + min(n - 1, v * n // 4 if n < 4 else v)


def player(t, n):
    hatc, skin, shirt, blue, boot = ramp(P + 1, 4), ramp(P + 5, 3), ramp(P + 8, 3), ramp(P + 11, 4), ramp(P + 15, 3)
    side, left = n < 8, 4 <= n < 8
    up = 0 if side else -1                  # on a ladder the hat is one row lower and the feet one higher
    out = []
    for y, row in enumerate(look(t)):
        o = []
        for x, v in enumerate(row):
            if v is None:
                o.append(CLEAR)
            elif v == 'line':
                o.append(P)
            elif y <= 3:
                o.append(P + 9 if y == 3 else hatc(v))
            elif y == 4:
                o.append(hatc(3 if x < 8 else 2))
            elif y <= 6:
                o.append(skin(v) if side else (boot(1) if 5 < x < 10 else skin(2)))
            elif y == 7:
                o.append(skin(1) if side else shirt(v))
            elif side:
                arm = (x <= 6) if not left else (x >= 9)
                if y <= 8:
                    o.append(shirt(v))
                elif y <= 11 and arm:
                    o.append(shirt(v) if y < 11 else skin(2))
                elif y <= 12:
                    o.append(blue(v))
                else:
                    o.append(boot(v))
            else:
                if x < 5 or x > 10:
                    o.append(skin(2) if x in (3, 4, 11, 12) and y in (6, 7, 10, 11) else shirt(v))
                elif y == 8:
                    o.append(shirt(v))
                elif y <= 11:
                    o.append(P + 9 if x in (6, 9) and y == 9 else blue(v))
                else:
                    o.append(boot(v))
        out.append(o)
    return out


def duck(t, n):
    right = n < 10
    out = []
    for y, row in enumerate(look(t)):
        o = []
        for x, v in enumerate(row):
            u = x if right else 15 - x
            if v is None:
                gap = 0 < y and 2 < y < 14 and 0 < u < 13 and any(t[y][k] for k in range(x)) and any(t[y][k] for k in range(x + 1, 16)) and t[y - 1][x]
                o.append(D + 1 if gap and y > 8 else CLEAR)
            elif v == 'line':
                o.append(D + 8 if y < 4 else D + 1)
            elif y <= 4 and u >= 12:
                o.append(D + 7 if v > 1 else D + 6)
            else:
                o.append(D + 1 + v + (y < 10))
        out.append(o)
    return out


def hen(t, n):
    body = ramp(N + 1, 4)
    out = []
    eats, back = n >= 6, n in (2, 3)
    left = n in (0, 4, 6)
    cols = [x for x in range(16) if any(t[y][x] for y in range(7, 12))]
    for y, row in enumerate(look(t)):
        o = []
        for x, v in enumerate(row):
            u = x if left else 15 - x           # from the side of the beak
            if v is None:
                o.append(CLEAR)
            elif v == 'line':
                o.append(N)
            elif eats:
                if y >= 12 and u >= 9 or y >= 13 and u >= 8:
                    o.append(N + 8 if v else N + 7)
                elif y >= 11 and u < 9:
                    o.append(N + 10 + (x + y) % 3)
                elif u < 2 or (y >= 9 and u < 4):
                    o.append(N + 8 if y != 6 else N + 6)
                elif u == 2 and y == 6:
                    o.append(N + 6)
                else:
                    o.append(body(v))
            elif y >= 12 and not (n in (4, 5) and y == 12):
                o.append(N + 8 if v else N + 7)
            elif back:
                o.append(N + 6 if y == 0 else N + 5 if y == 1 and x in (6, 9) else body(v))
            elif y == 0:
                o.append(N + 6)
            elif y <= 2:
                head = [k for k in range(16) if t[1][k]]
                front = (x - min(head)) if left else (max(head) - x)
                o.append(N + 8 if front < (2 if n < 2 else 1) and y == 1 or n in (4, 5) and front < 1 else body(3))
            else:
                o.append(body(v))
        out.append(o)
    return out


for name, paint, first in (('player', None, 0), ('hen', hen, 0)):
    b = original('cast/' + name)
    out = []
    for n in range(len(b) // 16):
        t = b[16 * n:16 * n + 16]
        f = paint or (duck if 8 <= n < 12 else player)
        out += f(t, n)
    save('cast/' + name, out, cast_palette())
