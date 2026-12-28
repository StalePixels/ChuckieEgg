#!/usr/bin/env python3
"""Decodes every item of map.json from the original file, and checks the map.

Writes PNGs, tunes and the speech lists to build/map/. It stops when an item is outside the
file, when a pointer leads to no list, or when a list does not end where the next one
starts. It then lists the bytes that are in no item, and the items that nothing uses."""
import json, pathlib, sys
from PIL import Image

TOP = pathlib.Path(__file__).resolve().parent.parent.parent
OUT = TOP / 'build/map'
tape = (TOP / 'original/Chuckie Egg.tap').read_bytes()
items = json.loads((TOP / 'tools/map/map.json').read_text())
by_id = {i['id']: i for i in items}


def stop(text):
    sys.exit(f'check.py: {text}')


def data(i):
    b = b''
    for p in i['pieces']:
        if p['offset'] + p['length'] > len(tape):
            stop(f"{i['id']} is outside the file")
        b += tape[p['offset']:p['offset'] + p['length']]
    return b


def save(i, im, zoom=2):
    f = OUT / (i['id'] + '.png')
    f.parent.mkdir(parents=True, exist_ok=True)
    im.resize((im.width * zoom, im.height * zoom), 0).save(f)


def bits(im, b, x, y, width):
    for r in range(len(b) // width):
        for c in range(width * 8):
            if b[r * width + c // 8] >> (7 - c % 8) & 1:
                im.putpixel((x + c, y + r), 255)


def tiles(i, b):
    if len(b) != 8 * i['count']:
        stop(f"{i['id']}: {len(b)} bytes for {i['count']} tiles")
    im = Image.new('L', (16 * 9, (i['count'] + 15) // 16 * 9), 70)
    for t in range(i['count']):
        im.paste(0, (t % 16 * 9, t // 16 * 9, t % 16 * 9 + 8, t // 16 * 9 + 8))
        bits(im, b[8 * t:8 * t + 8], t % 16 * 9, t // 16 * 9, 1)
    save(i, im, 4)


def sprites(i, b):
    if len(b) != 32 * i['count'] or len(i['names']) != i['count']:
        stop(f"{i['id']}: size")
    im = Image.new('L', (17 * i['count'], 16), 70)
    for n in range(i['count']):
        im.paste(0, (17 * n, 0, 17 * n + 16, 16))
        bits(im, b[32 * n:32 * n + 32], 17 * n, 0, 2)
    save(i, im, 4)


def page(i, b):
    w, h = i['width'], i['height']
    if len(b) != w * h:
        stop(f"{i['id']}: {len(b)} bytes for {w} x {h}")
    font = by_id['loader/font' if i['id'] == 'loader/page' else 'tiles/all']
    f, first = data(font), font['first']
    im = Image.new('L', (8 * w, 8 * h), 0)
    for n, t in enumerate(b):
        y = n // w if i.get('top_first') else h - 1 - n // w
        if first <= t < first + font['count']:
            bits(im, f[8 * (t - first):8 * (t - first) + 8], n % w * 8, y * 8, 1)
        elif first == 0:
            stop(f"{i['id']}: code {t} is no tile")
    save(i, im)


def tune(i, b):
    if len(b) % 2 or b[-2] or 0 in b[:-2:2]:
        stop(f"{i['id']}: the tune does not end at its end")
    f = OUT / (i['id'] + '.txt')
    f.parent.mkdir(parents=True, exist_ok=True)
    f.write_text(''.join(f'{b[n] / 10} s, {b[n + 1]} semitones above middle C\n' for n in range(0, len(b) - 2, 2)))


def hens(i, b):
    if len(b) != 21 * i['count']:
        stop('hens: size')
    for n in range(i['count']):
        r = b[21 * n:21 * n + 21]
        if r[0] % 4 or r[0] > 20:
            stop('hens: count')
        for k in range(5):
            x, y, state, zero = r[1 + 4 * k:5 + 4 * k]
            if state not in (0, 1, 2, 3, 4) or zero:
                stop(f'hens: level {n + 1}, hen {k + 1}')


def lifts(i, b):
    for n in range(i['count']):
        low, high, x, y = b[4 * n:4 * n + 4]
        if x == 255:
            continue
        line = (high & 0x18) << 3 | (low & 0xE0) >> 2 | high & 7
        if (low & 31) * 8 != x or 191 - line != y:
            stop(f'lifts: level {n + 1}')


def words(i, b):
    lists = by_id['speech/lists']
    first, d = int(lists['address'], 16), data(lists)
    at = first
    text = []
    for n in range(i['count']):
        p = b[2 * n] | b[2 * n + 1] << 8
        if p != at:
            stop(f'speech: list {n + 1} is at {p:04X}, and the one before ends at {at:04X}')
        said = []
        while d[at - first] != 255:
            said.append((d[at - first], d[at - first + 1]))
            if said[-1][1] > 63:
                stop(f'speech: list {n + 1} has word {said[-1][1]}')
            at += 2
        at += 2
        text.append(f'{n + 1}: ' + ' '.join(f'{w}@{t}' for t, w in said) + '\n')
    (OUT / 'speech').mkdir(parents=True, exist_ok=True)
    (OUT / 'speech/lists.txt').write_text(''.join(text))
    if at != first + len(d):
        stop(f'speech: the last list ends at {at:04X}')


def keys(i, b):
    for n in range(0, len(b), 2):
        if bin(b[n] ^ 31).count('1') != 1 or bin(b[n + 1] ^ 255).count('1') != 1:
            stop(f'keys: {n}')


kinds = dict(tiles=tiles, sprites=sprites, page=page, tune=tune, hens=hens, lifts=lifts, words=words, keys=keys)
used = bytearray(len(tape))
for i in items:
    b = data(i)
    if i['kind'] in kinds:
        kinds[i['kind']](i, b)
    for p in i['pieces']:
        for n in range(p['offset'], p['offset'] + p['length']):
            if used[n]:
                stop(f"{i['id']} has byte {n}, which another item has")
            used[n] = 1
print(f'{len(items)} items, no error')
n = 0
while n < len(used):
    m = n
    while m < len(used) and not used[m]:
        m += 1
    if m > n:
        print(f'in no item: {n}:{m - n}')
    n = max(m, n + 1)
idle = [i for i in items if i['kind'] == 'unused']
print('not used by the game:', ', '.join(f"{i['id']} {i['pieces'][0]['length']}" for i in idle))
