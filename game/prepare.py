"""Fetch only pinned redistributable inputs. Local WADs stay outside Git."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import zipfile

OUT = Path("build/game")
CACHE = Path(os.getenv("XDG_CACHE_HOME",Path.home()/".cache"))/"summit-game"
ENGINE = "e257a09527062bfb986b6e5e0780839b6cbd5b71"
WAD = "https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip"
PICO = "https://archive.ubuntu.com/ubuntu/pool/universe/p/picolibc/picolibc-aarch64-linux-gnu_1.8.6-2_all.deb"


def fetch(url, digest):
    CACHE.mkdir(parents=True, exist_ok=True)
    path = CACHE / digest
    if not path.is_file():
        tmp = path.with_suffix(f".{os.getpid()}")
        subprocess.run(["curl","-fsSL","--retry","2",url,"-o",tmp],check=True)
        if hashlib.sha256(tmp.read_bytes()).hexdigest()!=digest:
            raise ValueError("unexpected download digest for "+url)
        tmp.replace(path)
    if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
        raise ValueError(f"corrupt download cache at {path}")
    return path


def sources():
    engine = fetch(f"https://codeload.github.com/ozkl/doomgeneric/tar.gz/{ENGINE}",
                   "26f8f60daa6c6e4d3c01e5eac9fb700d592dede803d13ac848154ff356b2a2e7")
    pico = fetch(PICO,"bd72df27869912e8e09d61af489f8d78b50f14178dca82dbb72efa068325bd2b")
    with tarfile.open(engine) as archive:
        for item in archive:
            path = Path(item.name)
            if item.isfile() and (path.parent.name=="doomgeneric" or path.name=="LICENSE"):
                (OUT/"src"/path.name).write_bytes(archive.extractfile(item).read())
    # ar and zstd are also available via Homebrew. No Debian package manager
    # or host installation of this cross-libc is needed.
    data = subprocess.check_output(["ar","p",pico,"data.tar.zst"])
    inflated = subprocess.check_output(["zstd","-dc"], input=data)
    subprocess.run(["tar","-xf","-","-C",OUT/"pico"],input=inflated,check=True)


def validate(data):
    if not 12 <= len(data) <= (32 << 20):
        raise ValueError("WAD size outside the mapped window")
    magic,n,offset = struct.unpack_from("<4sII",data)
    if magic!=b"IWAD" or n==0 or offset+16*n>len(data):
        raise ValueError("invalid IWAD directory")
    for i in range(n):
        start,size=struct.unpack_from("<II",data,offset+16*i)
        if size and start+size>len(data):
            raise ValueError(f"invalid lump {i}")
    return n


def volume(free_only=False):
    local = [Path("game-data")/name for name in ("doom1.wad","doom.wad")]
    selected = next((p for p in local if p.is_file()),None)
    if selected and not free_only:
        data = selected.read_bytes()
        label = selected.name
    else:
        file = fetch(WAD,"3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59")
        with zipfile.ZipFile(file) as z:
            label = "freedoom1.wad"
            data = z.read("freedoom-0.13.0/"+label)
            (OUT/"COPYING.txt").write_bytes(z.read("freedoom-0.13.0/COPYING.txt"))
    n = validate(data)
    print(f"{label}: {n} entries, {len(data)} bytes")
    # A dedicated read-only disk avoids the 16 KiB user document limit.
    target = OUT/("freedoom.img" if free_only else "game.img")
    with target.open("wb") as out:
        out.write(struct.pack("<8sI16s", b"SUMWAD01", len(data),label.encode()))
        out.seek(65536)
        out.write(data)
        out.truncate((32<<20)+65536)


if __name__=="__main__":
    (OUT/"src").mkdir(parents=True,exist_ok=True)
    (OUT/"pico").mkdir(exist_ok=True)
    if sys.argv[1]=="sources":
        sources()
    else:
        volume(sys.argv[1]=="free")
