#!/usr/bin/env python3
"""Software tests on the Python konsol model (tools/emu6502.py): CPU self-tests, boot ROM menu and loader,
UART monitor. Screenshots go to build/shots/."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../../tools"))
from emu6502 import Konsol, write_png
from mkcart import build, ek_block

B = os.path.join(HERE, "../build")
SHOTS = os.path.join(B, "shots")
os.makedirs(SHOTS, exist_ok=True)
failed = 0

def check(name, ok, detail=""):
    global failed
    print(("PASS  " if ok else "FAIL  ") + name + (f" ({detail})" if detail and not ok else ""))
    if not ok:
        failed += 1

def rom(name):
    return open(os.path.join(B, name), "rb").read()

def screen_text(k):
    """The 64x32 tile map as text (font tiles are ASCII codes)."""
    rows = []
    for r in range(30):
        rows.append("".join(chr(k.ppu.vram[0x4000 + 2 * (r * 64 + c)]) if 32 <= k.ppu.vram[0x4000 + 2 * (r * 64 + c)] < 96 else "."
                            for c in range(40)))
    return "\n".join(rows)

def run(k, frames, pad=None, shot=None):
    pic = None
    for f in range(frames):
        if pad and f in pad: k.pads[0] = pad[f]
        pic = k.frame(render=shot is not None and f == frames - 1)
    if shot:
        write_png(os.path.join(SHOTS, shot), pic)
    return k

# ---------------------------------------------------------------- section runner
# The tests below are cut into sections by "#@ name" lines. `T=a,b python3 test_sw.py` (make -C sw test T=a,b)
# runs only the named sections; the "common" one (helpers) always runs. No T: everything.
OPT_IN = ("doruk_tum",)
def run_sections():
    src = open(__file__).read().split("\n")
    marks = [i for i, l in enumerate(src) if l.startswith("#@ ")]
    chunks = [(src[i][3:].strip(), i, (marks[n + 1] if n + 1 < len(marks) else len(src)))
              for n, i in enumerate(marks)]
    names = [c[0] for c in chunks]
    want = [w for w in os.environ.get("T", "").replace(" ", "").split(",") if w]
    bad = [w for w in want if w not in names]
    if bad:
        sys.exit(f"unknown section(s) {bad}; sections: {', '.join(n for n in names if n != 'common')}")
    for name, a, b in chunks:
        if want and name != "common" and name not in want:
            continue
        if not want and name in OPT_IN:                  # slow sections run only when named in T
            continue
        # the line numbers of tracebacks stay those of the file
        exec(compile("\n" * a + "\n".join(src[a:b]), __file__, "exec"), globals())
    print("all software tests passed" if not failed else f"{failed} software test(s) failed")
    sys.exit(1 if failed else 0)

run_sections()

#@ cpu
# CPU tests
for t in ("cputest", "ppucpu"):
    k = run(Konsol(rom(t + ".bin")), 10)
    check(f"{t} on the model", k.test == 1, f"test code {k.test}")

#@ boot
# boot ROM: logo, then the menu lists the cartridge's games
cart = rom("carttest.bin")
k = run(Konsol(rom("boot.bin"), cart), 30, shot="logo.png")
check("logo shows the title", "AMIRAL 64" in screen_text(k) and "AMIRAL OYUN EVI" in screen_text(k), screen_text(k))
check("start-up jingle plays", any(r == 0 and v for _, r, v in k.apu_log))
k = run(k, 100, shot="menu.png")
txt = screen_text(k)
check("menu lists both test games", "TEST OYUN A" in txt and "TEST OYUN B" in txt and "2-4P" in txt, txt)
check("boot greeting on the UART", b"AMIRAL 64 BOOT ROM" in k.uart_out, k.uart_out)
# down, then A: game B is loaded and runs
k = run(k, 30, pad={2: 0x04, 6: 0x00, 10: 0x80, 14: 0x00})
check("game B loaded from the cartridge and running", k.test == 0xB2, f"test {k.test}")
run(k, 2, shot="game_b.png")
check("game B drew its text", "TEST OYUN B CALISIYOR" in screen_text(k), screen_text(k))
# Select + Start returns to the menu
k = run(k, 200, pad={0: 0x30, 4: 0x00})
check("Select+Start returns to the menu", "OYUN SEC" in screen_text(k), screen_text(k))

# keyboard diagnostics in the menu: scan codes on the 7-segment display and the UART
k = run(Konsol(rom("boot.bin"), cart), 140)
k.kbd += [0x1D, 0xF0, 0x1D]
k = run(k, 3)
check("menu shows PS/2 codes", bytes(k.disp[0:3]) == bytes([0x1D, 0xF0, 0x1D]) and b"KB 1D" in bytes(k.uart_out),
      f"{bytes(k.disp[0:4]).hex()} {bytes(k.uart_out)[-30:]}")

# UART monitor: write a byte, dump it
k = run(Konsol(rom("boot.bin"), cart), 5)
k.uart_in += list(b"W 1234 5A\r") + list(b"D 1230\r")
k = run(k, 20)
out = bytes(k.uart_out)
check("monitor W/D", k.ram[0x1234] == 0x5A and b"1230: 00 00 00 00 5A" in out, out[-120:])

# a cartridge in the flash wins over the BRAM one
k = run(Konsol(rom("boot.bin"), cart, flash=cart.replace(b"TEST OYUN A", b"FLSH OYUN A")), 150)
txt = screen_text(k)
check("flash cartridge preferred", "FLSH OYUN A" in txt and "FLASH" in txt, txt)
k = run(Konsol(rom("boot.bin"), cart), 150)
check("BRAM cartridge when the flash is empty", "TEST OYUN A" in screen_text(k) and "BRAM" in screen_text(k))

# a directory of 16: ten entries (the 9th and 10th are past the old limit of 8), listed, loaded by the menu and by the API
ga, gb = rom("gametest_A.bin"), rom("gametest_B.bin")
ents = [(f"JOKER {i}", 1, 1, ga if i != 9 else gb, 0, 0, 0x9000, b"") for i in range(10)]
ents[8] = ("DOKUZUNCU", 1, 2, ga, 0, 0, 0x9000, b"")
ents[9] = ("ONUNCU", 1, 4, gb, 0, 0, 0x9000, b"")
cart10 = bytes(build(ents))
check("directory: 10 entries, games start at $0400", cart10[4] == 10 and int.from_bytes(cart10[16 + 20:16 + 23], "little") == 0x400)
k = run(Konsol(rom("boot.bin"), cart10), 140, shot="menu10.png")
txt = screen_text(k)
check("menu of 10: every name listed, one row apart", all(n in txt for n in ("JOKER 0", "JOKER 7", "DOKUZUNCU", "ONUNCU")) and "OYUN SEC" in txt, txt)
for _ in range(9):
    k.pads[0] = 0x04; run(k, 2); k.pads[0] = 0; run(k, 2)
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
for _ in range(300):
    run(k, 1)
    if k.test: break
check("menu of 10: the 10th entry loads (game B)", k.test == 0xB2, f"test {k.test:02X}")
for idx, want in ((8, 0xA1), (9, 0xB2), (1, 0xA1), (5, 0xA1)):
    k = run(Konsol(rom("boot.bin"), cart10), 140)             # (at the menu, the cartridge source settled)
    prog = bytes([0xA9, idx, 0x20, 0xF0, 0xFF])               # LDA #idx / JSR $FFF0 (the API every launcher uses)
    for i, b in enumerate(prog): k.ram[0x700 + i] = b
    k.pc = 0x700
    for _ in range(300):
        run(k, 1)
        if k.test: break
    check(f"API $FFF0: entry {idx} loads and runs", k.test == want, f"test {k.test:02X}")

#@ lz
# cartridge packing (tools/lz.py): the boot ROM unpacks while loading, byte for byte like the original
import random
def api_load(cartimg, idx, flash=False):
    """JSR $FFF0 with A = idx from RAM, stepped until the loaded game's first instruction; returns (k, cycles).
    flash: the image is in the QSPI flash (CART_SRC = 1) instead of the BRAM cartridge"""
    k = Konsol(rom("boot.bin"), b"", flash=cartimg) if flash else Konsol(rom("boot.bin"), cartimg)
    k.frame()
    k.cart_src = 1 if flash else 0
    for i, b in enumerate([0xA2, 0xFF, 0x9A, 0xA9, idx, 0x20, 0xF0, 0xFF]): k.ram[0x700 + i] = b
    k.pc = 0x700
    e = 16 + 32 * idx
    start = int.from_bytes(cartimg[e + 25:e + 27], "little")
    c0 = k.cycles
    for _ in range(20_000_000):
        k.step()
        if k.pc == start and k.sp == 0xFF: break
    else:
        raise RuntimeError("the loader never started the game")
    return k, k.cycles - c0
rnd = random.Random(5)
tests = {
    "zeros (long matches)": bytes(5000),
    "random (long literal runs)": bytes(rnd.randrange(256) for _ in range(3000)),
    "ab ab ab (overlapping match)": b"ab" * 900,
    "text": (b"KRISTAL OCAK TOPLA, KAZ, KACIS. " * 40) + bytes(range(200)) + (b"XYZ" * 60),
    "one byte": b"\x42",
    "ends in a match": bytes(range(100)) + bytes(range(100))[:50],
    "mixed": bytes(rnd.randrange(8) if i % 40 < 30 else rnd.randrange(256) for i in range(6000)),
}
for z in (True, False):
    ents = [(n[:19], 1, 1, d, 0, 0, 0x9000, b"") for n, d in tests.items()]
    img = bytes(build(ents, z))
    for i, (n, d) in enumerate(tests.items()):
        k, cyc = api_load(img, i)
        got = bytes(k.game[0:len(d)])
        check(f"{'packed' if z else 'raw'} load, {n}: identical to the original", got == d,
              f"first difference at {next((j for j in range(len(d)) if got[j] != d[j]), -1)}")
# every game of the real cartridge: unpacked equals the binary, and the time it takes
cartfull = rom("cart.bin")
for i, g in enumerate(("launcher", "kristal", "blok", "tilsim", "yildiz", "fitil", "olimpiyat", "koridor")):
    d = rom(f"game_{g}.bin")
    load = int.from_bytes(cartfull[16 + 32 * i + 25:16 + 32 * i + 27], "little")
    k, cyc = api_load(cartfull, i)
    mem = k.ram if load < 0x8000 else k.game
    got = bytes(mem[load if load < 0x8000 else load - 0x9000:][:len(d)])
    check(f"cartridge: {g} unpacked is identical to its binary", got == d and cartfull[16 + 32 * i + 29] & 2, f"{len(d)} bytes")
    check(f"cartridge: {g} loads in under a second", cyc / 6.25e6 < 1.0, f"{cyc / 6.25e6:.2f} s")
    print(f"      {g}: {cyc} cycles = {cyc / 6.25e6:.2f} s at 6.25 MHz")
# the same from the QSPI flash (CART_SRC = 1): the packed Kristal Ocak, then its extra data block by API $FFF3
k, cyc = api_load(cartfull, 1, flash=True)
d = rom("game_kristal.bin")
check("flash: a packed game unpacks from CART_SRC=1 identical to its binary", bytes(k.ram[0x400:0x400 + len(d)]) == d and k.cart_src == 1)
ekk0 = rom("game_kristal.bin.ek")
for i, b in enumerate([0xA9, 0x00, 0xA2, 0xB0, 0x20, 0xF3, 0xFF, 0x00]): k.ram[0x700 + i] = b      # LDA #0 / LDX #$B0 / JSR $FFF3 / BRK
k.pc = 0x700
for _ in range(3_000_000):
    k.step()
    if k.pc == 0x707: break
check("flash: the extra data block (API $FFF3) unpacks from the flash too", bytes(k.rd(0xB000 + i) for i in range(len(ekk0))) == ekk0)

#@ common
def kristal_save(unlocked, stars=(0,) * 9, best=0):
    b = [ord("K"), ord("O"), unlocked] + list(stars) + [best & 255, best >> 8]
    c = 0x5A
    for v in b[2:]:
        c = (((c << 1) | (c >> 7)) & 255) ^ v
    return bytes(b + [c])
full = rom("cart.bin")
def tap(mask, player=0, after=4):
    k.pads[player] = mask; run(k, 2); k.pads[player] = 0; run(k, after)
# ---------------------------------------------------------------- games
def load_game(name):
    """Boot ROM in ROM, the game at $9000, started directly. Returns (konsol, symbols)."""
    k = Konsol(rom("boot.bin"))
    g = rom(f"game_{name}.bin")
    k.game[:len(g)] = g
    k.pc = 0x9000
    syms = {}
    for l in open(os.path.join(B, f"game_{name}.lbl")):
        _, addr, label = l.split()
        syms[label.lstrip(".")] = int(addr, 16)
    return k, syms

def hold(k, mask, frames, player=0):
    k.pads[player] = mask
    run(k, frames)
    k.pads[player] = 0
    run(k, 2)

def peek(k, syms, name, off=0, size=1):
    a = syms["_" + name] + off
    v = 0
    for i in range(size):
        v |= k.rd(a + i) << (8 * i)
    return v

def load_low(name):
    k = Konsol(rom("boot.bin"))
    g = rom(f"game_{name}.bin")
    k.ram[0x400:0x400 + len(g)] = g
    if os.path.exists(os.path.join(B, f"game_{name}.bin.ek")):      # extra data: where the loader leaves the port
        k.cart = bytearray(ek_block(rom(f"game_{name}.bin.ek")) + (rom(f"game_{name}.bin.dat") if os.path.exists(os.path.join(B, f"game_{name}.bin.dat")) else b"")); k.cart_addr = 0
    k.pc = 0x400
    syms = {}
    for l in open(os.path.join(B, f"game_{name}.lbl")):
        _, addr, label = l.split()
        syms[label.lstrip(".")] = int(addr, 16)
    return k, syms

def pal_nz(k, p):
    """True if palette p (0..15) has any non-black colour in entries 1..15."""
    a = 0x5000 + p * 32
    return any(k.ppu.vram[a + 2:a + 32])

#@ kristal
k, S = load_low("kristal")
check("kristal: fits below $8000 (loads at $0400)", len(rom("game_kristal.bin")) <= 0x7C00)
run(k, 60, shot="kristal_title.png")              # (the extra data, 8 KB, is read in first)
check("kristal: title screen", "KRISTALLERI TOPLA" in screen_text(k), screen_text(k))
check("kristal: title palettes visible after fade (text 0-3 and hero 8)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 8)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 8)])
check("kristal: crystals fall behind the title", sum(1 for i in range(8, 16) if k.rd(0x300 + 4 * i) < 240) >= 4)
ST_TITLE, ST_DEMO, ST_SELECT, ST_CARD, ST_PLAY, ST_PAUSE, ST_DEATH, ST_CLEAR, ST_OVER = range(9)
st = lambda: peek(k, S, "state")
tap(0x10, player=1)                       # Enter = keyboard player 2 Start
run(k, 10, shot="kristal_select.png")
txt = screen_text(k)
check("kristal: Start opens the mine select", st() == ST_SELECT and "TOPRAK OCAK" in txt and txt.count("KILITLI") == 8, txt)
tap(0x10)
run(k, 30, shot="kristal_card.png")
txt = screen_text(k)
check("kristal: level card (name, target, a line about the level)", st() == ST_CARD and "ILK KAZI" in txt and "HEDEF" in txt
      and "KRISTAL" in txt and "KAYADAN KAC" in txt, txt)
tap(0x80)                                 # A: on with the level
run(k, 10, shot="kristal_level1.png")
txt = screen_text(k)
check("kristal: level 1 drawn with its HUD", st() == ST_PLAY and "00/10" in txt and "PUAN" in txt and "OCAK 1-1" in txt, txt)
check("kristal: level 1-1 palettes visible after fade (text 0-3, hero 8, icons 13)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 8, 13)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 8, 13)])
W = 32
cell = lambda x, y: peek(k, S, "map", y * W + x) & 15
check("kristal: hero starts at (1,1)", peek(k, S, "hero_x") == 1 and peek(k, S, "hero_y") == 1)
check("kristal: the miner is a sprite", k.rd(0x300) < 240 and k.rd(0x302) <= 10)
def walk(mask, until, limit=120):
    """hold a direction until the hero reaches a cell (the game moves once per 6-frame step)"""
    k.pads[0] = mask
    for _ in range(limit):
        if until(): break
        run(k, 1)
    k.pads[0] = 0
    run(k, 2)
hx = lambda: peek(k, S, "hero_x")
hy = lambda: peek(k, S, "hero_y")
# the sprite slides: while walking right it moves a few pixels a frame, never a whole cell at once
# (the OAM the PPU shows: copied by DMA in the NMI)
xs = []
k.pads[0] = 0x01
for _ in range(20):
    run(k, 1); xs.append(k.ppu.vram[0x5201] | (0x100 if k.ppu.vram[0x5203] & 0x80 else 0))
k.pads[0] = 0; run(k, 2)
steps = [b - a for a, b in zip(xs, xs[1:])]
check("kristal: the miner slides from cell to cell", max(steps) <= 4 and sum(1 for d in steps if d > 0) >= 8, xs)
# (level 1-1: a crystal at (5,1), a rock at (10,1), a crystal at (16,1))
walk(0x01, lambda: hx() == 9)
check("kristal: walks right through dirt", hx() == 9 and cell(3, 1) == 0 and cell(8, 1) == 0, f"x={hx()}")
walk(0x04, lambda: hy() == 2)                 # down
walk(0x01, lambda: hx() == 10)                # right: under the rock at (10,1)
k.pads[0] = 0x01                              # right again: the rock wobbles once, then falls into (10,2)
wobbled = dusty = False
for _ in range(30):
    run(k, 1)
    if peek(k, S, "map", 1 * W + 10) & 0x20: wobbled = True
    if any(13 <= k.rd(0x300 + 4 * i + 2) <= 15 and k.rd(0x300 + 4 * i) < 240 for i in range(1, 5)): dusty = True
    if hx() == 11: k.pads[0] = 0
k.pads[0] = 0
run(k, 12)
check("kristal: the rock wobbles before it falls", wobbled)
check("kristal: rock falls into the dug cell", cell(10, 2) == 3 and cell(10, 1) == 0, f"(10,1)={cell(10,1)} (10,2)={cell(10,2)}")
check("kristal: dust flies where the rock lands", dusty)
pal5 = lambda: bytes(k.ppu.vram[0x5000 + 5 * 32 + 10:0x5000 + 5 * 32 + 18])
c0 = pal5(); run(k, 9)
check("kristal: the crystals' colours turn round", pal5() != c0)
walk(0x08, lambda: hy() == 1)                 # up to (11,1)
walk(0x01, lambda: hx() == 16)                # right to the crystal at (16,1)
check("kristal: crystals collected", peek(k, S, "gems") == 2 and peek(k, S, "score", size=2) == 20,
      f"gems={peek(k, S, 'gems')} hero=({hx()},{hy()})")
# B + direction: dig the dirt below without moving
k.pads[0] = 0x44; run(k, 8); k.pads[0] = 0; run(k, 2)
check("kristal: B + direction digs without moving", cell(16, 2) == 0 and (hx(), hy()) == (16, 1), f"({hx()},{hy()}) {cell(16, 2)}")
# a press shorter than a step is not lost
k.pads[0] = 0x01; run(k, 1); k.pads[0] = 0; run(k, 9)
check("kristal: a short press still moves one cell", (hx(), hy()) == (17, 1), f"({hx()},{hy()})")
# pause menu: Start, then Devam
tap(0x10)
check("kristal: Start opens the pause menu", st() == ST_PAUSE and "DURAKLADI" in screen_text(k) and "MENUYE DON" in screen_text(k),
      screen_text(k))
run(k, 1, shot="kristal_pause.png")
tap(0x10)
check("kristal: Devam goes back to the level", st() == ST_PLAY and "DURAKLADI" not in screen_text(k) and hx() == 17)
k.wr(S["_time_left"], 1); k.wr(S["_time_left"] + 1, 0)
run(k, 200, shot="kristal_timeout.png")
check("kristal: time out costs a life", peek(k, S, "lives") == 2 and st() == ST_PLAY and (hx(), hy()) == (1, 1),
      f"lives={peek(k, S, 'lives')} state={st()}")
# pause, Yeniden basla: the level again, one life less
tap(0x10); tap(0x04); tap(0x80)
run(k, 90)
check("kristal: pause menu restart costs a life", peek(k, S, "lives") == 1 and st() == ST_PLAY, f"lives={peek(k, S, 'lives')}")
# hold A: the level again; with the last life it is the end
walk(0x01, lambda: hx() == 3)
k.pads[0] = 0x80; run(k, 30)
check("kristal: holding A shows the restart bar", "YENIDEN" in screen_text(k))
run(k, 40); k.pads[0] = 0
run(k, 90, shot="kristal_over.png")
txt = screen_text(k)
check("kristal: A held on the last life: game over", st() == ST_OVER and "PUAN" in txt and "REKOR" in txt, txt)
run(k, 30); tap(0x10); run(k, 10)            # (a screen takes a few frames to draw)
check("kristal: game over goes back to the mine select", st() == ST_SELECT)
# play level 1 again and finish it with every crystal and no death: three stars, level 2 opens
tap(0x10); run(k, 25); tap(0x80); run(k, 5)
k.wr(S["_gems"], peek(k, S, "gems_total"))
k.wr(S["_won"], 1)
run(k, 60)
check("kristal: level end counts the time left into the points", st() == ST_CLEAR and "BOLUM TAMAM" in screen_text(k))
run(k, 140, shot="kristal_clear.png")
T_istar = int(next(l.split()[2] for l in open(os.path.join(B, "kristal/art.h")) if l.startswith("#define T_istar ")))
lit = sum(1 for c in range(64) if k.ppu.vram[0x4000 + 2 * (15 * 64 + c)] == T_istar)
check("kristal: level end gives three stars", peek(k, S, "time_left", size=2) == 0 and peek(k, S, "score", size=2) >= 250
      and lit == 3, f"score={peek(k, S, 'score', size=2)} stars={lit}")
tap(0x10); run(k, 10)
txt = screen_text(k)
check("kristal: then the card of the next level", st() == ST_CARD and "KAYA YOLU" in txt, txt)
save = bytes(k.ram[0x2E8:0x2F7])
check("kristal: save area: level 2 open, three stars on level 1", save[0:2] == b"KO" and save[2] == 2 and save[3] == 3, save.hex())
# switched on again (RAM kept): the save is read
k, S = load_low("kristal")
k.ram[0x2E8:0x2F7] = save
run(k, 60)
check("kristal: the best score on the title", "REKOR" in screen_text(k))
tap(0x10, player=1); run(k, 10)
txt = screen_text(k)
check("kristal: the save is read when the game starts again", txt.count("KILITLI") == 7, txt)
tap(0x01); tap(0x10); run(k, 10)
check("kristal: the opened level can be chosen", st() == ST_CARD and "KAYA YOLU" in screen_text(k))
# a wrong check byte: the save is not used
k, S = load_low("kristal")
k.ram[0x2E8:0x2F7] = save[:14] + bytes([save[14] ^ 1])
run(k, 60); tap(0x10, player=1); run(k, 10)
check("kristal: a broken save is not used", screen_text(k).count("KILITLI") == 8)
# left alone, the title plays a demo: the first level by itself, the door opens; a key ends it
k, S = load_low("kristal")
run(k, 680)
check("kristal: the title starts a demo when left alone", st() == ST_PLAY and peek(k, S, "demo") == 1 and "DEMO" in screen_text(k))
# the demo is the level's solution: it collects the crystals and goes out of the door, then the title again
most = opened = 0; died = False
for f in range(700):
    run(k, 1, shot="kristal_demo.png" if f == 300 else None)
    if st() != ST_PLAY: break
    most = max(most, peek(k, S, "gems")); opened |= peek(k, S, "exit_open"); died |= not peek(k, S, "alive")
check("kristal: the demo collects the crystals and leaves by the door", most >= 10 and opened and not died and st() == ST_TITLE,
      f"gems={most} open={opened} died={died} state={st()}")
run(k, 620)
tap(0x80)
check("kristal: a key ends the demo", st() == ST_TITLE)

# Faz 6: cracked walls and dynamite, set up on level 1 by writing the map
k, S = load_low("kristal")
run(k, 60); tap(0x10, player=1); run(k, 10); tap(0x10); run(k, 30); tap(0x80); run(k, 10)
EMPTY, DIRT, WALL, ROCK, GEM, GEM2, EXIT, HERO, CRACK, DYN, LIT, GAS, BOOM = range(13)
setc = lambda x, y, v: k.wr(S["_map"] + y * W + x, v)
# a rock over a gap over a cracked wall, walled in at the sides
for y in range(8, 12):
    setc(19, y, WALL); setc(21, y, WALL); setc(20, y, EMPTY)
setc(20, 7, WALL); setc(20, 8, ROCK); setc(20, 10, CRACK)
saw_hit = False
for _ in range(80):
    run(k, 1)
    if peek(k, S, "map", 10 * W + 20) == CRACK | 0x20: saw_hit = True
check("kristal: a falling rock breaks the cracked wall and falls through", saw_hit and cell(20, 10) == EMPTY and cell(20, 11) == ROCK,
      f"{[cell(20, y) for y in range(8, 12)]}")
# dynamite: place it to the right with B, run down; a stick next to it goes off too (chain),
# the crystal and the steel wall stay, the rock goes
k.wr(S["_dyns"], 2)
setc(2, 1, EMPTY); setc(3, 1, DYN); setc(3, 2, GEM); setc(4, 1, WALL); setc(4, 2, ROCK)
walk(0x41, lambda: cell(2, 1) == LIT, limit=20)
check("kristal: B + direction on an empty cell places lit dynamite", cell(2, 1) == LIT and (hx(), hy()) == (1, 1)
      and peek(k, S, "dyns") == 1, f"{cell(2, 1)} ({hx()},{hy()})")
walk(0x04, lambda: hy() == 3)
burnt = set()
for _ in range(40):
    run(k, 1); burnt |= {(x, y) for x in range(0, 6) for y in range(0, 4) if cell(x, y) == BOOM}
run(k, 20, shot="kristal_dynamite.png")
check("kristal: the dynamite blows up the 3x3 round it", {(1, 1), (2, 1), (1, 2), (2, 2)} <= burnt and cell(2, 2) != ROCK
      and cell(1, 2) == EMPTY and not any(y in (0, 3) for _, y in burnt), sorted(burnt))
check("kristal: a stick in the blast goes off too (chain)", cell(4, 2) != ROCK and cell(3, 1) != DYN, f"{cell(4, 2)} {cell(3, 1)}")
check("kristal: crystals and steel walls stay", cell(3, 2) == GEM and cell(4, 1) == WALL and cell(1, 0) == WALL,
      f"{cell(3, 2)} {cell(4, 1)}")
check("kristal: the miner out of the blast lives", peek(k, S, "alive") == 1 and st() == ST_PLAY)
# the last stick, right above the miner, who stays: the blast kills him
walk(0x48, lambda: cell(1, 2) == LIT, limit=20)
run(k, 30)
check("kristal: the blast kills the miner", st() == ST_DEATH and "PATLADIN" in screen_text(k), f"state={st()}")

# Faz 7: firedamp and mine carts, on a fresh level 1
k, S = load_low("kristal")
run(k, 60); tap(0x10, player=1); run(k, 10); tap(0x10); run(k, 30); tap(0x80); run(k, 10)
RAIL, CART = 13, 14
setc = lambda x, y, v: k.wr(S["_map"] + y * W + x, v)
setr = lambda x, y, v: k.wr(S["_rail"] + y * W + x, v)
# firedamp next to the miner: dug, it spreads for four steps and then blows up; the miner gets away
setc(2, 1, GAS)
k.pads[0] = 0x01
f = 0; dug = boom = None; smoky = False
while f < 120 and boom is None:
    run(k, 1); f += 1
    if dug is None and hx() == 2: dug = f
    if hx() >= 4: k.pads[0] = 0
    if any(k.rd(0x300 + 4 * i + 2) == 16 and k.rd(0x300 + 4 * i) < 240 for i in range(1, 5)): smoky = True
    if cell(2, 1) == BOOM: boom = f
k.pads[0] = 0
check("kristal: firedamp spreads (smoke) and blows up four steps after it is dug",
      dug is not None and boom is not None and 20 <= boom - dug <= 30 and smoky, f"dug={dug} boom={boom} smoke={smoky}")
run(k, 20)
check("kristal: the miner got away from the firedamp", peek(k, S, "alive") == 1 and hx() == 4 and cell(2, 2) != ROCK)
# a closed-in test track: rails on rows 8 and 10 from x=19 to 29
for y in range(7, 12):
    for x in range(18, 31):
        setc(x, y, WALL); setr(x, y, 0)
for y in (8, 10):
    for x in range(19, 30):
        setc(x, y, RAIL); setr(x, y, RAIL)
setc(20, 10, CART | 0x10); setc(23, 10, ROCK)          # row 10: a cart going right, a rock on the rails
setc(20, 8, CART | 0x10); setc(20, 7, ROCK)            # row 8: a cart with a rock lying on it
row10 = lambda: [cell(x, 10) for x in range(19, 30)]
run(k, 6 * 2 * 7)
r = row10()
check("kristal: the cart pushes the rock along the rails", r.index(ROCK) >= 7 and CART in r and r.index(CART) == r.index(ROCK) - 1,
      r)
run(k, 6 * 2 * 4)
r = row10()
check("kristal: at the end it turns back", r[-1] == ROCK and r.index(CART) < 9, r)
check("kristal: a rock lying on the cart holds it", cell(20, 8) == CART and cell(20, 7) == ROCK, [cell(x, 8) for x in range(19, 30)])
check("kristal: rails stay where the cart was", all(cell(x, 8) == RAIL for x in range(21, 30)) and cell(21, 10) in (RAIL, CART))
run(k, 1, shot="kristal_rails.png")
# the miner on the rails in front of the cart is run over
setc(hx(), hy(), 0)
cx = 19 + row10().index(CART)                   # going left now: the miner two cells to its left
k.wr(S["_hero_x"], cx - 2); k.wr(S["_hero_y"], 10); setc(cx - 2, 10, HERO)
f = 0
while f < 150 and st() == ST_PLAY:
    run(k, 1); f += 1
check("kristal: the cart runs the miner over", st() == ST_DEATH, f"state={st()} row={row10()}")

# Faz 8: the Lava Depths are dark; a save that opens level 3
k, S = load_low("kristal")
k.ram[0x2E8:0x2F7] = kristal_save(7)
run(k, 60); tap(0x10, player=1); run(k, 10)
for _ in range(6): tap(0x01)
tap(0x10); run(k, 30); tap(0x80); run(k, 10)
attr = lambda x, y: k.ppu.vram[0x4000 + 2 * ((2 + 2 * y) * 64 + 2 * x) + 1]
check("kristal: level 3 is dark", st() == ST_PLAY and peek(k, S, "dark") == 1 and peek(k, S, "level") == 6 and "OCAK 3-1" in screen_text(k))
check("kristal: the lantern lights the cells round the miner", attr(2, 1) in (4, 5, 6) and attr(3, 2) in (4, 5, 6) and attr(1, 4) in (4, 5, 6),
      [attr(x, 1) for x in range(1, 9)])
check("kristal: far cells are dim, far crystals glow a little", attr(8, 5) == 7 and attr(15, 1) == 10 and attr(9, 5) == 9,
      f"{attr(8, 5)} {attr(15, 1)} {attr(9, 5)}")
pv = lambda p, i: k.ppu.vram[0x5000 + p * 32 + 2 * i] | k.ppu.vram[0x5000 + p * 32 + 2 * i + 1] << 8
check("kristal: the dark palettes are dimmed copies", pv(7, 6) < pv(4, 6) and pv(10, 6) < pv(5, 6) and pv(7, 6) != 0, f"{pv(7, 6):03x} {pv(4, 6):03x}")
run(k, 1, shot="kristal_dark.png")
# walking: the light goes with the miner; each step's work fits in a frame (a main-loop pass every frame)
# (level 3-1: right 2, down 1, right 6)
l0 = peek(k, S, "loops"); f0 = k.frames
for mask, until in ((0x01, lambda: hx() == 3), (0x04, lambda: hy() == 2), (0x01, lambda: hx() == 9)):
    walk(mask, until, limit=40)
l1 = peek(k, S, "loops"); nf = k.frames - f0
check("kristal: in the dark every frame gets its main-loop pass (a step fits in a frame)", (l1 - l0) & 255 == nf & 255,
      f"{(l1 - l0) & 255}/{nf & 255}")
run(k, 30)
check("kristal: the light went with the miner", (hx(), hy()) == (9, 2) and attr(9, 4) in (4, 5, 6) and attr(1, 1) == 7 and attr(2, 1) == 7,
      f"({hx()},{hy()}) {attr(9, 4)} {attr(1, 1)}")
# the oil runs low: the light shrinks to two cells; a bottle fills the lantern
lit = lambda x, y: attr(x, y) in (4, 5, 6)
check("kristal: full oil: the light reaches three cells", lit(9, 5) and lit(11, 3), f"{attr(9, 5)} {attr(11, 3)}")
k.wr(S["_oil"], 20); run(k, 70)
check("kristal: low oil: the light shrinks", not lit(9, 5) and not lit(11, 3) and lit(9, 3) and lit(10, 2)
      and int(screen_text(k).splitlines()[1][14:16]) <= 20, f"{attr(9, 5)} {attr(11, 3)} {screen_text(k).splitlines()[1]}")
setc = lambda x, y, v: k.wr(S["_map"] + y * W + x, v)
OIL = 15
setc(hx() - 1, hy(), OIL)
x0 = hx(); walk(0x02, lambda: hx() == x0 - 1, limit=20)
check("kristal: an oil bottle fills the lantern", peek(k, S, "oil") >= 59, f"oil={peek(k, S, 'oil')}")
# high score entry on game over (rekor slot 0), preserving $02E8 save
k.wr(S["_score"], 0x58); k.wr(S["_score"] + 1, 0x02)     # 600 (> default 500 -> rank 1)
k.wr(S["_lives"], 1)
k.wr(S["_time_left"], 1); k.wr(S["_time_left"] + 1, 0)
run(k, 160)
check("kristal: high score reaches game over", st() == ST_OVER, f"state={st()}")
run(k, 45); tap(0x10); run(k, 15, shot="kristal_rekor.png")
check("kristal: high score name entry opens", "YENI REKOR!" in screen_text(k), screen_text(k))
hold(k, 0x08, 2); hold(k, 0x80, 2)                       # 'B'
hold(k, 0x80, 2); hold(k, 0x80, 2)                       # 'B', 'B'
run(k, 25)
slot0 = k.ram[0x210:0x210 + 19]
check("kristal: high score saved in slot 0 and $02E8 kept",
      bytes(slot0[1:4]) == b"BBB" and (slot0[4] | (slot0[5] << 8)) == 600 and bytes(k.ram[0x2E8:0x2EA]) == b"KO" and st() == ST_SELECT,
      f"slot0={bytes(slot0[:8])} save={bytes(k.ram[0x2E8:0x2EA])} st={st()}")

#@ kristal_seviye
ST_TITLE, ST_DEMO, ST_SELECT, ST_CARD, ST_PLAY, ST_PAUSE, ST_DEATH, ST_CLEAR, ST_OVER = range(9)
st = lambda: peek(k, S, "state")
W = 32
hx = lambda: peek(k, S, "hero_x")
hy = lambda: peek(k, S, "hero_y")
# Faz 9: every level is solved by its stored moves (tools/kristal_sim.py plans them on a model of the rules)
sys.path.insert(0, os.path.join(HERE, "../../tools"))
from kristal_sim import parse_level, decode
LV = os.path.join(HERE, "../games/kristal/levels")
BTN = {"": 0, "U": 0x08, "D": 0x04, "L": 0x02, "R": 0x01}
for i, name in enumerate(sorted(os.listdir(LV))):
    keys, _ = parse_level(os.path.join(LV, name))
    moves = decode(keys["solution"])
    k, S = load_low("kristal")
    k.ram[0x2E8:0x2F7] = kristal_save(9)
    run(k, 60); tap(0x10, player=1); run(k, 10)
    for _ in range(i): tap(0x01)
    tap(0x10); run(k, 30); tap(0x80); run(k, 3)
    ok_start = st() == ST_PLAY and peek(k, S, "level") == i
    done = 0
    for m in moves:
        k.pads[0] = BTN[m[1]] | 0x40 if m.startswith("b") else BTN[m]
        s0 = peek(k, S, "steps")
        for _ in range(14):
            run(k, 1)
            if peek(k, S, "steps") != s0 or st() != ST_PLAY: break
        if st() != ST_PLAY: break
        done += 1
    k.pads[0] = 0
    run(k, 3)
    check(f"kristal: level {name[:3]} is solved by its moves", ok_start and st() == ST_CLEAR and peek(k, S, "gems") >= int(keys["need"]),
          f"state={st()} after {done}/{len(moves)} moves, gems={peek(k, S, 'gems')}, at ({hx()},{hy()})")

#@ yildiz
# Yildiz Muhafizi v2 runs from $0400 with code and data in the extra data; the test variables are globals.
k, S = load_low("yildiz")
check("yildiz: fits below $8000 and the extra data in 17 KB",
      len(rom("game_yildiz.bin")) <= 0x7C00 and len(rom("game_yildiz.bin.ek")) <= 0x4400,
      f"{len(rom('game_yildiz.bin'))} + {len(rom('game_yildiz.bin.ek'))}")
def yw(name, v, size=1, off=0):
    for i in range(size): k.wr(S["_" + name] + off + i, (v >> (8 * i)) & 255)
def yr(name, size=1, off=0):
    return peek(k, S, name, off, size)
def ys(name, off=0, size=1):                     # signed
    v = peek(k, S, name, off, size)
    return v - (1 << (8 * size)) if v >> (8 * size - 1) else v
EN_SAUCER, EN_DART, EN_MINE, EN_KAMI, EN_TURRET, EN_SHIELD, EN_ROCK, EN_ROCKS, EN_LAYER = range(1, 10)
def spawn(slot, typ, x, y, hp=None, mode=0):
    yw("en_type", typ, 1, slot); yw("en_hp", hp if hp is not None else {1: 1, 2: 1, 3: 3, 4: 1, 5: 3, 6: 3, 7: 4, 8: 1, 9: 4}[typ], 1, slot)
    yw("en_t", 0, 1, slot); yw("en_mode", mode, 1, slot); yw("en_drop", 0, 1, slot); yw("en_fl", 0, 1, slot)
    yw("en_x", x * 4, 2, 2 * slot); yw("en_y", y * 4, 2, 2 * slot); yw("en_base", y * 4, 2, 2 * slot)
def start_sector(n, boss=0):
    yw("dbg_boss", boss); yw("dbg_sector", n)
    for _ in range(600):
        run(k, 1)
        if "SEKTOR" in screen_text(k) and yr("sector") == n - 1: break
    run(k, 5)
def in_play(maxf=900):
    for _ in range(maxf):
        run(k, 1)
        if yr("dirty") == 0 and "DALGA" in screen_text(k): return True
    return False

run(k, 180, shot="yildiz_title.png")
check("yildiz: title with the score table", "SON GALAKSI" in screen_text(k) and "REKOR TABLOSU" in screen_text(k) and "AMI" in screen_text(k)
      and "SPACE/ENTER" in screen_text(k), screen_text(k))
hold(k, 0x10, 2); run(k, 330, shot="yildiz_story.png")
check("yildiz: the story is told", "ANA GEMI DORT SEKTORU" in screen_text(k) and "SON UMUT" in screen_text(k), screen_text(k))

# every sector can be started directly: its card, then the sector's own sky
for n in (1, 2, 3, 4):
    k, S = load_low("yildiz"); run(k, 120)
    yw("dbg_sector", n)
    for _ in range(400):
        run(k, 1)
        if yr("sector") == n - 1 and any(nm in screen_text(k) for nm in ("ASTEROIT", "MOR BULUTSU", "MADEN ISTASYONU", "ANA GEMI")): break
    run(k, 70, shot=f"yildiz_card{n}.png")
    name = ("ASTEROIT KUSAGI", "MOR BULUTSU", "MADEN ISTASYONU", "ANA GEMI")[n - 1]
    check(f"yildiz: sector {n} card shows its name", name in screen_text(k) and yr("sector") == n - 1, screen_text(k))
    for _ in range(400):
        run(k, 1)
        if yr("dirty") == 0 and "DALGA" in screen_text(k): break
    run(k, 20)
    check(f"yildiz: sector {n} begins (score line, dalga 1)", "SEKTOR" in screen_text(k) and "DALGA" in screen_text(k), screen_text(k))
    check(f"yildiz: sector {n} uses its own backdrop colour", (k.ppu.vram[0x5000] | k.ppu.vram[0x5001] << 8) in (0x001, 0x103, 0x012, 0x200) and yr("sector") == n - 1)

# --- sector 1 in detail
k, S = load_low("yildiz"); run(k, 120)
yw("dbg_sector", 1)
check("yildiz: play", in_play(), screen_text(k))
check("yildiz: the first ship, three bombs", yr("lives") == 3 and yr("bombs") == 3 and yr("weapon") == 0)
k.pads[0] = 0x80                                         # hold A: auto fire
run(k, 100, shot="yildiz_play1.png")
check("yildiz: shots fly", sum(yr("sh_on", 1, i) for i in range(12)) >= 2, [yr("sh_on", 1, i) for i in range(12)])
# a saucer right in the line of fire is shot down and counts for the chain
px, py = yr("px", 2), yr("py", 2)
spawn(0, EN_SAUCER, px + 70, py)
yw("en_base", (py) * 4, 2, 0)
sc0 = yr("score", 2)
run(k, 40)
check("yildiz: a saucer is shot down for points", yr("score", 2) > sc0, f"score {sc0} -> {yr('score', 2)}")
check("yildiz: the chain counts", yr("chain") >= 1, yr("chain"))
k.pads[0] = 0
# the shielded ship is hit only from behind
yw("invuln", 250)
spawn(1, EN_SHIELD, px + 60, py, mode=0)
yw("en_a", 0, 1, 1)                                       # turns round only at the far left: its front is to the player for now
hp0 = yr("en_hp", 1, 1)
k.pads[0] = 0x80; run(k, 30); k.pads[0] = 0
check("yildiz: a shielded ship's front takes no damage", yr("en_type", 1, 1) == EN_SHIELD and yr("en_hp", 1, 1) == hp0, f"hp {hp0} -> {yr('en_hp', 1, 1)}")
yw("en_mode", 1, 1, 1)                                    # turned round: its back is to the player
yw("en_x", (px + 60) * 4, 2, 2); yw("en_y", py * 4, 2, 2)
k.pads[0] = 0x80; run(k, 30); k.pads[0] = 0
check("yildiz: from behind it can be hurt", yr("en_type", 1, 1) == 0 or yr("en_hp", 1, 1) < hp0)
# splitting asteroid: two small rocks
yw("invuln", 250)
for i in range(9): yw("en_type", 0, 1, i)
spawn(0, EN_ROCK, px + 70, py, hp=1)
k.pads[0] = 0x80; run(k, 40); k.pads[0] = 0
smalls = sum(1 for i in range(9) if yr("en_type", 1, i) == EN_ROCKS)
check("yildiz: a big asteroid splits in two", smalls == 2, f"{smalls} small rocks")

# --- power-ups
def give(kind, x=None, y=None):
    yw("pu_on", 1, 1, 0); yw("pu_kind", kind, 1, 0); yw("pu_t", 0, 1, 0)
    yw("pu_x", yr("px", 2) if x is None else x, 2, 0); yw("pu_y", yr("py", 2) if y is None else y, 2, 0)
for i in range(9): yw("en_type", 0, 1, i)
for i in range(10): yw("eb_on", 0, 1, i)
yw("invuln", 250)
give(0); run(k, 3)
check("yildiz: weapon power-up: double shot", yr("weapon") == 1 and yr("pu_on") == 0)
give(1); run(k, 3); check("yildiz: speed power-up", yr("spdlv") == 1)
give(2); run(k, 3); check("yildiz: shield power-up", yr("shield") == 1)
give(3); run(k, 3); check("yildiz: satellite power-up", yr("nopt") == 1)
give(4); run(k, 3); check("yildiz: bomb power-up", yr("bombs") == 4)
yw("weapon", 2); yw("cool", 0); k.pads[0] = 0x80; run(k, 4); k.pads[0] = 0
vy = sorted(ys("sh_vy", i) for i in range(12) if yr("sh_on", 1, i))
check("yildiz: weapon level 2 fires a three-way fan", -2 in vy and 2 in vy and 0 in vy, vy)
for i in range(12): yw("sh_on", 0, 1, i)
yw("weapon", 3); yw("cool", 0); k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
check("yildiz: weapon level 3 fires piercing lasers", any(yr("sh_on", 1, i) and yr("sh_kind", 1, i) for i in range(12)))
run(k, 3, shot="yildiz_weapons.png")
# a laser goes through a row of enemies
for i in range(9): yw("en_type", 0, 1, i)
for i in range(12): yw("sh_on", 0, 1, i)
px, py = yr("px", 2), yr("py", 2)
for i in range(3): spawn(i, EN_DART, px + 60 + 40 * i, py, hp=1)
yw("invuln", 250)
yw("cool", 0); k.pads[0] = 0x80; run(k, 6); k.pads[0] = 0
yw("cool", 99)
run(k, 40)
dead = sum(1 for i in range(3) if yr("en_type", 1, i) == 0)
check("yildiz: a laser pierces several enemies", dead >= 2, f"{dead} of 3 down")
yw("cool", 0)

# --- smart bomb
for i in range(9): yw("en_type", 0, 1, i)
for i in range(3): spawn(i, EN_SAUCER, 200 + 30 * i, 80 + 30 * i)
yw("eb_on", 1, 1, 0); yw("eb_x", 800, 2, 0); yw("eb_y", 400, 2, 0); yw("eb_vx", 0, 1, 0); yw("eb_vy", 0, 1, 0)
b0 = yr("bombs")
k.pads[0] = 0x40; run(k, 2); k.pads[0] = 0
white = (k.ppu.vram[0x5000] | k.ppu.vram[0x5001] << 8)
cleared = all(yr("en_type", 1, i) == 0 for i in range(9)) and yr("eb_on") == 0
run(k, 1, shot="yildiz_bomb.png")
run(k, 14)                                                 # (the flash holds the game for a few frames)
check("yildiz: the smart bomb wipes the screen", b0 == yr("bombs") + 1 and cleared, f"bombs {b0} -> {yr('bombs')}")
check("yildiz: the bomb flashes the screen white", white >= 0xAAA, hex(white))

# --- getting hit: shield, then a life
yw("invuln", 0); yw("shield", 1); yw("pdead", 0)
px, py = yr("px", 2), yr("py", 2)
yw("eb_on", 1, 1, 0); yw("eb_x", (px + 4) * 4, 2, 0); yw("eb_y", (py + 4) * 4, 2, 0); yw("eb_vx", 0, 1, 0); yw("eb_vy", 0, 1, 0)
run(k, 2)
check("yildiz: the shield takes one hit", yr("shield") == 0 and yr("lives") == 3)
yw("invuln", 0)
yw("eb_on", 1, 1, 0); yw("eb_x", (px + 4) * 4, 2, 0); yw("eb_y", (py + 4) * 4, 2, 0)
run(k, 2, shot="yildiz_hit.png")
check("yildiz: a hit costs a ship and a weapon level, the chain ends", yr("lives") == 2 and yr("weapon") == 2 and yr("chain") == 0, f"lives {yr('lives')} weapon {yr('weapon')}")
run(k, 100)
check("yildiz: the new ship appears, protected for a while", yr("pdead") == 0 and yr("invuln") > 0)

# --- the frame budget in a crowded, busy moment
yw("invuln", 250)
for i in range(9): spawn(i, EN_SAUCER if i % 2 else EN_DART, 120 + 20 * i, 40 + 20 * i)
for i in range(10):
    yw("eb_on", 1, 1, i); yw("eb_kind", i & 1, 1, i); yw("eb_x", (200 + i * 10) * 4, 2, 2 * i); yw("eb_y", (30 + 20 * i) * 4, 2, 2 * i)
    yw("eb_vx", 0xFE, 1, i); yw("eb_vy", 1, 1, i)
yw("weapon", 2); yw("nopt", 2); yw("invuln", 250)
for i in range(3): yw("par_life", 18, 1, i)
k.pads[0] = 0x80 | 0x08
l0 = yr("dbg_loops")
run(k, 120)
loops = (yr("dbg_loops") - l0) & 255
check("yildiz: the main loop keeps up with 60 fps in a crowd", loops >= 117, f"{loops} passes in 120 frames")
k.pads[0] = 0

# --- game over: continue screen, then the high score entry
yw("lives", 0); yw("pdead", 1)
yw("score", 3100, 2)
for _ in range(200):
    run(k, 1)
    if "OYUN BITTI" in screen_text(k): break
check("yildiz: game over offers a continue", "OYUN BITTI" in screen_text(k) and "DEVAM?" in screen_text(k), screen_text(k))
run(k, 1, shot="yildiz_continue.png")
hold(k, 0x80, 2)                                           # continue
for _ in range(500):
    run(k, 1)
    if yr("lives") == 3 and yr("pdead") == 0 and "DALGA" in screen_text(k): break
check("yildiz: continuing gives three ships again, one continue less", yr("lives") == 3 and yr("continues") == 1, f"{yr('lives')} {yr('continues')}")
yw("continues", 0); yw("lives", 0); yw("pdead", 1); yw("invuln", 0)
for _ in range(1500):
    run(k, 1)
    if "YENI REKOR!" in screen_text(k): break
check("yildiz: no continues left: the high score entry for a good score", "YENI REKOR!" in screen_text(k), screen_text(k))
run(k, 40)
hold(k, 0x08, 2); hold(k, 0x01, 2); hold(k, 0x08, 2); run(k, 1, shot="yildiz_rekor.png")
hold(k, 0x80, 2); hold(k, 0x80, 2)
for _ in range(300):
    run(k, 1)
    if "REKOR TABLOSU" in screen_text(k): break
run(k, 40, shot="yildiz_rekor2.png")
slot = 0x210 + 19 * 3
puan = k.rd(slot + 4) | k.rd(slot + 5) << 8 | k.rd(slot + 6) << 16
check("yildiz: the new score is first in the shared table (slot 3)", puan == 31000 and 32 <= k.rd(slot + 1) < 96, f"{puan} {k.rd(slot + 1)}")

# --- bosses: every sector's boss comes, has phases, can be beaten, then the results
names = ("TAS DEV", "HAYALET", "MADENCI", "ANA GEMI")
for n in (1, 2, 3, 4):
    k, S = load_low("yildiz"); run(k, 120)
    yw("dbg_boss", 1); yw("dbg_sector", n)
    for _ in range(700):
        run(k, 1)
        if yr("bs_on") and yr("bs_type") == n - 1: break
    check(f"yildiz: boss {n} arrives after the warning", yr("bs_on") == 1 and yr("bs_type") == n - 1)
    run(k, 140, shot=f"yildiz_boss{n}.png")
    check(f"yildiz: boss {n}: name and health bar on the score line", names[n - 1] in screen_text(k) and yr("bs_hp", 2) > 20)
    mx = yr("bs_max", 2)
    yw("invuln", 250)
    yw("bs_hp", mx * 2 // 3 - 1, 2); run(k, 4)
    ph1 = yr("bs_phase")
    run(k, 60, shot=f"yildiz_boss{n}_p2.png")
    yw("bs_hp", mx // 3 - 1, 2); run(k, 4)
    ph2 = yr("bs_phase")
    check(f"yildiz: boss {n} changes its phases", (ph1, ph2) == (1, 2), (ph1, ph2))
    # it shoots in its phases
    run(k, 120)
    check(f"yildiz: boss {n} shoots", yr("eb_on") + sum(yr("eb_on", 1, i) for i in range(1, 10)) >= 1)
    # a shot into its weak point hurts
    hp0 = yr("bs_hp", 2)
    core = {1: (5, 16, 18, 16), 2: (5, 15, 18, 18), 3: (18, 17, 14, 14), 4: (5, 22, 20, 20)}[n]
    for _try in range(8):                                   # the boss moves: aim again from where it is now
        run(k, 1)
        bx, by = yr("bs_x", 2), yr("bs_y", 2)
        for i in range(12): yw("sh_on", 0, 1, i)
        yw("sh_on", 1, 1, 0); yw("sh_kind", 0, 1, 0); yw("sh_vy", 0, 1, 0)
        yw("sh_x", bx + core[0] + core[2] // 2 - 18, 2, 0); yw("sh_y", by + core[1] + core[3] // 2 - 8, 2, 0)
        run(k, 1)
        if yr("bs_hp", 2) < hp0: break
    check(f"yildiz: a shot into boss {n}'s weak point hurts it", yr("bs_hp", 2) < hp0, f"{hp0} -> {yr('bs_hp', 2)}")
    # the rest of the body only stops the shot
    run(k, 1)
    hp0 = yr("bs_hp", 2)
    bx, by = yr("bs_x", 2), yr("bs_y", 2)
    yw("sh_on", 1, 1, 0); yw("sh_x", bx - 4, 2, 0); yw("sh_y", by + 2, 2, 0)
    run(k, 3)
    check(f"yildiz: the body of boss {n} is armoured", yr("bs_hp", 2) == hp0 and yr("sh_on", 1, 0) == 0, f"{hp0} -> {yr('bs_hp', 2)}")
    yw("bs_hp", 0, 2)                                       # beaten
    run(k, 45, shot=f"yildiz_boss{n}_dead.png")
    run(k, 85)
    for _ in range(600):
        run(k, 1)
        if "ISABET ORANI" in screen_text(k): break
    run(k, 200, shot=f"yildiz_sonuc{n}.png")
    check(f"yildiz: beating boss {n} brings the results", "ISABET ORANI" in screen_text(k) and "TOPLANAN GUC" in screen_text(k) and "BOSS SURESI" in screen_text(k), screen_text(k))
    hold(k, 0x10, 2)
    for _ in range(400):
        run(k, 1)
        if n < 4 and "SEKTOR %d" % (n + 1) in screen_text(k) or n == 4 and "ANA GEMI DUSTU" in screen_text(k): break
    if n == 4:
        run(k, 300, shot="yildiz_ending.png")
        check("yildiz: after the last boss the ending", "ANA GEMI DUSTU" in screen_text(k) or "SENIN SAYENDE" in screen_text(k), screen_text(k))
    else:
        check(f"yildiz: after sector {n} comes sector {n + 1}", yr("sector") == n and yr("score", 2) > 0, f"sector {yr('sector')}")

# --- pause and the menu
k, S = load_low("yildiz"); run(k, 120)
yw("dbg_sector", 1)
in_play()
hold(k, 0x10, 2); run(k, 3)
check("yildiz: Start pauses", "DURAKLATILDI" in screen_text(k))
hold(k, 0x10, 2); run(k, 3)
check("yildiz: Start goes on", "DURAKLATILDI" not in screen_text(k))
k.keys[0x76 >> 3] |= 1 << (0x76 & 7)                       # Esc
run(k, 3)
check("yildiz: Esc leaves the game (the boot ROM runs again)", k.pc >= 0xE000, f"pc {k.pc:04X}")

#@ fitil
k, S = load_low("fitil")
check("fitil: fits below $8000 (loads at $0400)", len(rom("game_fitil.bin")) <= 0x7C00)
run(k, 40, shot="fitil_setup.png")
check("fitil: setup screen names the keys", "OYUNCU SAYISI" in screen_text(k) and "SOL SHIFT" in screen_text(k)
      and "OKLAR" in screen_text(k) and "TUR SAYISI" in screen_text(k), screen_text(k))
check("fitil: setup palettes visible after fade (text 0-3 and players 8-11)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 8, 9, 10, 11)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 8, 9, 10, 11)])
hold(k, 0x01, 2); hold(k, 0x01, 2)        # Right x2: 4 players
check("fitil: player count", peek(k, S, "nplayers") == 4, f"{peek(k, S, 'nplayers')}")
hold(k, 0x02, 2)                          # Left: back to 3
hold(k, 0x04, 2); hold(k, 0x01, 2)        # Down -> TUR SAYISI, Right -> 5
check("fitil: round target switches to 5", peek(k, S, "win_target") == 5, f"{peek(k, S, 'win_target')}")
hold(k, 0x02, 2)                          # Left -> back to 3
check("fitil: round target switches back to 3", peek(k, S, "win_target") == 3, f"{peek(k, S, 'win_target')}")
hold(k, 0x10, 2)
run(k, 35, shot="fitil_arena.png")
check("fitil: 3-player round starts", peek(k, S, "nplayers") == 3 and peek(k, S, "alive_count") == 3,
      f"n={peek(k, S, 'nplayers')} alive={peek(k, S, 'alive_count')}")
check("fitil: arena palettes visible after fade (text 0-3 and players 8-11)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 8, 9, 10, 11)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 8, 9, 10, 11)])
G = lambda x, y: peek(k, S, "grid", y * 15 + x)
hold(k, 0x80, 1)                          # P1 drops a bomb at (1,1) ...
check("fitil: bomb placed", G(1, 1) == 3, f"{G(1,1)}")
hold(k, 0x04, 40)                         # ... and walks down, out of the flame's reach
check("fitil: P1 walked to safety", peek(k, S, "px") == 1 and peek(k, S, "py") >= 3, f"({peek(k, S, 'px')},{peek(k, S, 'py')})")
run(k, 130, shot="fitil_boom.png")
check("fitil: bomb exploded, P1 survived", G(1, 1) == 0 and peek(k, S, "palive") == 1)
# P2 and P3 blow themselves up: P1 wins the round
k.pads[1] = 0x80; k.pads[2] = 0x80
run(k, 2); k.pads[1] = 0; k.pads[2] = 0
run(k, 240, shot="fitil_round.png")
check("fitil: last player standing wins the round", peek(k, S, "pwins") == 1, f"wins={[peek(k, S, 'pwins', i) for i in range(4)]}")
check("fitil: round message", "OYUNCU TURU ALDI" in screen_text(k), screen_text(k))
# nobody leaves the arena: walking into the border is refused even if the grid said floor there
run(k, 100)                               # round 2 has started
k.wr(S["_grid"] + 1 * 15 + 0, 0)          # pretend the left border cell next to P1 were floor
hold(k, 0x02, 30)                         # P1 holds Left at (1,1)
check("fitil: the border is never walkable", peek(k, S, "round_no") == 2 and peek(k, S, "px") == 1,
      f"round {peek(k, S, 'round_no')} px {peek(k, S, 'px')}")
# shared pause menu: DEVAM and YENIDEN BASLA
hold(k, 0x10, 2); run(k, 5)
check("fitil: pause menu opens", "DURAKLADI" in screen_text(k) and "DEVAM" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 5)               # DEVAM
check("fitil: pause DEVAM resumes", "DURAKLADI" not in screen_text(k) and peek(k, S, "round_no") == 2)
hold(k, 0x10, 2); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 35)  # YENIDEN BASLA
check("fitil: pause YENIDEN restarts match", peek(k, S, "round_no") == 1 and peek(k, S, "pwins") == 0)
# give P1 2 wins and let P2+P3 blow themselves up -> P1 wins the match and slot 4 records KIR=1
k.wr(S["_pwins"], 2)
k.pads[1] = 0x80; k.pads[2] = 0x80
run(k, 2); k.pads[1] = 0; k.pads[2] = 0
run(k, 360)
slot4 = k.ram[0x210 + 19 * 4:0x210 + 19 * 5]
check("fitil: match win recorded in rekor slot 4 as KIR=1",
      bytes(slot4[1:4]) == b"KIR" and (slot4[4] | (slot4[5] << 8) | (slot4[6] << 16)) == 1,
      f"slot4={bytes(slot4[:10])}")
# finish match_won -> back to setup -> start -> pause -> MENUYE DON
run(k, 80)
hold(k, 0x80, 2); run(k, 50)
hold(k, 0x10, 2); run(k, 40)
hold(k, 0x10, 2); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 20)
check("fitil: pause MENUYE DON returns to boot ROM", k.pc >= 0xE000, f"pc={k.pc:04X}")

#@ olimpiyat
# Mahalle Olimpiyati v2: six events, lanes side by side, podium; runs from $0400. dbg_auto: the computer presses for the humans.
k, S = load_low("olimpiyat")
check("olimpiyat: fits below $8000", len(rom("game_olimpiyat.bin")) <= 0x7C00, len(rom("game_olimpiyat.bin")))
def ow(name, v, size=1, off=0):
    for i in range(size): k.wr(S["_" + name] + off + i, (v >> (8 * i)) & 255)
def orr(name, size=1, off=0): return peek(k, S, name, off, size)
run(k, 150, shot="olimpiyat_title.png")
check("olimpiyat: title", "OYUNCU SAYISI" in screen_text(k) and "ZORLUK" in screen_text(k) and "SHIFT" in screen_text(k) and "AMI" in screen_text(k), screen_text(k))
names = ("KOSU 100 M", "ENGELLI KOSU", "UZUN ATLAMA", "GULLE ATMA", "HALTER", "REFLEKS")
shots = ("kosu", "engelli", "atlama", "gulle", "halter", "refleks")
def play_event(ev, players, shot_at=300):
    global k, S
    k, S = load_low("olimpiyat"); run(k, 100)
    ow("nplayers", players); ow("diff", 1); ow("dbg_auto", 1); ow("dbg_ev", ev + 1)
    loops0 = None
    seen = False
    for f in range(9000):
        run(k, 1)
        t = screen_text(k)
        if f == shot_at: run(k, 1, shot=f"olimpiyat_{shots[ev]}_{players}.png")
        if (orr("scene") == 6 and "PUAN" in t): break
    return orr("scene") == 6 and "PUAN" in screen_text(k)
for ev in range(6):
    ok = play_event(ev, 1 if ev in (0, 1) else 2, shot_at=420 if ev < 2 else 300)
    check(f"olimpiyat: {names[ev]} is played to the podium", ok, f"event {orr('cur_ev')}")
    check(f"olimpiyat: {names[ev]} gives points", orr("pts") >= 1, f"pts {[orr('pts', 1, i) for i in range(4)]}")
# four players side by side in the sprint, the camera follows
k, S = load_low("olimpiyat"); run(k, 100)
ow("nplayers", 4); ow("dbg_auto", 1); ow("dbg_ev", 1)
for _ in range(2500):
    run(k, 1)
    if orr("frame_t", 2) > 60: break
run(k, 1, shot="olimpiyat_kosu_4.png")
sx = [k.rd(0x300 + 4 * i + 1) for i in range(4)]
check("olimpiyat: four runners on screen in four lanes", sum(1 for i in range(4) if k.rd(0x300 + 4 * i) < 240) == 4, [k.rd(0x300 + 4 * i) for i in range(4)])
l0 = orr("dbg_loops", 2); run(k, 100)
check("olimpiyat: the loop keeps up with 60 fps in a four-lane race", ((orr("dbg_loops", 2) - l0) & 0xFFFF) >= 97, (orr("dbg_loops", 2) - l0))
for _ in range(4000):
    run(k, 1)
    if (orr("scene") == 6 and "PUAN" in screen_text(k)) or "DEVAM: A" in screen_text(k): break
check("olimpiyat: all four finish and get a table", "DEVAM: A" in screen_text(k) or orr("scene") == 6, screen_text(k))
run(k, 1, shot="olimpiyat_tablo.png")
# a record is broken
k, S = load_low("olimpiyat"); run(k, 100)
ow("rec", 5000, 2, 0); ow("nplayers", 2); ow("dbg_auto", 1); ow("dbg_ev", 1)
for _ in range(4000):
    run(k, 1)
    if orr("fresh_rec") == 1: break
check("olimpiyat: a new record is noticed", orr("fresh_rec") == 1 and orr("rec", 2) < 5000, orr("rec", 2))
run(k, 5, shot="olimpiyat_rekor.png")
# event record persists across restart in $02CE..$02DC
saved_rec = orr("rec", 2)
ol_save = bytes(k.ram[0x02CE:0x02DD])
k, S = load_low("olimpiyat"); k.ram[0x02CE:0x02DD] = ol_save; run(k, 100)
check("olimpiyat: event record persists across restart", orr("rec", 2) == saved_rec and saved_rec < 5000, f"got {orr('rec', 2)} want {saved_rec}")
# shared pause menu during an event: DEVAM, YENIDEN BASLA, MENUYE DON
ow("nplayers", 2); ow("dbg_ev", 1)
for _ in range(600):
    run(k, 1)
    if "MAHALLE REKORU" in screen_text(k): break
run(k, 15)                                                # let intro fade-in finish
hold(k, 0x80, 2)
for _ in range(400):
    run(k, 1)
    if "MARS!" in screen_text(k): break
run(k, 10)
hold(k, 0x10, 2); run(k, 5)
check("olimpiyat: pause menu opens", "DURAKLADI" in screen_text(k) and "DEVAM" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 5)                               # DEVAM
check("olimpiyat: pause DEVAM resumes", "DURAKLADI" not in screen_text(k))
hold(k, 0x10, 2); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 40)            # YENIDEN BASLA -> back to event intro
check("olimpiyat: pause YENIDEN restarts event", "MAHALLE REKORU" in screen_text(k) or "KOSU 100 M" in screen_text(k), screen_text(k))
for _ in range(600):
    run(k, 1)
    if "MAHALLE REKORU" in screen_text(k): break
run(k, 15)
hold(k, 0x80, 2)
for _ in range(400):
    run(k, 1)
    if "MARS!" in screen_text(k): break
hold(k, 0x10, 2); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 20)
check("olimpiyat: pause MENUYE DON returns to boot ROM", k.pc >= 0xE000, f"pc={k.pc:04X}")
# a false start in the reflex event is a foul
k, S = load_low("olimpiyat"); run(k, 100)
ow("nplayers", 2); ow("dbg_ev", 6)
run(k, 30)
for _ in range(600):
    run(k, 1)
    if "A: BASLA" in screen_text(k): break
hold(k, 0x80, 2)
for _ in range(400):
    run(k, 1)
    if "TABANCAYI" in screen_text(k): break
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
run(k, 5, shot="olimpiyat_faul.png")
check("olimpiyat: pressing before the pistol is a foul", orr("res", 2, 0) == 9999 or "FAUL" in screen_text(k), screen_text(k))
# the podium ceremony and the shared table
k, S = load_low("olimpiyat"); run(k, 100)
ow("nplayers", 3); ow("dbg_auto", 1); ow("dbg_ev", 6)
for _ in range(5000):
    run(k, 1)
    if orr("scene") == 6 and "PUAN" in screen_text(k): break
run(k, 60, shot="olimpiyat_podyum.png")
check("olimpiyat: podium ceremony with the totals", orr("scene") == 6 and "PUAN" in screen_text(k), screen_text(k))
check("olimpiyat: confetti on the screen", sum(1 for i in range(28, 40) if k.rd(0x300 + 4 * i) < 240) >= 6)

#@ launcher
# ---------------------------------------------------------------- launcher (the real cartridge)
import re
full = rom("cart.bin")
def defines(path):
    return {m.group(1): int(m.group(2)) for m in re.finditer(r"#define (T_\w+) (\d+)", open(os.path.join(B, path)).read())}
TL = {**defines("launcher/art.h"), **defines("launcher/tabs.h")}
lsym = {}
for l in open(os.path.join(B, "game_launcher.lbl")):
    _, addr, label = l.split()
    lsym[label.lstrip(".")] = int(addr, 16)
# the jukebox buffer (JB_BUF in launcher/main.c) sits at $9A00: the linker does not know it, so the BSS must end below it
bss = re.search(r"^BSS\s+([0-9A-F]{6})\s+[0-9A-F]{6}\s+([0-9A-F]{6})", open(os.path.join(B, "game_launcher.map")).read(), re.M)
check("launcher: the variables (BSS) end below the jukebox buffer at $9A00", bss and int(bss.group(1), 16) + int(bss.group(2), 16) <= 0x9A00, bss and bss.groups())
lv = lambda k, name, size=1: sum(k.rd(lsym["_" + name] + i) << (8 * i) for i in range(size))
mapcell = lambda k, x, y: (k.ppu.vram[0x4000 + y * 128 + x * 2], k.ppu.vram[0x4000 + y * 128 + x * 2 + 1])
def to_home(k, limit=900):
    for _ in range(limit):
        run(k, 1)
        if k.test == 0xD1: return True
    return False
def to_launcher(k, limit=300):
    """until the launcher itself runs (the boot ROM's power-on line comes first), plus a few frames"""
    for _ in range(limit):
        run(k, 1)
        if k.test in (0xD0, 0xD1): break
    run(k, 15)
def press(k, mask, hold_frames=3, after=4):
    k.pads[0] = mask; run(k, hold_frames); k.pads[0] = 0; run(k, after)
# a cold start: the boot ROM's power-on line, then the opening scene with all five channels, then the home screen
k = Konsol(rom("boot.bin"), full)
k.apu_log = []
run(k, 20)
check("boot: the power-on line names AMIRAL 64", "AMIRAL 64  64K RAM  5 KANAL SES  HAZIR" in screen_text(k), screen_text(k)[:300])
run(k, 40, shot="launcher_splash.png")
check("launcher: started by the boot ROM instead of the menu", k.test in (0xD0, 0xD1) and "OYUN SEC" not in screen_text(k), f"test {k.test}")
run(k, 340)
chreg = lambda c: 0x16 if c == 4 else 4 * c + 2          # the wave channel's registers start at $8114
channels = [any(r == chreg(c) and v & 15 for _, r, v in k.apu_log) for c in range(5)]
check("launcher: the opening fanfare uses all five channels", all(channels), channels)
for _ in range(60):
    run(k, 1)
    if "AMIRAL OYUN EVI" in screen_text(k): break
txt = screen_text(k)
check("launcher: the opening ends with the company line and the slogan", "AMIRAL OYUN EVI" in txt, txt)
for _ in range(90):
    run(k, 1)
    if "BES KANAL" in screen_text(k): break
run(k, 2, shot="launcher_splash_end.png")
check("launcher: the slogan is typed", "BES KANAL" in screen_text(k), screen_text(k))
check("launcher: home screen after the opening", to_home(k))
run(k, 40, shot="launcher_home.png")
row0 = {}
row0_seen = lambda tab: row0.__setitem__(tab, [k.ppu.vram[0x4000 + 2 * c] for c in range(40) if 0x30 <= k.ppu.vram[0x4000 + 2 * c] <= 0x5A])
row0_seen("OYUNLAR")
txt = screen_text(k)
check("launcher: home screen: tabs, the game's text, the count read from the directory",
      all(w in txt for w in ("OYUNLAR", "MUZIK KUTUSU", "KOLLAR", "HAKKINDA", "MADENI KAZ", "OYUNCU", "01/09")), txt)
cells = [mapcell(k, 21, r) for r in range(17, 23)]
check("launcher: the first card is in the middle of the strip with its icon", cells[0][0] == TL["T_frT"] and cells[2][0] >= 136, cells)
l0 = lv(k, "loops", 2)
run(k, 100)
check("launcher: the main loop runs every frame (100 passes in 100 frames)", lv(k, "loops", 2) - l0 == 100, lv(k, "loops", 2) - l0)
press(k, 0x01, 3, 40)
run(k, 30, shot="launcher_blok.png")
check("launcher: Right picks the next game", "DUSEN BLOKLARI" in screen_text(k) and "02/09" in screen_text(k), screen_text(k))
# a choice spreads its work over frames; the loop keeps up (nearly every frame, and the next press is seen)
l0 = lv(k, "loops", 2)
press(k, 0x02, 3, 27)
check("launcher: after a choice the main loop still passes at least 28 of 30 frames", lv(k, "loops", 2) - l0 >= 28, lv(k, "loops", 2) - l0)
press(k, 0x01, 3, 40)
# Select: the tabs in turn
press(k, 0x20, 3, 30)
run(k, 10, shot="launcher_muzik_a.png")
row0_seen("MUZIK")
txt = screen_text(k)
check("launcher: Select opens MUZIK KUTUSU with the songs and effects", lv(k, "tab") == 1 and "ACILIS FANFARI" in txt and "DENIZ SARKISI" in txt and "MENU TEMASI" in txt and "PATLAMA" not in txt, txt)
k.apu_log = []
press(k, 0x80, 3, 1)
run(k, 100, shot="launcher_muzik.png")
bar_tiles = {mapcell(k, 24 + 3 * c, 13 - r)[0] for c in range(5) for r in range(8)}
check("launcher: A plays the opening fanfare, the channel meters move", any(TL["T_bar1"] <= v <= TL["T_bar8"] for v in bar_tiles) and
      sum(1 for c in range(5) if any(r == chreg(c) and v & 15 for _, r, v in k.apu_log)) >= 3, sorted(bar_tiles))
press(k, 0x08, 3, 4)
# the jukebox data (game_launcher.bin.dat): 'JB', games, songs, 8 bytes per game, 24 per song (name first)
jbd = rom("game_launcher.bin.dat")
jb_games, jb_songs = jbd[2], jbd[3]
jb_last = jbd[4 + 8 * jb_games + 24 * (jb_songs - 1):][:20].split(b"\0")[0].decode()
check("launcher: Up from the top wraps to the last item (the last game's last song), the list scrolls", mapcell(k, 1, 20)[0] == ord(">") and jb_last in screen_text(k) and mapcell(k, 1, 4)[0] == ord("^"), (jb_last, mapcell(k, 1, 20)))
check(f"launcher: the jukebox data holds every game's songs ({jb_songs} songs of {jb_games} games)", lv(k, "jb_n") == jb_songs and jb_games == len(re.findall(r"\w+=\w+", re.search(r"^JUKEBOX = (.*)$", open(os.path.join(HERE, "../Makefile")).read(), re.M).group(1))), lv(k, "jb_n"))
# a song of another game: Down wraps to the top, 25 more reach TILSIM: BASLIK (7 Kristal and 3 Blok songs come first)
for _ in range(26): press(k, 0x04, 3, 4)
check("launcher: the list shows the games' songs under their game names", mapcell(k, 1, 20)[0] == ord(">") or "TILSIM: BASLIK" in screen_text(k), screen_text(k))
k.apu_log = []
press(k, 0x80, 3, 1)
run(k, 240, shot="launcher_muzik_oyun.png")
# Align both APU logs on the song's start (filtre=2 -> reg 0x13 = 2): the first few frames before A takes effect
# still carry writes from ACILIS FANFARI and sfx_secim.
jb_s = next(f for f, r, v in k.apu_log if (r, v) == (0x13, 2))
jb_seq = [(f - jb_s, r, v) for f, r, v in k.apu_log if r < 0x40 and 0 <= f - jb_s < 230]
kg, _ = load_low("tilsim"); kg.apu_log = []
run(kg, 300)
gm_s = next(f for f, r, v in kg.apu_log if (r, v) == (0x13, 2))
gm_seq = [(f - gm_s, r, v) for f, r, v in kg.apu_log if r < 0x40 and 0 <= f - gm_s < 230]
chs = sum(1 for c in range(5) if any(r == chreg(c) and v & 15 for _, r, v in jb_seq))
check("launcher: A on TILSIM: BASLIK plays Tilsim's title song, read from the cartridge (the same notes as in the game)",
      len(jb_seq) > 1000 and jb_seq == gm_seq and chs >= 4, f"len {len(jb_seq)}/{len(gm_seq)} channels {chs}")
check("launcher: the channel meters move for another game's song", any(TL["T_bar1"] <= mapcell(k, 24 + 3 * c, 13 - r)[0] <= TL["T_bar8"] for c in range(5) for r in range(8)))
press(k, 0x40, 3, 4)
k.apu_log = []
run(k, 10)
silent = not any(r == chreg(c) and v & 15 for _, r, v in k.apu_log for c in range(5))
check("launcher: B stops the music",
      lv(k, "ses_playing") == 0 and not any(k.rd(lsym["_ses_on"] + c) for c in range(5)) and silent,
      f"playing={lv(k, 'ses_playing')} on={[k.rd(lsym['_ses_on'] + c) for c in range(5)]} silent={silent}")
press(k, 0x20, 3, 30)
run(k, 10, shot="launcher_kol_a.png")
row0_seen("KOLLAR")
txt = screen_text(k)
check("launcher: Select opens KOLLAR: four pads and the keys", lv(k, "tab") == 2 and "KOL" in txt and "KLAVYE" in txt and "LSH" in txt, txt)
k.pads[0] = 0x80 | 0x08; run(k, 4, shot="launcher_kol.png")
a_on = mapcell(k, 1 + 7, 6)[0] == TL["T_pa1"] and mapcell(k, 1 + 1, 6)[0] == TL["T_pu1"]
k.pads[0] = 0; run(k, 4)
a_off = mapcell(k, 1 + 7, 6)[0] == TL["T_pa0"] and mapcell(k, 1 + 1, 6)[0] == TL["T_pu0"]
check("launcher: the pad test shows buttons live (A and Up of pad 1 light up and go out)", a_on and a_off, (a_on, a_off))
k.keys[0x1D >> 3] |= 1 << (0x1D & 7); run(k, 3)
check("launcher: the pad test shows keyboard keys (W)", k.ppu.vram[0x4000 + 12 * 128 + 2 * 1 + 1] == 1, k.ppu.vram[0x4000 + 12 * 128 + 3])
k.keys[0x1D >> 3] &= ~(1 << (0x1D & 7)); run(k, 3)
press(k, 0x20, 3, 30)
run(k, 10, shot="launcher_hakkinda.png")
row0_seen("HAKKINDA")
check("launcher: no tab draws text on row 0 (the tab bar is on row 1)", len(row0) == 4 and not any(row0.values()), row0)
txt = screen_text(k)
check("launcher: Select opens HAKKINDA with the specs and credits", lv(k, "tab") == 3 and "AMIRAL OYUN EVI" in txt and "6502" in txt and "ISLEMCI" in txt, txt)
press(k, 0x20, 3, 30)
txt = screen_text(k)
check("launcher: Select goes round to OYUNLAR again, the same game chosen", lv(k, "tab") == 0 and "DUSEN BLOKLARI" in txt, txt)
# a high score of the game in the shared table shows on the card
for i in range(0x210, 0x2E0): k.ram[i] = 0
slot = 1                                              # Blok Yagmuru's slot
base = 0x210 + 19 * slot
body = b"ABC" + (12345).to_bytes(3, "little") + b"XYZ" + (500).to_bytes(3, "little") + b"QRS" + (100).to_bytes(3, "little")
chk = 0xA5
for b in body: chk ^= b
k.ram[base] = chk; k.ram[base + 1:base + 19] = body
press(k, 0x02, 3, 20); press(k, 0x01, 3, 40)
txt = screen_text(k)
check("launcher: the best score and its initials show on the card (shared high score table)", "REKOR" in txt and "ABC" in txt and "012345" in txt, txt)
# A loads the game through the boot ROM API
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
for _ in range(120):
    run(k, 1)
    if k.test == 0xB0: break
check("launcher: A loads the game through the boot ROM API", k.test == 0xB0, f"test {k.test}")
check("launcher: remembers the choice for the way back", bytes(k.ram[0x2FC:0x2FF]) == b"KW\x01", bytes(k.ram[0x2FC:0x2FF]))
run(k, 20)
k.pads[0] = 0x30; run(k, 3); k.pads[0] = 0          # Select + Start: back to the menu = the launcher, warm
for _ in range(300):
    run(k, 1)
    if k.test == 0xD1: break
check("launcher: back from a game without the opening, same game chosen",
      k.test == 0xD1 and "DUSEN BLOKLARI" in screen_text(k), screen_text(k))
# Start skips the opening
k = Konsol(rom("boot.bin"), full)
to_launcher(k)
k.pads[0] = 0x10; run(k, 3); k.pads[0] = 0
check("launcher: Start skips the opening scene", to_home(k, 200), f"test {k.test}")
# 15 games: the directory limit. The real launcher on a cartridge of 15 test entries with the ten icons
from mkcart import build as mk_build
ga = rom("gametest_A.bin")
ents = [("AMIRAL 64", 1, 1, rom("game_launcher.bin"), 1, 0, 0x400, rom("game_launcher.bin.ek"))]
nm = ["KRISTAL OCAK", "BLOK YAGMURU", "TILSIM", "YILDIZ MUHAFIZI", "FITIL ARENASI", "MAHALLE OLIMPIYATI", "KORIDOR 64",
      "DORUK'UN YOLCULUGU", "ALTIN KANCA", "OYUN ON", "OYUN ONBIR", "OYUN ONIKI", "OYUN ONUC", "OYUN ONDORT", "OYUN ONBES"]
for i, n in enumerate(nm):
    ents.append((n, 1, 2 if i == 9 else 1, ga, 0, [1, 5, 6, 2, 3, 4, 7, 8, 9, 1, 2, 3, 4, 5, 6][i], 0x9000, b""))
cart15 = bytes(mk_build(ents, True))
k = Konsol(rom("boot.bin"), cart15)
to_launcher(k)
k.pads[0] = 0x10; run(k, 3); k.pads[0] = 0
check("launcher: 15 games: home screen", to_home(k, 300), f"test {k.test}")
run(k, 30)
check("launcher: 15 games: the count is 15", "01/15" in screen_text(k), screen_text(k))
for g in range(1, 15):
    press(k, 0x01, 3, 6)
run(k, 40, shot="launcher_15.png")
txt = screen_text(k)
check("launcher: 15 games: Right 14 times reaches the last", "15/15" in txt and lv(k, "sel") == 14, txt)
cells = [mapcell(k, 18 + 7 * 14 + 1 + i - (lv(k, "kam_x", 2) >> 3 << 0) % 64 if False else 0, 17) for i in range(1)]
press(k, 0x01, 3, 40)
txt = screen_text(k)
check("launcher: 15 games: Right from the last wraps to the first", "01/15" in txt and lv(k, "sel") == 0, txt)
press(k, 0x02, 3, 40)
check("launcher: 15 games: Left from the first wraps to the last", "15/15" in screen_text(k) and lv(k, "sel") == 14)
for g in range(6): press(k, 0x02, 3, 6)
run(k, 30)
txt = screen_text(k)
check("launcher: icon 9 (Altin Kanca) has its text", "SALLANAN KANCAYLA" in txt and "BECERI" in txt and "YENI!" in txt, txt)
press(k, 0x02, 3, 20)
run(k, 30)
txt = screen_text(k)
check("launcher: icon 8 (Doruk's Journey) has its text and the NEW badge", "ZIPLA, MANTARLARI EZ" in txt and "PLATFORM" in txt and "YENI!" in txt, txt)
# the demo: 30 seconds without a key replays the opening, then each game's card in turn, a key ends it
k = Konsol(rom("boot.bin"), full)
to_launcher(k)
k.pads[0] = 0x10; run(k, 3); k.pads[0] = 0
to_home(k, 300)
check("launcher: no demo yet", lv(k, "demo_on") == 0)
for _ in range(1850): run(k, 1) if False else None
n = 0
while n < 2300 and not lv(k, "demo_on"):
    run(k, 10); n += 10
check("launcher: left alone for 30 seconds the demo starts", lv(k, "demo_on") == 1 and 1750 <= n <= 2250, n)
run(k, 100, shot="launcher_demo.png")
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
run(k, 80)
check("launcher: a key ends the demo, the home screen is back with its game", lv(k, "demo_on") == 0 and lv(k, "tab") == 0 and "OYUNLAR" in screen_text(k), screen_text(k))
k = Konsol(rom("boot.bin"), full)
k.pads[0] = 0x20                                    # Select held at power-up: the boot ROM menu
run(k, 140); k.pads[0] = 0; run(k, 5)
txt = screen_text(k)
check("Select at power-up: the boot ROM menu lists the cartridge", "OYUN SEC" in txt and "TILSIM" in txt and "BLOK YAGMURU" in txt, txt)

#@ blok
# ---------------------------------------------------------------- blok yagmuru
k, S = load_low("blok")
check("blok: fits below $8000 (loads at $0400)", len(rom("game_blok.bin")) <= 0x7C00)
run(k, 40, shot="blok_title.png")
check("blok: title screen + rekor table", "BASLANGIC SEVIYESI" in screen_text(k) and "AMI" in screen_text(k), screen_text(k))
check("blok: title palettes visible after fade (text 0-3 and sprites 12)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 12)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 12)])
check("blok: rekor table has blank rows between entries 1, 2, 3",
      chr(k.ppu.vram[0x4000 + (19 * 64 + 14) * 2]) == "1"
      and chr(k.ppu.vram[0x4000 + (21 * 64 + 14) * 2]) == "2"
      and chr(k.ppu.vram[0x4000 + (23 * 64 + 14) * 2]) == "3")
check("blok: old $02E0 address unused", k.rd(0x02E0) == 0)
# idle 20 seconds (1200 frames) starts attract-mode demo (fast-forward idle counter near 1200)
k.wr(S["_title_idle"], 1195 & 0xFF); k.wr(S["_title_idle"] + 1, 1195 >> 8)
run(k, 60, shot="blok_demo.png")
check("blok: demo mode starts after 20s idle", k.rd(S["_demo_mode"]) == 1)
run(k, 120)
check("blok: demo AI drops pieces", any(k.rd(S["_board"] + i) for i in range(220)) or peek(k, S, "score", size=4) > 0)
hold(k, 0x80, 2)                                    # any button exits demo back to title
run(k, 55)
check("blok: button exits demo to title", k.rd(S["_demo_mode"]) == 0 and "BASLANGIC SEVIYESI" in screen_text(k), screen_text(k))
hold(k, 0x10, 2)
run(k, 55, shot="blok_play.png")
check("blok: playfield", "SIRADAKI" in screen_text(k) and k.test == 0xB1)
def key(k, code, frames=2):
    k.keys[code >> 3] |= 1 << (code & 7); run(k, frames)
    k.keys[code >> 3] &= ~(1 << (code & 7)); run(k, 2)
k.wr(S["_cur"], 2); k.wr(S["_rot"], 0); k.wr(S["_px"], 3); k.wr(S["_py"], 4)   # a T piece in open space
key(k, 0x22)                                        # X: turn right
r1 = k.rd(S["_rot"])
key(k, 0x1A); key(k, 0x1A)                          # Z twice: turn left twice
check("blok: X / Z on the keyboard turn the piece", r1 == 1 and k.rd(S["_rot"]) == 3, f"rot {r1} -> {k.rd(S['_rot'])}")
hold(k, 0x80, 2)                                    # A: turn right (pad)
check("blok: A turns the piece", k.rd(S["_rot"]) == 0, f"rot {k.rd(S['_rot'])}")
held0 = k.rd(S["_hold"])
k.pads[0] = 0x20; run(k, 3)
check("blok: Select does not hold while it is down", k.rd(S["_hold"]) == held0)
k.pads[0] = 0; run(k, 3)
check("blok: Select holds the piece when let go", k.rd(S["_hold"]) == 2 and held0 == 255, f"hold {held0} -> {k.rd(S['_hold'])}")
for x in range(10):
    for y in range(22): k.wr(S["_board"] + y * 10 + x, 0)
# an I piece over a row with a 4-cell gap: a hard drop clears it
BOARD = S["_board"]
for x in (0, 1, 2, 7, 8, 9): k.wr(BOARD + 21 * 10 + x, 3)
k.wr(S["_cur"], 0); k.wr(S["_rot"], 0); k.wr(S["_px"], 3); k.wr(S["_py"], 1)
hold(k, 0x08, 4)                                    # Up: hard drop (the redraw after the board was cleared takes 2 frames)
run(k, 40, shot="blok_clear.png")
check("blok: a full row is cleared and scored", peek(k, S, "lines", size=2) == 1 and peek(k, S, "score", size=4) >= 100
      and all(k.rd(BOARD + 21 * 10 + x) == 0 for x in range(10)),
      f"lines {peek(k, S, 'lines', size=2)} score {peek(k, S, 'score', size=4)} row {[k.rd(BOARD + 210 + x) for x in range(10)]}")
# shared pause menu: DEVAM, YENIDEN BASLA
hold(k, 0x10, 2); run(k, 5)
check("blok: pause menu opens", "DURAKLADI" in screen_text(k) and "DEVAM" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 5)                         # DEVAM
check("blok: pause DEVAM resumes", "DURAKLADI" not in screen_text(k) and peek(k, S, "lines", size=2) == 1)
hold(k, 0x10, 2); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 35)      # YENIDEN BASLA
check("blok: pause YENIDEN restarts", "SIRADAKI" in screen_text(k) and peek(k, S, "lines", size=2) == 0 and peek(k, S, "score", size=4) == 0)
# set a high score (> 1000) and top out -> OYUN BITTI -> YENI REKOR!
k.wr(S["_score"], 0xD0); k.wr(S["_score"] + 1, 0x07); k.wr(S["_score"] + 2, 0); k.wr(S["_score"] + 3, 0)  # 2000
for _ in range(40):
    hold(k, 0x08, 2)
    run(k, 30)
    if "OYUN BITTI" in screen_text(k): break
run(k, 70, shot="blok_over.png")
check("blok: topping out ends the game", "OYUN BITTI" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 35, shot="blok_rekor.png")
check("blok: high score name entry appears", "YENI REKOR!" in screen_text(k), screen_text(k))
hold(k, 0x08, 2); hold(k, 0x80, 2)                  # 'B'
hold(k, 0x80, 2); hold(k, 0x80, 2)                  # 'B', 'B'
run(k, 40)
check("blok: high score saved in slot 1, $02E0 still empty",
      bytes(k.ram[0x210 + 19 * 1 + 1:0x210 + 19 * 1 + 4]) == b"BBB" and k.rd(0x02E0) == 0 and "BBB" in screen_text(k),
      f"slot1={bytes(k.ram[0x210 + 19:0x210 + 26])} 02E0={k.rd(0x02E0)}")
# pause menu MENUYE DON returns to boot ROM
hold(k, 0x10, 2); run(k, 40)                        # start game
hold(k, 0x10, 2); run(k, 5)                         # pause
hold(k, 0x04, 2); hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 20)
check("blok: pause MENUYE DON returns to boot ROM", k.pc >= 0xE000, f"pc={k.pc:04X}")

