# Qodora Kernel v1.0.0

**A real, bootable, from-scratch x86 operating-system kernel.**
Designed and developed by **Shiboshree Roy** (Qodora Software Solution Service Ltd.)

![Qodora Kernel booting in QEMU](boot.png)

## Honest note first

No new kernel is "more powerful than Linux". Linux is 30+ years of work by
thousands of developers, tens of millions of lines, and drivers for almost
every device on Earth. Qodora Kernel is the real foundation such systems are
built from: it boots on x86, handles interrupts, keyboard and timer, manages
physical memory and a heap, runs cooperative tasks, and gives you a working
shell with a RAM filesystem. That is the correct base to grow from — not a
toy printout, and not a Linux replacement.

## What works (verified by booting in QEMU)

- Multiboot 1 boot into 32-bit protected mode (GRUB / QEMU `-kernel`)
- VGA text console 80x25 with colors, scrolling, hardware cursor
- Serial COM1 console mirrored (input + output)
- GDT (flat), IDT with CPU exception handlers and panic screen
- PIC remapping, PIT timer IRQ at 100 Hz (ticks/uptime)
- PS/2 keyboard IRQ with scancode map and Shift support
- Multiboot memory-map parsing, physical 4 KB frame allocator (bitmap)
- `kmalloc`/`kfree` free-list heap (4 MB arena)
- RamFS: create/read/write/delete files, preloaded `README.txt`, `about.txt`
- Cooperative multitasking: real assembly context switch, round-robin tasks
- Qodora Shell with line editing

## Shell commands

```
help  about  sysinfo  mem  ls  cat <file>  write <file> <text>  rm <file>
echo <text>  calc <a> <op> <b>  tasks  uptime  color <name>  clear
version  reboot  halt
```

## Build and run

Requirements: `gcc` (with `-m32` support), `make`, `qemu-system-i386`.

```bash
./build.sh              # build build/qodora-kernel.elf
./run-qemu.sh           # graphical window, type with your keyboard
./run-qemu-serial.sh    # terminal mode over serial (Ctrl-A x exits QEMU)
python3 test-boot.py    # automated boot test driving the serial shell
```

## Running on real hardware / VirtualBox

The kernel ELF is Multiboot 1 compliant, so GRUB can boot it:

```
menuentry "Qodora Kernel" {
    multiboot /boot/qodora-kernel.elf
    boot
}
```

Put the ELF on a GRUB-bootable USB/ISO and boot from it. **Caution:** test in
QEMU/VirtualBox first. Real hardware varies (UEFI-only machines need CSM/
legacy boot for this 32-bit Multiboot path), and this kernel has no disk,
USB, network or graphics drivers yet — it will not touch your disks, but
always keep your normal OS boot entry available.

## Architecture

```
src/boot.S    Multiboot header, stack, GDT/IDT loaders,
              ISR/IRQ stubs, context switch (GNU as)
src/kernel.c  Freestanding C kernel: VGA, serial, interrupts,
              memory, heap, RamFS, tasks, shell (no libc)
linker.ld     Load at 1 MB, Multiboot header first
Makefile      gcc -m32 -ffreestanding, one-command build
test-boot.py  Automated QEMU boot + shell verification
```

## Roadmap

Paging + virtual memory → ring-3 user mode + syscalls → ATA/AHCI disk driver
→ persistent filesystem → ELF program loader → network driver → 64-bit port.

## License

MIT — Shiboshree Roy
