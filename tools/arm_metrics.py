"""Reconstruct the ARM tables from serial dumps, independent of QEMU."""
import gzip
import json
from pathlib import Path
import re
from statistics import median

from bench_arm import JOBS, OUT, POLICIES, ROOT
from parse_trace import TRACE_RE, EVENT_NAMES

PUBLISHED = ROOT / "benchmarks/arm64"
SAMPLES = "samples.json.gz"


def adaptation(records):
    # Match the original measurement convention. Exclude the first preemption
    # after the sleep phase and count subsequent bursts, including the first
    # one lasting at least V2's CPU allotment (five ticks).
    pid = records[0][1]
    events = [(t, e) for t, p, e in records if pid == p]
    last_sleep = max(i for i, (_, e) in enumerate(events) if e == "SLEEP")
    marker = next(i for i, (_, e) in enumerate(events) if i > last_sleep and e == "PREEMPT")
    durations = []
    for t, event in events[marker+1:]:
        if event == "RUN":
            start = t
        if event in ("PREEMPT", "EXIT", "YIELD", "SLEEP"):
            durations.append(t - start)
    index = next((n for n, d in enumerate(durations, 1) if d >= 5), None)
    return index, durations


def measure(log, policy, job, cpus=1):
    if f"BENCH policy={policy} workload={job} quantum_ms=10\n" not in log:
        raise ValueError("wrong benchmark identity or quantum")
    if not log.endswith("BENCH END\n") or "EL0 fault" in log or "PANIC" in log:
        raise ValueError("guest failed to complete")
    counters = re.findall(r"^PMU calls=(\d+) cycles=(\d+) hits=(\d+) hit_cycles=(\d+) "
                          r"events=(\d+) ticks=(\d+)$", log, re.M)
    if len(counters) != 1:
        raise ValueError("missing or duplicate PMU report")
    calls, cycles, hits, hit_cycles, events, elapsed = map(int, counters[0])
    records = [(int(t, 16), int(pid, 16), ev) for line in log.splitlines()
               if (m := TRACE_RE.fullmatch(line)) for t, pid, ev in [m.groups()]]
    if len(records) != events or not records or records[0][2] != "SPAWN":
        raise ValueError("incomplete trace")
    if not (0 < hits <= calls and 0 < hit_cycles <= cycles):
        raise ValueError("inconsistent cycle counters")

    # Trace records include global boosts and bookkeeping. Check that the
    # subset of RUN events independently agrees with successful picks.
    live = set()
    cores = [tuple(map(int, match)) for match in re.findall(
        r"^CORE id=(\d+) calls=(\d+) cycles=(\d+) hits=(\d+) hit_cycles=(\d+)$", log, re.M)]
    tags = [tuple(map(int, match)) for match in re.findall(
        r"^TRACE .* cpu=(\d+) local=(\d+)$", log, re.M)]
    if [c[0] for c in cores] != list(range(cpus)) or len(tags) != events:
        raise ValueError("missing CPU evidence")
    if [sum(c[k] for c in cores) for k in range(1,5)] != [calls,cycles,hits,hit_cycles]:
        raise ValueError("per-CPU PMU mismatch")
    running, starts = {}, {}
    per_cpu = [0]*cpus
    total_ticks = peak = 0
    previous = records[0][0]
    for (tick,pid,event),(cpu,local) in zip(records,tags):
        if cpu >= cpus:
            raise ValueError("event on offline core")
        if tick < previous or event not in EVENT_NAMES:
            raise ValueError("invalid trace event")
        previous = tick
        if event == "SPAWN":
            if pid in live:
                raise ValueError("duplicate spawn")
            live.add(pid)
        elif event == "RUN":
            if pid not in live or cpu in running or pid in running.values():
                raise ValueError("invalid dispatch")
            running[cpu], starts[cpu] = pid, local
            peak = max(peak,len(running))
            per_cpu[cpu] += 1
        elif event in ("PREEMPT", "YIELD", "SLEEP", "EXIT"):
            if running.get(cpu) != pid or local < starts[cpu]:
                raise ValueError("unpaired burst")
            total_ticks += local - starts[cpu]
            del running[cpu]
            if event == "EXIT":
                live.remove(pid)

    def count(event):
        return sum(e == event for _, _, e in records)

    expected = {"concurrent": 2, "forker": 5}.get(job, 1)
    if per_cpu != [c[3] for c in cores] or running:
        raise ValueError("successful picks disagree with per-CPU RUN events")
    if live or count("EXIT") != expected or hits != count("RUN"):
        raise ValueError("incomplete process set or inconsistent RUN count")
    if records[-1][0] - records[0][0] != elapsed:
        raise ValueError("elapsed tick mismatch")
    base = dict(cpus=cpus,peak=peak,per_cpu=per_cpu,events=events, dispatches=hits, preempts=count("PREEMPT"),
                sleeps=count("SLEEP"), demotions=count("DEMOTE"), boosts=count("BOOST"),
                run_ticks=total_ticks, elapsed_ticks=elapsed, calls=calls, cycles=cycles,
                hit_cycles=hit_cycles, cycles_per_call=cycles/calls, cycles_per_hit=hit_cycles/hits)
    if job == "flipper":
        if count("SLEEP") != 10:
            raise ValueError("incomplete flipper sleep phase")
        # A burst stays on one CPU. Subtract that CPU's own counter even
        # when the next dispatch migrates the process to another queue.
        local_records = [(local,pid,event) for (_,pid,event),(_,local) in zip(records,tags)]
        base["adapt"], base["bursts"] = adaptation(local_records)
    return base


def read_samples(path=None, cpus=1):
    if path is None:
        folder = "smp" if cpus == 2 else "."
        path = OUT / folder / SAMPLES
        if not path.exists():
            path = PUBLISHED / folder / SAMPLES
    data = json.loads(gzip.decompress(Path(path).read_bytes()))
    if data["info"]["cpus"] != cpus:
        raise ValueError("unexpected CPU count")
    if len(data["logs"]) != 3 * len(POLICIES) * len(JOBS):
        raise ValueError("expected exactly three full matrices")
    trials, rows = [], {}
    for job in JOBS:
        for policy in POLICIES:
            group = []
            for trial in range(1, 4):
                log = data["logs"][f"{policy}_{job}_{trial}.log"]
                row = measure(log, policy, job, data["info"]["cpus"])
                trials.append(dict(policy=policy, workload=job, trial=trial, **row))
                group.append(row)
            # Keep one actual trial for count relationships. Choose the
            # middle trace length, breaking ties by dispatches then duration.
            # CPU phases may vary even with fixed instruction counting.
            result = sorted(group, key=lambda r: (r["events"],r["dispatches"],r["elapsed_ticks"]))[1].copy()
            for key in ("cycles_per_call","cycles_per_hit"):
                result[key] = median(r[key] for r in group)
            rows[job, policy] = result
    return rows, trials, data["info"]


def comparison(rows):
    print("ARM64 vCPUs", rows["cpu_bound","rr"]["cpus"])
    for job in JOBS:
        print(job)
        print("policy  events  dispatches  preempts    calls   cycles/call   cycles/hit")
        for policy in POLICIES:
            row = rows[job, policy]
            print(f"{policy:7} {row['events']:6} {row['dispatches']:11} {row['preempts']:9}"
                  f" {row['calls']:8} {row['cycles_per_call']:13.1f} {row['cycles_per_hit']:12.1f}")


def flipper(rows):
    print("ARM64 vCPUs", rows["flipper","rr"]["cpus"])
    for policy in POLICIES:
        row = rows["flipper", policy]
        print(policy, row["adapt"] or "never", row["bursts"])