#@ tilsim
# ---------------------------------------------------------------- tilsim
import itertools
from collections import Counter
def tilsim_value(cards):
    """the game's scoring without charms (hand level 1)"""
    BC = [5, 12, 22, 30, 35, 40, 45, 70, 110]; BM = [1, 2, 2, 3, 4, 4, 5, 7, 9]
    r = [c & 15 for c in cards]; s_ = [c >> 4 for c in cards]; cnt = Counter(r)
    fl = len(cards) == 5 and len(set(s_)) == 1
    st = len(cards) == 5 and len(cnt) == 5 and (max(r) - min(r) == 4 or set(r) == {12, 0, 1, 2, 3})
    v = sorted(cnt.values(), reverse=True)
    t = (8 if st and fl else 7 if v[0] == 4 else 6 if v[0] == 3 and len(v) > 1 and v[1] == 2 else 5 if fl else 4 if st
         else 3 if v[0] == 3 else 2 if v[0] == 2 and len(v) > 1 and v[1] == 2 else 1 if v[0] == 2 else 0)
    sc = cards if t in (4, 5, 6, 8) else [max(cards, key=lambda c: c & 15)] if t == 0 else [c for c in cards if cnt[c & 15] >= 2]
    return (BC[t] + sum((c & 15) + 2 if (c & 15) < 9 else 11 if (c & 15) == 12 else 10 for c in sc)) * BM[t]

