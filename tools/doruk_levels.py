#!/usr/bin/env python3
"""Doruk'un Yolculugu: level text files -> the packed level data (.dat) the game reads from the cartridge.

    doruk_levels.py out.dat levels/*.txt          (files sorted by name: 1-1.txt, 1-2.txt ... = levels 0, 1, ...)

A level file: header lines "title ...", "tileset N", "time N", then a line "map" and 14 lines of equal width, one
character per 16x16 metatile (the legend is below). Everything else after is ignored.

Packed (.dat): 16 x 3 bytes: offset of each level (from the start of the .dat, 0 = none). A level:
  width (2), number of spawns (1), time (2 bytes, seconds), tileset (1), spawns x 3 bytes (x, y, kind; x up to 255 metatiles
  wide levels use x as the low byte and the spawn list is sorted by x), column offsets (2 bytes each, from the level start),
  then the columns: each 14 cells, run-length coded as (count, value) pairs until 14 cells are covered.
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lz

ROWS = 14
# metatile ids (the game's tileset files give each its tiles; ids >= 16 are never solid)
TILES = {".": 0, "#": 1, "D": 2, "b": 3, "?": 4, "p": 5, "T": 6, "L": 7, "g": 8, "^": 9, "S": 10, "s": 11, "X": 12, "w": 13, "i": 14}
SOLID_IDS = {1, 2, 3, 4, 5, 10, 11, 12}
# spawn kinds (entity characters leave an empty metatile behind)
SPAWN = {"@": 1, "o": 2, "m": 3, "F": 4, "z": 5, "d": 6, "u": 7, "k": 8, "h": 9, "x": 10, "c": 11, "f": 12, "B": 13, "r": 14}

def parse_level(path):
    lines = [l.rstrip("\n") for l in open(path)]
    meta = {"title": "", "tileset": 1, "time": 300}
    i = 0
    while i < len(lines) and lines[i].strip() != "map":
        k, _, v = lines[i].partition(" ")
        if k in meta: meta[k] = int(v) if v.strip().isdigit() else v.strip()
        i += 1
    rows = [l for l in lines[i + 1:i + 1 + ROWS]]
    if len(rows) != ROWS or len({len(r) for r in rows}) != 1:
        sys.exit(f"{path}: the map must have {ROWS} rows of equal length")
    w = len(rows[0])
    tiles = [[0] * ROWS for _ in range(w)]
    spawns = []
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch in TILES: tiles[x][y] = TILES[ch]
            elif ch in SPAWN: spawns.append((x, y, SPAWN[ch]))
            else: sys.exit(f"{path}: unknown character {ch!r} at {x},{y}")
    spawns.sort()
    return {"width": w, "tiles": tiles, "spawns": spawns, "tileset": int(meta["tileset"]), "time": int(meta["time"]), "title": meta["title"]}

def rle_column(col):
    out, i = [], 0
    while i < len(col):
        j = i
        while j < len(col) and col[j] == col[i]: j += 1
        out += [j - i, col[i]]
        i = j
    return bytes(out)

def pack_level(lv):
    w = lv["width"]
    head = w.to_bytes(2, "little") + bytes([len(lv["spawns"])]) + lv["time"].to_bytes(2, "little") + bytes([lv["tileset"]])
    sp = b"".join(bytes([x & 255, y, k]) for x, y, k in lv["spawns"])
    cols = [rle_column(lv["tiles"][x]) for x in range(w)]
    base = len(head) + len(sp) + 2 * w
    offs, pos = b"", base
    for c in cols:
        offs += pos.to_bytes(2, "little"); pos += len(c)
    return head + sp + offs + b"".join(cols)

def sprite_bytes(path):
    """the sprite blocks of a gfx.py art file as raw 16x16 patterns (128 bytes each, 4 bits a pixel)"""
    lines = [l.strip() for l in open(path)]
    out, i = b"", 0
    while i < len(lines):
        if lines[i].startswith("sprite "):
            rows = lines[i + 1:i + 17]
            out += bytes(px(r[k]) << 4 | px(r[k + 1]) for r in rows for k in range(0, 16, 2))
            i += 17
        else: i += 1
    return out

def px(c): return 0 if c == "." else int(c, 16)

def story_bytes(path):
    """story.txt: pages separated by lines holding only '%%'; packed as count(1), 2-byte offsets from the block start, texts ending in 0"""
    text = "\n".join(l for l in open(path).read().split("\n") if not l.startswith("#"))
    pages = [p.strip("\n") for p in text.split("\n%%\n") if p.strip()]
    head = bytes([len(pages)]); pos = 1 + 2 * len(pages); body = b""
    for p in pages:
        head += pos.to_bytes(2, "little"); t = p.encode() + b"\0"; body += t; pos += len(t)
    return head + body

def art_blocks(path, first_sprite):
    """tiles (all) and the sprites from number first_sprite on, as raw bytes, from the game's art file (tools/gfx.py's parser)"""
    from gfx import parse_art
    tiles, sprites, _, _ = parse_art(path)
    return bytes(b for t in tiles for b in t), bytes(b for sp in sprites[first_sprite:] for b in sp), bytes(b for sp in sprites[:first_sprite] for b in sp)

def pack_ek(b):
    """pack a block in the boot ROM $FFF3 format: [mode (0 raw, 1 LZ), size lo, size hi, data]"""
    if not b:
        return b""
    c = lz.pack(b)
    if len(c) < len(b):
        return bytes([1]) + len(b).to_bytes(2, "little") + c
    return bytes([0]) + len(b).to_bytes(2, "little") + b

def pack_all(paths, sprites=None, story=None, art=None, demo=None):
    """header: 24 offsets of 3 bytes (from the start of the .dat): 0-15 the levels, 16 the story pages, 17 the boss and Lale sprites,
    18 the tile patterns, 19 the resident sprites (from the Kufcuk on), 20 the demo's pad record (raw), 21 Doruk's 14 sprites.
    All blocks except 20 (the streamed demo) are stored as boot ROM $FFF3 ek-blocks (LZ-packed)."""
    blobs = [pack_ek(pack_level(parse_level(p))) for p in paths]
    tl, sp, hero = art_blocks(art, 14) if art else (b"", b"", b"")
    extra = [
        pack_ek(story_bytes(story)) if story else b"",
        pack_ek(sprite_bytes(sprites)) if sprites else b"",
        pack_ek(tl),
        pack_ek(sp),
        open(demo, "rb").read() if demo and os.path.exists(demo) else b"\0\0",
        pack_ek(hero),
    ]
    HEAD = 24 * 3
    table = bytearray(HEAD)
    pos = HEAD
    data = b""
    for n, b in enumerate(blobs + extra):
        if n >= 16 and n < len(blobs): raise SystemExit("more than 16 levels")
        slot = n if n < len(blobs) else 16 + n - len(blobs)
        table[3 * slot:3 * slot + 3] = pos.to_bytes(3, "little")
        data += b; pos += len(b)
    return bytes(table) + data

def unpack_column(dat, level_off, x):
    """a column back from the packed data (the game's loader does the same on the 6502)"""
    mode = dat[level_off]
    size = int.from_bytes(dat[level_off + 1:level_off + 3], "little")
    lvl = lz.unpack(dat[level_off + 3:], size)[0] if mode else dat[level_off + 3:level_off + 3 + size]
    nsp = lvl[2]
    offs = 6 + 3 * nsp
    p = int.from_bytes(lvl[offs + 2 * x:offs + 2 * x + 2], "little")
    out = []
    while len(out) < ROWS:
        out += [lvl[p + 1]] * lvl[p]; p += 2
    return out

if __name__ == "__main__":
    args = sys.argv[2:]
    opt = {}
    for k in ("--story", "--sprites", "--art", "--demo"):
        if k in args:
            i = args.index(k); opt[k[2:]] = args[i + 1]; del args[i:i + 2]
    paths = sorted(args, key=lambda p: os.path.basename(p))
    data = pack_all(paths, **opt)
    open(sys.argv[1], "wb").write(data)
    print(f"{len(paths)} levels, {len(data)} bytes")
