#!/usr/bin/env python3
"""Generates the level text files of Doruk'un Yolculugu (sw/games/doruk/levels/W-S.txt) from a fixed seed per level:
segments of ground, gaps, steps, platforms, brick rows and enemy groups, harder from level to level.
Level 1-1 is hand made (kept). usage: doruk_gen.py out_dir"""
import sys, os, random

ROWS = 14
SEED_FIX = {(4, 3): 2}          # seed nudges for levels the bot could not finish (tools/doruk_scan.py)
GROUND = 12            # the ground's top row; rows 0-5 stay empty (the sky scenery)

def make(world, stage, seed):
    rnd = random.Random(seed)
    diff = (world - 1) * 4 + stage                      # 1..16
    width = 120 + 7 * diff
    g = [["."] * (width + 8) for _ in range(ROWS)]
    W = len(g[0])
    def put(x, y, c):
        if 0 <= x < W and 0 <= y < ROWS: g[y][x] = c
    def ground(a, b):
        for x in range(a, b + 1): g[GROUND][x] = "#"; g[GROUND + 1][x] = "D"
    enemies = {1: "mmz", 2: "mmdz", 3: "mmzu", 4: "mmdzuk"}[world]
    if diff <= 2: enemies = "m"
    x = 18
    ground(0, 17)                                  # a long safe start
    put(2, GROUND - 1, "@")
    plan_fire = width // 2
    placed_fire = False
    while x < width - 12:
        kind = rnd.choice(["flat", "flat", "gap", "steps", "plat", "bricks", "enemies", "enemies"] if diff > 1 else ["flat", "gap", "plat", "enemies"])
        if kind == "flat":
            n = rnd.randint(6, 12); ground(x, x + n - 1)
            for k in range(rnd.randint(0, 3)): put(x + 1 + 2 * k, GROUND - 2, "o")
            x += n
        elif kind == "gap":
            n = 2
            ground(x, x + 3)                        # a landing pad before the gap
            for k in range(n): put(x + 4 + k, GROUND - 3, "o")
            ground(x + 4 + n, x + 7 + n)
            x += 8 + n
        elif kind == "steps":
            h = 1
            ground(x, x + 9)
            for s in range(1, h + 1):
                for xx in range(x + 3 + (s - 1) * 2, x + 8 - (s - 1) * 2): put(xx, GROUND - s, "X")
            x += 10
        elif kind == "plat":
            ground(x, x + 9)
            for xx in range(x + 3, x + 7): put(xx, GROUND - 3, "p")
            for xx in range(x + 3, x + 7): put(xx, GROUND - 4, "o")
            x += 10
        elif kind == "bricks":
            ground(x, x + 9)
            for xx in range(x + 3, x + 7): put(xx, GROUND - 3, "b")
            put(x + 5, GROUND - 3, "?")
            if world >= 2: put(x + 4, GROUND - 3, "s")
            x += 10
        else:
            n = rnd.randint(12, 16); ground(x, x + n - 1)
            for k in range(1 + (1 if diff > 5 else 0)):                 # one or two, never close together
                put(x + 3 + 7 * k + rnd.randint(0, 2), GROUND - 1, rnd.choice(enemies))
            x += n
        if not placed_fire and x >= plan_fire:
            put(x - 3, GROUND - 1, "f"); placed_fire = True
        if rnd.random() < 0.15: put(x - 5, GROUND - 1, "h")
    ground(x, W - 1)
    put(W - 6, GROUND - 1, "F")
    if stage == 4:                                      # a boss waits before the bell
        ground(W - 44, W - 1)                           # a flat, empty arena (the game walls it in while the boss lives)
        for xx in range(W - 44, W - 3):
            for yy in range(6, GROUND):
                g[yy][xx] = '.'
        put(W - 22, GROUND - 1, "B")
        put(W - 6, GROUND - 1, "F")
    if world == 1:
        for tx in range(8, W - 8, 11):
            if g[GROUND][tx] == "#" and all(g[y][tx] == "." for y in (9, 10, 11)):
                for y in (9, 10, 11): put(tx, y, "T")
                put(tx - 1, 8, "L"); put(tx, 8, "L"); put(tx + 1, 8, "L"); put(tx, 7, "L")
    names = {1: "PINAR ORMANI", 2: "YANKI MAGARALARI", 3: "BULUT KOPRULERI", 4: "CURUK KULE"}
    return f"title {names[world]} {world}-{stage}\ntileset {world}\ntime {300 + 20 * stage}\nmap\n" + "\n".join("".join(r) for r in g) + "\n"

if __name__ == "__main__":
    out = sys.argv[1]
    for w in range(1, 5):
        for st in range(1, 5):
            if (w, st) == (1, 1): continue
            open(os.path.join(out, f"{w}-{st}.txt"), "w").write(make(w, st, 1000 * w + 10 * st + SEED_FIX.get((w, st), 0)))