k, S = load_low("tilsim")
check("tilsim: fits below $8000 (loads at $0400)", len(rom("game_tilsim.bin")) <= 0x7C00)
run(k, 70, shot="tilsim_title.png")
check("tilsim: title with the seed", "KADERIN KARTLARI" in screen_text(k) and "TOHUM" in screen_text(k), screen_text(k))
def tilsim_enter(k):
    """from the stop's map into the gate"""
    for _ in range(300):
        run(k, 1)
        if "BASLANGIC JOKERI" in screen_text(k): hold(k, 0x80, 2)
        if k.test == 0xE3: break
    run(k, 20)
    hold(k, 0x80, 2)
    for _ in range(200):
        run(k, 1)
        if k.test == 0xE1: break
    run(k, 40)
hold(k, 0x10, 2)                                    # Start: play the shown seed with the classic deck
for _ in range(300):
    run(k, 1)
    if "BASLANGIC JOKERI" in screen_text(k):
        run(k, 10, shot="tilsim_start.png"); hold(k, 0x80, 2)
    if k.test == 0xE3: break
run(k, 30, shot="tilsim_map.png")
check("tilsim: the stop's map shows the gates and the hand levels",
      "SIRADAKI KAPI" in screen_text(k) and "EL SEVIYELERI" in screen_text(k), screen_text(k))
