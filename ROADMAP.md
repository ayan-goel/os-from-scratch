# Summit on ARM64

The first five minutes should tell the story. Boot from a checkout with
`make run`, open a window, save a note, run a workload, switch policies
while it runs, and read the note again after quitting QEMU. The guest owns
the pixels, input, processes and disk. macOS supplies a virtual machine.

ARM64 is the primary kernel, default build and scheduler research target.
Keep RISC-V as a legacy reference for [the original results](writeup/legacy/README.md).
Share the policy implementations, trace format, shell commands and workload
sources so the two targets cannot quietly acquire different algorithms.
Build ARM objects separately. Target one vCPU and QEMU's fixed virt board
first. This avoids SMP synchronization and Apple-specific hardware drivers.
Each phase below depends on a passing check from the previous phase.

## 1. Boot and schedule on AArch64

1. Add a freestanding Clang/LLD build, linker scripts and an assembly entry.
   Start at EL1, initialize the stack and BSS, install aligned exception
   vectors and bring up PL011 diagnostics before enabling translation.
2. Identity-map RAM and device registers with distinct memory attributes.
   Give each process private text and stack mappings with EL0 permissions.
   Validate user pointers and exercise the return path through SVC and IRQ.
3. Configure GICv3 and the architectural timer. Charge preemption, wake
   sleepers and feed the existing 64-slot table and policy hooks. Use the
   generic counter for elapsed time because PMU cycles vary across hosts.
4. Cross-build the embedded programs. Exercise fork, exec, wait, write,
   getpid, yield, sleep and exit. Share shell dispatch with the serial port.

Gate — boot headless under TCG, observe EL0 output, timer preemption and
child reaping, switch through rr/mlfq/v1/v2/bandit, and verify a real trace.
Rebuild the RISC-V reference separately.

## 2. Draw pixels and receive input

1. Configure a 32-bit RAM framebuffer through QEMU fw_cfg. This keeps
   scanout independent of a GPU command processor. Add clipping, fills,
   text and a readable bitmap font with its license.
2. Discover modern virtio MMIO devices and negotiate split queues. Keep
   DMA buffers alive through completion. Decode keyboard modifiers,
   absolute tablet coordinates and button transitions.
3. Keep serial diagnostics available with the display disabled.

Gate — capture a monitor screendump, inspect glyphs and colors, inject
keys and tablet events through QMP and check the guest's response.

## 3. Make a desktop

1. Draw an original wallpaper, taskbar, clock and cursor. Cache static
   pixels and composite in a back buffer to avoid exposing partial frames.
2. Track window bounds, stacking, focus, drag capture and close/reopen.
   Constrain movement so a title bar always stays reachable.
3. Share text, buttons and hit testing across applications. Route typing
   to the focused window and keep desktop service independent of workloads.

Gate — inspect a desktop capture. Click through overlapping windows, drag
a title bar, close and reopen a window, and verify the pixels change.

## 4. Persist documents

1. Add synchronous virtio-blk requests over the same queue transport.
   Use a separate raw disk outside cleanable build output.
2. Implement a bounded flat text store with validated names, sizes and
   metadata. Initialize blank media only. Keep embedded binaries read-only
   and fail visibly on unsupported or damaged media.
3. Expose saved files to the shell and desktop through the same lookup path.

Gate — write and read on a disposable disk, quit the VM, boot a second
VM against that image and compare contents. Check invalid input and ensure
a clean build preserves the user's disk.

## 5. Give the windows useful work

1. Add small freestanding string, memory and formatting routines. Keep
   desktop applications in a trusted event loop for now. User workloads
   still execute at EL0. A public GUI syscall ABI can wait until the
   toolkit stabilizes.
2. Connect Terminal to the original shell and stdout. Support listing,
   reading, launching and stopping processes plus live scheduler controls.
3. Let Files open documents in Editor. Support naming, editing and saving,
   and report capacity or disk errors without losing unsaved edits.
4. Render live task accounting and policy controls from kernel state.
   Implement keyboard-controlled Snake with collision and restart.

