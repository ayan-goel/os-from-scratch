# Summit

[**Launch the live desktop**](https://rawcdn.githack.com/ayan-goel/os-from-scratch/428876b1a18f35ec6ceb382ca22076e982866c07/index.html) in Chrome.
If the host shows its external content notice, select **Open the page**.
The public demo uses a shared CDN origin. Keep personal data out of it.

Summit is an ARM64 operating system built from scratch in C and assembly.
Write and compile C in the guest, edit your program, reboot and run it
again. Fetch a web page and check its CRC. Launch Freedoom from the taskbar and switch schedulers in Tasks. Each window belongs to a separate user process.

![Summit running two user processes in Terminal with the V2 policy selected in Tasks](docs/desktop.png)

[Watch the desktop demo](docs/summit.gif) · [Read the roadmap](ROADMAP.md) · [Scheduler paper](writeup/main.pdf)

## Boot the desktop in Chrome

The [static browser build](web/README.md) runs the AArch64 ELF in QEMU
WebAssembly, with a local IndexedDB volume. It uses one emulated core and
omits guest networking. The page includes Freedoom's own art and levels.
To serve locally after installing the dependencies below, run `make web`
and `python3 web/serve.py`, then open [localhost:8126](http://localhost:8126/).

![Freedoom in the Summit desktop running in Chrome](docs/browser.png)

## Boot on an Apple Silicon Mac

Install the Xcode Command Line Tools if you don't already have Git and Make.
Then, with [Homebrew](https://brew.sh) installed, run the following from this checkout.

```sh
brew install llvm lld qemu python zstd
make run
```

The first launch builds the AArch64 kernel, packs ELF programs onto
`build/system.img` and creates a 2 MiB writable disk in `summit-data.img`.
Later launches reuse the writable disk. You can also double-click
[Summit.command](Summit.command) in Finder. Quit QEMU with Command-Q.
The kernel boots inside a VM on the Mac. It needs no macOS disk access
beyond the image and leaves the Mac's boot configuration alone.

On Apple Silicon the launcher selects HVF, the host CPU and Cocoa.
The native launcher defaults to two CPUs. Choose one to four with `make run CPUS=4`. Use
`make run ACCEL=tcg` for software emulation. The automated checks run on
Linux with TCG. The HVF and Cocoa path still needs an Apple Silicon test.

On Ubuntu 24.04, install the tools and start the SDL window with the same target.

```sh
sudo apt install make clang llvm lld python3 curl binutils zstd qemu-system-arm qemu-system-gui seabios
make run
```

## Play Freedoom

Click **Freedoom** on the taskbar or type `doom` in Terminal. The game
opens in the first level. Its art and levels come from **Freedoom Phase 1**.
Use the arrow keys to move and turn, A/D to strafe, E to use, Space to
fire and Esc for the menu. Close the window with the ×. Sound and
game saves are unavailable.

![Freedoom in its own Summit process](docs/freedoom.png)

The first build downloads a pinned open-source engine and cross-runtime.
The launcher fetches the official Freedoom archive, checks the SHA-256
and builds a read-only game disk. To use your own compatible data,
drop `doom1.wad` or `doom.wad` into `game-data/` beside the Makefile and
restart with `make run`. Local files take precedence and stay out of Git.
See [game sources, limits and licenses](game/README.md).

## Try it

1. **Terminal** has focus at boot. Type `run spin 2`, then `ps`. Leave the
   workers running. The up and down arrows scroll the output.
2. **Tasks** shows the live process table. Click MLFQ, V2 or Bandit
   and watch the tick and burst counters. Return to Terminal and type
   `quantum 5`. Use `kill 3` and `kill 4` to stop the workers on a fresh boot,
   or use the IDs from `ps`.
3. **Editor** opens `notes.txt`. Type something and click Save or press
   Control-S. Tab switches between the filename and the body. Use the
   arrow keys to edit. Close the window with the × and reopen it from
   the top bar. The editor retains unsaved text until you quit QEMU or discard it.
4. **Files** opens folders and documents by name. Click an icon or use
   the arrow keys to select an item. Choose Rename or Delete, then Enter
   to confirm or Esc to cancel. New folder takes a name and Enter. Quit QEMU, run `make run` again and
   click the document to open it. Try `cat notes.txt` in Terminal too.
5. **Snake** starts with Space or an arrow key. Turn with arrows or WASD,
   pause with Space and reset with R. Switching windows pauses the game.

Click any title bar to focus and drag it. The taskbar clock shows UTC.
The terminal also accepts `help`, `ls`, `cat README`, `write name text`,
`run init`, `stats`, `sched rr`, `trace 32`, `cycles` and `clear`. Trace
records go to the host terminal that launched QEMU.

### Try a crash without taking down the desktop

Leave a sentence unsaved in Editor. Open Snake and press Control-K.
That deliberately attempts a write to kernel memory. The kernel reports
a process fault in Terminal, closes Snake and releases its pages. Keep
typing in Editor, save, then click Snake again. Use `ps` to see its new
PID. [The isolation test](tests/isolation.py) drives the same sequence.

## Compile a program inside Summit

In Terminal, save a small C program and run it with the
[c4 compiler](third_party/c4/README.md).

```sh
write main.c int main(){return 6*7;}
c4 main.c
```

The output starts with `exit(42)`. Open main.c in Files, change the
expression in Editor, save and rerun. The compiler runs at EL0 and
executes its own bytecode. It supports a C subset with functions, loops
and pointers. It does not emit native ARM64 binaries. The other upstream
port is sbase cksum. The [DoomGeneric port](game/README.md) links Picolibc for its additional C runtime needs.

![Editing main.c after compiling it in the guest](docs/editor.png)

## Files and networking

Try these commands inside the guest. Programs start asynchronously.
Paths in Terminal start at the writable volume root.

```sh
mkdir work
write work/note hello
ls work
stat work/note
cksum work/note
mv work/note work/saved
chmod 400 work/saved
cat work/saved
ping 10.0.2.2
dns example.com
cores
```

The [cksum port](third_party/sbase/README.md) runs the original sbase
source using Summit's startup, libc and system calls. `rm work/saved`
removes a file. Only empty directories can be removed. The single guest
account uses owner permission bits. Directory entries store an inode
number, parent, name, type, mode, modification time, size and revision.

**Serve a test page on your Mac.** In a second host terminal, serve
a temporary directory on loopback only.

```sh
cd "$(mktemp -d)"
printf '<h1>Hello from the host</h1>\n' > index.html
python3 -m http.server 8080 --bind 127.0.0.1
```

In Summit, run `wget http://10.0.2.2:8080/index.html page`, then
`cat page`. Stop the host server with Ctrl-C. QEMU user networking maps
10.0.2.2 to the host gateway and 10.0.2.3 to its DNS proxy. The guest
uses 10.0.2.15. The [driver](arm/net.c) exchanges Ethernet frames over
virtio, resolves the gateway with ARP and validates IPv4. User programs
implement [ICMP](libc/ping.c), [UDP and DNS](libc/inet.c) and a
[TCP client](libc/wget.c). Use one client at a time. The HTTP client
expects a close-delimited HTTP 200 response of at most 32 KiB including
headers. It supports plain HTTP only, without TLS, redirects or chunked
decoding. Use it with trusted test pages.

### Your files

The guest stores up to 64 files and directories. Each file holds
16,320 bytes. Editor supports ASCII notes up to 2,000 bytes. Names are
case sensitive and use up to 31 letters, digits, dots, hyphens or
underscores per component. The maximum path is 127 bytes. Control-D
discards unsaved edits. The shell's `write` replaces a file directly.

On first boot the [format tool](tools/mkfs.py) imports recoverable
Summit I notes from `summit.img` when present. It keeps the original
and refuses to overwrite an existing volume. Each new record alternates
between two checksummed copies and flushes to disk. The guest selects
the latest intact generation at mount. A failed validation disables
writes. Back up `summit-data.img` with QEMU closed. `make clean` keeps
both data images.

## Under the desktop

| Component | Implementation |
| --- | --- |
| CPU | [PSCI startup and scheduling](arm/smp.c), [GICv3 and timers](arm/board.c), per-core stacks and queues. A ticket lock protects kernel operations. User processes can execute concurrently. |
| Processes | [ELF64 loader](arm/program.c), [64 slots](arm/process.c), [SVC ABI](arm/abi.h), [libc](libc) and [shared descriptors and pipes](arm/files.c). |
| Memory | [Physical frames and heap](arm/memory.c), [private translation tables](arm/space.c), copy-on-write fork, lazy anonymous pages and a guard page below each 64 KiB stack. |
| Display | [1024 × 768 ramfb](arm/draw.c), [compositor](arm/desktop.c), [window IPC](arm/server.c), a [procedural wallpaper](arm/landscape.c) and [DejaVu font](arm/FONT-LICENSE). |
| Input | [Virtio MMIO queues](arm/virtio.c) for a US keyboard and absolute tablet. |
| Storage | [System image builder](tools/mksystem.py) and [writable inode tree](arm/store.c) on separate virtio block devices. |

At boot the kernel reads the program disk into a kernel cache. Each launch
validates the AArch64 ELF and maps its code and data into a private 2 MiB
user range. Programs are statically linked. The kernel handles shell
built-ins and owns the display. The [desktop clients](apps) and [game](game/guest.c) run at EL0
with private pixel buffers. This teaching OS has no external package
manager, desktop clipboard or multi-user security model.

## Build and test

| Command | What it does |
| --- | --- |
| `make` or `make arm` | Build `build/os.elf` and the system image with Clang and LLD |
| `make headless` | Boot a serial-only ARM machine under TCG with only the program disk |
| `make test` | Boot disposable VMs, check serial output, inject keyboard and pointer events, inspect framebuffer pixels and test recovery across restarts |
| `make demo` | Capture a sequence of real QEMU frames into `build/summit.gif` with FFmpeg |
| `make benchmark` | Run the 40-cell matrix three times each on one and two vCPUs and generate tables and figures |
| `make report` | Regenerate the analysis from the archived ARM64 serial logs |
| `make paper` | Build the ARM64 paper from the published tables and figures using pdfLaTeX |

Tests use Python 3.10+, the host POSIX `cksum` and QEMU with PNG support.
The DNS check needs a working resolver. The HTTP test serves a unique
page on loopback, downloads it via the guest NIC and compares its CRC.
Screenshots
land in `build/`. [The demo script](tests/demo.py) compiles C, edits the
source, restarts the VM, runs it again and [plays Snake](docs/snake.png)
before deliberately crashing and restarting that client. Its frames are spaced one second
apart for readability. Tests and the demo use temporary disks.

## Scheduler deep dive

**V2 produced fewer trace records than MLFQ on five workloads, tied on
`mixed`, and lost on `flipper` and `wolf`.** That pattern held on both
one and two vCPUs. V2 logged fewer events overall but required more
dispatches on both configurations. MLFQ also records boosts and demotions.

![One-vCPU trace records and dispatches by policy](benchmarks/arm64/matrix.png)

Darker cells show larger counts within each row of each panel.
[Read the paper](writeup/main.pdf) · [One vCPU](benchmarks/arm64/matrix.csv) · [Two vCPUs](benchmarks/arm64/smp/matrix.csv)

| Policy | Events, 1 / 2 CPUs | Dispatches, 1 / 2 | Cycles per call, 1 / 2 | Cycles per successful pick, 1 / 2 |
| --- | ---: | ---: | ---: | ---: |
| Round-robin | 884 / 894 | 342 / 346 | 472.8 / 548.4 | 39.7 / 40.8 |
| MLFQ | 693 / 696 | 231 / 232 | 2368.4 / 2777.9 | 1070.1 / 1093.6 |
| V1 burst predictor | 893 / 899 | 345 / 348 | 805.4 / 801.3 | 817.6 / 815.3 |
| V2 classifier | 685 / 685 | 241 / 241 | 2519.4 / 2852.9 | 1606.4 / 1612.3 |
| Contextual bandit | 884 / 894 | 342 / 346 | 847.6 / 951.6 | 522.4 / 521.7 |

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

On one vCPU with `concurrent`, V2 finished both workers in 301 ticks and MLFQ took
310. The I/O worker waited four and five ticks after its first two
wakeups under MLFQ. Both wakeups aligned with preemptions under V2.
On two vCPUs both finished in 301 ticks in the representative trial. Try the [same five schedulers](kernel/sched.c) from Tasks or with
`sched rr`, `sched mlfq`, `sched v1`, `sched v2` and `sched bandit`.

### Reproduce the ARM64 results

The published runs used **Linux x86-64, QEMU 8.2.2 TCG, one or two Cortex-A72
vCPUs, Clang/LLD 18 and a 10 ms timer tick**. Each trial boots Summit
without the GUI, runs to the last process exit and dumps the trace.
QEMU's instruction-count clock advances one virtual nanosecond per
instruction. This mode serializes vCPUs on the host, so the 240 boots
measure scheduling behavior without estimating hardware speedup. These are emulated PMU cycles. HVF on a Mac uses a different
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
