from boot import machine
from disk import drive
from tempfile import TemporaryDirectory
from pathlib import Path

with TemporaryDirectory() as tmp:
    path = Path(tmp, "disk.img")
    path.write_bytes(bytes(32768))
    with machine(*drive(path)) as run:
        run("PASS process ABI", "run abitest")
        run("PASS file descriptions","run fdtest")
        run("PASS pipe EOF and backpressure","run pipetest")
print("PASS guest programs")
