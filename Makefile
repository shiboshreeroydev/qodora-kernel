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

disk:
	python3 tools/make-test-disk.py

run: all disk
	qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M -drive file=build/test-disk.img,format=raw,if=ide,index=0

run-serial: all disk
	qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M -drive file=build/test-disk.img,format=raw,if=ide,index=0 -serial stdio -display none -monitor none

clean:
	rm -rf build

.PHONY: all run run-serial disk clean
