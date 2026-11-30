"""Walks through Doruk'un Yolculugu's screens on the emulator and saves screenshots.
   usage: doruk_tour.py out_dir "frame:BUTTONS[:shot.png],..."   BUTTONS = letters A B S(tart) U D L R joined, or - for none.
   Example: doruk_tour.py shots "100:-:title.png,110:S,200:-:intro.png"  (a button is held for 2 frames at its frame)"""
import sys, os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from emu6502 import Konsol, write_png
from mkcart import ek_block
B = os.path.join(ROOT, "sw/build") + "/"
BTN = {"A": 0x80, "B": 0x40, "S": 0x10, "U": 0x08, "D": 0x04, "L": 0x02, "R": 0x01}
def tour(out, script, save=None, dev=None):
    k = Konsol(open(B + "boot.bin", "rb").read())
    g = bytearray(open(B + "game_doruk.bin", "rb").read())
    k.ram[0x400:0x400 + len(g)] = g
    k.cart = bytearray(ek_block(open(B + "game_doruk.bin.ek", "rb").read()) + open(B + "game_doruk.bin.dat", "rb").read()); k.cart_addr = 0
    if dev:
        sym = {}
        for l in open(B + "game_doruk.lbl"):
            _, a, n = l.split(); sym[n.lstrip(".")] = int(a, 16)
        k.ram[sym["_dev_skip"]] = dev
    k.pc = 0x400
    if save: k.ram[0x2F8:0x2FC] = bytes([ord("D"), ord("U"), save, save ^ 0x5A])
    steps = {}
    for it in script.split(","):
        p = it.split(":")
        steps[int(p[0])] = (sum(BTN[c] for c in p[1] if c in BTN), p[2] if len(p) > 2 else None)
    last = max(steps)
    hold = 0
    for f in range(last + 3):
        if f in steps: hold = 2; mask = steps[f][0]
        k.pads[0] = mask if hold else 0
        if hold: hold -= 1
        shot = steps[f][1] if f in steps else None
        pic = k.frame(render=bool(shot))
        if shot: write_png(os.path.join(out, shot), pic); print("saved", shot, f)
if __name__ == "__main__":
    save = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3] != "-" else None
    dev = int(sys.argv[4]) if len(sys.argv) > 4 else None
    tour(sys.argv[1], sys.argv[2], save, dev)