hold(k, 0x80, 2)
for _ in range(200):
    run(k, 1)
    if k.test == 0xE1: break
run(k, 40, shot="tilsim_hand.png")
hand_of = lambda: [k.rd(S["_hand"] + i) for i in range(k.rd(S["_hand_n"]))]
first = hand_of()
check("tilsim: 8 cards dealt, sorted by rank", len(first) == 8 and [c & 15 for c in first] == sorted([c & 15 for c in first], reverse=True),
      [hex(c) for c in first])
hold(k, 0x04, 2); run(k, 30, shot="tilsim_deck.png")                # Down: the deck grid
check("tilsim: Down shows the deck (the cards still to be drawn)", "DESTE" in screen_text(k) and "KALAN" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 30)
check("tilsim: any key goes back from the deck to the hand", "CIP" in screen_text(k) and "KALAN" not in screen_text(k), screen_text(k))
# the same seed deals the same hand
k2, _ = load_low("tilsim"); run(k2, 120); hold(k2, 0x10, 2); tilsim_enter(k2)
check("tilsim: the same seed deals the same cards", [k2.rd(S["_hand"] + i) for i in range(8)] == first)
def best(hand):
    b = (0, 0)
    for n in range(1, 6):
        for comb in itertools.combinations(range(len(hand)), n):
            v = tilsim_value([hand[i] for i in comb])
            if v > b[0]: b = (v, sum(1 << i for i in comb))
    return b
