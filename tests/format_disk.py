import struct
import tempfile
import sys
from pathlib import Path
from disk import boot

sys.path.insert(0,"tools")
from mkfs import create, checksum

with tempfile.TemporaryDirectory() as tmp:
    old, new = Path(tmp,"v1"), Path(tmp,"v2")
    image = bytearray(32768)
    struct.pack_into("<III32s5s",image,2048,0x31544d53,1,5,b"test",b"hello")
    struct.pack_into("<I",image,4092,checksum(image[2048:4092]))
    old.write_bytes(image)
    create(new,old)
    assert old.read_bytes()==image and new.stat().st_size==2<<20
    with boot(new) as run:
        run("hello","cat test")
    try:
        create(new)
    except FileExistsError:
        pass
    else:
        raise AssertionError("reformatted an existing disk")
    image[2092] ^= 1
    old.write_bytes(image)
    try:
        create(Path(tmp,"bad"),old)
    except ValueError:
        pass
    else:
        raise AssertionError("imported unrecoverable data")
print("PASS mkfs, v1 migration and overwrite refusal")
