#!/usr/bin/env python3
"""The cartridge's packer: an LZ4 style byte format that the boot ROM's 6502 unpacker (lz_unpack) reads
straight from the cartridge port.

Stream = sequences. Each: token byte (high nibble literal count, low nibble match length - 4; a nibble of 15
is followed by extra bytes, each added on, 255 means another follows), the literal bytes, then (unless the
output is complete) a 2-byte little endian offset back into the output and the extra match length bytes.
The unpacker stops when, after a run of literals, the output has reached the size it was told (so the
stream always ends with a literal run, possibly of 0 bytes). Matches may overlap their own output.

    lz.py pack in out        lz.py unpack in out size
"""
import sys

MINMATCH = 4
MAXMATCH = 600           # longer runs become several matches (keeps the search fast on long runs)

def _lenbytes(n):
    """extra bytes of a length nibble that was 15 (n = the part over 15)"""
    out = bytearray()
    while n >= 255:
        out.append(255); n -= 255
    out.append(n)
    return out

def pack(data):
    """Greedy parse with one byte of lazy matching, offsets as short as possible (hash chains on 4 bytes)."""
    n = len(data)
    chains = {}
    best = [None] * n          # best[i] = [(length, offset), ...] with growing lengths; the last is the longest
    for i in range(n - MINMATCH + 1):
        key = data[i:i + 4]
        cand = chains.setdefault(key, [])
        found = []
        top = 0
        for j in reversed(cand[-160:]):
            if i - j > 65535:
                break
            l = 4
            while l < MAXMATCH and i + l < n and data[j + l] == data[i + l]:
                l += 1
            if l > top:
                top = l
                found.append((l, i - j))
                if l >= MAXMATCH:
                    break
        best[i] = found
        cand.append(i)
    return _pack_lazy(data, best)

def _pack_lazy(data, best):
    n = len(data)
    out = bytearray()
    i = 0
    lit_start = 0
    def emit(lit_end, match):
        nonlocal out
        ll = lit_end - lit_start
        tok_l = min(ll, 15)
        if match:
            ml, off = match
            tok_m = min(ml - MINMATCH, 15)
        else:
            tok_m = 0
        out.append(tok_l << 4 | tok_m)
        if ll >= 15:
            out += _lenbytes(ll - 15)
        out += data[lit_start:lit_end]
        if match:
            out += bytes([off & 255, off >> 8])
            if ml - MINMATCH >= 15:
                out += _lenbytes(ml - MINMATCH - 15)
    def score(m):
        return m[0] if m else 0
    while i < n:
        m = best[i][-1] if best[i] else None      # longest match (the list ends with the longest)
        if m:
            # lazy matching: a clearly longer match one byte later wins
            nm = best[i + 1][-1] if i + 1 < n and best[i + 1] else None
            if nm and nm[0] > m[0] + 1:
                i += 1
                continue
            # shortest offset giving that length (cheaper to read, same size): the list is by growing length
            ml = m[0]
            off = min(o for (l, o) in best[i] if l >= ml)
            emit(i, (ml, off))
            i += ml
            lit_start = i
        else:
            i += 1
    emit(n, None)                                 # the final literal run (may be empty)
    return bytes(out)

def unpack(stream, size):
    out = bytearray()
    p = 0
    while True:
        tok = stream[p]; p += 1
        ll = tok >> 4
        if ll == 15:
            while True:
                b = stream[p]; p += 1
                ll += b
                if b != 255:
                    break
        out += stream[p:p + ll]; p += ll
        if len(out) == size:
            return bytes(out), p
        off = stream[p] | stream[p + 1] << 8; p += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = stream[p]; p += 1
                ml += b
                if b != 255:
                    break
        ml += MINMATCH
        for _ in range(ml):
            out.append(out[-off])
        if len(out) > size:
            raise ValueError("overrun")

if __name__ == "__main__":
    if sys.argv[1] == "pack":
        d = open(sys.argv[2], "rb").read()
        c = pack(d)
        open(sys.argv[3], "wb").write(c)
        print(f"{len(d)} -> {len(c)} ({100 * len(c) // max(1, len(d))}%)")
    else:
        d, used = unpack(open(sys.argv[2], "rb").read(), int(sys.argv[4]))
        open(sys.argv[3], "wb").write(d)
