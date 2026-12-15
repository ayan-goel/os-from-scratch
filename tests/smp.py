from boot import machine
import re
for n in (1,2,4):
    with machine(cpus=n) as run:
        run("CPU 0 ticks=","cores")
        data=run("sched: round-robin","sched")
        assert int(data.splitlines()[0])>0
        assert all(re.search(f"CPU {i} ticks=[1-9]".encode(),data) for i in range(1,n)),data
print("PASS 1/2/4 CPU PSCI and private timers")
