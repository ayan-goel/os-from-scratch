# Both architectures embed the same workload sources.
.DEFAULT_GOAL := all
USER_PROGS := init hello cpu_bound io_bound spin mixed bursty forker flipper wolf

.PHONY: all qemu disasm benchmark report paper clean
all: arm
qemu: run
disasm: arm
	$(LLVM)llvm-objdump -d build/os.elf | less

benchmark:
	bash tools/run_experiments.sh
	python3 tools/compare_policies.py
	python3 tools/adaptation.py
	python3 tools/arm_report.py

report:
	python3 tools/arm_report.py --archived

paper:
	cd writeup && pdflatex -halt-on-error main.tex && pdflatex -halt-on-error main.tex

# summit.img belongs to the user and lives outside build/.
clean: clean-riscv
	rm -rf build

include arm/build.mk
include kernel/riscv.mk
include game/build.mk

.PHONY: web
web: arm free-volume
	python3 web/package.py
