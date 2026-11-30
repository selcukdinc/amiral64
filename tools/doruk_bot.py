#!/usr/bin/env python3
"""A bot that plays Doruk'un Yolculugu on the emulator (tests): it reads the game's state from RAM and the level from
the level text, and returns the pad mask for the next frame. Always runs right; jumps at walls, gaps and Kufcuks and
holds the button through the jump. (A closed-loop controller: it needs no copy of the game's rules, only of its map.)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from doruk_levels import parse_level, SOLID_IDS

BTN_A, BTN_B, BTN_RIGHT, BTN_LEFT = 0x80, 0x40, 0x01, 0x02
HERO_W, HERO_H = 10, 24

class Bot:
    def __init__(self, level_path):
        self.lv = parse_level(level_path)
        self.jump_frames = 0
        self.t = 0
        self.px = self.pbx = 0
        self.prev_ground = True
        self.world = int(os.path.basename(level_path).split("-")[0])

    def solid(self, px, py):
        if px < 0 or px >> 4 >= self.lv["width"]: return True
        if py < 0 or py >> 4 >= 14: return False
        return self.lv["tiles"][px >> 4][py >> 4] in SOLID_IDS

    def decide(self, s):
        """s: dict with hx, hy (pixels), vy, on_ground, enemies [(type, x, y, state)]"""
        hx, hy = s["hx"], s["hy"]
        self.t += 1
        mask = BTN_RIGHT
        jump = False
        hammered = False
        feet = hy + HERO_H
        ahead = hx + HERO_W
        boss = [e for e in s["enemies"] if e[0] == 13]
        if boss:
            return self.fight(s, boss[0])
        if s["on_ground"]:
            # a wall within reach at knee or chest height
            for dx in (3, 8, 14):
                for yy in (feet - 4, feet - 14):
                    if self.solid(ahead + dx, yy): jump = True
            # a gap: no ground under the next few pixels (5 px below feet handles a 1-frame snap above the floor)
            if not any(self.solid(ahead + dx, feet + 5) for dx in (2,)) :
                jump = True
            # a Kufcuk close ahead
            for (t, ex, ey, st) in s["enemies"]:
                near = 0 < ex - ahead < 34 and abs(ey - (hy + 8)) < 28
                if t in (5, 6, 7, 8) and 0 < ex - ahead < 28 and abs(ey - (hy + 8)) < 28 and not (t == 8 and st == 2):
                    if self.t % 16 < 2: mask |= BTN_B               # hops, thorns, storm puffs, shields: the hammer (a press, then a pause)
                    hammered = True
                elif t == 13 and 0 < ex - ahead < 24 and abs((ey + 16) - (hy + 12)) < 34:
                    if self.t % 16 < 2: mask |= BTN_B                 # a boss: the hammer
                    hammered = True
                elif t in (3,) and st == 0 and near: jump = True
                elif t == 8 and st == 1 and near: jump = True
        if jump and s["on_ground"] and not hammered:
            self.jump_frames = 34
        if self.jump_frames > 0:
            mask |= BTN_A
            self.jump_frames -= 1
            if not s["on_ground"] and s["vy"] >= 0 and self.jump_frames < 28: self.jump_frames = 0
        return mask

    def fight(self, s, b):
        """The boss arena: walk to the boss, face it, swing the hammer every 16 frames; a flier is hit from the air."""
        hx, hy = s["hx"], s["hy"]
        _, bx, by, _ = b
        dx = (bx + 16) - (hx + 5)
        mask = 0
        gap = abs(dx) - 21                     # pixels between the hero's box and the boss's box
        sg = 1 if dx > 0 else -1
        v, vb = hx - self.px, bx - self.pbx    # speeds now (a pixel a frame): closing speed along the line to him
        self.px, self.pbx = hx, bx
        closing = (v - vb) * sg
        geff = gap - 7 * max(closing, 0)       # where the gap will be once he stops
        swing = self.t % 16 < 2
        kuf = [e for e in s["enemies"] if e[0] == 3 and e[3] == 0 and abs((e[1] + 8) - (hx + 5)) <= 24]
        if kuf:
            kx = kuf[0][1] + 8 - (hx + 5)
            kdir = BTN_RIGHT if kx > 0 else BTN_LEFT
            return (kdir | BTN_B) if (self.t & 1) else 0
        toward = BTN_RIGHT if dx > 0 else BTN_LEFT
        if gap <= 14 and swing and geff > 0: mask = toward | BTN_B                 # turn to him (a tap), swing
        elif geff > 9: mask = toward
        elif geff < 3 and closing > -2: mask = BTN_LEFT if dx > 0 else BTN_RIGHT        # too close: back off
        if self.jump_frames > 0:
            mask |= BTN_A
            self.jump_frames -= 1
            if not s["on_ground"] and s["vy"] >= 0 and self.jump_frames < 28: self.jump_frames = 0
        return mask
