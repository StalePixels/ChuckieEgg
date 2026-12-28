#!/usr/bin/env python3
"""build/art.png: the painted tiles and figures beside the original's, enlarged."""
from common import *

Z = 5
im = Image.new('RGB', (1500, 1000), (30, 24, 40))


def put(name, w, h, columns, x0, y0, n0=0, count=None):
    b, a = original(name), Image.open(TOP / 'art' / (name + '.png'))
    p = a.getpalette()
    count = count or len(b) // h
    for k in range(count):
        n = n0 + k
        cx, cy = x0 + k % columns * (w + 2) * Z, y0 + k // columns * (2 * h + 3) * Z
        for y in range(h):
            for x in range(w):
                v = a.getpixel((x, n * h + y))
                if v != CLEAR:
                    im.paste(tuple(p[3 * v:3 * v + 3]), (cx + x * Z, cy + y * Z, cx + x * Z + Z, cy + y * Z + Z))
                if b[n * h + y][x]:
                    im.paste((200, 200, 200), (cx + x * Z, cy + (y + h + 1) * Z, cx + x * Z + Z, cy + (y + h + 1) * Z + Z))


put('cast/player', 16, 16, 16, 5, 5)
put('cast/hen', 16, 16, 8, 100, 185)
put('tiles/low', 8, 8, 10, 830, 185, 1, 5)
put('tiles/high', 8, 8, 16, 830, 290, 0x28, 16)
put('tiles/low', 8, 8, 28, 5, 400, 0x41, 56)
put('loader/font', 8, 8, 28, 5, 640, 0, 66)
im.save(TOP / 'build/art.png')
