"""Create a Summit II volume without modifying an existing disk."""
import argparse
import struct
from pathlib import Path

SIZE = 2 << 20
RECORD = 16384


def checksum(data):
    n = 2166136261
    for b in data:
        n = ((n ^ b)*16777619) & 0xffffffff
    return n


def create(path, legacy=None):
    disk = bytearray(SIZE)
    if legacy and legacy.exists():
        old = legacy.read_bytes()
        if len(old) != 32768:
            raise ValueError("unexpected Summit I disk size")
        for slot in range(8):
            pair = old[4096*slot:4096*(slot+1)]
            if not any(pair):
                continue
            copies = []
            for bank in range(2):
                raw = pair[bank*2048:bank*2048+2048]
                magic, seq, size, name = struct.unpack_from("<III32s", raw)
                if (magic == 0x31544d53 and seq and seq % 2 == bank and size <= 2000
                        and name[0] and not name[-1]
                        and checksum(raw[:-4]) == struct.unpack_from("<I", raw, 2044)[0]):
                    copies.append((seq, name, raw[44:44+size]))
            if not copies:
                raise ValueError(f"cannot recover old slot {slot}")
            _, name, text = max(copies)
            record = bytearray(RECORD)
            struct.pack_into("<IIIIII32sI", record, 0, 0x32544d53, 1, len(text),
                             0, 0o100644, 0, name, 0)
            record[60:60+len(text)] = text
            struct.pack_into("<I", record, RECORD-4, checksum(record[:-4]))
            start = (slot*2+1)*RECORD
            disk[start:start+RECORD] = record
    # Exclusive creation prevents accidental reformat when two launchers race.
    with path.open("xb") as out:
        out.write(disk)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("disk", type=Path)
    ap.add_argument("--import-v1", type=Path)
    args = ap.parse_args()
    create(args.disk, args.import_v1)
