"""Check published evidence, the live protocol and rejection of damaged logs."""
import gzip
import json
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))

from arm_metrics import PUBLISHED, SAMPLES, measure, read_samples
from bench_arm import capture

path = PUBLISHED / SAMPLES
rows, trials, _ = read_samples(path)
assert len(rows) == 40 and len(trials) == 120
for policy, durations in (("mlfq", [2, 4, 8]), ("v2", [1, 1, 5])):
    row = rows["flipper", policy]
    assert row["adapt"] == 3 and row["bursts"][:3] == durations
for policy in ("rr", "v1", "bandit"):
    assert rows["flipper", policy]["adapt"] is None
assert rows["concurrent", "mlfq"]["sleeps"] == 30

log = json.loads(gzip.decompress(path.read_bytes()))["logs"]["v2_flipper_1.log"]
for broken in (log.replace("TRACE", "lost", 1), log.replace("BENCH END", ""),
               log.replace("PMU", "CNTVCT"), log.replace("ev=RUN", "ev=EXIT", 1)):
    try:
        measure(broken, "v2", "flipper")
    except ValueError:
        continue
    raise AssertionError("corrupt sample accepted")

fresh = measure(capture("v2", "flipper"), "v2", "flipper")
assert fresh["adapt"] == 3 and fresh["cycles_per_call"] > 0
smp = PUBLISHED / "smp" / SAMPLES
rows, trials, _ = read_samples(smp, 2)
assert len(rows)==40 and len(trials)==120
assert all(row["peak"]==2 for row in trials if row["workload"]=="concurrent")
log=json.loads(gzip.decompress(smp.read_bytes()))["logs"]["v2_concurrent_1.log"]
for damaged in (log.replace("cpu=1","cpu=0"),log.replace("CORE id=1","CORE id=0")):
    try:
        measure(damaged,"v2","concurrent",2)
    except ValueError:
        continue
    raise AssertionError("bad CPU ownership accepted")
assert measure(capture("rr","forker",2),"rr","forker",2)["peak"]==2
print("PASS 240 ARM64 samples, CPU ownership, invalid logs and live PMU capture")
