# Original RISC-V results

This directory preserves the [original paper](main.pdf), TeX and figures
for the UART kernel. The [current study](../main.pdf) uses ARM64 Summit.

The historical table combined the Phase 7 V2 classifier with Phase 6
comparisons. Entries count trace records, including scheduler bookkeeping,
over fixed capture windows. It reported fewer V2 records than MLFQ on all
eight workloads. Both reached the long-burst threshold after three bursts
on flipper. The old paper used RISC-V `rdcycle` to measure pick cost.

| Workload | RR | MLFQ | V1 | V2 | Bandit |
| --- | ---: | ---: | ---: | ---: | ---: |
| cpu_bound | 73 | 18 | 29 | 9 | 25 |
| io_bound | 93 | 99 | 93 | 93 | 93 |
| mixed | 33 | 39 | 33 | 33 | 33 |
| bursty | 33 | 36 | 33 | 33 | 33 |
| forker | 25 | 36 | 28 | 28 | 39 |
| concurrent | 124 | 112 | 122 | 102 | 118 |
| flipper | 59 | 53 | 57 | 41 | 55 |
| wolf | 331 | 323 | 329 | 311 | 325 |

Use `make riscv`, `make qemu-riscv` or `make test-riscv` with the Homebrew
`riscv64-elf-gcc`, `riscv64-elf-binutils` and `qemu` packages. On Ubuntu,
install `gcc-riscv64-unknown-elf` and `qemu-system-misc` and pass
`CROSS=riscv64-unknown-elf` to Make. Ctrl-A then X quits the UART session.

For legacy logs use `bash tools/run_experiments.sh 6`,
`python3 tools/compare_policies.py --phase 6`,
`python3 tools/adaptation.py --riscv` and `python3 tools/phase6_graphs.py`.
A phase selects a protocol and destination. To reproduce an older policy
revision, also check out that revision. The ARM64 study changes the ISA,
compiler, timing model, workload launch and measurement window together.
A difference between tables cannot be attributed solely to the ISA.
