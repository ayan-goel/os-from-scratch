# Summit ARM64 benchmark data

[Matrix](matrix.csv) · [Trials](trials.csv) · [Policy summary](summary.csv) · [VM and kernel digest](machine.json)

The datasets contain three boots per combination of five policies,
eight jobs and two CPU counts. The files here cover one vCPU. The
[two-vCPU matrix](smp/matrix.csv), [trials](smp/trials.csv) and
[serial archive](smp/samples.json.gz) are in `smp/`. The [archive](samples.json.gz)
contains a JSON object with the QEMU command and unedited guest serial output
through `BENCH END`. Captured on Ubuntu 24.04 x86-64 with QEMU 8.2.2,
Clang/LLD 18 and the ARM64 kernel at commit `f7e98a9`. The ELF hash
includes debug paths and may differ between checkouts.

- `events` counts every trace record through the last reap, including demotions
  and boosts. `dispatches` counts RUN records. `preempts` and `sleeps`
  include all participating processes, including children and wait blocks.
- `per_cpu` lists successful picks per core and `peak` is the maximum
  number of simultaneously open RUN intervals. Each RUN must end on
  its starting core. No PID can have two open RUN intervals.
- `run_ticks` sums RUN intervals on each core's local clock. `elapsed_ticks` spans first spawn through last
  exit. Both use 10 ms ticks, so a short burst may contribute zero.
- `calls` includes every scheduler lookup in that window, including misses.
  `cycles` is their summed PMCCNTR delta. `hit_cycles` restricts that sum to
  calls returning a process. The two ratios divide by calls and dispatches,
  respectively. In summary.csv, `all` and `hits` average these ratios across
  the eight workloads with equal weight. The count columns are sums.
- `bursts` lists flipper's CPU bursts after its first post-sleep preemption.
  The last entry includes the tail ending in EXIT. `adapt` is the one-based
  index of the first burst lasting five or more ticks. Blank means either
  no qualifying burst or a workload other than flipper.

The report checks complete lifetimes, matching RUN and successful pick
counts, duration, trace length and per-core PMU totals. For counts the
report takes the middle trial after sorting by events, dispatches and
elapsed ticks. This preserves the relationships between counters.
Timing ratios use the median of the three run means within each cell.
The two-vCPU study uses the same TCG instruction clock as the one-vCPU
study. Instruction counting serializes virtual CPUs on the host. The
matrix measures guest scheduling behavior, not physical parallel speedup.
The separate `tests/smp.py` stress test runs normal multithreaded TCG.

Run `make report` to recompute the checked-in evidence in
`results/arm64/report/`. Run `make benchmark` for new measurements in
`results/arm64/` and a new report. Only `python3 tools/arm_report.py --publish`
replaces this snapshot. To inspect one run from the archive, from the repo root:

```sh
mkdir -p build
python3 - <<'PY'
import gzip, json
from pathlib import Path
data = json.load(gzip.open("benchmarks/arm64/samples.json.gz"))
Path("build/v2.log").write_text(data["logs"]["v2_flipper_1.log"])
PY
python3 tools/parse_trace.py build/v2.log --workload-summary
```

![Trace counts alongside successful dispatches](matrix.png)

Darker cells indicate larger values within the same workload and metric.

![Emulated PMU cost per picker invocation](overhead.png)

![Flipper burst lengths after the first CPU preemption](adaptation.png)
