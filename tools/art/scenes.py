#!/usr/bin/env python3
"""Paints the backgrounds, which are wholly our own, and packs them in gfx/own/scenes.bin.

Scene 0 to 7 are the levels, 8 the title, 9 the board for the other pages. Each is 256 x
192, with the panel in the top 24 rows. scenes.bin has: a table with a page and an offset
(3 bytes) for the 6 parts of each scene, then of its palettes. A part is 8K, packed with
zx7. The palettes are 3 for each scene, for the rounds of the game: day, dusk and night,
each 96 colours of 2 bytes for the indexes 128 to 223."""
import math, random, struct, subprocess, sys, tempfile
from PIL import ImageDraw
from common import *

W, H = 256, 192
random.seed(1983)


class Scene:
    def __init__(self, floor, ladder, sky):
        self.floor, self.ladder = floor, ladder
        self.im = Image.new('RGB', (W, H), sky)
        self.d = ImageDraw.Draw(self.im)

    def box(self, x, y, w, h, c):
        self.d.rectangle((x, y, x + w - 1, y + h - 1), fill=c)

    def poly(self, p, c):
        self.d.polygon(p, fill=c)

    def ball(self, x, y, r, c, ry=None):
        ry = ry or r
        self.d.ellipse((x - r, y - ry, x + r, y + ry), fill=c)

    def line(self, x0, y0, x1, y1, c, w=1):
        self.d.line((x0, y0, x1, y1), fill=c, width=w)

    def dot(self, at, c):
        x, y = int(at[0]), int(at[1])
        if 0 <= x < W and 0 <= y < H:
            self.im.putpixel((x, y), c)

    def bands(self, y, colours, h):
        for n, c in enumerate(colours):
            self.box(0, y + n * h, W, h, c)

    def stars(self, n, y1, cs):
        for _ in range(n):
            self.dot((random.randrange(W), random.randrange(26, y1)), random.choice(cs))

    def panel(self, dark=(1, 0, 1), mid=(2, 0, 1), light=(3, 1, 1), edge=(4, 2, 1)):
        self.box(0, 0, W, 24, mid)
        self.box(0, 0, W, 1, light)
        self.box(0, 8, W, 8, dark)
        self.box(0, 8, W, 1, (0, 0, 0))
        self.box(0, 15, W, 1, mid)
        self.box(0, 23, W, 1, (0, 0, 0))
        self.box(0, 22, W, 1, dark)