score = lambda: peek(k, S, "score", size=4)
gates = 0
shop_seen = False
k.wr(S["_ncharm"], 0)                              # (tilsim_value has no charms: drop the free starting charm)
for hand_no in range(30):
    v, m = best(hand_of())
    if hand_no and v < 90 and k.rd(S["_discards_left"]):
        # a weak hand: throw away up to 5 low cards that are not in a pair (Select acts when let go)
        h = hand_of(); cnt = Counter(c & 15 for c in h)
        out = sorted([i for i, c in enumerate(h) if cnt[c & 15] < 2], key=lambda i: h[i] & 15)[:5]
        if out:
            k.wr(S["_selmask"], sum(1 << i for i in out))
            hold(k, 0x20, 2); run(k, 20)
            continue
    before = score()
    k.wr(S["_selmask"], m)
    hold(k, 0x10, 2)
    k.pads[0] = 0x80                                # hold A: fast scoring
    for _ in range(900):
        run(k, 1)
        if k.test == 0xE2 or (score() - before == v and "KART SEC" in screen_text(k)): break
    k.pads[0] = 0
    if hand_no == 0:
        run(k, 5, shot="tilsim_scored.png")
        check("tilsim: a hand scores chips x mult like the rules say", score() - before == v, f"got {score() - before}, want {v}")
    if k.test == 0xE2:
        gates += 1
        for _ in range(500):                         # the payout tally: wait for the total, then A
            run(k, 1)
            if "TOPLAM" in screen_text(k): break
        run(k, 60, shot="tilsim_kazanc.png")
        check("tilsim: the payout is tallied line by line", "KAPI ODULU" in screen_text(k) and "TOPLAM" in screen_text(k) and "FAIZ" in screen_text(k), screen_text(k))
        hold(k, 0x80, 2)
        run(k, 160, shot="tilsim_shop.png")
        if not shop_seen:
            shop_seen = True
            check("tilsim: the shop opens after a gate", "PAZAR" in screen_text(k) and "ALTIN" in screen_text(k), screen_text(k))
            n0 = k.rd(S["_ncharm"]); g0 = k.rd(S["_gold"])
            hold(k, 0x80, 2); run(k, 10)
            check("tilsim: buying a charm costs gold", k.rd(S["_ncharm"]) == n0 + 1 and k.rd(S["_gold"]) < g0,
                  f"charms {k.rd(S['_ncharm'])} gold {g0}->{k.rd(S['_gold'])}")
        if gates == 2:
            # a card pack from the shop: Right Right A on the third place (the offer is forced), take the first card
            k.wr(S["_offer_type"] + 2, 3); k.wr(S["_sold"] + 2, 0); k.wr(S["_gold"], 40)
            hold(k, 0x01, 2); hold(k, 0x01, 2); run(k, 4)
            hold(k, 0x80, 2); run(k, 40, shot="tilsim_pack.png")
            check("tilsim: a card pack shows three cards to choose from", "DESTEYE EKLENIR" in screen_text(k), screen_text(k))
            hold(k, 0x80, 2); run(k, 40)
            xn = k.rd(S["_xn"]); xc = k.rd(S["_xcard"])
            check("tilsim: the chosen card joins the deck for good", xn == 1 and (xc >> 6 or xc & 15 == 15), f"xn {xn} card {xc:02X}")
            check("tilsim: back in the shop after the pack", "PAZAR" in screen_text(k), screen_text(k))
            hold(k, 0x10, 2)
            tilsim_enter(k)
            check("tilsim: the deck holds 53 cards with the pack card", k.rd(S["_deck_n"]) == 53 and k.rd(S["_xn"]) == 1, f"deck {k.rd(S['_deck_n'])}")
            break
        hold(k, 0x10, 2)
        tilsim_enter(k)
    run(k, 30)
