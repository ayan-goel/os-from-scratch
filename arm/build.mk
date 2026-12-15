# Keep ELF tools independent of Apple's Mach-O compiler and linker.
ifeq ($(shell uname -s),Darwin)
LLVM := $(shell brew --prefix llvm)/bin/
LLD := $(shell brew --prefix lld)/bin/
endif
ACC := $(LLVM)clang --target=aarch64-none-elf -mgeneral-regs-only -ffreestanding \
       -fno-stack-protector -O2 -g -Wall -Wextra -Werror -MMD -MP -Ikernel -Iarm
ALD := $(LLD)ld.lld
ARM_SRC := $(wildcard arm/*.c) kernel/fs.c kernel/sched.c kernel/shell.c \
           kernel/trace.c kernel/ring.c kernel/io.c
ARM_OBJ := build/arm/boot.o $(patsubst %.c,build/%.o,$(ARM_SRC)) \
           $(patsubst %,build/user/%_bin.o,$(USER_PROGS))
ARM_QEMU := qemu-system-aarch64 -machine virt,gic-version=3 -nic none -m 256M -smp 1 \
            -kernel build/os.elf -serial stdio -monitor none
.PHONY: arm headless
arm: build/os.elf
headless: arm
	$(ARM_QEMU) -cpu cortex-a72 -accel tcg -display none

build/os.elf: $(ARM_OBJ) arm/kernel.ld
	$(ALD) -T arm/kernel.ld -o $@ $(ARM_OBJ)
build/%.o: %.c
	@mkdir -p $(@D)
	$(ACC) -c $< -o $@
build/arm/boot.o: arm/boot.S arm/font.raw
	@mkdir -p $(@D)
	$(ACC) -c $< -o $@
build/user/%_bin.o: build/user/%.o build/user/ulib.o arm/user.ld
	$(ALD) -T arm/user.ld --oformat=binary -o build/user/$*.bin $< build/user/ulib.o
	cd build && $(LLVM)llvm-objcopy -I binary -O elf64-littleaarch64 -B aarch64 user/$*.bin user/$*_bin.o
.PRECIOUS: build/user/%.o
-include $(wildcard build/*/*.d)
