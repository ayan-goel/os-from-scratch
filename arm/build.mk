CPUS ?= 2
# Keep ELF tools independent of Apple's Mach-O compiler and linker.
HOST_OS := $(shell uname -s)
HOST_CPU := $(shell uname -m)
ifeq ($(HOST_OS),Darwin)
ifndef BREW_PREFIX
BREW_PREFIX := $(shell brew --prefix)
endif
LLVM = $(BREW_PREFIX)/opt/llvm/bin/
LLD = $(BREW_PREFIX)/opt/lld/bin/
endif
ACC = $(LLVM)clang --target=aarch64-none-elf -mgeneral-regs-only -ffreestanding \
       -fno-stack-protector -O2 -g -Wall -Wextra -Werror -MMD -MP -Ikernel -Iarm
ALD = $(LLD)ld.lld
ARM_SRC := $(wildcard arm/*.c) kernel/sched.c kernel/shell.c \
           kernel/trace.c kernel/ring.c kernel/io.c
ARM_OBJ := build/arm/boot.o $(patsubst %.c,build/%.o,$(ARM_SRC))
ARM_QEMU := qemu-system-aarch64 -machine virt,gic-version=3 -netdev user,id=eth -device virtio-net-device,netdev=eth -m 256M -smp $(CPUS) \
            -kernel build/os.elf -serial stdio -monitor none -global virtio-mmio.force-legacy=false \
  -drive file=build/system.img,format=raw,readonly=on,if=none,id=system -device virtio-blk-device,drive=system
.PHONY: arm headless run test demo
ifeq ($(HOST_OS)-$(HOST_CPU),Darwin-arm64)
ACCEL ?= hvf
else
ACCEL ?= tcg
endif
ifeq ($(HOST_OS),Darwin)
DISPLAY_BACKEND ?= cocoa
else
DISPLAY_BACKEND ?= sdl
endif
VCPU = $(if $(filter hvf,$(ACCEL)),host,cortex-a72)
DESKTOP_DEVICES := -device ramfb \
        -device virtio-keyboard-device -device virtio-tablet-device \
        -drive file=summit-data.img,format=raw,if=none,id=notes -device virtio-blk-device,drive=notes

# Exclusive creation protects the disk if two launchers race on first boot.
summit-data.img:
	python3 tools/mkfs.py $@ --import-v1 summit.img

run: arm summit-data.img game-volume
	$(ARM_QEMU) -name "ARM64 Operating System" -accel $(ACCEL) -cpu $(VCPU) \
	    -display $(DISPLAY_BACKEND) $(DESKTOP_DEVICES) $(GAME_DISK)
test: arm free-volume
	python3 tests/wad.py
	python3 tests/game.py
	python3 tests/image.py
	python3 tests/loader.py
	python3 tests/programs.py
	python3 tests/memory.py
	python3 tests/smp.py
	python3 tests/network.py
	python3 tests/boot.py
	python3 tests/bench.py
	python3 tests/desktop.py
	python3 tests/disk.py
	python3 tests/format_disk.py
	python3 tests/notes.py
	python3 tests/tasks.py
	python3 tests/snake.py
	python3 tests/walkthrough.py
	python3 tests/isolation.py
demo: arm free-volume
	python3 tests/demo.py

arm: build/os.elf build/system.img
headless: arm
	$(ARM_QEMU) -cpu cortex-a72 -accel tcg -display none

build/os.elf: $(ARM_OBJ) arm/kernel.ld arm/build.mk
	$(ALD) -T arm/kernel.ld -o $@ $(ARM_OBJ)
build/arm/boot.o: arm/boot.S arm/font.raw arm/relief.raw
	@mkdir -p $(@D)
	$(filter-out -mgeneral-regs-only,$(ACC)) -c $< -o $@
.SECONDARY: $(patsubst %,build/user/%.o,$(USER_PROGS) ulib)
-include $(wildcard build/*/*.d)

CLIENTS := terminal editor files tasks snake
TOOLS := c4 wget dns ping net libtest cksum fstest fs
PROGRAMS := $(USER_PROGS) zero protect wadtest cowtest abitest fdtest pipetest maptest $(CLIENTS) $(TOOLS) doom
build/bin/%.elf: build/user/%.o build/user/ulib.o arm/program.ld
	@mkdir -p $(@D)
	$(ALD) -s -z max-page-size=4096 -T arm/program.ld -o $@ $< build/user/ulib.o

build/system.img: tools/mksystem.py arm/build.mk $(patsubst %,build/bin/%.elf,$(PROGRAMS))
	python3 tools/mksystem.py $@ $(filter %.elf,$^)

GUI_LIB := build/apps/client.o build/apps/raster.o build/apps/widget.o build/apps/font.o build/arm/runtime.o
$(patsubst %,build/bin/%.elf,$(CLIENTS)): build/bin/%.elf: build/apps/%.o $(GUI_LIB) arm/program.ld
	@mkdir -p $(@D)
	$(ALD) -s -z max-page-size=4096 -T arm/program.ld -o $@ $(filter %.o,$^)
build/apps/%.o: apps/%.c
	@mkdir -p $(@D)
	$(ACC) -DCLIENT -Ilibc/include -c $< -o $@
build/apps/raster.o build/apps/widget.o: build/apps/%.o: arm/%.c
	@mkdir -p $(@D)
	$(ACC) -DCLIENT -Ilibc/include -c $< -o $@
build/apps/font.o: apps/font.S arm/font.raw
	@mkdir -p $(@D)
	$(ACC) -c $< -o $@

build/libc/%.o: libc/%.c
	@mkdir -p $(@D)
	$(ACC) -Ilibc/include -fwrapv -c $< -o $@
$(patsubst %,build/bin/%.elf,$(TOOLS)): build/bin/%.elf: build/libc/%.o build/libc/libc.o build/arm/runtime.o arm/program.ld
	@mkdir -p $(@D)
	$(ALD) -s -z max-page-size=4096 -T arm/program.ld -o $@ $(filter %.o,$^)

# Keep the upstream size_t/ssize_t loop comparison intact.
build/libc/cksum.o: third_party/sbase/cksum.c
	@mkdir -p $(@D)
	$(ACC) -Ilibc/include -Wno-sign-compare -c $< -o $@
build/bin/dns.elf build/bin/ping.elf build/bin/wget.elf: build/libc/inet.o

# c4 intentionally uses assignments in conditions and signed pointer words.
build/libc/c4.o: third_party/c4/c4.c
	@mkdir -p $(@D)
	$(ACC) -Ilibc/include -fwrapv -Wno-parentheses -Wno-sign-compare -c $< -o $@

# Keep this generic rule last. macOS ships GNU Make 3.81, which takes the first
# matching pattern instead of the most specific one, so an earlier position
# would drop the libc include path from the app and libc rules above.
# These arithmetic workloads intentionally wrap their signed accumulators.
build/%.o: %.c
	@mkdir -p $(@D)
	$(ACC) $(if $(filter user/%,$<),-fwrapv) -c $< -o $@
