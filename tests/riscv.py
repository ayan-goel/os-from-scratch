"""Verify that the original board still reaches its interactive dashboard."""
import os
import select
import subprocess
import time

args = ["qemu-system-riscv64", "-machine", "virt", "-cpu", "rv64", "-m", "128M",
        "-nographic", "-bios", "none", "-kernel", "kernel.elf", "-nic", "none"]
with subprocess.Popen(args, stdout=subprocess.PIPE, stdin=subprocess.PIPE) as vm:
    try:
        deadline = time.monotonic() + 10
        data = b""
        while b"init: all children done" not in data or b"\x1b[24;1H$ " not in data:
            remaining = deadline - time.monotonic()
            assert remaining > 0 and select.select([vm.stdout], [], [], remaining)[0], data[-500:]
            chunk = os.read(vm.stdout.fileno(), 4096)
            assert chunk and b"PANIC" not in chunk, chunk
            data = (data + chunk)[-16384:]
    finally:
        vm.terminate()
print("PASS RISC-V dashboard boot")
