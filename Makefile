CC      = gcc
CFLAGS  = -m32 -std=gnu11 -O2 -Wall -Wextra -ffreestanding -fno-stack-protector \
          -fno-pie -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone -nostdlib -nostartfiles
LDFLAGS = -m32 -no-pie -nostdlib -Wl,--build-id=none,-n -T linker.ld
UCFLAGS = -m32 -std=gnu11 -O2 -Wall -Wextra -ffreestanding -fno-stack-protector \
          -fno-pie -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -nostdlib -nostartfiles -static
ULDFLAGS = -m32 -no-pie -nostdlib -static -Wl,--build-id=none -T user/user.ld

all: build/qodora-kernel.elf

build/hello.elf: user/hello.c user/user.ld
	mkdir -p build
	$(CC) $(UCFLAGS) -c user/hello.c -o build/hello.o
	$(CC) $(ULDFLAGS) build/hello.o -o $@
	@echo "Built $@ (ring-3 ELF user program)"

build/hello_elf.h: build/hello.elf tools/embed-elf.py
	python3 tools/embed-elf.py

build/qodora-kernel.elf: src/boot.S src/kernel.c linker.ld build/hello_elf.h
	mkdir -p build
	$(CC) $(CFLAGS) -c src/boot.S -o build/boot.o
	$(CC) $(CFLAGS) -Ibuild -c src/kernel.c -o build/kernel.o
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
