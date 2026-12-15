"""Exercise both optional filenames using synthetic test data only."""
import os
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0,"game")
from prepare import validate,volume

sample = struct.pack("<4sII",b"IWAD",1,12)+struct.pack("<II8s",0,0,b"MARKER")
assert validate(sample)==1
for bad in [sample[:-1],b"x"+sample[1:],sample[:12]+struct.pack("<II8s",99,1,b"BAD")]:
    try:
        validate(bad)
    except ValueError:
        continue
    raise AssertionError("accepted invalid data")
with tempfile.TemporaryDirectory() as tmp:
    os.chdir(tmp)
    Path("build/game").mkdir(parents=True)
    Path("game-data").mkdir()
    for name in ("doom.wad","doom1.wad"):
        Path("game-data",name).write_bytes(sample)
        volume()
        with open("build/game/game.img","rb") as f:
            assert f.read(28)==struct.pack("<8sI16s",b"SUMWAD01",len(sample),name.encode())
            f.seek(65536)
            assert f.read(len(sample))==sample
print("PASS WAD bounds and local disk selection")
