"""Run one fresh Summit VM per sample and retain the serial evidence."""
import argparse
import concurrent.futures
import gzip
import hashlib
import json
import os
from pathlib import Path
import platform
import select
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "results/arm64"
POLICIES = ("rr", "mlfq", "v1", "v2", "bandit")
JOBS = ("cpu_bound", "io_bound", "mixed", "bursty", "forker", "concurrent", "flipper", "wolf")
QEMU = ["qemu-system-aarch64", "-machine", "virt,gic-version=3", "-nic", "none",
        "-cpu", "cortex-a72,pmu=on", "-m", "256M", "-smp", "1", "-display", "none",
        "-serial", "stdio", "-monitor", "none", "-accel", "tcg",
        "-icount", "shift=0,sleep=on", "-kernel", "build/os.elf",
        "-global","virtio-mmio.force-legacy=false",
        "-drive","file=build/system.img,format=raw,readonly=on,if=none,id=sys",
        "-device","virtio-blk-device,drive=sys"]


def command(cpus):
    args = QEMU.copy()
    args[args.index("-smp")+1] = str(cpus)
    return args


def capture(policy, job, cpus=1):
    # icount advances virtual time by one ns per instruction. Each run starts
    # from reset so host load and previous policy state cannot seed a sample.
    with subprocess.Popen(command(cpus), cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT) as vm:
        try:
            vm.stdin.write(f"bench {policy} {job}\n".encode())
            vm.stdin.flush()
            deadline = time.monotonic() + 30
            data = bytearray()
            while b"BENCH END\n" not in data:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([vm.stdout], [], [], remaining)[0]:
                    raise TimeoutError(policy, job, data[-300:])
                chunk = os.read(vm.stdout.fileno(), 16384)
                data.extend(chunk)
                if not chunk or any(s in data for s in (b"PANIC", b"EL0 fault", b"BENCH ERROR")):
                    raise RuntimeError(policy, job, data[-500:])
            return data.decode().split("BENCH END\n")[0] + "BENCH END\n"
        finally:
            vm.terminate()
            try:
                vm.wait(timeout=2)
            except subprocess.TimeoutExpired:
                vm.kill()


def run(cell):
    policy, job, trial, cpus = cell
    log = capture(policy, job, cpus)
    path = output(cpus) / f"{policy}_{job}_{trial}.log"
    path.write_text(log)
    return path.name, log


def output(cpus):
    return OUT if cpus == 1 else OUT / "smp"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workers", type=int, default=2)
    parser.add_argument("--cpus",type=int,choices=[1,2])
    args = parser.parse_args()
    for cpus in ([args.cpus] if args.cpus else [1,2]):
        matrix(cpus,args.workers)


def matrix(cpus,workers):
    OUT = output(cpus)
    OUT.mkdir(parents=True, exist_ok=True)
    cells = [(p, j, t, cpus) for t in range(1, 4) for j in JOBS for p in POLICIES]
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        logs = dict(pool.map(run, cells))
    # Publish a single complete snapshot. Reports never mix stale individual
    # logs with a partial run interrupted in the middle of the matrix.
    info = dict(host=platform.system() + " " + platform.machine(), cpus=cpus,command=command(cpus),
                system_sha256=hashlib.sha256((ROOT / "build/system.img").read_bytes()).hexdigest(),
                qemu=subprocess.check_output([QEMU[0], "--version"], text=True).splitlines()[0],
                kernel_sha256=hashlib.sha256((ROOT / "build/os.elf").read_bytes()).hexdigest())
    payload = json.dumps(dict(info=info, logs=logs), sort_keys=True).encode()
    tmp = OUT / "samples.tmp"
    tmp.write_bytes(gzip.compress(payload, mtime=0))
    tmp.replace(OUT / "samples.json.gz")
    print(f"Captured {len(logs)} boots in {OUT}")


if __name__ == "__main__":
    main()
