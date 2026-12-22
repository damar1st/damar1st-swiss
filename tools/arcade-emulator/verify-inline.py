#!/usr/bin/env python3
"""Check that the linked GameCube DOL contains Swiss's inline argv reserve."""
import pathlib
import struct
import sys

dol = pathlib.Path(sys.argv[1]).read_bytes()
def word(offset):
    return struct.unpack_from(">I", dol, offset)[0]

entry = word(0xe0)
for i in range(7):
    offset, address, length = (word(base + 4*i) for base in (0, 0x48, 0x90))
    if address <= entry < address + length:
        pos = offset + entry - address
        if entry + 48 + 2048 > address + length or pos + 48 + 2048 > len(dol):
            raise SystemExit("Inline argv reserve exceeds text section")
        expected = (0x53574953, 0x53415247, 2048, 0)
        if tuple(word(pos + 32 + 4*j) for j in range(4)) != expected:
            raise SystemExit("Missing Swiss inline argv marker")
        if word(pos + 4) != 0x5f617267 or any(dol[pos+48:pos+48+2048]):
            raise SystemExit("Invalid argv tag or nonempty reserve")
        print(f"Verified Swiss inline argv reserve at entry {entry:08x}")
        break
else:
    raise SystemExit("DOL entry not in text section")
