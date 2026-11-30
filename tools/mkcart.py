#!/usr/bin/env python3
"""Builds the konsol cartridge image (the games the boot ROM's menu offers).

    mkcart.py [-z] out.bin out.mem "NAME:players:game.bin[:icon[:load]]" ...      (players like 1 or 2-4)

A name starting with '*' marks the launcher (flags bit0): the boot ROM starts it instead of its own menu.
icon: a number the launcher uses for the game's picture (0 = generic).
load: load address in hex (default 9000: up to 20 KB; 0400: up to 31 KB, see sw/game_c_low.cfg).

-z packs every game and its extra data with tools/lz.py (directory flags bit1; the boot ROM unpacks while loading).

Layout: 16-byte header ("K65C", game count, version 1), 16 directory entries of 32 bytes
(name 20 bytes, offset 3, size 2, load address 2, min players, max players, flags, icon, 0), games from $0400.
A game's extra data (<game.bin>.ek, see sw/game_c_ek.cfg) follows the game directly, as a block
[mode (0 raw, 1 packed), size lo, size hi] + data; the size in the directory is the game's unpacked size, so
after loading it the cartridge port points at the extra data (k_ek_yukle -> boot ROM API $FFF3 reads the block).
A <game.bin>.dat file follows the extra data block untouched (not packed, random access): after k_ek_yukle the cartridge
port's address is where it starts (the game reads $8710-$8712 to know), see sw/games/doruk and tools/jukebox.py (the launcher's music box).
The image is padded with $FF to 384 KB (the BRAM cartridge, 96 x 4 KB banks written as
<out>_00.mem ...; the same bytes go to the QSPI flash).
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lz

BANKS = 96                # BRAM cartridge: 96 banks of 4 KB = 384 KB (CART_BANKS in hw/konsol_core.vhd)
SIZE = BANKS * 4096
GAME_MAX = {0x9000: 0x5000, 0x0400: 0x7C00}

def ek_block(ek, pack=False):
    """an extra data block as the cartridge holds it: mode (0 raw, 1 packed), size lo, size hi, data"""
    return bytes([1 if pack else 0]) + len(ek).to_bytes(2, "little") + (lz.pack(ek) if pack else ek)

def build(games, pack=False):
    img = bytearray(b"\xff" * SIZE)
    img[0:16] = b"K65C" + bytes([len(games), 1]) + bytes(10)
    off = 0x400            # after the header and 16 directory entries (16 + 16 * 32 = 528 bytes)
    for i, g in enumerate(games):
        name, pmin, pmax, data, flags, icon, load, ek = g[:8]
        dat = g[8] if len(g) > 8 else b""
        if load not in GAME_MAX:
            sys.exit(f"mkcart: {name}: load address {load:04X} is not 9000 or 0400")
        if len(data) > GAME_MAX[load]:
            sys.exit(f"mkcart: {name} is {len(data)} bytes, more than {GAME_MAX[load]}")
        flags |= 2 if pack else 0
        body = lz.pack(data) if pack else data
        if ek:
            ek = ek_block(ek, pack)
        if off + len(body) + len(ek) + len(dat) > SIZE:
            sys.exit("mkcart: the cartridge is full")
        e = 16 + 32 * i
        img[e:e + 32] = (name.upper().encode("ascii")[:20].ljust(20, b"\0") + off.to_bytes(3, "little")
                         + len(data).to_bytes(2, "little") + load.to_bytes(2, "little") + bytes([pmin, pmax, flags, icon, 0]))
        img[off:off + len(body)] = body
        img[off + len(body):off + len(body) + len(ek)] = ek
        img[off + len(body) + len(ek):off + len(body) + len(ek) + len(dat)] = dat      # data the game reads itself (after its extra data block)
        off = (off + len(body) + len(ek) + len(dat) + 15) & ~15
    return img

def main():
    pack = len(sys.argv) > 1 and sys.argv[1] == "-z"
    if pack:
        del sys.argv[1]
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    games = []
    for spec in sys.argv[3:]:
        name, players, path, *rest = spec.split(":")
        pmin, _, pmax = players.partition("-")
        flags = 1 if name.startswith("*") else 0
        icon = int(rest[0]) if rest else 0
        load = int(rest[1], 16) if len(rest) > 1 else 0x9000
        ek = open(path + ".ek", "rb").read() if os.path.exists(path + ".ek") else b""
        dat = open(path + ".dat", "rb").read() if os.path.exists(path + ".dat") else b""
        games.append((name.lstrip("*"), int(pmin), int(pmax or pmin), open(path, "rb").read(), flags, icon, load, ek, dat))
    if len(games) > 16:
        sys.exit("mkcart: at most 16 games")
    img = build(games, pack)
    open(sys.argv[1], "wb").write(img)
    with open(sys.argv[2], "w") as f:
        f.write("".join(f"{b:02x}\n" for b in img))
    base = sys.argv[2][:-len(".mem")]
    for n in range(BANKS):
        with open(f"{base}_{n:02x}.mem", "w") as f:
            f.write("".join(f"{b:02x}\n" for b in img[n * 4096:(n + 1) * 4096]))

if __name__ == "__main__":
    main()
