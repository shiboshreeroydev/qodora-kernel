CC      = gcc
CFLAGS  = -m32 -std=gnu11 -O2 -Wall -Wextra -ffreestanding -fno-stack-protector \
          -fno-pie -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone -nostdlib -nostartfiles
LDFLAGS = -m32 -no-pie -nostdlib -Wl,--build-id=none,-n -T linker.ld

all: build/qodora-kernel.elf

build/qodora-kernel.elf: src/boot.S src/kernel.c linker.ld
	mkdir -p build
	$(CC) $(CFLAGS) -c src/boot.S -o build/boot.o
	$(CC) $(CFLAGS) -c src/kernel.c -o build/kernel.o
	$(CC) $(LDFLAGS) build/boot.o build/kernel.o -o $@
	@echo "Built $@"

run: all
	qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M

run-serial: all
	qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M -serial stdio -display none -monitor none

clean:
	rm -rf build

.PHONY: all run run-serial clean