check("tilsim: two gates opened by good play", gates == 2, f"gates {gates}")

# the order of the charms matters: a charm that multiplies and one that adds (ILK = 24 multiplies only in first place, ATES = 0 adds 4)
def one_hand_with(order, shot=None):
    kk, SS = load_low("tilsim"); run(kk, 120); hold(kk, 0x10, 2)
    tilsim_enter(kk)
    for i, c in enumerate(order):
        kk.wr(SS["_charm"] + i, c); kk.wr(SS["_charm_val"] + i, 0)
    kk.wr(SS["_ncharm"], len(order))
    before = peek(kk, SS, "score", size=4)
    kk.wr(SS["_selmask"], 1)
    hold(kk, 0x10, 2)
    kk.pads[0] = 0 if shot else 0x80
    for _ in range(900):
        run(kk, 1)
        if shot and "+4 CARPAN" in screen_text(kk): run(kk, 2, shot=shot); shot = None; kk.pads[0] = 0x80
        if peek(kk, SS, "score", size=4) > before and "KART SEC" in screen_text(kk): break
    kk.pads[0] = 0
    return peek(kk, SS, "score", size=4) - before
a_, b_ = one_hand_with([24, 0]), one_hand_with([0, 24], shot="tilsim_scored_charm.png")
check("tilsim: the order of the charms changes the score (first-place multiplier before the adder)", a_ > b_ > 0, f"{a_} vs {b_}")
# the copy charm (KOPYA = 30) repeats the one on its right: ATES adds +4 mult, so [KOPYA, ATES] beats [ATES] = [ATES, KOPYA]
c1, c2, c3 = one_hand_with([30, 0]), one_hand_with([0]), one_hand_with([0, 30])
check("tilsim: the copy charm repeats the charm to its right (and nothing when it is last)", c1 > c2 > 0 and c2 == c3, f"{c1} {c2} {c3}")
# enhanced cards: one card played (a 10, chips 10 + 5 for the high card, mult 1); the gold one adds 30 chips and a coin, the glass one
# doubles the mult, the stone one is 50 chips with no rank, the steel one in the hand multiplies by 1.5
def one_hand_cards(cards, mask=1):
    kk, SS = load_low("tilsim"); run(kk, 120); hold(kk, 0x10, 2)
    tilsim_enter(kk)
    kk.wr(SS["_ncharm"], 0)
    for i, c in enumerate(cards): kk.wr(SS["_hand"] + i, c)
    kk.wr(SS["_hand_n"], len(cards)); kk.wr(SS["_selmask"], mask)
    before = peek(kk, SS, "score", size=4); g0 = kk.rd(SS["_gold"])
    hold(kk, 0x10, 2)
    kk.pads[0] = 0x80
    for _ in range(900):
        run(kk, 1)
        if peek(kk, SS, "score", size=4) > before and "KART SEC" in screen_text(kk): break
    kk.pads[0] = 0
    return peek(kk, SS, "score", size=4) - before, kk.rd(SS["_gold"]) - g0
plain, _ = one_hand_cards([0x08, 0x01])
gold_, dg = one_hand_cards([0x48, 0x01])
glass, _ = one_hand_cards([0x88, 0x01])
stone, _ = one_hand_cards([0x0F, 0x01])
steel, _ = one_hand_cards([0x08, 0xC1], 1)
check("tilsim: a plain card scores chips x mult", plain == 15, plain)
check("tilsim: a gold card adds 30 chips and a coin", gold_ == 45 and dg >= 1, f"{gold_} gold {dg}")
check("tilsim: a glass card doubles the mult", glass == 30, glass)
check("tilsim: a stone card is 50 chips with no rank", stone == 55, stone)
check("tilsim: a steel card held in the hand multiplies the mult by 1.5", steel == 22, steel)
k, S = load_low("tilsim")
# skipping a gate gives its tag; the short deck has no 2 3 4
k, S = load_low("tilsim")
run(k, 70)
hold(k, 0x01, 2); hold(k, 0x01, 2)                  # deck: KLASIK -> KOR -> KISA
run(k, 5, shot="tilsim_title.png")
check("tilsim: deck chosen on the title", k.rd(S["_deck_kind"]) == 2 and "KISA" in screen_text(k), screen_text(k))
hold(k, 0x10, 2)
for _ in range(300):
    run(k, 1)
    if "BASLANGIC JOKERI" in screen_text(k): hold(k, 0x80, 2)
    if k.test == 0xE3: break
run(k, 30)
kind, arg = k.rd(S["_tag_kind"]), k.rd(S["_tag_arg"])
gold0, lv0 = k.rd(S["_gold"]), k.rd(S["_hlevel"] + arg)
hold(k, 0x40, 2)                                    # B: skip the small gate
for _ in range(100):
    run(k, 1)
    if k.rd(S["_gate"]) == 1: break
ok = {0: k.rd(S["_gold"]) == gold0 + 10, 1: k.rd(S["_hlevel"] + arg) == lv0 + 1, 2: k.rd(S["_free_rerolls"]) == 3 if "_free_rerolls" in S else True,
      3: True, 4: True, 5: k.rd(S["_ncharm"]) == 1}[kind]
check("tilsim: skipping the small gate gives its tag and moves on", k.rd(S["_gate"]) == 1 and ok, f"tag {kind} gate {k.rd(S['_gate'])}")
tilsim_enter(k)
check("tilsim: the short deck has 40 cards without 2 3 4", k.rd(S["_deck_n"]) == 40 and all((c & 15) >= 3 for c in hand_of()),
      [hex(c) for c in hand_of()])
k.keys[0x76 >> 3] |= 1 << (0x76 & 7)                # Esc: back to the menu (the boot ROM resets)
run(k, 3)
check("tilsim: Esc leaves the game (the boot ROM runs again)", k.pc >= 0xE000, f"pc {k.pc:04X}")

#@ koridor
# ---------------------------------------------------------------- koridor 64
k, S = load_low("koridor")
check("koridor: fits below $8000 (loads at $0400)", len(rom("game_koridor.bin")) <= 0x7C00)
run(k, 80, shot="koridor_title.png")
check("koridor: title names the keys and rekor table", "SHIFT" in screen_text(k) and "OKLAR" in screen_text(k) and "AMI" in screen_text(k), screen_text(k))
check("koridor: title palettes visible after fade (text 0-3 and sprites 12)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 12)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 12)])
hold(k, 0x10, 2); run(k, 30, shot="koridor_play.png")
check("koridor: level 1 with its HUD", "DEPO" in screen_text(k) and "MERMI" in screen_text(k), screen_text(k))
check("koridor: play palettes visible after fade (text 0-3, enemy 12, gun 13)",
      all(pal_nz(k, p) for p in (0, 1, 2, 3, 12, 13)),
      [pal_nz(k, p) for p in (0, 1, 2, 3, 12, 13)])
# the view is drawn: wall tiles (96..223) fill the middle row of the view
mid = [k.ppu.vram[0x4000 + 2 * (12 * 64 + c)] for c in range(40)]
check("koridor: walls in the view", all(96 <= t < 224 for t in mid), mid)
def setp(x, y, a):
    for name, v in (("px", int(x * 256)), ("py", int(y * 256)), ("ang", a)):
        k.wr(S["_" + name], v & 255); k.wr(S["_" + name] + 1, v >> 8)
f0 = k.rd(S["_frames_drawn"])
k.pads[0] = 0x01; run(k, 120); k.pads[0] = 0
fps = (k.rd(S["_frames_drawn"]) - f0) & 255
check("koridor: at least 20 frames a second while turning", fps >= 40, f"{fps} frames in 2 s")
run(k, 10)                                          # (the game still holds the last pad state for a frame)
setp(5.3, 2.5, 0)                                   # a demon straight ahead in the first room
for name, v in (("ex", 0x0780), ("ey", 0x0280)):
    k.wr(S["_" + name], v & 255); k.wr(S["_" + name] + 1, v >> 8)
run(k, 6, shot="koridor_demon.png")
oam = [k.rd(0x300 + 4 * i + 2) for i in range(64) if k.rd(0x300 + 4 * i) < 240]
check("koridor: the demon is drawn as sprites", len(oam) > 8, oam)
for _ in range(6):
    if k.rd(S["_kills"]): break
    k.pads[0] = 0x80; run(k, 4); k.pads[0] = 0; run(k, 14)
check("koridor: shooting the demon kills it", k.rd(S["_kills"]) == 1 and k.rd(S["_ammo"]) < 30,
      f"kills {k.rd(S['_kills'])} ammo {k.rd(S['_ammo'])}")
# shared pause menu: DEVAM and YENIDEN BASLA
hold(k, 0x10, 4); run(k, 5)
check("koridor: pause menu opens", "DURAKLADI" in screen_text(k) and "DEVAM" in screen_text(k), screen_text(k))
hold(k, 0x80, 2); run(k, 6)                         # DEVAM
check("koridor: pause DEVAM resumes", "DURAKLADI" not in screen_text(k) and k.rd(S["_kills"]) == 1)
hold(k, 0x10, 4); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 30)      # YENIDEN BASLA
check("koridor: pause YENIDEN restarts level", k.rd(S["_kills"]) == 0 and "DEPO" in screen_text(k))
setp(2.5, 4.6, 256)                                 # walk south into the door at (2,6)
k.pads[0] = 0x08; run(k, 40); k.pads[0] = 0; run(k, 4)
check("koridor: walking into a door opens it", k.rd(S["_map"] + 6 * 32 + 2) == 0)
check("koridor: walls stop the player", k.rd(S["_py"] + 1) < 9)
setp(17.5, 10.6, 256)                               # the exit portal at (17,11)
k.pads[0] = 0x08; run(k, 30); k.pads[0] = 0; run(k, 30, shot="koridor_exit.png")
check("koridor: the portal ends the level", "SIRADAKI KAT" in screen_text(k) and k.rd(S["_won"]) == 1, screen_text(k))
hold(k, 0x10, 4); run(k, 40)
check("koridor: level 2 follows", k.rd(S["_level"]) == 2 and "REAKTOR" in screen_text(k), screen_text(k))
# win level 2 with high score -> ZAFER! -> YENI REKOR! (slot 6)
k.wr(S["_score"], 0xD0); k.wr(S["_score"] + 1, 0x07)  # 2000 (> default 1500)
setp(16.5, 16.6, 256)                               # level 2 exit portal at (16,17)
k.pads[0] = 0x08; run(k, 30); k.pads[0] = 0; run(k, 30)
check("koridor: level 2 victory banner", "USSU GOLGELERDEN" in screen_text(k), screen_text(k))
hold(k, 0x10, 4); run(k, 25, shot="koridor_rekor.png")
check("koridor: high score name entry opens", "YENI REKOR!" in screen_text(k), screen_text(k))
hold(k, 0x08, 2); hold(k, 0x80, 2)                  # 'B'
hold(k, 0x80, 2); hold(k, 0x80, 2)                  # 'B', 'B'
run(k, 30)
slot6 = k.ram[0x210 + 19 * 6:0x210 + 19 * 7]
check("koridor: high score saved in slot 6",
      bytes(slot6[1:4]) == b"BBB" and (slot6[4] | (slot6[5] << 8)) >= 2000,
      f"slot6={bytes(slot6[:8])}")
# start again -> pause -> MENUYE DON returns to boot ROM
hold(k, 0x10, 2); run(k, 30)
hold(k, 0x10, 4); run(k, 5)
hold(k, 0x04, 2); hold(k, 0x04, 2); hold(k, 0x80, 2); run(k, 20)
check("koridor: pause MENUYE DON returns to boot ROM", k.pc >= 0xE000, f"pc {k.pc:04X}")

#@ altin
# ---------------------------------------------------------------- Altin Kanca (1-2 player mining game)
k, S = load_low("altin")
check("altin: fits below $8000 (31 KB)", len(rom("game_altin.bin")) <= 0x7C00, f"{len(rom('game_altin.bin'))} bytes")
def aw(name, v, size=1, off=0):
    for i in range(size): k.wr(S["_" + name] + off + i, (v >> (8 * i)) & 255)
def ar(name, size=1, off=0):
    return peek(k, S, name, off, size)
def asg(name, off=0):
    v = peek(k, S, name, off, 1)
    return v - 256 if v >= 128 else v

run(k, 40, shot="altin_title.png")
txt = screen_text(k)
check("altin: title screen with modes and high scores",
      "1 OYUNCU" in txt and "2P KARSILIKLI" in txt and "2P ORTAK" in txt and "REKOR TABLOSU" in txt, txt)

# Fixed seed, start 1P, skip story with Start
aw("dbg_seed", 7)
hold(k, 0x10, 3); run(k, 50)                           # Start -> story box (types letter by letter)
check("altin: story box shown", "DEDENIN ESKI MADENI" in screen_text(k), screen_text(k))
hold(k, 0x10, 3); run(k, 25)                           # Start skips story -> stage 1 play
check("altin: stage 1 starts", ar("screen") == 1 and "PARA:" in screen_text(k) and "HEDEF:" in screen_text(k), screen_text(k))

# Frame budget check: main loop runs every frame
l0 = ar("loops", 2)
run(k, 60)
check("altin: main loop runs every frame (60 passes in 60 frames)", ar("loops", 2) - l0 == 60, ar("loops", 2) - l0)

# Wait for hook to swing to angle ~0 (straight down toward the medium gold at tile (19,13)), hold A to grab it
for _ in range(200):
    run(k, 1)
    if -2 <= asg("h_ang") <= 2 and ar("h_state") == 0: break
m0 = ar("money", 2)
k.pads[0] = 0x80
for _ in range(50):
    run(k, 1)
    if ar("h_state") == 2: break
run(k, 5, shot="altin_1p.png")
k.pads[0] = 0
for _ in range(120):
    run(k, 1)
    if ar("h_state") == 0: break
check("altin: holding A at the right angle catches gold and increases money", ar("money", 2) > m0, f"{m0} -> {ar('money', 2)}")

# Heavy vs light retraction speed: compare OBJ_GOLD_L (3) vs OBJ_GOLD_S (1)
aw("h_state", 2); aw("h_len4", 400, 2); aw("h_len", 100, 2)
aw("h_carry", 3); aw("h_cspeed", 3)                    # giant gold
len_h0 = ar("h_len", 2); run(k, 20); dh_heavy = len_h0 - ar("h_len", 2)
aw("h_state", 2); aw("h_len4", 400, 2); aw("h_len", 100, 2)
aw("h_carry", 1); aw("h_cspeed", 11)                   # small gold
len_l0 = ar("h_len", 2); run(k, 20); dh_light = len_l0 - ar("h_len", 2)
check("altin: heavy object retracts slower than light object", dh_heavy < dh_light and dh_heavy > 0, f"heavy {dh_heavy} vs light {dh_light}")

# Dynamite (B) destroys held heavy item
aw("h_state", 2); aw("h_len4", 400, 2); aw("h_len", 100, 2); aw("h_carry", 6); aw("h_cspeed", 4); aw("dyn", 2)
hold(k, 0x40, 2); run(k, 5)
check("altin: B throws dynamite and clears held item", ar("h_carry") == 0 and ar("dyn") == 1, f"carry={ar('h_carry')} dyn={ar('dyn')}")

# Stage goal reached -> shop opens, buying item deducts money
aw("money", 1000, 2); aw("timer_sec", 1); aw("timer_sub", 2)
for _ in range(160):
    run(k, 1)
    if ar("screen") == 2: break
