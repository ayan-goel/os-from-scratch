from boot import machine

with machine(faults=True) as run:
    trace=run("PASS isolated faults","run protect")
    assert trace.count(b"EL0 fault")==3, trace
    run("hello from pid","run hello")
print("PASS user fault containment")
