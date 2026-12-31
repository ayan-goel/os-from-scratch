"""Exercise the actual virt machine. No host mocks or compiler libraries."""
import os
import select
import subprocess
import time
from contextlib import contextmanager


@contextmanager
def machine(*extra, timeout=10, cpus=1, faults=False, system="build/system.img"):
    # TCG stays the default so results match on every host. ACCEL=hvf runs the
    # same checks on Apple Silicon hardware, which rejects emulated CPU models.
    accel = os.getenv("ACCEL", "tcg")
    args = ["qemu-system-aarch64", "-machine", "virt,gic-version=3", "-smp", str(cpus), "-nic", "none",
            "-cpu", "host" if accel == "hvf" else "cortex-a72", "-accel", accel, "-m", "256M", "-display", "none",
            "-serial", "stdio", "-monitor", "none", "-kernel", "build/os.elf",
            "-global","virtio-mmio.force-legacy=false",
            "-drive",f"file={system},format=raw,if=none,id=sys,readonly=on",
            "-device","virtio-blk-device,drive=sys", *extra]
    with subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as vm:
        data = b""

        def expect(pattern, command=None):
            nonlocal data
            if command:
                vm.stdin.write(command if isinstance(command, bytes) else (command + "\n").encode())
                vm.stdin.flush()
            deadline = time.monotonic() + timeout
            while pattern.encode() not in data:
                remaining = deadline - time.monotonic()
                assert remaining > 0 and select.select([vm.stdout], [], [], remaining)[0], (pattern, data)
                chunk = os.read(vm.stdout.fileno(), 8192)
                assert chunk, data
                data += chunk
                assert b"PANIC" not in data and (faults or b"EL0 fault" not in data), data
            output, data = data.split(pattern.encode(), 1)
            return output

        try:
            expect("PMM and kernel heap OK")
            expect("MMU bounds OK")
            expect("Shell ready.")
            yield expect
        finally:
            vm.terminate()
            try:
                vm.wait(timeout=3)
            except subprocess.TimeoutExpired:
                vm.kill()


if __name__ == "__main__":
    with machine() as run:
        log = run("init: all children done", "run init")
        assert log.count(b"init: reaped") == 3 and b"hello from pid" in log
        run("spawned pid 5", "run spin 2")
        for pid, policy in enumerate(("mlfq", "v1", "v2", "bandit", "rr"), 7):
            name = "round-robin" if policy == "rr" else policy
            run("sched: switched to " + name, "sched " + policy)
            run("trace: cleared", "trace clear")
            # A yielding hello can finish in the tick that clears the
            # trace. Two ten-tick sleeps outlast every policy allotment,
            # so the two spin workers must have crossed a timer boundary.
            run(f"spawned pid {pid} (io_bound)", "run io_bound")
            run("round=0x0000000000000002")
            run("ev=PREEMPT", "trace 64")
            run(f"killed pid {pid}", f"kill {pid}")
        run("quantum: set to 2 ms", "quantum 2")
        run("killed pid 5", "kill 5")
        run("killed pid 6", "kill 6")
        run("kill: no such pid", "kill 6")
    print("PASS EL0, fork/exec/wait, preemption under five schedulers, trace and shell")
