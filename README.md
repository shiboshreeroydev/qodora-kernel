# Qodora Kernel v2.0.0

**A real, bootable, from-scratch x86 operating-system kernel.**
Designed and developed by **Shiboshree Roy** (Qodora Software Solution Service Ltd.)

![Qodora Kernel booting in QEMU](boot.png)

## Honest note first

No new kernel is "more powerful than Linux". Linux is 30+ years of work by
thousands of developers, tens of millions of lines, and drivers for almost
every device on Earth. Qodora Kernel is the real foundation such systems are
built from — and v2.0.0 adds the three subsystems that turn a boot demo into
an operating system core: **paging, ring-3 user mode with syscalls, and a
real ATA disk driver**. It is not a toy printout, and not a Linux
replacement.

## What works (verified by booting in QEMU, 24/24 boot-test checks)

- Multiboot 1 boot into 32-bit protected mode (GRUB / QEMU `-kernel`)
- VGA text console 80x25 with colors, scrolling, hardware cursor
- Serial COM1 console mirrored (input + output)
- GDT with kernel + user (DPL3) segments and a TSS; IDT with CPU exception
  handlers and panic screen
- PIC remapping, PIT timer IRQ at 100 Hz (ticks/uptime, per-task tick counts)
- PS/2 keyboard IRQ with scancode map and Shift support
- Multiboot memory-map parsing, physical 4 KB frame allocator (bitmap)
- **Paging**: page directory + page tables, identity map of installed RAM
  (up to 128 MB), `CR0.PG` enabled, page-fault handler printing the fault
  address (CR2) and decoded error code before panicking. Kernel pages are
  supervisor-only; only the user program's code and stack pages are
  CPL3-accessible.
- **Ring-3 user mode**: TSS kernel stack, `iret` drop to CPL3 with its own
  user stack page, syscall gate `int 0x80` (IDT DPL3). The bundled user
  program proves CPL=3 from its own CS register, prints only through
  syscalls, queries pid/uptime, yields, and exits with a code back to the
  shell.
- **ATA PIO disk driver**: primary-bus master detection with IDENTIFY
  (model, serial, capacity), LBA28 sector reads. Verified against a QEMU
  raw disk image with a known signature string at sector 1.
- `kmalloc`/`kfree` free-list heap (4 MB arena)
- RamFS: create/read/write/delete files, preloaded `README.txt`, `about.txt`
- Cooperative multitasking: real assembly context switch, round-robin tasks
  with per-task timer-tick accounting
- Qodora Shell with line editing

## Syscall interface (`int 0x80`)

ABI: `eax` = number, `ebx`/`ecx`/`edx` = arguments, return value in `eax`.

| Number | Name    | Arguments                | Returns       |
|--------|---------|--------------------------|---------------|
| 1      | write   | ebx=fd, ecx=buf, edx=len | bytes written |
| 2      | exit    | ebx=exit code            | never returns |
| 3      | uptime  | —                        | timer ticks   |
| 4      | yield   | —                        | 0             |
| 5      | getpid  | —                        | 1             |

## Shell commands

```
help  about  sysinfo  mem  ls  cat <file>  write <file> <text>  rm <file>
echo <text>  calc <a> <op> <b>  tasks  paging  usermode  disk
readsec <lba>  disksig  uptime  color <name>  clear  version  reboot  halt
```

Try it: `paging`, then `usermode` (watch the CPL=3 program print through
syscalls and exit with code 7), then `disk`, `disksig` and `readsec 1`
(real ATA sector read with hex dump).

## Build and run

Requirements: `gcc` (with `-m32` support), `make`, `python3`,
`qemu-system-i386`.

```bash
./build.sh              # build build/qodora-kernel.elf
./run-qemu.sh           # graphical window + test disk attached
./run-qemu-serial.sh    # terminal mode over serial (Ctrl-A x exits QEMU)
python3 test-boot.py    # automated boot test (24 checks, incl. disk)
```

The run scripts create `build/test-disk.img` (8 MB raw image, signature
`QODORA-DISK-SIGNATURE-v2 ...` at sector 1, via `tools/make-test-disk.py`)
and attach it as the primary IDE master, so `disk`/`disksig`/`readsec`
work out of the box. To use your own image instead:

```bash
qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M \
  -drive file=your-disk.img,format=raw,if=ide,index=0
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
QEMU/VirtualBox first. Real hardware varies (UEFI-only machines need
CSM/legacy boot for this 32-bit Multiboot path). The ATA driver only
*reads* (IDENTIFY + sector reads, no writes), but always keep your normal
OS boot entry available.

## Architecture

```
src/boot.S               Multiboot header, stack, GDT/IDT/TSS loaders,
                         ISR/IRQ/syscall stubs, context switch,
                         ring-3 entry/exit (GNU as)
src/kernel.c             Freestanding C kernel: VGA, serial, interrupts,
                         paging, ATA PIO driver, syscalls, user program,
                         memory, heap, RamFS, tasks, shell (no libc)
linker.ld                Load at 1 MB, Multiboot header first
Makefile                 gcc -m32 -ffreestanding, one-command build
tools/make-test-disk.py  8 MB raw test disk with sector-1 signature
test-boot.py             Automated QEMU boot + shell verification (24 checks)
```

## Honest limits

- Identity-mapped paging only — no per-process address spaces yet
- One built-in user program; no ELF loader, no `fork`/`exec`
- ATA PIO reads only (LBA28, primary master); no writes, no AHCI/NVMe
- RamFS is volatile; no persistent filesystem yet
- No network, USB, or graphics drivers; 32-bit only

## Roadmap (v3)

Per-process page directories → ELF program loader → preemptive scheduling
→ ATA writes + persistent filesystem (FAT32) → network driver → 64-bit port.

## License

MIT — Shiboshree Roy
