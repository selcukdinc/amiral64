"""Screenshot of Doruk'un Yolculugu: the bot plays level W-S for N frames, then a PNG is written.
   usage: doruk_shot.py W-S frames out.png [hx>=X]   (the bot plays until frame N, or until Doruk's x reaches X, whichever is first)"""
import sys, os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from emu6502 import Konsol, write_png
from mkcart import ek_block
from doruk_bot import Bot
B = os.path.join(ROOT, "sw/build") + "/"
def shot(world, stage, frames, out, hx_stop=None):
    k = Konsol(open(B + "boot.bin", "rb").read())
    g = bytearray(open(B + "game_doruk.bin", "rb").read())
    sym = {}
    for l in open(B + "game_doruk.lbl"):
        _, a, n = l.split(); sym[n.lstrip(".")] = int(a, 16)
    g[sym["_world"] - 0x400] = world; g[sym["_stage"] - 0x400] = stage; g[sym["_dev_skip"] - 0x400] = 1
    k.ram[0x400:0x400 + len(g)] = g
    k.cart = bytearray(ek_block(open(B + "game_doruk.bin.ek", "rb").read()) + open(B + "game_doruk.bin.dat", "rb").read()); k.cart_addr = 0
    k.pc = 0x400
    rd = lambda n, s=1, off=0: sum(k.rd(sym["_" + n] + off + i) << (8 * i) for i in range(s))
    bot = Bot(os.path.join(ROOT, f"sw/games/doruk/levels/{world}-{stage}.txt"))
    for f in range(20): k.frame()
    pic = None
    for f in range(frames):
        en = [(rd("e_type", 1, i), rd("e_x16", 2, 2 * i) >> 4, rd("e_y16", 2, 2 * i) >> 4, rd("e_state", 1, i)) for i in range(14)]
        s = {"hx": rd("hx16", 2) >> 4, "hy": rd("hy16", 2) >> 4, "vy": (lambda v: v - 256 if v > 127 else v)(rd("hvy")), "on_ground": rd("on_ground"), "enemies": [e for e in en if e[0]]}
        k.pads[0] = bot.decide(s)
        last = f == frames - 1 or (hx_stop is not None and s["hx"] >= hx_stop)
        pic = k.frame(render=last)
        if last: break
    write_png(out, pic)
if __name__ == "__main__":
    w, st = map(int, sys.argv[1].split("-"))
    shot(w, st, int(sys.argv[2]), sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else None)