run(k, 10, shot="altin_dukkan.png")
check("altin: reaching goal opens the shop", ar("screen") == 2 and "HOS GELDIN" in screen_text(k), screen_text(k))
ms0 = ar("money", 2); pr0 = ar("shop_price", 2)
hold(k, 0x80, 2); run(k, 5)
check("altin: buying in shop deducts money", ar("money", 2) == ms0 - pr0 and ar("shop_bought") == 1, f"{ms0} - {pr0} != {ar('money', 2)}")
hold(k, 0x10, 2); run(k, 15)                           # Start leaves shop -> stage 2
check("altin: leaving shop starts stage 2", ar("screen") == 1 and ar("stage") == 2, f"scr={ar('screen')} st={ar('stage')}")

# Time runs out below goal -> OYUN BITTI
aw("money", 100, 2); aw("timer_sec", 1); aw("timer_sub", 2)
for _ in range(40):
    run(k, 1)
    if ar("screen") == 3: break
run(k, 10, shot="altin_sonu.png")
check("altin: missing goal shows OYUN BITTI", ar("screen") == 3 and "HEDEFE ULASILAMADI" in screen_text(k), screen_text(k))

# 2-player VS mode: both ropes extend toward each other and collide -> both retract
k, S = load_low("altin")
run(k, 45)
hold(k, 0x04, 3); run(k, 12)                           # Down -> 2P KARSILIKLI
hold(k, 0x10, 3); run(k, 25)                           # Start -> play 2P VS
check("altin: 2P VS mode starts", ar("screen") == 1 and ar("mode") == 1 and "1P:" in screen_text(k) and "2P:" in screen_text(k), screen_text(k))
aw("h_state", 0, 1, 0); aw("h_state", 0, 1, 1)
aw("h_ang", 58, 1, 0); aw("h_dir", 1, 1, 0)            # P1 aimed right-down (hits P2 at y~92, clear of objects)
aw("h_ang", 256 - 58, 1, 1); aw("h_dir", 255, 1, 1)    # P2 aimed left-down (crossing P1!)
k.pads[0] = 0x80; k.pads[1] = 0x80
collided = False
for f in range(60):
    run(k, 1)
    if ar("h_state", 1, 0) == 2 and ar("h_state", 1, 1) == 2 and ar("sp_t") > 0:
        collided = True
        run(k, 1, shot="altin_2p.png")
        break
k.pads[0] = 0; k.pads[1] = 0
check("altin: 2P ropes collide and both retract", collided, f"st=({ar('h_state',1,0)},{ar('h_state',1,1)}) sp={ar('sp_t')}")

#@ ses
# ---------------------------------------------------------------- sound: APU model, sound engine
import math
import numpy as np
from apu_model import APU, render_log, tone_stats
def model_mean(writes, frames=30):
    a = APU()
    for r, v in writes: a.write(r, v)
    return float(np.concatenate([a.render(735) for _ in range(frames)]).mean())
sq = [(0x10, 15), (0x11, 15), (0, 194), (1, 0), (2, 0x1F), (3, 0)]
f, _ = tone_stats([(0, r, v) for r, v in sq], 60)
check("APU model: square P=194 at 1001.6 Hz (as tb_apu)", abs(f - 1001.6) < 4, f"{f:.1f} Hz")
m = model_mean(sq)
check("APU model: 25 % duty, volume 15, master 15 -> mean level 63.3", abs(m - 63.3) < 1.5, f"{m:.1f}")
f, _ = tone_stats([(0, r, v) for r, v in [(0x10, 15), (0x11, 15), (8, 48), (9, 0), (10, 0x0F), (11, 0)]], 60)
check("APU model: triangle P=48 at 996.5 Hz", abs(f - 996.5) < 4, f"{f:.1f} Hz")
_, rms = tone_stats([(0, r, v) for r, v in [(0x10, 15), (0x11, 15), (12, 20), (13, 0), (14, 0x0F), (15, 0)]], 30)
check("APU model: noise is heard", rms > 0.02, f"rms {rms:.3f}")

# APU v2 in the model, with the numbers tb_apu checks in VHDL
def model_v2(writes, ticks=0, frames=10):
    a = APU(2)
    for r, v in writes:
        if r == "tick": a.frame_tick()
        else: a.write(r, v)
    for _ in range(ticks): a.frame_tick()
    return float(np.concatenate([a.render(735) for _ in range(frames)]).mean())
base = [(0x10, 15), (0x11, 0x1F)]
m = model_v2(base + [(0x20 + i, 0xFF) for i in range(8)] + [(0x14, 48), (0x15, 0), (0x16, 15), (0x17, 0)])
check("APU v2 model: wave channel level (tb_apu: 112..124)", 112 < m < 124, f"{m:.1f}")
m = model_v2(base + [(0x1A, 0x20), (0, 194), (1, 0), (2, 0x2C), (3, 0)], ticks=4, frames=2)
check("APU v2 model: attack after 4 frames (tb_apu: 12..22)", 12 < m < 22, f"{m:.1f}")
m = model_v2(base + [(0x1A, 0x06), (0, 194), (1, 0), (2, 0xAF), (3, 0)], ticks=20, frames=2)
check("APU v2 model: decay stops at the sustain volume (tb_apu: 45..56)", 45 < m < 56, f"{m:.1f}")
a = APU(2)
for r, v in base + [(4, 200), (5, 0), (6, 0x2F), (7, 0), (0x19, 0x8B)]: a.write(r, v)
a.frame_tick()
check("APU v2 model: sweep 200 -> 175", a.period[1] == 175, a.period[1])

def load_player(name, ver=2):
    k = Konsol(rom("boot.bin"))
    k.apu_version = ver
    g = rom(f"sesoyna_{name}.bin")
    k.ram[0x400:0x400 + len(g)] = g
    if os.path.exists(os.path.join(B, f"sesoyna_{name}.bin.ek")):
        k.cart = bytearray(ek_block(rom(f"sesoyna_{name}.bin.ek"))); k.cart_addr = 0
    k.pc = 0x400
    syms = {}
    for l in open(os.path.join(B, f"sesoyna_{name}.lbl")):
        _, addr, label = l.split()
        syms[label.lstrip(".")] = int(addr, 16)
    run(k, 5)
    return k, syms
NOTE_NAMES = "C C# D D# E F F# G G# A A# B".split()
def note_of(period, tri=False):
    f = 1562500 / ((32 if tri else 8) * (period + 1))
    m = round(12 * math.log2(f / 440) + 57)
    return f"{NOTE_NAMES[m % 12]}{m // 12}"
def channel_notes(log, ch, frames, tri=False):
    """the notes channel ch starts (period changes while its volume is up), in order"""
    per, vol, out = 0, 0, []
    byf = {}
    for f, r, v in log: byf.setdefault(f, []).append((r, v))
    for f in range(frames):
        for r, v in byf.get(f, ()):
            if r == 4 * ch: per = (per & 0xF00) | v
            elif r == 4 * ch + 1: per = (per & 0xFF) | (v & 15) << 8
            elif r == 4 * ch + 2: vol = v & 15
        n = note_of(per, tri) if vol else None
        if n and (not out or out[-1] != n): out.append(n)
        if not vol and out and out[-1] is not None: out.append(None)
    return [n for n in out if n]

k, S = load_player("deneme", 1)
cyc = {"in": False, "n": 0, "sum": 0, "max": 0}
tick, step0 = S["_ses_tick"], k.step
def timed_step():
    if not cyc["in"] and k.pc == tick:
        cyc.update({"in": True, "sp": k.sp, "c0": k.cycles})
    step0()
    if cyc["in"] and k.sp == cyc["sp"] + 2:
        c = k.cycles - cyc["c0"]; cyc["in"] = False
        cyc["n"] += 1; cyc["sum"] += c; cyc["max"] = max(cyc["max"], c)
k.step = timed_step
k.wr(S["_secim"], 0); k.wr(S["_komut"], 1)
k.apu_log = []
f0 = k.frames
run(k, 240)
log = [(f - f0, r, v) for f, r, v in k.apu_log]
mel = channel_notes(log, 0, 240)
check("ses: the test song's melody (square 1)", mel[:5] == ["A5", "G5", "E5", "C5", "D5"], mel[:8])
arp = channel_notes(log, 1, 60)
check("ses: arpeggio chords on square 2 (A minor)", set(arp[:6]) == {"A4", "C5", "E5"}, arp[:8])
bass = channel_notes(log, 2, 240, tri=True)
check("ses: triangle bass and kick", "A3" in bass and len(bass) > 4, bass[:10])
check("ses: noise drums", sum(1 for f, r, v in log if r == 14 and v & 15) >= 8)
check("ses: no wave channel writes on an APU v1", not any(0x14 <= r <= 0x2F for f, r, v in log))
check("ses: version 1 detected", k.rd(S["_surum"]) == 1)
# an effect borrows square 1, then the music has it back
k.wr(S["_secim"], 0); k.wr(S["_komut"], 2)
k.apu_log = []
f0 = k.frames
run(k, 90)
log = [(f - f0, r, v) for f, r, v in k.apu_log]
fx = channel_notes(log, 0, 40)
check("ses: the effect plays on square 1 (C5 E5 G5 C6 ...)", fx[:4] == ["C5", "E5", "G5", "C6"], fx[:8])
check("ses: after the effect the music has square 1 again", k.rd(S["_ses_on"] + 5) == 0 and k.rd(S["_ses_on"]) == 1
      and any(f > 50 and r == 2 and v & 15 for f, r, v in log))
k.step = step0
avg = cyc["sum"] // max(cyc["n"], 1)
check("ses: the engine takes under 9 % of a frame (avg), 15 % at most", avg < 9400 and cyc["max"] < 15600,
      f"avg {avg} max {cyc['max']} cycles of {6250000 // 60}")
run(k, 700)
check("ses: the song loops back (L)", k.rd(S["_ses_playing"]) == 1)
k.wr(S["_komut"], 3); run(k, 3)
check("ses: stop", k.rd(S["_ses_playing"]) == 0 and not any(k.rd(S["_ses_on"] + i) for i in range(5)))
# APU v2: the wave channel plays (its wave RAM loaded from the instrument's wave)
k, S = load_player("deneme", 2)
check("ses: APU v2 detected", k.rd(S["_surum"]) == 2)
k.wr(S["_secim"], 0); k.wr(S["_komut"], 1)
k.apu_log = []
f0 = k.frames
run(k, 200)
log = [(f - f0, r, v) for f, r, v in k.apu_log]
vox = [8, 13, 15, 14, 10, 6, 5, 7, 11, 12, 10, 6, 3, 2, 4, 7, 8, 8, 6, 3, 1, 1, 3, 6, 8, 9, 7, 4, 2, 2, 4, 6]
check("ses: v2 wave RAM holds the 'vox' wave", list(k.apu[0x20:0x30]) == [vox[2 * i] << 4 | vox[2 * i + 1] for i in range(16)],
      list(k.apu[0x20:0x30]))
wv = []
per, vol = 0, 0
for f, r, v in log:
    if r == 0x14: per = (per & 0xF00) | v
    elif r == 0x15: per = (per & 0xFF) | (v & 15) << 8
    elif r == 0x16: vol = v & 15
    if r == 0x16 and vol:
        n = note_of(per, tri=True)
        if not wv or wv[-1] != n: wv.append(n)
check("ses: v2 wave channel plays its part (E4 F4 ...)", wv[:2] == ["E4", "F4"], wv[:6])
check("ses: v2 channel mask has the wave channel", (0x11, 0x1F) in [(r, v) for f, r, v in k.apu_log] or k.apu[0x11] == 0x1F)

# the library's effects through k_sfx (the old SFX_ ids)
k, S = load_player("std")
for i in range(8):
    k.wr(S["_secim"], i); k.wr(S["_komut"], 2)
    k.apu_log = []
    run(k, 4)
    ok = any(r in (2, 6, 10, 14) and v & 15 for f, r, v in k.apu_log)
    if not ok: break
    run(k, 120)
check("ses: the 8 standard effects play", ok, f"effect {i}")

# a recording renders to sound (the registers set before it count too)
sys.path.insert(0, os.path.join(HERE, "../../tools"))
import sesdinle
kd, Sd = sesdinle.player("deneme")
lg, nf = sesdinle.record(kd, Sd, 1, 0, 120, True)
x = render_log(lg, nf, 2)
check("ses: a recorded song renders to sound (sesdinle)", float(np.sqrt((x ** 2).mean())) > 0.03,
      f"rms {float(np.sqrt((x ** 2).mean())):.4f}")

#@ muzik
# ---------------------------------------------------------------- every game has its own music
def plays_music(k, S, frames=120):
    k.apu_log = []
    run(k, frames)
    loud = {r >> 2 for f, r, v in k.apu_log if r < 16 and (r & 3) == 2 and v & 15}
    return k.rd(S["_ses_playing"]) == 1 and len(loud) >= 2, loud
for g, low in (("blok", 1), ("yildiz", 1), ("fitil", 1), ("olimpiyat", 1), ("koridor", 1), ("tilsim", 1), ("kristal", 1), ("altin", 1)):
    k, S = load_low(g) if low else load_game(g)
    ok, loud = plays_music(k, S)
    check(f"{g}: its title music plays (channels {sorted(loud)})", ok)
    shared = any(n in S for n in ("_rekor_isim_gir", "_durak"))     # the shared name entry and pause menu (lib/rekor.c, lib/durak.c) use k_sfx
    check(f"{g}: no old k_sfx effects linked (only through the shared screens)", g in ("yildiz", "olimpiyat", "altin") or shared or "_sfx_std_blip" not in S)
k, S = load_low("tilsim")
ek = rom("game_tilsim.bin.ek")
run(k, 120)
check("tilsim: the music came from the cartridge's extra data to $9000",
      len(ek) > 1000 and bytes(k.rd(0x9000 + i) for i in range(len(ek))) == ek, f"{len(ek)} bytes")
k = Konsol(rom("boot.bin"), rom("cart.bin"))
k.apu_log = []
run(k, 90)
check("launcher: the opening fanfare plays", any(r == 2 and v & 15 for f, r, v in k.apu_log))
# the real cartridge: Tilsim loaded by the boot ROM finds its music after itself
full = rom("cart.bin")
k = Konsol(rom("boot.bin"), full)
k.pads[0] = 0x20; run(k, 140); k.pads[0] = 0; run(k, 5)      # Select at power-up: the boot ROM menu
for _ in range(3):
    k.pads[0] = 0x04; run(k, 3); k.pads[0] = 0; run(k, 3)    # down to TILSIM (4th entry)
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
for _ in range(400):
    run(k, 1)
    if k.test == 0xE0: break
run(k, 120)
check("tilsim from the cartridge: extra data (code, pictures, music) read in: the title runs", k.test == 0xE0
      and "TOHUM" in screen_text(k) and "KADERIN KARTLARI" in screen_text(k), f"test {k.test}")
# and Kristal Ocak (2nd entry): its pictures, palettes and music come from the extra data too
ekk = rom("game_kristal.bin.ek")
k = Konsol(rom("boot.bin"), full)
k.pads[0] = 0x20; run(k, 140); k.pads[0] = 0; run(k, 5)
k.pads[0] = 0x04; run(k, 3); k.pads[0] = 0; run(k, 3)
k.pads[0] = 0x80; run(k, 3); k.pads[0] = 0
run(k, 300, shot="kristal_cart.png")
check("kristal from the cartridge: extra data read in, the title is up and its music plays",
      bytes(k.rd(0xB000 + i) for i in range(len(ekk))) == ekk and "KRISTALLERI TOPLA" in screen_text(k)
      and any(r < 16 and (r & 3) == 2 and v & 15 for _, r, v in k.apu_log[-400:]), screen_text(k)[:400])

#@ nocart
# no cartridge
k = run(Konsol(rom("boot.bin"), b""), 150)
check("missing cartridge message", "KARTUS BULUNAMADI" in screen_text(k), screen_text(k))

#@ kutuphane
# the shared library parts (lib/fade.c kamera.c msprite.c kutu.c rekor.c durak.c, k_split2): tests/libtest.c is
# driven by writing a command number to `cmd`; `done` follows it when the command has finished
k, S = load_game("libtest")
run(k, 5)
def poke(name, v, size=1):
    for i in range(size): k.wr(S["_" + name] + i, (v >> (8 * i)) & 255)
def call(c, maxf=800, probe=None, **kw):
    """run command c to its end (a blocking one may take many frames); returns the probe's value each frame"""
    for n, v in kw.items(): poke(n, v, {"lw": 2, "lres": 4}.get(n, 1))
    poke("done", 0); poke("cmd", c)
    trace = []
    for f in range(maxf):
        run(k, 1)
        if probe: trace.append(probe())
        if peek(k, S, "done") == c: return trace
    raise RuntimeError(f"command {c} did not finish")
pal1 = lambda: (k.ppu.vram[0x5022], k.ppu.vram[0x5023] & 15)       # palette 1, colour 1: pal_a[1] = $F84
lum = lambda: sum((v >> 4) + (v & 15) for v in pal1()[:1]) + pal1()[1]
check("lib: the test program runs", peek(k, S, "frame_count") > 0)
check("lib: palette starts as written", pal1() == (0x84, 0xF), pal1())
tr = call(1, a1=8, probe=lum)
check("lib: k_fade_out darkens step by step to black, one step a frame", pal1() == (0, 0) and all(a >= b for a, b in zip(tr, tr[1:])) and tr[0] > tr[-1] and len(tr) <= 12, tr)
tr = call(1, a1=8, probe=lum)
check("lib: a second k_fade_out while black stays black (no flash of the old colours)", not any(tr) and pal1() == (0, 0), tr)
tr = call(2, a1=8, probe=lum)[1:]                # (the first sample is still the old, full colour)
check("lib: k_fade_in brightens from black back to the colours", pal1() == (0x84, 0xF) and all(a <= b for a, b in zip(tr, tr[1:])) and tr[-1] > tr[0], tr)
check("lib: k_fade_in preserves untouched palettes (text palette 0 stays bright)",
      (k.ppu.vram[0x5002], k.ppu.vram[0x5003] & 15) == (0xFF, 0xF),
      (k.ppu.vram[0x5002], k.ppu.vram[0x5003] & 15))
tr = call(3, a1=8, probe=lambda: pal1())[1:]
check("lib: k_flash starts white and falls back to the colours, one step a frame", tr[0][1] >= 14 and tr[0][0] >= 0xE0 and pal1() == (0x84, 0xF) and len(tr) <= 12, tr)
call(4, a1=6, a2=30)
dx = [v - 256 if v > 127 else v for v in (peek(k, S, "log_dx", i) for i in range(40))]
dy = [v - 256 if v > 127 else v for v in (peek(k, S, "log_dy", i) for i in range(40))]
check("lib: k_shake stays within its amplitude, moves, and dies down", max(map(abs, dx + dy)) <= 6 and any(dx[:10]) and any(dy[:10])
      and not any(dx[30:] + dy[30:]), (dx, dy))
