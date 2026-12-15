import struct
from pathlib import Path
from boot import machine

image=bytearray(Path("build/system.img").read_bytes())
for i in range(struct.unpack_from("<I",image,8)[0]):
    name,offset,size=struct.unpack_from("<16sII",image,16+24*i)
    name=name.rstrip(b"\0")
    if name==b"wolf":
        struct.pack_into("<H",image,offset+18,62)
    if name==b"mixed":
        struct.pack_into("<Q",image,offset+24,0)
    if name==b"bursty":
        struct.pack_into("<I",image,offset+68,7)
    if name==b"forker":
        struct.pack_into("<Q",image,offset+72,size+1)
Path("build/bad.img").write_bytes(image)
with machine(system="build/bad.img") as run:
    for name in ("wolf","mixed","bursty","forker","missing"):
        run("not found","run "+name)
    run("hello from pid","run hello")
    for _ in range(2):
        run("BSS clean","run zero")
print("PASS disk ELF bounds, entry, machine, W^X and BSS reuse")