Gate — drive the apps with QMP, check the saved note after reboot, and
inspect screenshots with several windows open. Exercise a policy switch
with runnable work and confirm the game responds to input.

## 6. Ship a reproducible demo

1. Select HVF, host CPU and Cocoa on Apple Silicon, TCG on Linux. Include
   a Finder-friendly launcher and document Homebrew dependencies, input,
   disk location, recovery and the limits of the guest.
2. Lead the README with an actual guest screenshot and a short hands-on
   demo. Keep the research, experiment commands and paper in a deep dive.
3. Automate headless checks with deadlines, temporary images and teardown.
   Run clean builds and the full suite before pushing the branch for draft
   review. Leave main untouched.

Gate — repeat the demo under TCG from clean build products, inspect the
release captures, and verify the macOS command line. Actual HVF/Cocoa
execution requires an Apple Silicon host and is a separate validation step.

## 7. Benchmark the ARM64 kernel

1. Run each of five policies on eight workloads with a fresh boot per
   sample. Start both concurrent workers in one tick. Stop at the last
   reap so host timing and post-run idle scans stay out of the sample.
2. Capture PMCCNTR around each picker call under Linux QEMU TCG. Separate
   successful picks from all calls. Retain the original trace-count and
   flipper adaptation metrics alongside dispatches and preemptions.
3. Repeat the 40-cell matrix three times. Archive serial logs and reject
   truncated traces, mismatched process lifetimes or inconsistent counts.
4. Generate the tables and figures from those logs and build the
   [ARM64 paper](writeup/main.pdf). Keep measured results specific to
   TCG. A Mac HVF run would be a separate experiment.

Gate — `make benchmark` captures and analyzes 120 boots. `make report`
replays the [published evidence](benchmarks/arm64/README.md).
`make test` checks the archive and a fresh ARM64 PMU run.

# Summit II • A process-based ARM64 system

The desktop above is the starting point. The next release should boot from
a checkout, execute disk programs, survive application failures and run
concurrent work across cores. The sequence below is the implementation
order. Finish each slice, run its check against the real guest and commit
the verified change before starting the next. Use temporary disks in tests.
Keep the 32 KiB Summit I image intact when changing formats.

## 8. Disk programs and EL0 applications

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 8.1 | Cross-link static AArch64 ELF executables. Build an indexed, read-only virtio system image separate from writable files so upgrades leave user data alone. | Inspect ELF headers and segment permissions. Verify the image index, offsets, lengths and byte-for-byte extraction of every program. |
| 8.2 | Discover the program disk and read ELF64 headers and loadable segments. Reject bad machines, bounds, entry points and writable executable segments before replacing the current process. | Boot a valid hello program, then reject damaged and missing binaries without losing the shell. Check zero-filled storage. |
| 8.3 | Route workload launch, fork and exec through the disk loader. Remove ARM binary embedding. | Inspect kernel symbols, run init to completion, check three reaps and concurrent scheduling. Boot the legacy target separately. |
| 8.4 | Introduce the smallest event and drawing interface needed for EL0 windows. Move Terminal and the shell front end into an executable. | Enter commands with QMP, check process identity, stdout, keyboard focus and the captured pixels. |
| 8.5 | Move Editor and Files to separate executables with private working state. | Type, save, restart the VM and open the same bytes from Files. Check distinct application PIDs. |
| 8.6 | Move Tasks and Snake to executables. Pass snapshots through the ABI and use a monotonic clock for animation. | Switch all five policies under load and check the process list. Play, pause and reset Snake and inspect screendumps. |

The minimal event interface in this phase bootstraps the apps. Phase 14
owns the final server protocol, failure recovery and isolation tests.

