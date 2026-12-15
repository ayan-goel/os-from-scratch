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
| `make arm` | Build `build/os.elf` with Clang, LLD and llvm-objcopy |
| `make headless` | Boot a serial-only ARM machine under TCG without a disk |
| `make test` | Boot disposable VMs, check serial output, inject keyboard and pointer events, inspect framebuffer pixels and test recovery across restarts |
| `make demo` | Capture a sequence of real QEMU frames into `build/summit.gif` with FFmpeg |
| `make test-riscv` | Build and boot the original UART dashboard with the RISC-V toolchain |

Tests use Python 3's standard library and QEMU with PNG support. Screenshots
land in `build/`. [The demo script](tests/demo.py) saves a note, restarts
the VM, reads the note and plays Snake. Its frames are spaced one second
apart for readability. Tests and the demo use temporary disks.

## Scheduler deep dive

The desktop shares [the five policy implementations](kernel/sched.c),
[trace ring](kernel/trace.c), [shell commands](kernel/shell.c) and
workloads with the original RISC-V experiment. Switch policies while the
same processes run, either from Tasks or with `sched <name>`.

| Policy | Decision |
| --- | --- |
| `rr` | Sweep runnable slots in order |
| `mlfq` | Use four levels with 1, 2, 4 and 8 tick allotments and periodic boosts |
| `v1` | Prefer short predicted bursts using an exponential moving average |
| `v2` | Classify recent bursts as interactive, I/O-bound, CPU-bound or batch |
| `bandit` | Score eight features with a linear model and an exploration bonus |

The [paper](writeup/main.pdf) reports the original **RISC-V** measurements.
The windowed V2 classifier beat MLFQ on the workload matrix and matched
its three-burst adaptation on `flipper`. Exploration cost hurt the bandit
on CPU-heavy workloads. ARM's `cycles` command reports elapsed architectural
counter ticks per pick. Use RISC-V for the original `rdcycle` measurements.

### Run the reference kernel

```sh
brew install riscv64-elf-gcc riscv64-elf-binutils qemu
make qemu
```

The original `make` target still builds `kernel.elf`. Exit its ANSI
dashboard with Ctrl-A then X. On Ubuntu use `gcc-riscv64-unknown-elf`
and `qemu-system-misc` with `make test-riscv CROSS=riscv64-unknown-elf`.

The matrix covers `cpu_bound`, `io_bound`, `mixed`, `bursty`, `forker`,
concurrent CPU and I/O workers, `flipper` (sleep to compute) and `wolf`
(yields followed by compute). The 16,384-entry trace ring captures
scheduling events. The harness needs Bash, Perl, Python and matplotlib.

```sh
make
bash tools/run_experiments.sh 6
python3 tools/compare_policies.py --phase 6
python3 tools/adaptation.py
```

Logs and derived data go to `results/`. Phase numbers select output
directories and workloads. To compare historical kernels, use builds
from the corresponding revisions. Running phases 6 and 7 on one
checkout measures the same implementation twice.