# camera: 200 columns, HUD of 2 rows; the tile of column c, row r is c * 3 + r
k.ppu.vram[0x4000 + 2 * 50:0x4000 + 2 * 50 + 2] = b"HU"        # a HUD tile at row 0, column 50 must stay
def map_ok(x, lo_row=2):
    bad = []
    for c in range(x >> 3, min((x >> 3) + 41, 200)):
        for r in range(lo_row, 30):
            a = 0x4000 + r * 128 + (c & 63) * 2
            if k.ppu.vram[a] != (c * 3 + r) & 255 or k.ppu.vram[a + 1] != c & 7: bad.append((c, r))
    return bad
call(5, lw=200, a1=2)
check("lib: kam_ayarla(0) draws the first 41 columns, HUD rows untouched", not map_ok(0) and k.ppu.vram[0x4000 + 100] == ord("H"), map_ok(0)[:4])
call(6, lw=0, a1=8)
check("lib: kam_uygula with a HUD: the top fixed, the world from line 14", peek(k, S, "split_line") == 14 and peek(k, S, "split_xl") == 0)
for _ in range(110): call(6, lw=1000, a1=8)
kx = peek(k, S, "kam_x", size=2)
check("lib: kam_takip follows the hero at the given speed, hero near the middle", kx == 840, kx)
check("lib: every column in view is in the map after streaming right", not map_ok(kx), map_ok(kx)[:4])
check("lib: the scroll registers carry the camera", peek(k, S, "split_xl") + 256 * peek(k, S, "split_xh") == 840 & 511, "")
for _ in range(110): call(6, lw=100, a1=8)
kx = peek(k, S, "kam_x", size=2)
check("lib: kam_takip back to the left (the left edge streams in)", kx == 0 and not map_ok(kx), (kx, map_ok(kx)[:4]))
call(7, lw=5000)
kx = peek(k, S, "kam_x", size=2)
check("lib: kam_ayarla clamps to the end of the level (200 columns)", kx == 1280 and not map_ok(kx), (kx, map_ok(kx)[:4]))
# k_split2: three bands in a frame, seen line by line
call(8, a1=0)
rec = {}
orig = k.ppu.line
def spy(L): rec[L] = k.ppu.scroll_x; return orig(L)
k.ppu.line = spy
run(k, 1); k.frame(render=True)
k.ppu.line = orig
check("lib: k_split + k_split2: three bands (0, 100 from line 42, 200 from line 122)",
      rec[10] == 0 and rec[30] == 0 and rec[50] == 100 and rec[100] == 100 and rec[130] == 200 and rec[239] == 200,
      {l: rec[l] for l in (10, 30, 50, 100, 130, 239)})
call(8, a1=1)
rec = {}
k.ppu.line = spy
run(k, 1); k.frame(render=True)
k.ppu.line = orig
check("lib: k_split2(0) switches the second band off", rec[50] == 100 and rec[130] == 100, {l: rec[l] for l in (50, 130)})
# metasprites
call(9, a1=10, a2=0)
o = lambda i: [k.rd(0x300 + 4 * i + j) for j in range(4)]
check("lib: msp_draw puts the parts in OAM slots, returns the next free one", peek(k, S, "res") == 13 and o(10) == [84, 92, 5, 1] and o(11) == [84, 108, 6, 2] and o(12) == [100, 92, 7, 3], (o(10), o(11), o(12)))
call(9, a1=20, a2=1)
check("lib: msp_draw mirrored: parts swap sides, ATTR_FLIPX set", o(21) == [84, 76, 6, 2 | 0x10] and o(20) == [84, 92, 5, 1 | 0x10], (o(20), o(21)))
call(10, a1=7)
check("lib: anim_step walks the frames with their delay", [peek(k, S, "log_dx", i) for i in range(7)] == [0, 0, 1, 1, 1, 0, 0])
call(11)
call(12)
pa = bytes(range(128))
v = lambda s: bytes(k.ppu.vram[0x2000 + s * 128:0x2000 + s * 128 + 128])
check("lib: msp_flush copies the first 5 queued patterns to their slots", v(3) == pa and v(4) == bytes(255 - i for i in range(128)) and v(12) == pa and v(13) != pa)
call(12)
check("lib: the next flush brings the rest", v(13) == pa and v(15) == pa)
# story text box
call(13, a1=20, a2=6, lw=0)
for f in range(120): call(14)
row = lambda r: "".join(chr(k.ppu.vram[0x4000 + r * 128 + c * 2]) for c in range(3, 21)).rstrip()
check("lib: kutu types the page with word wrap, then waits", row(3) == "HELLO WORLD THIS" and row(4) == "IS A LONG TEXT" and peek(k, S, "res") == 1, (row(3), row(4)))
k.pads[0] = 0x80; call(14); k.pads[0] = 0; run(k, 2)
for f in range(40): call(14)
check("lib: A at the page end turns the page", row(3) == "SECOND PAGE" and row(4) == "", row(3))
for f in range(60): call(14)
k.pads[0] = 0x80; call(14); k.pads[0] = 0; run(k, 2); call(14)
check("lib: A at the last page ends the box (kutu_adim returns 0)", peek(k, S, "res") == 0)
call(13, a1=20, a2=6, lw=0)
k.pads[0] = 0x80; call(14); k.pads[0] = 0
check("lib: A while typing shows the whole page at once", row(3) == "HELLO WORLD THIS" and row(4) == "IS A LONG TEXT")
# high scores
for i in range(0x210, 0x2E0): k.ram[i] = 0
call(15, a1=2, lw=1000)
rk = lambda i: (peek(k, S, "lres", size=4) if call(16, a1=2, a2=i) is not None else 0)
check("lib: rekor_baslat fills a never written slot (ust, ust/2, ust/4)", [rk(0), rk(1), rk(2)] == [1000, 500, 250], [rk(0), rk(1), rk(2)])
call(15, a1=2, lw=7777)
check("lib: a valid table is kept by the next rekor_baslat", rk(0) == 1000)
def sira(p):
    call(17, a1=2, lres=p); r = peek(k, S, "res"); return r - 256 if r > 127 else r
check("lib: rekor_sira: 5000 is first, 600 second, 100 nothing, a tie does not count", [sira(5000), sira(600), sira(100), sira(250), sira(0)] == [0, 1, -1, -1, -1], [sira(5000), sira(600), sira(100)])
for i, ch in enumerate(b"XYZ"): k.wr(S["_name"] + i, ch)
call(18, a1=2, a2=1, lres=600)
check("lib: rekor_ekle inserts and pushes the lower places down", [rk(0), rk(1), rk(2)] == [1000, 600, 500] and bytes(k.ram[0x210 + 19 * 2 + 1 + 6:0x210 + 19 * 2 + 1 + 9]) == b"XYZ"
      and bytes(k.ram[0x210 + 19 * 2 + 1 + 12:0x210 + 19 * 2 + 1 + 15]) == b"RAL", [rk(0), rk(1), rk(2)])
k.ram[0x210 + 19 * 2 + 5] ^= 0x40
call(15, a1=2, lw=4000)
check("lib: a damaged slot is refilled with the defaults", rk(0) == 4000 and rk(2) == 1000, rk(0))
# name entry: Up Up A, Up A, A  -> "CDD"
poke("done", 0); poke("lres", 12345, 4); poke("a1", 0); poke("cmd", 19)
def press(mask, frames=2):
    k.pads[0] = mask; run(k, frames); k.pads[0] = 0; run(k, 3)
run(k, 6)
txt = screen_text(k)
check("lib: the name entry screen shows the score", "YENI REKOR" in txt and "00012345" in txt, txt)
for m in (0x08, 0x08, 0x80, 0x08, 0x80, 0x80): press(m)
run(k, 5)
check("lib: name entry returns the letters chosen with Up and A", peek(k, S, "done") == 19 and bytes(peek(k, S, "name", i) for i in range(3)) == b"CDD",
      bytes(peek(k, S, "name", i) for i in range(3)))
# pause menu: the screen under it comes back
for r in range(8, 20):
    for c in range(8, 32): k.ppu.vram[0x4000 + r * 128 + c * 2] = ord("Q") if (r + c) & 1 else ord("W")
before = bytes(k.ppu.vram[0x4000:0x4000 + 0x1000])
poke("done", 0); poke("cmd", 20)
run(k, 6)
txt = screen_text(k)
check("lib: durak shows DURAKLADI and the three choices", "DURAKLADI" in txt and "DEVAM" in txt and "YENIDEN BASLA" in txt and "MENUYE DON" in txt, txt)
press(0x04); press(0x80); run(k, 4)
check("lib: durak: Down, A = DURAK_YENIDEN, the tiles under it are put back", peek(k, S, "res") == 1 and bytes(k.ppu.vram[0x4000:0x4000 + 0x1000]) == before)
for seq, want in (((0x04, 0x04, 0x80), 2), ((0x40,), 0), ((0x10,), 0)):
    poke("done", 0); poke("cmd", 20); run(k, 6)
    for m in seq: press(m)
    run(k, 4)
    check(f"lib: durak result {want} for {[hex(m) for m in seq]}", peek(k, S, "res") == want and peek(k, S, "done") == 20, peek(k, S, "res"))

#@ doruk
# ---------------------------------------------------------------- Doruk'un Yolculugu (games/doruk)
from doruk_bot import Bot
def load_doruk(world=1, stage=1):
    k, S = load_low("doruk")
    k.ram[S["_dev_skip"]] = 1                      # straight into the level (no title, story or map)
    k.ram[S["_world"]] = world; k.ram[S["_stage"]] = stage
    return k, S
k, S = load_doruk()
check("doruk: fits below $8000 (loads at $0400)", len(rom("game_doruk.bin")) <= 0x7C00, len(rom("game_doruk.bin")))
run(k, 60, shot="doruk_start.png")
txt = screen_text(k)
check("doruk: level 1-1 is up with its HUD", "PUAN" in txt and "SURE" in txt and "D1-1" in txt and peek(k, S, "lvl_w", size=2) == 112, txt)
check("doruk: Doruk stands on the ground at the start", peek(k, S, "hvy") in (0, 3) and k.rd(0x300) < 240 and peek(k, S, "hy16", size=2) >> 4 == 168, f"hy={peek(k, S, 'hy16', size=2) >> 4}")
hx0 = peek(k, S, "hx16", size=2)
k.pads[0] = 0x01; run(k, 30); k.pads[0] = 0
check("doruk: right runs, the camera follows later", peek(k, S, "hx16", size=2) > hx0 + 16 * 15, (hx0, peek(k, S, "hx16", size=2)))
run(k, 20)
check("doruk: friction brings him to a stop", peek(k, S, "hvx") == 0)
def jump_height(hold):
    y0 = peek(k, S, "hy16", size=2) >> 4
    k.pads[0] = 0x80; top = y0
    for f in range(hold):
        run(k, 1); top = min(top, peek(k, S, "hy16", size=2) >> 4)
    k.pads[0] = 0
    for f in range(60):
        run(k, 1); top = min(top, peek(k, S, "hy16", size=2) >> 4)
    return y0 - top
run(k, 30)
tap, full = jump_height(3), jump_height(40)
check("doruk: a held jump is higher than a tap (variable jump)", full > tap + 8 and 24 <= full <= 40, (tap, full))
check("doruk: he lands again (back on the ground line)", peek(k, S, "hy16", size=2) >> 4 == 168 and peek(k, S, "hvy") in (0, 3), peek(k, S, "hy16", size=2) >> 4)
# the bot plays the whole level with only the pad
k, S = load_doruk()
bot = Bot(os.path.join(HERE, "../games/doruk/levels/1-1.txt"))
s8 = lambda v: v - 256 if v > 127 else v
cleared = None
run(k, 60)                                               # (the art is read from the cartridge first: the loop starts after ~40 frames)
loops0 = peek(k, S, "loops", size=2)
for f in range(3500):
    en = [(peek(k, S, "e_type", i), peek(k, S, "e_x16", 2 * i, 2) >> 4, peek(k, S, "e_y16", 2 * i, 2) >> 4, peek(k, S, "e_state", i)) for i in range(12)]
    st = {"hx": peek(k, S, "hx16", size=2) >> 4, "hy": peek(k, S, "hy16", size=2) >> 4, "vy": s8(peek(k, S, "hvy")),
          "on_ground": peek(k, S, "on_ground"), "enemies": [e for e in en if e[0]]}
    k.pads[0] = bot.decide(st)
    run(k, 1, shot="doruk_bot_mid.png" if f == 900 else None)
    if peek(k, S, "state") == 2:
        cleared = f; break
nloops = peek(k, S, "loops", size=2) - loops0
run(k, 30, shot="doruk_clear.png")
banner = [k.rd(0x300 + 4 * i) for i in range(40, 51)]
check("doruk: BOLUM TAMAM stands in the middle of the screen in sprite letters (both words)", peek(k, S, "banner_on") == 1 and sum(1 for i in range(40, 51) if k.rd(0x300 + 4 * i) == 88) == 10, banner)
score_at_clear = peek(k, S, "score", size=2)
run(k, 700)
check("doruk: the remaining time is counted into the score at the bell", peek(k, S, "lvl_time", size=2) == 0 and peek(k, S, "score", size=2) > score_at_clear + 1000, (score_at_clear, peek(k, S, "score", size=2)))
check("doruk: the main loop runs every frame while the bot plays (jumps, enemies, scrolling)", cleared is not None and nloops >= (cleared + 1) * 0.98, (nloops, cleared))
check("doruk: the bot plays level 1-1 to the bell with the pad", cleared is not None and k.test == 0xF1, f"frame {cleared} hx={peek(k, S, 'hx16', size=2) >> 4}")
check("doruk: on the way he collected fireflies, scored and kept a life", peek(k, S, "flies", size=2) >= 4 and peek(k, S, "score", size=2) >= 100 and peek(k, S, "lives") == 3,
      (peek(k, S, "flies", size=2), peek(k, S, "score", size=2), peek(k, S, "lives")))

# music and effects: the world's song on the channels, a jump and a hammer swing add their own sounds
k, S = load_doruk(2, 1)
k.apu_log = []
run(k, 240)
dchreg = lambda c: 0x16 if c == 4 else 4 * c + 2
live = [c for c in range(5) if any(r == dchreg(c) and v & 15 for _, r, v in k.apu_log)]
check("doruk: the cave song plays on the square, triangle and noise channels", {0, 2, 3} <= set(live), live)
k.apu_log = []
k.pads[0] = 0x80; run(k, 6); k.pads[0] = 0x40; run(k, 4); k.pads[0] = 0; run(k, 20)
check("doruk: a jump and a hammer swing make sound effects (the effect channels are written)", len(k.apu_log) > 10, len(k.apu_log))
# the title, the story, the map and the save (all by the pad)
def dtap(mask, after=4):
    k.pads[0] = mask; run(k, 2); k.pads[0] = 0; run(k, after)
k, S = load_low("doruk")
run(k, 200, shot="doruk_title.png")
txt = screen_text(k)
check("doruk: the title screen has START and the best scores", "START" in txt and "AMI" in txt and "MUR" in txt, txt)
dtap(0x10, after=200)
run(k, 100, shot="doruk_intro.png")
txt = screen_text(k)
check("doruk: the intro story is typed into a box", "PINARKOY" in txt, txt)
for i in range(60):
    dtap(0x80, after=24)
    if "DUNYA HARITASI" in screen_text(k): break
run(k, 40, shot="doruk_map.png")
txt = screen_text(k)
check("doruk: after the intro the world map offers only the first world", "DUNYA HARITASI" in txt and "PINAR" in txt and txt.count("-----") == 3, txt)
dtap(0x80, after=150)
run(k, 120, shot="doruk_world1.png")
check("doruk: the world opens with its story page", "PINAR ORMANI" in screen_text(k), screen_text(k))
for i in range(40):
    dtap(0x80, after=24)
    if k.test == 0xF0: break
run(k, 60)
check("doruk: A through the story starts level 1-1", k.test == 0xF0 and "D1-1" in screen_text(k) and peek(k, S, "world") == 1 and peek(k, S, "stage") == 1, screen_text(k))
# a saved game: all four worlds open, the intro is skipped
k, S = load_low("doruk")
k.ram[0x2F8:0x2FC] = bytes([ord("D"), ord("U"), 4, 4 ^ 0x5A])
run(k, 120); dtap(0x10, after=300)
txt = screen_text(k)
check("doruk: a save with four open worlds goes straight to the map and shows all four", "DUNYA HARITASI" in txt and "-----" not in txt and "CURUK" in txt, txt)
dtap(0x02, after=10); dtap(0x02, after=10); dtap(0x80, after=200)
run(k, 100, shot="doruk_world2.png")
check("doruk: Left twice picks the second world and opens its story page", "YANKI MAGARALARI" in screen_text(k), screen_text(k))
# the demo: left alone on the title, level 1-1 plays itself from the recorded pad, a button ends it
k, S = load_low("doruk")
run(k, 1500)
x0 = peek(k, S, "hx16", size=2)
run(k, 300, shot="doruk_demo.png")
check("doruk: left alone on the title the demo plays level 1-1 by itself", peek(k, S, "demo_on") == 1 and "D1-1" in screen_text(k) and peek(k, S, "hx16", size=2) > x0 + 16 * 8, (x0, peek(k, S, "hx16", size=2)))
dtap(0x10, after=200)
check("doruk: a button ends the demo (the title again)", peek(k, S, "demo_on") == 0 and "START" in screen_text(k), screen_text(k))
# the bosses: the bot walks to each stage 4 and beats the boss in its arena
for w in (1, 2, 3, 4):
    k, S = load_doruk(w, 4)
    won = None
    for f in range(6000):
        en = [(peek(k, S, "e_type", i), peek(k, S, "e_x16", 2 * i, 2) >> 4, peek(k, S, "e_y16", 2 * i, 2) >> 4, peek(k, S, "e_state", i)) for i in range(14)]
        st = {"hx": peek(k, S, "hx16", size=2) >> 4, "hy": peek(k, S, "hy16", size=2) >> 4, "vy": (lambda v: v - 256 if v > 127 else v)(peek(k, S, "hvy")),
              "on_ground": peek(k, S, "on_ground"), "enemies": [e for e in en if e[0]]}
        if f == 0: bot = Bot(os.path.join(HERE, f"../games/doruk/levels/{w}-4.txt"))
        k.pads[0] = bot.decide(st)
        run(k, 1, shot=f"doruk_boss{w}.png" if f == 2000 + 150 * w else None)
        if peek(k, S, "state") == 2: won = f; break
    check(f"doruk: the bot beats the world {w} boss and rings the bell", won is not None and peek(k, S, "boss_alive") == 0, (won, peek(k, S, "boss_alive")))

#@ doruk_tum
# every Doruk level played to the bell by the bot (slow: about a minute a level; run with T=doruk_tum)
import doruk_scan
for w in range(1, 5):
    for st in range(1, 5):
        res = doruk_scan.play(w, st, 6000)
        check(f"doruk: the bot plays level {w}-{st} to the bell", res[0] is not None, res)