## 9. Application ABI and libc

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 9.1 | Define a shared SVC number table, register convention, bounded copy-in/out and errors. Expose exit, getpid, fork, exec, wait, kill, sleep and time. | A guest test checks bad pointers, unknown calls, fork return values, exit status, kill and advancing time. |
| 9.2 | Build per-process descriptor tables, shared open descriptions, open, close, read, write, stat, seek and directory operations. | Exercise invalid descriptors, EOF, offsets and independent opens. Test namespace calls against the directory backend in 10. |
| 9.3 | Implement bounded pipes, dup2, fork inheritance, backpressure and EOF on last writer close. | Pass more than a pipe buffer through a child, compare bytes, close endpoints and reap without a stall. |
| 9.4 | Add anonymous mappings, unmap and heap break management. Start with eager backing before the VM work in 11. | Write across page boundaries, release and reuse pages, reject overlap or invalid sizes. |
| 9.5 | Supply startup arguments, strings, allocation, formatted output and buffered file routines. | User-space self-tests cover format conversions, allocation reuse, file round trips and argv. |
| 9.6 | Port a genuine third-party C program. Preserve its upstream version and license. Choose a small portable tool first so the port tests the ABI independently of graphics. | Run it in EL0 against known input and compare output to an independent reference. Assess larger ports against the working interfaces. |

## 10. Hierarchical storage

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 10.1 | Define a versioned writable volume, allocation limits, metadata, recovery and host mkfs or fsck. | Format a disposable image, check its invariants, corrupt a copy and verify rejection or recovery. Confirm launch cannot truncate old media. |
| 10.2 | Resolve absolute and relative paths, directories, names, modes and sizes. Support create, mkdir, stat, readdir, rename and unlink. | Exercise nested paths, duplicate creation, traversal, permissions, nonempty directory rejection, full storage and restart persistence. |
| 10.3 | Connect shell commands and the Files and Editor interfaces to the same namespace. | Use shell and pointer input interchangeably to create, browse, edit, rename and remove files. Verify state after reboot. |

## 11. Memory and fault handling

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 11.1 | Account for physical RAM, reserve kernel and DMA memory, reference count pages and provide a reusable kernel heap. | Boot-time allocation, alignment, free, exhaustion and reuse tests check for leaks and overlap. |
| 11.2 | Install independent address spaces and enforce read-only text, execute-never data and user/kernel separation. | Two processes write the same VA without interference. Bad execution or a text write kills only the offending process. |
| 11.3 | Resolve first touches on lazy heap and anonymous pages. Handle unmap and invalid addresses in the fault path. | Verify zero-fill, allocation on first use, reclamation and a controlled fault after unmap. |
| 11.4 | Share fork pages read-only until a write. Split shared pages on user faults and kernel copy-out, then reclaim on exit. | Compare parent and child values, check copy counters and repeat fork/wait until free memory returns to baseline. |

## 12. Network

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 12.1 | Discover virtio-net, negotiate MAC and queues, use QEMU user networking with a static private address. | Exchange real ARP frames with the virtual gateway and verify the resolved address. |
| 12.2 | Implement IPv4 checksums, length validation, ICMP echo and a user ping command. | Match a gateway reply by identifier and sequence and reject malformed packets or time out. |
| 12.3 | Add UDP and a bounded DNS A-record resolver. | Query the QEMU resolver, verify a matching response and distinguish unknown names from success. |
| 12.4 | Add TCP connection state, sequence and acknowledgment tracking, bounded retry and close. Build a user HTTP client. | Fetch a unique page served by a temporary host fixture over the virtual NIC, compare its body and test a failed connection. |

## 13. Multicore execution and research

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 13.1 | Boot secondary CPUs through PSCI with private stacks, exception state, GIC redistributors and timers. | Boot one and multiple cores, verify unique CPU IDs and timer progress on each. |
| 13.2 | Protect shared kernel and device state. Give each CPU a run queue, assign work to idle cores and prevent double dispatch. | Stress independent CPU workers, fork/wait and shared resources. Check overlapping user execution and per-core counts with every policy. |
| 13.3 | Extend trace and PMU accounting to distinguish CPUs and simultaneous bursts. | Validate trace lifetimes, no overlapping owners for a PID and consistency of per-core and global totals. |
| 13.4 | Run five policies by eight workloads on one and multiple cores. Separate emulated measurements from hardware performance. | Retain raw serial evidence, validate every sample, regenerate tables, figures, README and paper, and inspect the rendered PDF. |

