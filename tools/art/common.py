"""What the paint programs share: the original's pixels, the palettes, and the PNGs.

A colour is (red, green, blue), each from 0 to 7. Indexes of the common palette:
0 black, 1 to 62 things, 63 the shadow of letters, 64 to 127 eight ramps of eight for
letters: the row of a letter gives the step. The palette of a scene has the floor from
128, the ladders from 136, and its own colours from 144 to 223. 227 is transparent."""
import json, pathlib
from PIL import Image

TOP = pathlib.Path(__file__).resolve().parent.parent.parent
CLEAR = 227

COMMON = {
    'egg': (1, [(3, 2, 2), (5, 4, 3), (6, 5, 4), (7, 6, 5), (7, 7, 6), (7, 7, 7)]),
    'seed': (7, [(3, 2, 0), (5, 3, 0), (6, 4, 0), (7, 5, 1), (7, 6, 3)]),
    'cage': (12, [(2, 1, 0), (4, 2, 0), (5, 4, 1), (7, 6, 2), (7, 7, 5)]),
    'box': (22, [(1, 0, 0), (2, 0, 0), (3, 0, 0)]),
    'hat': (17, [(3, 1, 0), (4, 2, 0), (6, 4, 1), (7, 6, 2), (7, 1, 1)]),
}
SHADOW = 63
FLOOR, LADDER = 128, 136
# white, yellow, green, cyan, magenta, red, blue, orange
RAMPS = [
    [(7, 7, 7), (7, 7, 7), (7, 7, 7), (6, 7, 7), (6, 6, 7), (5, 6, 7), (5, 5, 7), (4, 5, 6)],
    [(7, 7, 5), (7, 7, 3), (7, 7, 1), (7, 6, 0), (7, 6, 0), (7, 5, 0), (6, 4, 0), (6, 3, 0)],
    [(6, 7, 5), (5, 7, 3), (4, 7, 2), (3, 7, 1), (2, 6, 1), (1, 5, 1), (1, 5, 1), (1, 4, 1)],
    [(6, 7, 7), (5, 7, 7), (4, 7, 7), (3, 7, 7), (2, 6, 7), (1, 5, 6), (1, 5, 6), (0, 4, 5)],
    [(7, 6, 7), (7, 5, 7), (7, 4, 7), (7, 3, 7), (6, 2, 6), (6, 2, 6), (5, 1, 5), (4, 1, 5)],
    [(7, 5, 4), (7, 4, 3), (7, 3, 2), (7, 2, 1), (6, 1, 1), (6, 1, 0), (5, 0, 0), (4, 0, 0)],
    [(5, 6, 7), (4, 5, 7), (4, 5, 7), (3, 4, 7), (2, 3, 7), (2, 3, 6), (2, 2, 6), (1, 2, 5)],
    [(7, 6, 4), (7, 6, 3), (7, 5, 2), (7, 5, 1), (7, 4, 0), (6, 3, 0), (6, 3, 0), (5, 2, 0)],
]
GREEN = [(1, 1, 0), (0, 2, 1), (1, 3, 1), (1, 4, 1), (2, 5, 2), (3, 6, 2), (5, 7, 3), (6, 7, 5)]
PINK = [(1, 0, 1), (3, 0, 2), (4, 1, 3), (5, 1, 4), (6, 2, 5), (7, 3, 6), (7, 5, 7), (7, 6, 7)]

CAST = {
    'player': (1, [(1, 0, 0), (4, 2, 0), (6, 4, 0), (7, 6, 1), (7, 7, 4),      # 1 line, 2-5 hat
                   (5, 3, 2), (7, 5, 3), (7, 6, 5),                            # 6-8 skin
                   (4, 0, 0), (6, 1, 1), (7, 3, 2),                            # 9-11 shirt
                   (0, 1, 3), (1, 2, 5), (2, 4, 7), (4, 6, 7),                 # 12-15 trousers
                   (2, 1, 0), (4, 2, 1), (5, 3, 2)]),                          # 16-18 boots, hair
    'hen': (32, [(1, 1, 2), (3, 4, 5), (4, 6, 6), (6, 7, 7), (7, 7, 7),        # 32 line, 33-36 feathers
                 (5, 1, 1), (7, 2, 1),                                         # 37-38 comb
                 (5, 3, 0), (7, 5, 0), (7, 6, 2),                              # 39-41 beak, legs
                 (3, 2, 0), (6, 4, 0), (7, 6, 1)]),                            # 42-44 seed
    'duck': (48, [(3, 1, 0), (5, 3, 0), (7, 5, 0), (7, 6, 0), (7, 7, 2), (7, 7, 5),
                  (6, 2, 0), (7, 3, 0), (1, 0, 0)]),                           # 54-55 beak, 56 eye
    'lift': (64, [(1, 1, 2), (3, 3, 4), (4, 5, 5), (6, 6, 7), (7, 7, 7), (5, 2, 0), (7, 5, 1)]),
}


def grey(v):
    return round(v * 255 / 7)


def table(sets):
    p = [(0, 0, 0)] * 256
    for first, colours in sets.values():
        p[first:first + len(colours)] = colours
    p[CLEAR] = (7, 0, 7)
    return p


def common_palette():
    p = table(COMMON)
    p[SHADOW] = (0, 0, 0)
    for n, r in enumerate(RAMPS):
        p[64 + 8 * n:72 + 8 * n] = r
    p[FLOOR:FLOOR + 8] = GREEN
    p[LADDER:LADDER + 8] = PINK
    return p


def cast_palette():
    return table(CAST)


def original(picture):
    """The rows of a picture of gfx/pictures.json, as lists of 0 and 1."""
    t = json.loads((TOP / 'gfx/pictures.json').read_text())
    p = next(p for p in t['pictures'] if p['id'] == picture)
    r = next(r for r in t['regions'] if r['name'] == p['region'])
    at = r['pieces'][0]['offset'] + int(p['address'], 16) - int(r['first'], 16)
    w = p['width_bytes']
    d = next((TOP / 'original').glob('*.tap')).read_bytes()
    return [[d[at + y * w + x // 8] >> (7 - x % 8) & 1 for x in range(8 * w)] for y in range(p['height'] * p['count'])]


def save(name, rows, palette):
    im = Image.new('P', (len(rows[0]), len(rows)))
    im.putpalette([grey(v) for c in palette for v in c])
    im.putdata([v for r in rows for v in r])
    f = TOP / 'art' / (name + '.png')
    f.parent.mkdir(parents=True, exist_ok=True)
    im.save(f)
