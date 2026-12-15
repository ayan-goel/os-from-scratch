import subprocess
from boot import machine
from disk import drive
from tempfile import TemporaryDirectory
from pathlib import Path

with TemporaryDirectory() as tmp:
    path = Path(tmp, "disk.img")
    path.write_bytes(bytes(2 << 20))
    with machine(*drive(path)) as run:
        run("PASS process ABI", "run abitest")
        run("PASS file descriptions","run fdtest")
        run("PASS pipe EOF and backpressure","run pipetest")
        run("PASS anonymous mappings and break","run maptest")
        run("PASS libc and argv","libtest argc ok")
        crc = subprocess.check_output(["cksum"], input=b"ok -7 42 ff").decode().strip()
        run(crc+" trial","cksum trial")
        run("Saved","write main.c int main(){return 6*7;}")
        run("exit(42) cycle =", "c4 main.c")
        run("Saved","write bad.c int x;")
        run("main() not defined","c4 bad.c")
        run("PASS hierarchical filesystem", "fstest")
    with machine(*drive(path)) as run:
        run("PASS tree restored","fstest check")
print("PASS guest programs")