## 14. Window server isolation and release

| Slice | Implementation | Correctness gate |
| --- | --- | --- |
| 14.1 | Enforce window ownership, bounded event queues, clipping, redraw and close/restart semantics across IPC. | Test overlapping windows, drag capture, focus, unauthorized access and repeated close/reopen. |
| 14.2 | Release resources on unexpected app exit and make the launcher able to restart it. | Deliberately fault a real GUI client. Check that another client can edit and save, then reopen the failed app with a new PID. |
| 14.3 | Record a fresh QMP demo, inspect screenshots, document limits and update the existing draft. | Clean builds, all guest and host tests, legacy boot, benchmark replay and disk preservation must pass before pushing. Leave main unchanged. |

Apple Silicon HVF and Cocoa require a separate Mac run. Document any
unverified host path and distinguish completed ports from future targets.

## Extra port after the SMP study

Bring up a small C compiler in EL0 in addition to sbase cksum. Use a
standalone, licensed implementation that can run entirely against the
guest libc. Test compilation from a saved source file, verify a computed
answer, and check diagnostics for invalid source. Keep compiler bytecode
distinct from AArch64 ELF executables in the documentation.

## Verification record

- `tests/image.py`, `tests/loader.py` and `tests/boot.py` check disk binaries,
  invalid executables and scheduling. `tests/programs.py` runs the process,
  descriptor, pipe, memory, libc and filesystem tests plus cksum and c4.
- `tests/format_disk.py`, `tests/disk.py` and `tests/notes.py` check migration,
  recovery, directory operations, permissions and reopening after restart.
- `tests/memory.py` exercises protected writes, execute-never pages,
  copy-on-write, frame reuse and continued execution after a user fault.
- `tests/network.py` checks ARP, ping, DNS and a fresh multi-packet HTTP
  response against an independent host checksum.
- `tests/smp.py` boots one, two and four CPUs and exercises all policies.
  `tests/bench.py` checks the two published 120-boot matrices and fresh
  guest samples. See the [multicore results](benchmarks/arm64/smp/matrix.csv).
- `tests/desktop.py`, `tests/tasks.py`, `tests/snake.py` and
  `tests/isolation.py` cover window behavior, process controls, game input,
  crash isolation and relaunch. `make demo` captures the [guest GIF](docs/summit.gif).
- The release checks use Linux TCG. The Linux launcher uses SDL after
  the GTK backend stalled during a graphical boot on the test host.
  Apple Silicon HVF and Cocoa remain a separate host check.

## 15. Freedoom in a user process

1. Pin the open-source DoomGeneric engine and the official Freedoom Phase 1
   release. Verify hashes, keep notices and validate the WAD directory.
   Check the default and optional local data paths without committing
   private game files.
2. Add a bounded memory extension and WAD reads for the game. Validate
   game mappings and disk bounds from EL0. Recheck the ordinary memory,
   fork and protection tests.
3. Cross-link a separate game ELF, wire keyboard down/up, clock and frame
   submission to the window server, and boot it under QEMU. Inspect the
   title and level captures. Compare frames after input and verify another
   client remains usable after exit.
4. Document installation, controls, provenance and limits. Exercise the
   game from the same launcher and disk layout users receive.

## 16. A browser that boots Summit

1. Pin an AArch64 WebAssembly emulator and build static assets with the
   same user ELFs. Check a real kernel UART boot and system disk discovery.
2. Bridge guest scanout and keyboard/pointer input. Inspect a real browser
   screenshot and use Terminal, Files and Editor through the browser.
   Verify refresh persistence if available.
3. Add a minimal responsive host page with load status, restart, fullscreen
   and controls. Verify a fresh boot and handle unsupported browsers.
4. Package for a static site. Test served assets, document deployment,
   and verify the public URL if the host grants deployment access. Keep
   the follow-up PR in draft.
