#!/usr/bin/env python3
"""build/levels.png: every level as the game shows it, in one of its three palettes, to look
at the colours. usage: levels.py [ROUND]"""
import struct, sys
from common import *

d = next((TOP / 'original').glob('*.tap')).read_bytes()
at = lambda a: 1674 + a - 0x8214
part = int(sys.argv[1]) if len(sys.argv) > 1 else 0
low, high = (Image.open(TOP / f'art/tiles/{n}.png') for n in ('low', 'high'))
cast = {n: Image.open(TOP / f'art/cast/{n}.png') for n in ('player', 'hen')}
common = common_palette()
scenes = (TOP / 'gfx/own/scenes.bin').read_bytes()
sheet = Image.new('RGB', (4 * 260, 2 * 196))
rgb = lambda c: tuple(grey(v) for v in c)
for n in range(8):
    im = Image.open(TOP / f'build/scene{n}.png').convert('RGB')
    page, off = struct.unpack_from('<BH', scenes, 3 * (60 + 3 * n + part))
    raw = scenes[page * 8192 + off:][:192]
    base = scenes[(lambda q: q[0] * 8192 + q[1])(struct.unpack_from('<BH', scenes, 3 * (60 + 3 * n))):][:192]
    colour = lambda r, k: (r[2 * k] >> 5, r[2 * k] >> 2 & 7, (r[2 * k] & 3) << 1 | r[2 * k + 1])
    if part:
        to = {rgb(colour(base, k)): rgb(colour(raw, k)) for k in range(16, 96)}
        im.putdata([to.get(p, p) for p in im.getdata()])
    pal = list(common)
    pal[128:144] = [colour(raw, k) for k in range(16)]

    def tile(c, x, y):
        t = low if c < 128 else high
        for r in range(8):
            for q in range(8):
                v = t.getpixel((q, c % 128 * 8 + r))
                if v != CLEAR:
                    im.putpixel((x + q, y + r), rgb(pal[v]))

    def figure(name, k, x, y):
        t = cast[name]
        for r in range(16):
            for q in range(16):
                v = t.getpixel((q, 16 * k + r))
                if v != CLEAR and x + q < 256:
                    im.putpixel((x + q, y + r), rgb(cast_palette()[v]))

    for r in range(21):
        for c in range(32):
            v = d[at(0xB3B0) + 672 * n + 32 * r + c]
            if v:
                tile(v, 8 * c, 184 - 8 * r)
    hens = d[at(0x9470) + 21 * n:][:21]
    for k in range(hens[0] // 4):
        x, y, s, _ = hens[1 + 4 * k:5 + 4 * k]
        figure('hen', s - 1, x, 191 - y - 15)
    figure('player', 0, 0x64, 191 - 0x17)
    figure('player', 8, 8, 191 - 0x98)
    sheet.paste(im, (n % 4 * 260, n // 4 * 196))
sheet.resize((2080, 784), 0).save(TOP / 'build/levels.png')
