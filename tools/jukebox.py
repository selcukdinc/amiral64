#!/usr/bin/env python3
"""jukebox: packs the music of every game into one block of data for the launcher's MUZIK KUTUSU.

    jukebox.py OUT.dat [--base 0x9A00] [--max 0x1200] TAG=games/NAME/muzik.ses ...

Each game's music file is compiled on its own (tools/sesc.py) and linked at the launcher's jukebox buffer
(--base), so the songs and their instruments hold absolute addresses that are right once the block is read into
that buffer. The launcher reads the block of the chosen song from the cartridge into the buffer and plays it
(ses_muzik). OUT.dat goes after the launcher's extra data in the cartridge (tools/mkcart.py takes <game>.bin.dat);
after k_ek_yukle() the cartridge port points at its first byte.

Layout (all numbers little endian):
    0   'J' 'B' nblocks nsongs
    4   nblocks x 8:  offset (3, from the start of this data), length (2), 3 spare
    ..  nsongs x 24:  name (20 bytes, "TAG: SONG", zero padded), block (1), address of the song in the buffer (2), 1 spare
    ..  the blocks (each an ek-block: mode, size lo, size hi, LZ-packed data; read by boot ROM API $FFF3)
A song's block is the one of its game: it holds all of the game's songs, effects and instruments.
Only songs are listed (not effects). Names are cut at 19 letters (the list is 20 wide).
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mkcart

CA65 = os.environ.get("CA65", "ca65")
LD65 = os.environ.get("LD65", "ld65")


def song_names(path):
    return [m.group(1) for l in open(path) for m in [re.match(r"\s*song\s+(\w+)", l)] if m]


def build_block(tag, ses, base, size, tmp):
    s, o, b, lbl, cfg = (os.path.join(tmp, f"{tag}.{x}") for x in ("s", "o", "bin", "lbl", "cfg"))
    h = os.path.join(tmp, f"{tag}.h")
    subprocess.check_call([sys.executable, os.path.join(HERE, "sesc.py"), ses, s, h])
    subprocess.check_call([CA65, "-o", o, s])
    open(cfg, "w").write(f"MEMORY {{ JB: start = ${base:04X}, size = ${size:04X}, type = rw, file = %O; }}\n"
                         "SEGMENTS { RODATA: load = JB, type = ro; }\n")
    subprocess.check_call([LD65, "-C", cfg, "-o", b, "-Ln", lbl, o])
    addr = {}
    for l in open(lbl):
        p = l.split()
        if len(p) == 3 and p[2].startswith("._mus_"):
            addr[p[2][6:]] = int(p[1], 16)
    return open(b, "rb").read(), addr


def main():
    args = sys.argv[1:]
    base, size = 0x9A00, 0x1200
    out, games = None, []
    while args:
        a = args.pop(0)
        if a == "--base":
            base = int(args.pop(0), 0)
        elif a == "--max":
            size = int(args.pop(0), 0)
        elif out is None:
            out = a
        else:
            games.append(a.split("=", 1))
    if not out or not games:
        sys.exit(__doc__)
    blocks, songs = [], []
    with tempfile.TemporaryDirectory() as tmp:
        for bi, (tag, ses) in enumerate(games):
            data, addr = build_block(tag.lower(), ses, base, size, tmp)
            if len(data) > size:
                sys.exit(f"jukebox: {tag}: the music is {len(data)} bytes, the buffer holds {size}")
            blocks.append(mkcart.ek_block(data, pack=True))
            for n in song_names(ses):
                name = f"{tag}: {n.upper().replace('_', ' ')}"[:19]
                songs.append((name, bi, addr[n]))
    if len(songs) > 255 or len(blocks) > 31:
        sys.exit("jukebox: too many songs or games")
    head = bytearray(b"JB" + bytes([len(blocks), len(songs)]))
    off = 4 + 8 * len(blocks) + 24 * len(songs)
    table = bytearray()
    for d in blocks:
        table += off.to_bytes(3, "little") + len(d).to_bytes(2, "little") + bytes(3)
        off += len(d)
    st = bytearray()
    for name, bi, a in songs:
        st += name.encode("ascii").ljust(20, b"\0") + bytes([bi]) + a.to_bytes(2, "little") + b"\0"
    with open(out, "wb") as f:
        f.write(head + table + st + b"".join(blocks))
    print(f"jukebox: {len(songs)} songs of {len(blocks)} games, {os.path.getsize(out)} bytes -> {out}")


if __name__ == "__main__":
    main()
