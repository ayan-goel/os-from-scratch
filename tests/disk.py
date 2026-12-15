"""Persistence and interrupted writes on a disposable virtio-blk image."""
import tempfile
from pathlib import Path
from boot import machine


def drive(path):
    return ("-drive", f"if=none,id=notes,file={path},format=raw",
            "-device", "virtio-blk-device,drive=notes")


def boot(path):
    return machine("-global", "virtio-mmio.force-legacy=false", *drive(path))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp, "disk.img")
        path.write_bytes(bytes(2 << 20))
        with boot(path) as run:
            run("Read-only system file", "write spin test")
            run("Use 1-31", "write a/b test")
            run("Saved", "write note first")
            run("Saved", "write note second")
            run("second", "cat note")
        with boot(path) as run:
            run("second", "cat note")
        damaged = bytearray(path.read_bytes())
        damaged[44] ^= 1
        path.write_bytes(damaged)
        with boot(path) as run:
            run("first", "cat note")
        damaged[16384+44] ^= 1
        path.write_bytes(damaged)
        with boot(path) as run:
            run("Invalid disk record", "write note lost")
        assert path.read_bytes() == damaged
    print("PASS disk saves, reboot, corruption fallback and write refusal")
