#!/usr/bin/env python3
"""How full a cartridge image is: cartfill.py cart.bin  (directory entries, bytes used up to the last game, free)."""
import sys
d = open(sys.argv[1], "rb").read()
n = d[4]
end = 0
for i in range(n):
    e = d[16 + 32 * i:48 + 32 * i]
    name = e[:20].rstrip(b"\0").decode()
    off = int.from_bytes(e[20:23], "little"); size = int.from_bytes(e[23:25], "little")
    flags = e[29]
    stop = off + size
    print(f"  {i:2d} {name:20s} at ${off:05X}  {size:6d} bytes  flags {flags}")
    end = max(end, stop)
# the extra data (and any packing) follow the last game: the last non-$FF byte is the true end
last = len(d)
while last > 0 and d[last - 1] == 0xFF:
    last -= 1
print(f"cartridge: {n} entries, {last} of {len(d)} bytes used, {len(d) - last} free ({(len(d) - last) // 1024} KB)")
