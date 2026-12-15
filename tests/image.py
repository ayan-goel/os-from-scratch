"""Verify the host image independently of the guest ELF parser."""
from pathlib import Path
import struct

disk = Path("build/system.img").read_bytes()
magic, count = struct.unpack_from("<8sI", disk)
import subprocess
assert b"_binary_user_" not in subprocess.check_output(["strings", "build/os.elf"])
assert magic == b"SUMELF01" and 10 <= count <= 64
last = 4096
names = set()
for i in range(count):
    name, offset, size = struct.unpack_from("<16sII", disk, 16+24*i)
    name = name.rstrip(b"\0").decode()
    assert name not in names and offset >= last and offset % 512 == 0
    names.add(name)
    last = offset + size
    elf = disk[offset:last]
    assert elf == Path("build/bin", name+".elf").read_bytes()
    assert elf[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", elf, 16) == (2,183)
    ph = struct.unpack_from("<Q",elf,32)[0]
    flags = [struct.unpack_from("<II",elf,ph+56*j) for j in range(struct.unpack_from("<H",elf,56)[0])]
    assert (1,5) in flags and all(f in (5,6) for t,f in flags if t == 1)
print("PASS system image", sorted(names))
