# Summit

A small operating system built from scratch in C and assembly. Boot it in
QEMU, drag a window, save a note, then start two CPU-bound processes and
change how the kernel shares the processor between them.

![Summit running two user processes in Terminal with the V2 policy selected in Tasks](docs/desktop.png)

[Watch the desktop demo](docs/summit.gif) · [Read the roadmap](ROADMAP.md) · [Scheduler paper](writeup/main.pdf)

## Boot on an Apple Silicon Mac

Install the Xcode Command Line Tools if you don't already have Git and Make.
Then, with [Homebrew](https://brew.sh) installed, run the following from this checkout.

```sh
brew install llvm lld qemu
make run
```

The first launch builds the AArch64 kernel and creates a 32 KiB disk in
`summit.img`. Later launches reuse it. You can also double-click
[Summit.command](Summit.command) in Finder. Quit QEMU with Command-Q.
The kernel boots inside a VM on the Mac. It needs no macOS disk access
beyond the image and leaves the Mac's boot configuration alone.

On Apple Silicon the launcher selects HVF, the host CPU and Cocoa. Use
`make run ACCEL=tcg` for software emulation. The automated checks run on
Linux with TCG. The HVF and Cocoa path still needs an Apple Silicon test.

On Ubuntu 24.04, install the tools and start the GTK window with the same target.

```sh
sudo apt install make clang llvm lld python3 qemu-system-arm qemu-system-gui seabios
make run
```

## Try it

1. **Terminal** has focus at boot. Type `run spin 2`, then `ps`. Leave the
   workers running. The up and down arrows scroll the output.
2. **Tasks** shows the live process table. Click MLFQ, V2 or Bandit
   and watch the tick and burst counters. Return to Terminal and type
   `quantum 5`. Use `kill 1` and `kill 2` to stop the workers on a fresh boot,
   or use the IDs from `ps`.
3. **Editor** opens `notes.txt`. Type something and click Save or press
   Control-S. Tab switches between the filename and the body. Use the
   arrow keys to edit. Close the window with the × and reopen it from
   the top bar. An unsaved buffer survives closing the window only.
4. **Files** lists saved documents. Quit QEMU, run `make run` again and
   click the document to open it. Try `cat notes.txt` in Terminal too.
5. **Snake** starts with Space or an arrow key. Turn with arrows or WASD,
   pause with Space and reset with R. Switching windows pauses the game.

Click any title bar to focus and drag it. The taskbar clock shows UTC.
The terminal also accepts `help`, `ls`, `cat README`, `write name text`,
`run init`, `stats`, `sched rr`, `trace 32`, `cycles` and `clear`. Trace
records go to the host terminal that launched QEMU.

## Under the desktop

| Component | Implementation |
| --- | --- |
| Boot | [Exception vectors](arm/boot.S), [MMU, PL011, GICv3 and virtual timer](arm/board.c) on QEMU's single-core `virt` board |
| Processes | [64 slots](arm/process.c), private EL0 images, a guard gap before each stack, timer preemption and eight SVC calls including fork, exec and wait |
| Display | [1024 × 768 ramfb](arm/draw.c) configured through fw_cfg, guest-side [compositor](arm/desktop.c), [procedural wallpaper](arm/landscape.c) and a [DejaVu glyph atlas](arm/FONT-LICENSE) |
| Input | [Virtio MMIO split queues](arm/virtio.c) for a keyboard and absolute tablet |
| Storage | [Virtio block driver and flat document store](arm/store.c) with two checksummed generations per slot and a flush on save |

The five graphical apps share a trusted EL1 event loop. The programs
in [user/](user) run at EL0. Their code and read-only data fit in 16 KiB,
with 4 KiB stacks. The kernel remaps the current process's pages on each
context switch. The desktop uses a US keyboard layout and printable ASCII.
There is no networking, package manager or host folder sharing.

### Your files

The guest has eight document slots of up to 2,000 bytes each. Names are
case sensitive and accept up to 31 letters, digits, dots, hyphens or
underscores. Changing the name saves a copy. Programs and README are
read-only. Control-D discards unsaved editor changes. The shell's
`write` command replaces a file directly.

`make clean` removes build products and keeps `summit.img`. Back it up
with QEMU closed. If the guest reports a damaged disk, keep the image
for recovery and move it aside before launching with a fresh one.
On mount, each slot uses the newest copy with a valid checksum. The
guest refuses writes when neither copy of an occupied slot is valid.

## Build and test

| Command | What it does |
| --- | --- |
| `make` or `make arm` | Build `build/os.elf` with Clang, LLD and llvm-objcopy |
| `make headless` | Boot a serial-only ARM machine under TCG without a disk |
| `make test` | Boot disposable VMs, check serial output, inject keyboard and pointer events, inspect framebuffer pixels and test recovery across restarts |
| `make demo` | Capture a sequence of real QEMU frames into `build/summit.gif` with FFmpeg |
| `make benchmark` | Run the 40-cell ARM64 scheduler matrix three times and generate tables and figures |
| `make report` | Regenerate the analysis from the archived ARM64 serial logs |
| `make paper` | Build the ARM64 paper from the published tables and figures using pdfLaTeX |

Tests use Python 3's standard library and QEMU with PNG support. Screenshots
land in `build/`. [The demo script](tests/demo.py) saves a note, restarts
the VM, reads the note and plays Snake. Its frames are spaced one second
apart for readability. Tests and the demo use temporary disks.

## Scheduler deep dive

**V2 produced fewer trace records than MLFQ on five workloads, tied on
`mixed`, and lost on `flipper` and `wolf`.** The ARM64 result changes
the conclusion of the original experiment. Across all eight jobs V2
logged 685 events to MLFQ's 693, yet dispatched user processes 241 times
to MLFQ's 231. MLFQ recorded 20 demotions and eight boosts. Removing
those policy-specific records gives 665 events for MLFQ.

![Five policies across eight workloads, with trace records and dispatches shown separately](benchmarks/arm64/matrix.png)

Darker cells show larger counts within each row of each panel.
[Read the paper](writeup/main.pdf) · [See all 40 results](benchmarks/arm64/matrix.csv) · [Inspect the 120 trials](benchmarks/arm64/trials.csv)

| Policy | Trace records | Dispatches | Preemptions | Cycles per call | Cycles per successful pick | Flipper adaptation |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Round-robin | 884 | 342 | 142 | 423.9 | 32.6 | Never |
| MLFQ | 693 | 231 | 28 | 2,363.8 | 1,063.7 | 3 bursts |
| V1 burst predictor | 893 | 345 | 142 | 801.0 | 812.1 | Never |
| V2 classifier | 685 | 241 | 38 | 2,514.2 | 1,598.6 | 3 bursts |
| Contextual bandit | 884 | 342 | 142 | 797.3 | 517.0 | Never |

Counts sum the eight workloads once. Costs give each workload equal
weight, using the median of three per-run means. A call includes any
`pick_next` lookup, even when the scheduler finds no work. A successful
pick returns a process. The kernel [samples the emulated PMU](arm/bench.h)
around that call. The interactive `cycles` command still uses generic
counter ticks so it works without a PMU.

On [flipper](user/flipper.c), ten sleeps precede a long compute phase.
After the first CPU preemption, MLFQ handed out bursts of 2, 4 and 8
ticks. V2 gave 1, 1 and 5. Both reached the five-tick threshold on
the third measured burst. MLFQ's longer slices meant 46 total records
against V2's 49. On `wolf` the counts were 317 and 319.

On `concurrent`, V2 finished both workers in 301 ticks and MLFQ took
310. The I/O worker waited four and five ticks after its first two
wakeups under MLFQ. Both wakeups aligned with preemptions under V2.
Try the [same five schedulers](kernel/sched.c) from Tasks or with
`sched rr`, `sched mlfq`, `sched v1`, `sched v2` and `sched bandit`.

### Reproduce the ARM64 results

The published runs used **Linux x86-64, QEMU 8.2.2 TCG, one Cortex-A72
vCPU, Clang/LLD 18 and a 10 ms timer tick**. Each trial boots Summit
without the GUI, runs to the last process exit and dumps the trace.
QEMU's instruction-count clock advances one virtual nanosecond per
instruction. These are emulated PMU cycles. HVF on a Mac uses a different
timing model and may not expose a PMU. The measurements do not predict
Apple Silicon performance.

With Python 3.10+ and matplotlib installed, run the following from the repo root.

```sh
make benchmark                      # three fresh boots per cell
python3 tools/compare_policies.py   # detailed counts and costs
python3 tools/adaptation.py         # flipper burst sequences
make report                         # replay the checked-in evidence
```

The [data guide](benchmarks/arm64/README.md) explains the archive, raw
logs, validation checks and how to regenerate the paper's inputs.
The original UART kernel remains available through `make riscv` and
`make qemu-riscv`. See [Original RISC-V results](writeup/legacy/README.md)
for historical numbers, build dependencies and the old experiment commands.
