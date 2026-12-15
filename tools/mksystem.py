"""A sector-aligned program directory. The writable volume is separate."""
import struct
import sys
from pathlib import Path

def pack(files):
    disk = bytearray(4 << 20)
    pos = 4096
    struct.pack_into("<8sI", disk, 0, b"SUMELF01", len(files))
    if len(files) > 64:
        raise ValueError("directory full")
    for i, path in enumerate(files):
        blob = path.read_bytes()
        name = path.stem.encode("ascii")
        if len(name) >= 16 or pos + len(blob) > len(disk):
            raise ValueError(path)
        struct.pack_into("<16sII", disk, 16+24*i, name, pos, len(blob))
        disk[pos:pos+len(blob)] = blob
        pos = (pos + len(blob) + 511) & ~511
    return disk

if __name__ == "__main__":
    Path(sys.argv[1]).write_bytes(pack(list(map(Path, sys.argv[2:]))))
