"""Build a standalone, same-origin site from verified Summit artifacts."""
import gzip
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys

sys.path.insert(0,"game")
from prepare import fetch

REV = "b7c549b5e6f4c376f76483a03e983214421434ad"
BASE = f"https://raw.githubusercontent.com/ktock/qemu-wasm-demo-images/{REV}/aarch64-alpine/"
FILES = {
    "out.js": "64861c7f1d5b6eb425698c6e840452ee1106515be0e1364dacf153aa87671912",
    "qemu-system-aarch64.worker.js": "0fe5449bd103bcac7ba9a5adc6a8eb5357d2d260522529dbe90ba95bdca910c2",
    "qemu-system-aarch64.wasm": "9780cb03a875e1c28cbbdb3ef4600b1e58ba2984bb803c25a135efd8cac6f8c6",
}
pages = "--pages" in sys.argv
SITE = Path("build/pages" if pages else "build/site")
SITE.mkdir(parents=True,exist_ok=True)


def compact(blob):
    # Remove DWARF and symbol names only. Keep the module's executable
    # sections byte-for-byte so the original worker can instantiate it.
    def leb(index):
        v = shift = 0
        while True:
            c = blob[index]
            index += 1
            v |= (c & 127) << shift
            if c < 128:
                return v,index
            shift += 7

    result=bytearray(blob[:8])
    start=8
    while start<len(blob):
        n, body=leb(start+1)
        end=body+n
        if blob[start] == 0:
            length,offset=leb(body)
            name=blob[offset:offset+length]
            if name==b"name" or name.startswith(b".debug"):
                start=end
                continue
        result.extend(blob[start:end])
        start=end
    return result


def pack(name,data):
    (SITE/name).write_bytes(gzip.compress(data, compresslevel=6, mtime=0))


for name,digest in FILES.items():
    blob=fetch(BASE+name,digest).read_bytes()
    if name.endswith(".wasm"):
        pack("emulator.gz",compact(blob))
    elif name=="out.js":
        marker=b'Module["FS_createPath"] = FS.createPath;'
        if blob.count(marker)<1:
            raise ValueError("unexpected Emscripten wrapper")
        # Export the VM's in-memory files for serial diagnostics and
        # IndexedDB snapshots. Host files are never mounted in the guest.
        (SITE/name).write_bytes(blob.replace(marker, marker+b'\nModule["summitFS"] = FS;',1))
    else:
        (SITE/name).write_bytes(blob)

elf=Path("build/os.elf").read_bytes()
phoff,=struct.unpack_from("<Q",elf,32)
sections,=struct.unpack_from("<Q",elf,40)
count,=struct.unpack_from("<H",elf,60)
sh=[struct.unpack_from("<IIQQQQIIQQ",elf,sections+i*64) for i in range(count)]
symbols={}
for h in sh:
    if h[1]==2:
        names=sh[h[6]][4]
        for i in range(h[4],h[4]+h[5],h[9]):
            off,_,_,_,address,_=struct.unpack_from("<IBBHQQ",elf,i)
            symbols[elf[names+off:].split(b"\0",1)[0]]=address
entry=symbols[b"_start"]
filepos,=struct.unpack_from("<Q",elf,phoff+8)
first,=struct.unpack_from("<Q",elf,phoff+16)
signature=struct.unpack_from("<8I",elf,filepos+entry-first)
meta={"entry":signature,"offset":symbols[b"scanout"]-entry,
      "address":symbols[b"scanout"],"display":symbols[b"display_state"]-entry,
      "input":symbols[b"web_input"]-symbols[b"scanout"]}

pack("kernel.gz",elf)
pack("system.gz",Path("build/system.img").read_bytes())
# Only the public, isolated game fixture may be redistributed.
data=Path("build/game/freedoom.img").read_bytes()
if pages:
    # Keep each Pages upload below the per-request limit. These are
    # contiguous parts of one gzip stream and must be decoded in order.
    archive=gzip.compress(data,compresslevel=6,mtime=0)
    meta["parts"]=[]
    for pos in range(0,len(archive),4_000_000):
        name=f"free-{len(meta['parts'])}.part"
        (SITE/name).write_bytes(archive[pos:pos+4_000_000])
        meta["parts"].append(name)
else:
    pack("freedoom.gz",data)
(SITE/"layout.json").write_text(json.dumps(meta))
for source,name in [
    ("game/FREEDOOM-LICENSE","freedoom.txt"), ("arm/FONT-LICENSE","fonts.txt"),
    ("build/game/src/LICENSE","doomgeneric.txt"),
    ("build/game/pico/usr/share/doc/picolibc-aarch64-linux-gnu/copyright","picolibc.txt"),
    ("third_party/c4/LICENSE","c4.txt"),("third_party/sbase/LICENSE","sbase.txt")]:
    shutil.copyfile(source,SITE/name)
for file in Path("web").iterdir():
    if file.suffix in (".js",".css",".html",".svg",".mp4",".jpg") or file.name=="_headers":
        shutil.copyfile(file,SITE/file.name)
(SITE/".nojekyll").touch()
print("Built static site in",SITE)
