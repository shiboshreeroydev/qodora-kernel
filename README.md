# Qodora Kernel v3.0.0

**A real, bootable, from-scratch x86 operating-system kernel.**
Designed and developed by **Shiboshree Roy** (Qodora Software Solution Service Ltd.)

![Qodora Kernel booting in QEMU](boot.png)

## Honest note first

No new kernel is "more powerful than Linux". Linux is 30+ years of work by
thousands of developers, tens of millions of lines, and drivers for almost
every device on Earth. Qodora Kernel is the real foundation such systems are
built from. v2.0.0 added paging, ring-3 user mode with syscalls, and an ATA
disk driver; **v3.0.0 adds an ELF program loader, ATA disk writes, and
QodoraFS — a persistent on-disk filesystem whose files survive reboot**
(proven by an automated two-boot test). It is not a toy printout, and not a
Linux replacement.

## What works (verified by booting in QEMU, 45/45 checks over 2 boots)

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
  supervisor-only; only user program and stack pages are CPL3-accessible.
- **Ring-3 user mode**: TSS kernel stack, `iret` drop to CPL3 with its own
  user stack page, syscall gate `int 0x80` (IDT DPL3).
- **ELF32 loader** (new in v3): parses the ELF header and program headers,
  validates magic/class/machine/type and every `PT_LOAD` segment (bounds,
  user-area addresses), copies segments into CPL3-accessible pages, zeroes
  BSS, and enters ring 3 at the ELF entry point. A corrupted ELF is
  rejected with a clear error — no crash (`exec bad`). The shipped user
  program `user/hello.c` is a real freestanding ELF executable
  (`build/hello.elf`, embedded into the kernel image at build time); it
  prints through syscalls only, proves CPL=3, writes its `.data`/`.bss`,
  and exits with code 42 (`exec hello`).
- **ATA PIO disk driver**: primary-bus master IDENTIFY (model, serial,
  capacity), LBA28 sector **reads and writes** with CACHE FLUSH
  (`writesec` verifies by read-back).
- **QodoraFS persistent filesystem** (new in v3): superblock + directory +
  contiguous file data on the ATA disk (layout below). Files written with
  `fswrite` are still there after reboot — the automated test boots QEMU
  twice against the same disk image and reads the file back in boot 2.
- `kmalloc`/`kfree` free-list heap (4 MB arena)
- RamFS: volatile in-memory files, preloaded `README.txt`, `about.txt`
- Cooperative multitasking: real assembly context switch, round-robin tasks
  with per-task timer-tick accounting
- Qodora Shell with line editing

## QodoraFS on-disk layout

512-byte sectors, LBA28 addressing on the primary ATA master:

| Sectors   | Contents                                                        |
|-----------|-----------------------------------------------------------------|
| 0–63      | Reserved (boot/signature area, never touched by QodoraFS)       |
| 64        | Superblock: magic `QODORAFS`, version 1, geometry               |
| 65–68     | Directory: 32 entries × 64 bytes (name, size, start sector, sector count, used flag) |
| 128–end   | File data, contiguous allocation (bump allocator)               |

Rules: max 32 files, max 64 KB per file, flat namespace (no
subdirectories). `format` creates the filesystem (erases previous QodoraFS
files). Deleted or outgrown space is reclaimed on the next `format`. There
is no journaling, permissions, or timestamps — simple and honest.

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
readsec <lba>  disksig  writesec <lba> <text>
exec hello  exec bad
format  fsinfo  fsls  fswrite <file> <text>  fscat <file>  fsrm <file>
uptime  color <name>  clear  version  reboot  halt
```

Try the persistence proof by hand:

```
format
fswrite note.txt Hello from before the reboot
reboot            (or restart QEMU with the same disk image)
fsls
fscat note.txt    -> Hello from before the reboot
```

## Build and run

Requirements: `gcc` (with `-m32` support), `make`, `python3`,
`qemu-system-i386`.

```bash
./build.sh              # build user/hello.elf + build/qodora-kernel.elf
./run-qemu.sh           # graphical window + test disk attached
./run-qemu-serial.sh    # terminal mode over serial (Ctrl-A x exits QEMU)
python3 test-boot.py    # automated test: 45 checks over TWO boots
```

The run scripts create `build/test-disk.img` (8 MB raw image, signature at
sector 1, via `tools/make-test-disk.py`) only if it does not exist, and
attach it as the primary IDE master — so QodoraFS files persist between
runs. Delete the image (or run `format`) to start clean. Your own image:

```bash
qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M \
  -drive file=your-disk.img,format=raw,if=ide,index=0
```

**Warning:** `format`, `fswrite`, and `writesec` really write to the
attached disk. Only attach disk images you are willing to overwrite.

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
CSM/legacy boot for this 32-bit Multiboot path). QodoraFS writes go to the
primary ATA master disk — on real hardware that could be a real drive, so
do not run `format`/`writesec` unless you mean it. Always keep your normal
OS boot entry available.

## Architecture

```
src/boot.S               Multiboot header, stack, GDT/IDT/TSS loaders,
                         ISR/IRQ/syscall stubs, context switch,
                         ring-3 entry/exit (GNU as)
src/kernel.c             Freestanding C kernel: VGA, serial, interrupts,
                         paging, ELF loader, ATA PIO read/write, QodoraFS,
                         syscalls, memory, heap, RamFS, tasks, shell (no libc)
user/hello.c             Freestanding ring-3 ELF user program (syscalls only)
user/user.ld             User program link script (loads at 32 MB)
linker.ld                Kernel load at 1 MB, Multiboot header first
Makefile                 Builds hello.elf, embeds it, builds the kernel
tools/make-test-disk.py  8 MB raw test disk with sector-1 signature
tools/embed-elf.py       Embeds build/hello.elf into the kernel image
test-boot.py             Automated QEMU test: 45 checks, 2 boots, persistence
```

## Honest limits

- Identity-mapped paging only — no per-process address spaces yet
- One embedded ELF program (`exec hello`); no `fork`, no loading programs
  from disk yet, user pages are RWX
- QodoraFS is contiguous and flat: no directories, permissions, timestamps,
  or journaling; deleted space is reclaimed only by `format`
- ATA PIO only (LBA28, primary master); no AHCI/NVMe/SATA
- Cooperative scheduling (no preemption)
- No network, USB, or graphics drivers; 32-bit only

## Roadmap (v4)

Per-process page directories → load ELF programs from QodoraFS →
preemptive scheduling → FAT32 read/write → network driver (RTL8139/e1000) →
64-bit long-mode port.

## License

MIT — Shiboshree Roy
