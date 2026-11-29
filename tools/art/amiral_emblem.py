"""AMIRAL 64 artwork pieces drawn with pix.Canvas: the helm-and-anchor emblem, the lighthouse and the waves.
(Imported by amiral_art.py; run on its own it writes a preview PNG: amiral_emblem.py out.png)"""
import math, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pix import Canvas

# emblem palette indices: 1 outline, 2 dark bronze, 3 bronze, 4 brass, 5 gold, 6 bright gold, 7 steel light, 8 steel, 9 steel dark, 10 white
EMBLEM_PAL = ["000", "010", "420", "851", "ca3", "fd6", "ffb", "dee", "9ab", "567", "fff", "000", "000", "000", "000", "000"]

def thick_line(c, x0, y0, x1, y1, w, col, hi=None, lo=None):
    """a line w pixels wide (perpendicular offsets), optional highlight / shadow edge colours"""
    dx, dy = x1 - x0, y1 - y0
    n = math.hypot(dx, dy) or 1
    px, py = -dy / n, dx / n
    for k in range(-(w // 2), w // 2 + 1):
        col_k = col
        if hi is not None and k == -(w // 2): col_k = hi
        if lo is not None and k == w // 2: col_k = lo
        c.line(x0 + px * k, y0 + py * k, x1 + px * k, y1 + py * k, col_k)

def emblem():
    c = Canvas(48, 48)
    cx = cy = 24
    # the wheel: rim, 8 spokes with handles
    for k in range(8):
        a = k * math.pi / 4 + math.pi / 8
        x1, y1 = cx + math.cos(a) * 19.5, cy + math.sin(a) * 19.5
        thick_line(c, cx, cy, x1, y1, 3, 3, 5, 2)
        c.disc(x1 + math.cos(a) * 1.5, y1 + math.sin(a) * 1.5, 3.2, 2)
        c.disc(x1 + math.cos(a) * 1.5, y1 + math.sin(a) * 1.5, 2.5, 4)
        c.disc(x1 + math.cos(a) * 1.5 - 0.7, y1 + math.sin(a) * 1.5 - 0.7, 1.1, 6)
    c.ring(cx, cy, 12, 17.5, 2)
    c.ring(cx, cy, 13, 16.5, 4)
    # light from the upper left: bright on that side of the rim, dark on the other
    for y in range(48):
        for x in range(48):
            if c.get(x, y) == 4:
                d = (x + 0.5 - cx) * -0.7 + (y + 0.5 - cy) * -0.7
                if d > 10: c.set(x, y, 6)
                elif d > 6: c.set(x, y, 5)
                elif d < -10: c.set(x, y, 3)
    c.ring(cx, cy, 12, 12.9, 1)
    # the hub
    c.disc(cx, cy, 9, 2); c.disc(cx, cy, 8, 3); c.disc(cx, cy, 6.5, 4); c.disc(cx - 1, cy - 1, 3.5, 5)
    c.ring(cx, cy, 6.5, 7.5, 2)
    # the anchor in front, steel, with a dark edge
    a = Canvas(48, 48)
    thick_line(a, cx, 12, cx, 38, 3, 8, 7, 9)                    # shank
    a.rect(cx - 8, 14, cx + 8, 16, 8)                            # stock
    a.line(cx - 8, 14, cx + 8, 14, 7); a.line(cx - 8, 16, cx + 8, 16, 9)
    a.disc(cx - 8.5, 15, 1.8, 8); a.disc(cx + 8.5, 15, 1.8, 8)   # stock knobs
    a.ring(cx, 9.5, 2, 3.8, 8); a.ring(cx, 9.5, 2.0, 2.6, 9)     # ring on top
    for t in range(0, 181, 2):                                   # the curved arms
        ang = math.radians(t)
        px, py = cx - math.cos(ang) * 13.5, 29 + math.sin(ang) * 9.5
        a.disc(px, py, 1.6, 8)
    a.poly([(cx - 17.5, 27), (cx - 11.5, 33), (cx - 14, 25)], 7)       # flukes
    a.poly([(cx + 17.5, 27), (cx + 11.5, 33), (cx + 14, 25)], 7)
    a.poly([(cx - 17.5, 27), (cx - 11.5, 33), (cx - 13.5, 34)], 8)
    a.poly([(cx + 17.5, 27), (cx + 11.5, 33), (cx + 13.5, 34)], 8)
    a.poly([(cx - 3, 40), (cx + 3, 40), (cx, 43.5)], 9)
    a.outline(1)
    for y in range(48):
        for x in range(48):
            if a.get(x, y): c.set(x, y, a.get(x, y))
    return c

LIGHT_PAL = ["000", "123", "345", "678", "abc", "eee", "a22", "e44", "fb4", "ff8", "246", "134", "ccd", "889", "fff", "000"]

def lighthouse():
    """24 wide x 96 tall tower: red and white bands, gallery, lantern room, roof; the lantern glows (colours 8-9)"""
    c = Canvas(24, 104)
    # tower: tapers from 20 wide at the bottom to 14 at the top
    top, bottom = 34, 100
    for y in range(top, bottom):
        t = (y - top) / (bottom - top)
        half = 7 + 3 * t
        band = ((y - top) // 11) % 2
        for x in range(24):
            dx = x + 0.5 - 12
            if abs(dx) <= half:
                shade = 3 if band == 0 else 6          # white / red body
                if dx < -half + 3: shade = 5 if band == 0 else 7      # lit side
                elif dx > half - 3.5: shade = 2 if band == 0 else 1   # shadow side
                if band == 0:
                    shade = {3: 4, 5: 5, 2: 3}[shade]
                c.set(x, y, shade)
    # a door and two little windows
    c.rect(10, 92, 13, 99, 11); c.rect(10, 91, 13, 91, 12); c.set(13, 95, 8)
    for wy in (62, 78):
        c.rect(11, wy, 12, wy + 3, 10); c.set(11, wy, 8)
    # gallery
    c.rect(2, 30, 21, 33, 2); c.rect(2, 30, 21, 30, 12); c.rect(3, 34, 20, 34, 1)
    for x in range(3, 21, 3): c.rect(x, 27, x, 29, 13)
    c.rect(2, 26, 21, 26, 13)
    # lantern room: glass glowing
    c.rect(6, 12, 17, 25, 8); c.rect(8, 14, 15, 23, 9); c.rect(10, 16, 13, 21, 14)
    for x in (6, 11, 17): c.rect(x, 12, x, 25, 2)
    c.rect(6, 12, 17, 12, 2); c.rect(6, 25, 17, 25, 2)
    # roof and finial
    c.poly([(4, 12), (19, 12), (12, 3)], 6); c.poly([(12, 3), (19, 12), (14, 12)], 1)
    c.rect(11, 0, 12, 4, 13); c.set(11, 0, 14)
    c.outline(1)
    return c

def rock(w=64, h=24):
    """a lump of rock: dark body with lighter ledges and cracks (a fixed pseudo-random texture)"""
    c = Canvas(w, h)
    for x in range(w):
        t = (x + 0.5) / w
        top = int(h * (0.5 - 0.5 * math.sin(math.pi * t) ** 0.9))
        for y in range(top, h):
            c.set(x, y, 2)
    for y in range(h):
        for x in range(w):
            if c.get(x, y) == 0: continue
            n = (x * 37 + y * 91 + (x * y) % 11) % 13
            if c.get(x, y - 1) == 0: c.set(x, y, 4)                   # lit top edge
            elif n == 0 or n == 7: c.set(x, y, 3)
            elif n == 4 and y > h // 2: c.set(x, y, 1)
    return c

def wave_tiles(period=8, amp=2.0, base=3):
    """a row of `period` tiles (8x8): the crest line of a sine wave, and a body row below, seamless at the ends"""
    crest = []
    body = []
    for k in range(period):
        t = Canvas(8, 8)
        b = Canvas(8, 8)
        for x in range(8):
            ph = (k * 8 + x) / (period * 8) * 2 * math.pi
            y = int(round(base + amp * math.sin(ph)))
            t.set(x, y - 1, 3)                 # light edge
            t.set(x, y, 2)
            for yy in range(y + 1, 8): t.set(x, yy, 1)
            # foam sparkle on the crest
            if (x + k * 3) % 7 == 0: t.set(x, y - 1, 4)
        for y in range(8):
            for x in range(8):
                v = 1
                if (x * 3 + y * 5 + k * 7) % 17 == 0: v = 2
                if (x + y * 2 + k * 5) % 23 == 0: v = 3
                b.set(x, y, v)
        crest.append(t); body.append(b)
    return crest, body

def preview(path):
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    from emu6502 import write_png
    def rgb(h): return int(h, 16)
    W, H = 330, 140
    img = [[0x012] * W for _ in range(H)]
    def blit(cv, pal, ox, oy):
        for y in range(cv.h):
            for x in range(cv.w):
                v = cv.p[y][x]
                if v and 0 <= oy + y < H and 0 <= ox + x < W: img[oy + y][ox + x] = rgb(pal[v])
    blit(emblem(), EMBLEM_PAL, 4, 4)
    blit(lighthouse(), LIGHT_PAL, 70, 2)
    wp = ["000", "012", "37b", "9df", "cff"] + ["000"] * 11
    crest, body = wave_tiles()
    for k in range(8):
        blit(crest[k], wp, 110 + k * 8, 20)
        blit(body[k], wp, 110 + k * 8, 28)
    blit(rock(), ["000", "211", "433", "655"] + ["000"] * 12, 110, 60)
    write_png(path, img, scale=4)

if __name__ == "__main__":
    preview(sys.argv[1])
