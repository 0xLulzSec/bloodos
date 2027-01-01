#!/usr/bin/env python3
"""Create a BloodFS disk image with files: mkfs.py out.img name=path ..."""
import struct
import sys

SECTOR = 512
img = bytearray(16 * 1024 * 1024)
files = []
next_sector = 16
for arg in sys.argv[2:]:
    if arg.endswith("/") and "=" not in arg:
        files.append((arg[:-1], 0, 0, 2))
        continue
    name, path = arg.split("=", 1)
    data = open(path, "rb").read()
    sectors = (len(data) + SECTOR - 1) // SECTOR
    img[next_sector * SECTOR:(next_sector + sectors) * SECTOR] = data.ljust(sectors * SECTOR, b"\0")
    files.append((name, len(data), next_sector, 1))
    next_sector += sectors

super_block = bytearray(SECTOR)
super_block[0:8] = b"BLOODFS1"
struct.pack_into("<Q", super_block, 16, next_sector)
img[0:SECTOR] = super_block

for slot, (name, size, start, used) in enumerate(files):
    entry = bytearray(64)
    entry[0:len(name)] = name.encode()
    struct.pack_into("<Q", entry, 32, size)
    struct.pack_into("<Q", entry, 40, start)
    struct.pack_into("<Q", entry, 48, used)
    sector = 1 + slot // 8
    off = sector * SECTOR + (slot % 8) * 64
    img[off:off + 64] = entry

open(sys.argv[1], "wb").write(img)
print(f"BloodFS image {sys.argv[1]}: {len(files)} files, next sector {next_sector}")
