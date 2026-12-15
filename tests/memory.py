from boot import machine

with machine(faults=True) as run:
    trace=run("PASS isolated faults","run protect")
    assert trace.count(b"EL0 fault")==3, trace
    run("hello from pid","run hello")
    run("PASS COW user write, copyout and reclaim","run cowtest")
print("PASS user fault containment")