def planks(s, y0, y1, step, cs, seam, light):
    x, n = 0, 0
    while x < W:
        w = step + (n * 5) % 7 - 3
        s.box(x, y0, w, y1 - y0, cs[n % len(cs)])
        s.box(x, y0, 1, y1 - y0, light)
        s.box(x + w - 1, y0, 1, y1 - y0, seam)
        for k in range(2):
            ky = y0 + 12 + (n * 37 + k * 71) % max(1, y1 - y0 - 24)
            s.ball(x + w // 2, ky, 2, seam, 3)
            s.dot((x + w // 2, ky), light)
            s.line(x + w // 2 - 3, ky - 12, x + w // 2 - 3, ky + 9, seam)
        x += w
        n += 1


def window(s, x, y, w, h, frame, sky):
    s.box(x - 3, y - 3, w + 6, h + 6, frame[0])
    s.box(x - 2, y - 2, w + 4, h + 4, frame[1])
    s.box(x, y, w, h, sky[0])
    for n, c in enumerate(sky[1:]):
        s.box(x, y + (n + 1) * h // len(sky), w, h - (n + 1) * h // len(sky), c)


def bars(s, x, y, w, h, frame):
    s.box(x + w // 2 - 1, y, 2, h, frame[1])
    s.box(x, y + h // 2 - 1, w, 2, frame[1])
    s.box(x - 5, y + h + 3, w + 10, 3, frame[1])
    s.box(x - 5, y + h + 6, w + 10, 1, frame[0])


def nest(s, x, y):
    s.box(x, y, 40, 26, (1, 0, 0))
    s.box(x, y, 40, 2, (3, 1, 0))
    s.box(x, y, 2, 26, (3, 1, 0))
    s.box(x + 38, y, 2, 26, (2, 1, 0))
    s.box(x, y + 21, 40, 5, (2, 1, 0))
    s.ball(x + 20, y + 20, 15, (3, 2, 0), 5)
    for k in range(-12, 13, 4):
        s.line(x + 20 + k, y + 18, x + 20 + k + 3, y + 23, (2, 1, 0))


def hen_house():
    s = Scene(GREEN, PINK, (1, 0, 0))
    planks(s, 24, H, 19, [(1, 1, 0), (2, 1, 0), (1, 1, 0)], (1, 0, 0), (2, 1, 0))
    fr = ((1, 0, 0), (3, 1, 0))
    window(s, 178, 82, 42, 34, fr, [(0, 0, 2), (0, 1, 3), (1, 1, 3)])
    s.ball(208, 93, 6, (4, 4, 4))
    s.ball(205, 91, 5, (0, 0, 2))
    s.poly([(178, 116), (178, 108), (190, 104), (204, 109), (220, 105), (220, 116)], (0, 1, 1))
    bars(s, 178, 82, 42, 34, fr)
    for x, y in ((60, 62), (104, 62), (60, 140), (150, 140), (194, 140)):
        nest(s, x, y)
    for y in (48, 126):
        s.box(0, y, W, 7, (2, 1, 0))
        s.box(0, y, W, 1, (3, 2, 1))
        s.box(0, y + 6, W, 1, (1, 0, 0))
        s.box(0, y + 7, W, 2, (0, 0, 0))
    return s


def hay(s, x, y, w=34, h=20):
    s.box(x, y, w, h, (2, 1, 0))
    s.box(x, y, w, 2, (3, 2, 1))
    s.box(x, y + h - 2, w, 2, (1, 1, 0))
    s.box(x + w - 1, y, 1, h, (1, 0, 0))
    for k in range(3, w - 2, 5):
        s.line(x + k, y + 4 + k % 3, x + k + 2, y + h - 5 - k % 4, (1, 1, 0))
        s.line(x + k + 2, y + 3, x + k + 1, y + 8, (3, 2, 1))
    for k in (w // 4, 3 * w // 4):
        s.box(x + k, y, 1, h, (1, 0, 0))


def loft():
    s = Scene([(1, 0, 0), (2, 1, 0), (4, 2, 0), (5, 3, 0), (6, 4, 1), (7, 5, 1), (7, 6, 2), (7, 7, 4)],
              [(1, 0, 0), (3, 0, 0), (4, 1, 0), (5, 1, 0), (6, 2, 1), (7, 3, 2), (7, 5, 4), (7, 6, 5)], (0, 1, 1))
    for y in range(24, H, 9):
        s.box(0, y, W, 9, [(0, 1, 1), (1, 1, 1)][(y // 9) & 1])
        s.box(0, y + 8, W, 1, (0, 0, 1))
        for x in range((y * 7) % 60, W, 71):
            s.box(x, y, 1, 8, (0, 0, 1))
    s.ball(128, 66, 24, (0, 0, 0))
    s.ball(128, 66, 22, (1, 2, 2))
    s.ball(128, 66, 19, (2, 3, 5))
    s.ball(138, 74, 11, (3, 4, 5), 4)
    s.ball(119, 62, 9, (3, 4, 5), 3)
    s.box(127, 45, 3, 43, (1, 2, 2))
    s.box(107, 65, 43, 3, (1, 2, 2))
    beam, lit, low = (1, 1, 0), (2, 2, 1), (0, 0, 0)
    for x0, y0, x1, y1 in ((-4, 110, 128, 22), (260, 110, 128, 22)):
        s.line(x0, y0 + 3, x1, y1 + 3, low, 9)
        s.line(x0, y0, x1, y1, beam, 8)
        s.line(x0, y0 - 3, x1, y1 - 3, lit, 1)
    s.box(0, 108, W, 8, beam)
    s.box(0, 108, W, 1, lit)
    s.box(0, 116, W, 2, low)
    for x in (30, 218):
        s.box(x, 108, 8, 84, beam)
        s.box(x, 108, 1, 84, lit)
        s.box(x + 8, 116, 2, 76, low)
    for x, y in ((0, 172), (36, 172), (18, 152), (150, 172), (186, 172), (222, 172), (168, 152), (204, 152), (186, 132), (88, 172)):
        hay(s, x, y)
    return s


def farmyard():
    s = Scene([(1, 0, 0), (2, 0, 0), (4, 1, 0), (5, 1, 0), (6, 2, 1), (7, 3, 1), (7, 5, 2), (7, 6, 4)],
              [(1, 1, 0), (2, 2, 0), (4, 3, 0), (5, 4, 0), (6, 5, 1), (7, 6, 2), (7, 7, 4), (7, 7, 6)], (1, 0, 2))
    s.bands(24, [(0, 0, 2), (1, 0, 2), (1, 0, 3), (2, 0, 3), (2, 1, 3), (3, 1, 3), (3, 1, 2), (4, 2, 2), (4, 2, 1)], 13)
    s.ball(70, 128, 22, (5, 3, 1))
    s.ball(70, 128, 18, (5, 4, 1))
    for x, y, w in ((150, 52, 26), (170, 58, 34), (30, 68, 30), (54, 63, 20), (214, 84, 24)):
        s.ball(x, y, w, (2, 1, 3), 3)
    s.poly([(0, 136)] + [(x, 132 - int(9 * math.sin(x / 31) + 5 * math.sin(x / 13))) for x in range(0, 257, 4)] + [(256, 192), (0, 192)], (1, 0, 2))
    s.poly([(0, 150)] + [(x, 146 - int(7 * math.sin(x / 44 + 2))) for x in range(0, 257, 4)] + [(256, 192), (0, 192)], (1, 1, 1))
    s.poly([(196, 142), (201, 92), (213, 92), (218, 142)], (0, 0, 1))
    s.poly([(199, 92), (207, 80), (215, 92)], (1, 0, 1))
    s.box(204, 112, 5, 7, (4, 3, 1))
    for a in (20, 110, 200, 290):
        r = math.radians(a)
        x1, y1 = 207 + 36 * math.cos(r), 90 + 36 * math.sin(r)
        s.line(207, 90, x1, y1, (0, 0, 0), 2)
        ox, oy = -7 * math.sin(r), 7 * math.cos(r)
        for k in range(8, 37, 7):
            px, py = 207 + k * math.cos(r), 90 + k * math.sin(r)
            s.line(px, py, px + ox, py + oy, (1, 0, 1))
        s.line(207 + 8 * math.cos(r) + ox, 90 + 8 * math.sin(r) + oy, x1 + ox, y1 + oy, (1, 0, 1))
    s.poly([(104, 146), (104, 118), (124, 102), (144, 118), (144, 146)], (1, 0, 0))
    s.poly([(100, 120), (124, 100), (148, 120), (144, 120), (124, 104), (104, 120)], (2, 0, 1))
    s.box(118, 128, 12, 18, (0, 0, 0))
    s.box(120, 112, 8, 6, (4, 3, 1))
    s.box(0, 160, W, 32, (0, 1, 0))
    for x in range(0, W, 17):
        s.box(x + 3, 150, 5, 24, (2, 1, 1))
        s.box(x + 3, 150, 1, 24, (3, 1, 1))
        s.poly([(x + 3, 150), (x + 5, 147), (x + 7, 150)], (2, 1, 1))
    for y in (156, 166):
        s.box(0, y, W, 3, (2, 1, 1))
        s.box(0, y, W, 1, (3, 1, 1))
    for x in range(0, W, 5):
        s.line(x, 191, x + (x * 7) % 5 - 2, 178 + (x * 3) % 6, (1, 2, 0) if x % 3 else (0, 2, 0))
    return s


def tree(s, x, y, h, r, c):
    dark, mid, light, bark = c
    s.poly([(x - 5, y), (x - 2, y - h), (x + 3, y - h), (x + 6, y)], bark[0])
    s.line(x - 3, y, x - 1, y - h, bark[1])
    s.line(x, y - h + 4, x - r // 2, y - h - r // 3, bark[0], 3)
    s.line(x, y - h + 4, x + r // 2, y - h - r // 3, bark[0], 3)
    pts = [(-.7, -.2, .55), (.7, -.2, .55), (0, -.7, .7), (-.35, .1, .5), (.35, .1, .5)]
    for dx, dy, q in pts:
        s.ball(x + dx * r, y - h - r * .3 + dy * r, q * r, dark)
    for dx, dy, q in pts:
        s.ball(x + dx * r - 2, y - h - r * .3 + dy * r - 3, q * r * .75, mid)
    for dx, dy, q in pts[:4]:
        s.ball(x + dx * r - 5, y - h - r * .3 + dy * r - 6, q * r * .35, light)


def orchard():
    s = Scene([(1, 0, 0), (2, 1, 1), (3, 2, 1), (4, 3, 2), (5, 4, 2), (6, 5, 3), (7, 6, 4), (7, 7, 5)],
              [(0, 1, 2), (0, 2, 3), (1, 3, 4), (1, 4, 5), (2, 5, 6), (3, 6, 7), (5, 7, 7), (6, 7, 7)], (0, 1, 2))
    s.bands(24, [(0, 1, 2), (0, 1, 2), (1, 2, 3), (1, 2, 3), (1, 3, 3), (2, 3, 3), (2, 3, 3)], 18)
    for x, y, w in ((40, 46, 30), (60, 41, 20), (180, 60, 34), (206, 55, 22)):
        s.ball(x, y, w, (1, 2, 3) if x < 100 else (2, 3, 3), 4)
    far = ((0, 1, 2), (0, 2, 2), (0, 2, 2), ((0, 1, 1), (0, 1, 1)))
    for x in range(8, 270, 34):
        tree(s, x, 142, 22, 20, far)
    s.box(0, 138, W, 54, (0, 1, 1))
    near = ((0, 1, 0), (0, 2, 0), (1, 2, 0), ((1, 0, 0), (2, 1, 0)))
    for x, r in ((30, 34), (116, 30), (212, 36)):
        tree(s, x, 178, 50, r, near)
        for k in range(9):
            a = k * 2.4
            ax, ay = x + math.cos(a) * r * (.3 + .07 * k), 178 - 60 - r * .1 + math.sin(a) * r * (.2 + .06 * k)
            s.ball(ax, ay, 2, (3, 0, 0))
            s.dot((int(ax) - 1, int(ay) - 1), (5, 2, 1))
    s.box(0, 176, W, 16, (0, 1, 0))
    for x in range(0, W, 4):
        s.line(x, 191, x + (x * 5) % 5 - 2, 174 + (x * 7) % 7, (0, 2, 0) if x % 3 else (1, 2, 0))
    return s


def barrel(s, x, y):
    s.ball(x + 14, y + 17, 15, (1, 0, 0), 20)
    s.box(x + 3, y, 23, 35, (2, 1, 0))
    s.ball(x + 14, y + 17, 14, (2, 1, 0), 19)
    s.box(x + 6, y + 1, 3, 33, (3, 2, 0))
    s.box(x + 20, y + 2, 5, 31, (1, 1, 0))
    for k in (6, 26):
        s.box(x + 1, y + k, 27, 3, (1, 1, 2))
        s.box(x + 5, y + k, 5, 3, (3, 3, 4))
    s.ball(x + 14, y + 1, 11, (3, 2, 1), 2)


def cellar():
    s = Scene([(0, 0, 1), (1, 1, 2), (2, 2, 3), (2, 3, 4), (3, 4, 5), (4, 5, 6), (5, 6, 7), (6, 7, 7)],
              [(1, 0, 0), (3, 1, 0), (4, 2, 0), (6, 3, 0), (7, 4, 0), (7, 5, 1), (7, 6, 3), (7, 7, 5)], (1, 1, 1))
    for r, y in enumerate(range(24, H, 14)):
        x = -((r * 13) % 24)
        while x < W:
            w = 20 + (x * 7 + r * 11) % 13
            c = [(1, 1, 1), (1, 1, 2), (1, 1, 1), (2, 1, 1)][(x * 3 + r * 5) % 4]
            s.box(x, y, w, 14, c)
            s.box(x, y, w, 1, (2, 2, 2))
            s.box(x, y + 12, w, 2, (0, 0, 1))
            s.box(x + w - 1, y, 1, 14, (0, 0, 1))
            x += w
    for x in (48, 176):
        s.box(x, 74, 52, 118, (0, 0, 1))
        s.ball(x + 25.5, 74, 26, (0, 0, 1), 24)
        s.box(x + 6, 78, 40, 114, (0, 0, 0))
        s.ball(x + 25.5, 78, 20, (0, 0, 0), 18)
        for k in range(9):
            a = math.pi * (k + .5) / 9
            cx, cy = x + 25.5 + 29 * math.cos(a), 75 - 27 * math.sin(a)
            s.ball(cx, cy, 5, (2, 2, 2))
            s.ball(cx + 1, cy + 1, 4, (1, 1, 2))
        for y in range(84, 192, 14):
            for q in (-7, 52):
                s.box(x + q, y, 7, 12, (1, 1, 2))
                s.box(x + q, y, 7, 1, (2, 2, 2))
    for x in (112, 136, 4):
        s.box(x + 2, 96, 3, 9, (1, 1, 1))
        s.ball(x + 3, 92, 7, (3, 1, 0), 9)
        s.ball(x + 3, 93, 5, (5, 2, 0), 7)
        s.ball(x + 3, 95, 2, (7, 5, 1), 4)
    for x, y in ((104, 157), (132, 157), (118, 122), (0, 157), (228, 157), (228, 122)):
        barrel(s, x, y)
    return s


def night():
    s = Scene(GREEN[:1] + [(0, 2, 2), (0, 3, 2), (1, 4, 3), (1, 5, 4), (2, 6, 5), (4, 7, 6), (6, 7, 7)],
              [(1, 0, 1), (2, 1, 3), (3, 2, 4), (4, 2, 5), (5, 3, 6), (6, 4, 7), (7, 6, 7), (7, 7, 7)], (0, 0, 1))
    s.bands(24, [(0, 0, 1), (0, 0, 1), (0, 0, 2), (0, 0, 2), (0, 1, 2), (0, 1, 3), (1, 1, 3), (1, 2, 3)], 15)
    s.stars(90, 125, [(2, 2, 4), (3, 3, 5), (4, 4, 6), (2, 2, 3)])
    s.ball(196, 62, 25, (1, 1, 3))
    s.ball(196, 62, 21, (4, 4, 4))
    s.ball(193, 60, 18, (5, 5, 4))
    for x, y, r in ((186, 54, 4), (202, 66, 5), (195, 74, 3), (206, 52, 2), (184, 68, 2)):
        s.ball(x, y, r, (4, 4, 4))
    s.poly([(0, 140), (40, 112), (74, 134), (118, 104), (160, 138), (214, 116), (256, 140), (256, 192), (0, 192)], (0, 1, 2))
    s.poly([(118, 104), (110, 110), (118, 114), (126, 110)], (1, 2, 3))
    s.box(0, 146, W, 24, (0, 1, 2))
    for y in range(148, 170, 4):
        s.box(196 - (y * 7) % 13 - 8, y, 26 - (y * 3) % 9, 1, (4, 4, 4))
        for x in range((y * 11) % 40, W, 47):
            s.box(x, y + 1, 14, 1, (1, 2, 3))
    s.poly([(0, 170), (60, 158), (120, 166), (256, 162), (256, 192), (0, 192)], (0, 1, 1))
    s.poly([(26, 166), (26, 144), (62, 144), (62, 162)], (0, 0, 1))
    s.poly([(20, 146), (34, 130), (56, 130), (68, 146)], (1, 0, 1))
    s.box(52, 124, 6, 12, (1, 0, 1))
    for x in (32, 48):
        s.box(x, 150, 8, 8, (5, 4, 1))
        s.box(x + 3, 150, 1, 8, (0, 0, 1))
        s.box(x, 153, 8, 1, (0, 0, 1))
    for x in (90, 104, 232, 246, 220):
        for k in range(4):
            s.poly([(x - 9 + k, 172 - k * 9), (x, 154 - k * 9), (x + 9 - k, 172 - k * 9)], (0, 1, 0))
    return s


def gear(s, x, y, r, c, back):
    for k in range(10):
        a = k * math.pi / 5 + .1
        s.line(x, y, x + (r + 4) * math.cos(a), y + (r + 4) * math.sin(a), c[0], 6)
    s.ball(x, y, r, c[0])
    s.ball(x, y, r - 2, c[1])
    s.ball(x, y, r // 2, c[0])
    s.ball(x, y, r // 4, back)


def factory():
    s = Scene([(1, 0, 0), (2, 2, 0), (3, 3, 0), (4, 4, 0), (5, 5, 1), (6, 6, 1), (7, 7, 3), (7, 7, 6)],
              [(1, 0, 1), (3, 0, 1), (4, 0, 1), (5, 1, 2), (6, 1, 2), (7, 2, 3), (7, 5, 5), (7, 6, 6)], (1, 1, 2))
    for y in range(24, H, 28):
        for x in range(0, W, 32):
            s.box(x, y, 32, 28, [(1, 1, 2), (0, 1, 2)][(x // 32 + y // 28) & 1])
            s.box(x, y, 32, 1, (1, 2, 3))
            s.box(x + 31, y, 1, 28, (0, 0, 1))
            for px, py in ((2, 3), (28, 3), (2, 24), (28, 24)):
                s.box(x + px, y + py, 2, 2, (2, 2, 3))
    c = ((1, 1, 1), (2, 2, 2))
    gear(s, 60, 86, 24, c, (0, 0, 1))
    gear(s, 100, 104, 14, ((1, 1, 2), (2, 2, 3)), (0, 0, 1))
    gear(s, 210, 70, 20, c, (0, 0, 1))
    for x in (20, 150, 238):
        s.box(x, 24, 9, 168, (1, 2, 2))
        s.box(x + 1, 24, 2, 168, (3, 4, 4))
        s.box(x + 7, 24, 2, 168, (0, 1, 1))
        for y in (58, 118, 170):
            s.box(x - 2, y, 13, 6, (2, 3, 3))
            s.box(x - 2, y + 5, 13, 1, (0, 1, 1))
    s.box(150, 40, 97, 9, (1, 2, 2))
    s.box(150, 41, 97, 2, (3, 4, 4))
    s.box(150, 47, 97, 2, (0, 1, 1))
    for y in (140,):          # a belt with crates
        s.box(0, y, W, 4, (2, 2, 3))
        s.box(0, y + 4, W, 9, (0, 0, 1))
        s.box(0, y + 13, W, 3, (1, 1, 2))
        for x in range(4, W, 18):
            s.ball(x + 4, y + 8, 4, (2, 2, 3))
            s.ball(x + 4, y + 8, 1, (0, 0, 1))
        for x in range(12, W, 36):
            s.box(x - 8, y - 11, 17, 11, (2, 1, 0))
            s.box(x - 8, y - 11, 17, 1, (3, 2, 1))
            s.box(x - 8, y - 6, 17, 1, (1, 0, 0))
    for x in (178,):
        s.box(x, 88, 40, 30, (1, 1, 1))
        s.box(x, 88, 40, 1, (3, 3, 3))
        s.ball(x + 12, 102, 8, (4, 4, 4))
        s.line(x + 12, 102, x + 17, 97, (4, 0, 0), 2)
        for k, q in enumerate(((4, 0, 0), (4, 3, 0), (0, 3, 0))):
            s.ball(x + 30, 94 + 8 * k, 2, q)
    return s


def winter():
    s = Scene([(0, 1, 2), (1, 2, 4), (2, 3, 5), (3, 4, 6), (4, 5, 7), (5, 6, 7), (6, 7, 7), (7, 7, 7)],
              [(1, 0, 0), (3, 0, 0), (4, 0, 0), (5, 1, 0), (6, 1, 1), (7, 2, 1), (7, 5, 4), (7, 7, 6)], (1, 1, 2))
    s.bands(24, [(1, 1, 2), (1, 1, 3), (1, 1, 3), (1, 2, 3), (1, 2, 3), (2, 2, 3), (2, 2, 3)], 17)
    s.poly([(0, 130), (46, 74), (84, 116), (128, 62), (178, 120), (216, 84), (256, 126), (256, 192), (0, 192)], (1, 2, 3))
    for x, y, q in ((46, 74, 18), (128, 62, 22), (216, 84, 15)):
        s.poly([(x, y), (x - q, y + q * 1.2), (x - q // 2, y + q), (x, y + q * 1.4), (x + q // 2, y + q), (x + q, y + q * 1.2)], (3, 3, 4))
    s.poly([(0, 138)] + [(x, 134 - int(6 * math.sin(x / 27))) for x in range(0, 257, 4)] + [(256, 192), (0, 192)], (2, 2, 3))
    for x, y, q in ((20, 172, 1.0), (52, 160, .7), (96, 170, .9), (150, 162, .75), (184, 174, 1.1), (232, 168, .95)):
        s.box(x - 2, y - 4, 5, 10, (1, 0, 0))
        for k in range(4):
            r = (22 - 4 * k) * q
            yy = y - k * 14 * q
            s.poly([(x - r, yy), (x, yy - 22 * q), (x + r, yy)], (0, 1, 1))
            s.poly([(x - r * .8, yy - 4 * q), (x, yy - 22 * q), (x + r * .3, yy - 14 * q), (x - r * .1, yy - 9 * q)], (3, 3, 4))
    s.poly([(0, 180)] + [(x, 176 - int(4 * math.sin(x / 19 + 1))) for x in range(0, 257, 4)] + [(256, 192), (0, 192)], (3, 3, 4))
    s.stars(100, 170, [(4, 4, 5), (3, 3, 5), (5, 5, 6)])
    return s


def title():
    s = Scene(GREEN, PINK, (1, 0, 1))
    cx, cy = 56, 168
    for k in range(24):
        a, b = math.pi + k * math.pi / 24, math.pi + (k + 1) * math.pi / 24
        s.poly([(cx, cy)] + [(cx + 420 * math.cos(q), cy + 420 * math.sin(q)) for q in (a, b)], [(1, 0, 1), (2, 0, 2)][k & 1])
    # dark and calm, because the lines of the title are in front of it
    s.ball(cx, cy, 66, (2, 0, 1))
    s.ball(cx, cy, 56, (3, 0, 1))
    s.ball(cx, cy, 46, (3, 1, 1))
    s.poly([(0, 156)] + [(x, 154 - int(6 * math.sin(x / 33 + 1))) for x in range(0, 257, 4)] + [(256, 192), (0, 192)], (0, 0, 1))
    s.poly([(78, 166), (78, 142), (94, 128), (110, 142), (110, 166)], (1, 0, 0))
    s.poly([(73, 145), (94, 125), (115, 145), (110, 145), (94, 130), (78, 145)], (1, 0, 1))
    s.box(0, 166, W, 26, (0, 1, 0))
    for x in range(0, W, 5):
        s.line(x, 175, x + (x * 7) % 5 - 2, 163 + (x * 3) % 5, (0, 2, 0) if x % 3 else (1, 2, 0))
    s.box(0, 176, W, 16, (0, 0, 0))
    s.box(0, 176, W, 1, (2, 2, 4))
    s.box(124, 0, 132, 172, (0, 0, 1))
    s.box(126, 0, 130, 170, (1, 1, 3))
    s.box(127, 0, 129, 169, (0, 0, 2))
    for r in range(11):
        s.box(127, 16 * r, 129, 8, (0, 0, 1))
    s.box(127, 0, 129, 8, (2, 0, 1))
    return s


def board():
    s = Scene(GREEN, PINK, (0, 0, 0))
    planks(s, 0, H, 21, [(1, 0, 0), (1, 0, 1), (1, 0, 0)], (0, 0, 0), (2, 1, 1))
    return s


SCENES = [hen_house, loft, farmyard, orchard, cellar, night, factory, winter, title, board]


def rounds(c):
    r, g, b = c
    f = lambda *v: tuple(max(0, min(7, int(q + .5))) for q in v)
    return c, f(r * 1.05 + (r > 0) * .4, g * .72, b * .72), f(r * .5, g * .62, b * .85 + (b > 0) * .5)


def nine(c):
    r, g, b = c
    return bytes((r << 5 | g << 2 | b >> 1, b & 1))


def build():
    parts, palettes = [], []
    sheet = Image.new('RGB', (W * 4, H * 3))
    for n, paint in enumerate(SCENES):
        s = paint()
        if n < 8:
            s.panel()
        px = list(s.im.getdata())
        use = sorted(set(px))
        if len(use) > 80:
            sys.exit(f'{paint.__name__}: {len(use)} colours')
        index = {c: 144 + k for k, c in enumerate(use)}
        d = bytes(index[c] for c in px)
        parts += [d[k:k + 8192] for k in range(0, len(d), 8192)]
        use += [(0, 0, 0)] * (80 - len(use))
        for k in range(3):
            palettes.append(b''.join(nine(c) for c in s.floor + s.ladder) + b''.join(nine(rounds(c)[k]) for c in use))
        prev = Image.new('RGB', (W, H))
        prev.putdata([tuple(grey(v) for v in c) for c in px])
        sheet.paste(prev, (n % 4 * W, n // 4 * H))
        prev.save(TOP / f'build/scene{n}.png')
        print(paint.__name__, len(set(px)), 'colours')
    sheet.save(TOP / 'build/scenes.png')
    with tempfile.TemporaryDirectory(dir=TOP / 'build') as t:
        t = pathlib.Path(t)
        for k, p in enumerate(parts):
            (t / f'{k:02}.bin').write_bytes(p)
        subprocess.run(['docker', 'run', '--rm', '-v', f'{t}:/w', '-w', '/w', 'z88dk/z88dk:latest', 'sh', '-c',
                        'ls *.bin | xargs -P 8 -I{} z88dk-zx7 -f {} {}.zx7'], check=True, stdout=subprocess.DEVNULL)
        blobs = [(t / f'{k:02}.bin.zx7').read_bytes() for k in range(len(parts))] + palettes
    at = 3 * len(blobs)
    head = b''
    body = b''
    for b in blobs:             # none of them crosses the end of a page
        gap = -at % 8192 if at % 8192 + len(b) > 8192 else 0
        at += gap
        head += struct.pack('<BH', at >> 13, at & 8191)
        body += bytes(gap) + b
        at += len(b)
    out = head + body
    out += bytes(-len(out) % 8192)
    (TOP / 'gfx/own/scenes.bin').write_bytes(out)
    print(len(out) // 8192, 'pages')


build()
