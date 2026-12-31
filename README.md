# ARM64 Operating System

[**Boot it in Chrome**](https://ayan-goel.github.io/os-from-scratch/) · [Watch it run on a Mac](https://ayan-goel.github.io/os-from-scratch/mac-demo.mp4) · [Run locally](#build-and-run)

A small ARM64 operating system written in C and assembly. You can write a C program in one window, compile it in another, restart the machine and run the saved program again. Each app runs in its own address space, including the game.

[![Freedoom running on the ARM64 Operating System on an Apple M3 Pro. Click to play the video](web/mac-demo.jpg)](https://ayan-goel.github.io/os-from-scratch/mac-demo.mp4)

The [63-second video](https://ayan-goel.github.io/os-from-scratch/mac-demo.mp4) shows `make run` on an Apple M3 Pro.

The browser runs the ARM64 kernel in QEMU WebAssembly. Use a physical keyboard. Press **Shift+Tab** to return to the browser controls. The demo uses one virtual CPU and saves its disk in this browser. Run locally for networking and up to four CPUs.

## Things to try

### Compile C, then change the answer

Type these two lines in **Terminal**.

```sh
write main.c int main(){return 6*7;}
c4 main.c
```

The result starts with `exit(42)`. Click **Files**, then **main.c**. Change the 7 to an 8 in **Editor** and press **Control-S**. Run `c4 main.c` again for `exit(48)`. The [c4 port](third_party/c4/README.md) compiles a subset of C to bytecode and executes it inside the guest.

![Editing the program](docs/editor.png)

In Files, click a name to open it or select its icon to rename or delete it. You can also manage the same directory tree in Terminal. Try `mkdir work`, `mv main.c work/main.c`, `ls work` and `cksum work/main.c`. The [checksum utility](third_party/sbase/README.md) comes from sbase.

### Play a game

Click **Freedoom** or type `doom` in Terminal. The [DoomGeneric port](game/README.md) starts the first level with art and levels from **Freedoom Phase 1**. Use the arrows to move and turn, A/D to strafe, E to interact, Space to fire and Esc for the menu. Audio and game saves are disabled.

![Freedoom running as a user process in Chrome](docs/browser.png)

**[Snake](docs/snake.png)** uses arrows to turn, Space to pause and R to reset. Switch windows and it pauses automatically.

### See what survives a crash

Leave some unsaved text in Editor. Open Snake and press **Control-K**. This test shortcut attempts a write to kernel memory. The system reports the fault in Terminal and closes Snake. Keep typing in Editor, save your work and reopen Snake. Run `ps` to see the new process ID.

### Watch two cores work

![Two CPU workers in Tasks after switching schedulers](docs/desktop.png)

In a local VM, run `cores`, then `run spin 2`. Open **Tasks** to see both workers accrue CPU ticks. Switch policies while they run, or type `quantum 5` to change the timer interval. Use `ps` and `kill <pid>` to stop each worker. Type `help` for the rest of the shell commands.

### Fetch a web page

In a local VM, try `ping 10.0.2.2` and `dns example.com`. To fetch a page from your own machine, serve a temporary directory in a second **host** terminal.

```sh
cd "$(mktemp -d)"
printf '<h1>Hello from the host</h1>\n' > index.html
python3 -m http.server 8080 --bind 127.0.0.1
```

Back in the **guest**, run `wget http://10.0.2.2:8080/index.html page`, then `cat page`. Stop the host server with Control-C. The client handles one plain HTTP connection at a time and expects a close-delimited 200 response of up to 32 KiB including headers. TLS, redirects and chunked encoding are unsupported.

## How it works

- **Boot and CPUs.** QEMU's `virt` board loads the [kernel entry point](arm/boot.S). The kernel installs exception vectors, enables the MMU, configures the [GICv3 and timer](arm/board.c) and starts secondary CPUs through [PSCI](arm/smp.c). Each CPU has its own stack and run queue. A ticket lock serializes kernel operations while user code can run in parallel.
- **Memory.** A [physical page allocator and kernel heap](arm/memory.c) back [private page tables](arm/space.c). The kernel allocates anonymous pages on first touch, shares forked pages until a write, and protects code and stacks separately. The game has a dedicated heap and a read-only map of its data disk.
- **Programs and system calls.** The [loader](arm/program.c) checks each static ELF on the system disk. [Processes](arm/process.c) run at EL0 and enter EL1 through the [SVC interface](arm/abi.h). A small [libc](libc) supplies startup, allocation and file I/O. Descriptors and pipes support communication across fork and exec.
- **Files.** The [filesystem](arm/store.c) stores parent links, names, sizes, owner permissions and modification times. Each change writes a checksummed revision and flushes the disk. Mount selects the newest intact copy. The writable volume has 64 entries of up to 16,320 bytes. Editor handles ASCII documents up to 2,000 bytes.
- **Drivers and windows.** The [virtio drivers](arm/virtio.c) handle input and disk queues. A [window server](arm/server.c) routes input to the focused app and clips its pixel buffer to the window. The [compositor](arm/desktop.c) draws the [alpine relief](tools/relief.cpp), chrome and cursor into a 1024 × 768 framebuffer. The [web client](web/README.md) displays those pixels and passes input through a guest memory ring.
- **Network.** The [virtio-net driver](arm/net.c) handles Ethernet, ARP and IPv4. User programs implement [ICMP](libc/ping.c), [UDP and DNS](libc/inet.c), and [TCP and HTTP](libc/wget.c). QEMU user networking connects the guest at 10.0.2.15 to its gateway at 10.0.2.2 and DNS proxy at 10.0.2.3.

[Scheduler measurements and raw traces](benchmarks/arm64/) cover all five policies on one and two virtual CPUs.

## Build and run

**Apple Silicon Mac.** Install the Xcode Command Line Tools and [Homebrew](https://brew.sh), then run these commands from the checkout.

```sh
brew install llvm lld qemu python zstd
make run
```

`make run` needs about 2 GB for the Homebrew tools. You can also open [Summit.command](Summit.command) in Finder. The launcher selects HVF and Cocoa. Use `make run ACCEL=tcg` for software emulation. Quit QEMU with Command-Q. Tested on an Apple M3 Pro with macOS 27, QEMU 10.2 and LLVM 23. `make test ACCEL=hvf` runs the guest tests on the Mac's own CPU.

**Ubuntu 24.04.** The Linux launcher uses SDL and TCG.

```sh
sudo apt install make clang llvm lld python3 curl binutils zstd qemu-system-arm qemu-system-gui seabios
make run
```

The first build downloads the pinned engine and runtime. The launcher downloads and checks the official Freedoom archive. For your own compatible data, put `doom1.wad` or `doom.wad` in `game-data/` and restart with `make run`. The public build always uses Freedoom.

The native launcher defaults to two CPUs. Set `CPUS=1` through `CPUS=4` on the make command. Your files live in `summit-data.img`. On first launch the [format tool](tools/mkfs.py) imports recoverable notes from an older `summit.img` without overwriting it. Back up the volume with QEMU closed. `make clean` keeps both data images.

| Command | Result |
| --- | --- |
| `make` | Build the ARM64 kernel and program disk |
| `make test` | Run guest, driver, storage and desktop tests on disposable images |
| `make demo` | Record the guest GIF with FFmpeg |
| `make web` | Build a [self-hosted browser demo](web/README.md) |
| `make pages` | Package the GitHub Pages site in `build/pages/` |
| `make test-riscv` | Boot the legacy RISC-V dashboard |

Tests need Python 3.10+, POSIX `cksum`, QEMU with PNG support and a working DNS resolver. On Ubuntu the legacy check needs `gcc-riscv64-unknown-elf` and `qemu-system-misc`. Run it with `CROSS=riscv64-unknown-elf`.

[Implementation roadmap](ROADMAP.md) · [Game sources and license](game/README.md) · [Font credits](arm/FONT-LICENSE)
