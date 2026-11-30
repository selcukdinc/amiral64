"""Records the demo of Doruk'un Yolculugu: the bot plays level 1-1 from the game's start (the same state the title's demo mode
starts from) and the pad of every main loop pass is written run-length coded to sw/games/doruk/demo.bin (pairs: pad, count; ends 0, 0).
usage: doruk_demo.py [frames]   (needs make -C sw build/game_doruk.bin first; rebuild the .dat afterwards)"""
import sys, os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from emu6502 import Konsol
from mkcart import ek_block
from doruk_bot import Bot
B = os.path.join(ROOT, "sw/build") + "/"
def record(frames=1100):
    k = Konsol(open(B + "boot.bin", "rb").read())
    g = bytearray(open(B + "game_doruk.bin", "rb").read())
    sym = {}
    for l in open(B + "game_doruk.lbl"):
        _, a, n = l.split(); sym[n.lstrip(".")] = int(a, 16)
    g[sym["_dev_skip"] - 0x400] = 1                      # starts level 1-1 at once, like the demo
    k.ram[0x400:0x400 + len(g)] = g
    k.cart = bytearray(ek_block(open(B + "game_doruk.bin.ek", "rb").read()) + open(B + "game_doruk.bin.dat", "rb").read()); k.cart_addr = 0
    k.pc = 0x400
    rd = lambda n, s=1, off=0: sum(k.rd(sym["_" + n] + off + i) << (8 * i) for i in range(s))
    bot = Bot(os.path.join(ROOT, "sw/games/doruk/levels/1-1.txt"))
    rec, started = [], False
    for f in range(frames + 100):
        en = [(rd("e_type", 1, i), rd("e_x16", 2, 2 * i) >> 4, rd("e_y16", 2, 2 * i) >> 4, rd("e_state", 1, i)) for i in range(14)]
        s = {"hx": rd("hx16", 2) >> 4, "hy": rd("hy16", 2) >> 4, "vy": (lambda v: v - 256 if v > 127 else v)(rd("hvy")), "on_ground": rd("on_ground"),
             "enemies": [e for e in en if e[0]]}
        m = bot.decide(s)
        l0 = rd("loops", 2)
        k.pads[0] = m
        k.frame()
        if rd("loops", 2) != l0 or started:                # the first passes: the pad is recorded from the pass that reads it
            started = True
            rec.append(m)
        if rd("state") == 2 or len(rec) >= frames: break
    out = bytearray()
    i = 0
    while i < len(rec):
        j = i
        while j < len(rec) and rec[j] == rec[i] and j - i < 255: j += 1
        out += bytes([rec[i], j - i]); i = j
    out += bytes([0, 0])
    return bytes(out), len(rec)
if __name__ == "__main__":
    data, n = record(int(sys.argv[1]) if len(sys.argv) > 1 else 1100)
    open(os.path.join(ROOT, "sw/games/doruk/demo.bin"), "wb").write(data)
    print(f"demo: {n} frames, {len(data)} bytes")
