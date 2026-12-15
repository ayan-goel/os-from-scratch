from boot import machine
import re
for n in (1,2,4):
    with machine(cpus=n) as run:
        run("CPU 0 ticks=","cores")
        data=run("sched: round-robin","sched")
        assert int(data.split()[0])>0
        assert all(re.search(f"CPU {i} ticks=[1-9]".encode(),data) for i in range(1,n)),data
print("PASS 1/2/4 CPU PSCI and private timers")
with machine(cpus=4) as run:
    run("spawned pid 8","run spin 8")
    for policy in ["mlfq","v1","v2","bandit","rr"]:
        run("switched to ","sched "+policy)
        run("CPU 0 ticks=","cores")
        data=run("Peak active=4")
        assert len(re.findall(rb"dispatches=[1-9]",data))==4, data
    for pid in range(1,9):
        run(f"killed pid {pid}",f"kill {pid}")
    run("PASS COW","run cowtest")
    run("PASS pipe EOF","run pipetest")
    run("init: all children done","run init")
print("PASS four cores, eight workers, every policy, fork, IPC and reaping")
