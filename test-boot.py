#!/usr/bin/env python3
"""Qodora Kernel v3 automated QEMU boot test.

Boot 1: all v1+v2 checks + ELF loader, bad-ELF rejection, ATA sector
        write/read-back, QodoraFS format + persistent file write.
Boot 2: SAME disk image, fresh kernel — the file must survive reboot
        (fsls + fscat), proving real on-disk persistence.
"""
import subprocess, sys, time, threading

# Fresh deterministic disk (signature at sector 1) for every test run.
subprocess.run([sys.executable, "tools/make-test-disk.py"], check=True)


def boot(cmds):
    proc = subprocess.Popen(
        ["qemu-system-i386", "-kernel", "build/qodora-kernel.elf", "-m", "128M",
         "-drive", "file=build/test-disk.img,format=raw,if=ide,index=0",
         "-serial", "stdio", "-display", "none", "-monitor", "none"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT)
    out = []

    def reader():
        while True:
            b = proc.stdout.read(1)
            if not b:
                break
            out.append(b)

    threading.Thread(target=reader, daemon=True).start()
    time.sleep(2)
    for c in cmds:
        proc.stdin.write((c + "\n").encode())
        proc.stdin.flush()
        time.sleep(0.7)
    time.sleep(1)
    proc.terminate()
    proc.wait(timeout=10)
    return b"".join(out).decode(errors="replace")


print("================ BOOT 1 ================")
text1 = boot([
    "help", "sysinfo", "ls", "cat README.txt", "mem",
    "calc 25 + 17", "write note.txt Hello Qodora", "cat note.txt",
    "tasks", "paging", "usermode", "disk", "disksig", "readsec 1",
    # v3: ELF loader + bad ELF + disk write + QodoraFS
    "exec hello", "exec bad",
    "writesec 2 QODORA-WRITE-TEST", "readsec 2",
    "format", "fsinfo",
    "fswrite persist.txt Survives reboot - QodoraFS works",
    "fsls", "fscat persist.txt",
    "uptime", "about", "version",
])
print(text1)

print("================ BOOT 2 (same disk, persistence proof) ================")
text2 = boot(["fsinfo", "fsls", "fscat persist.txt", "exec hello"])
print(text2)

checks1 = [
    # v1 checks
    "Qodora Kernel v3.0.0", "Shiboshree Roy", "qodora>",
    "Qodora Shell commands", "RAM total", "README.txt",
    "Frames: total", "25 + 17 = 42", "Hello Qodora",
    "[task A]", "[task B]", "All tasks finished",
    # v2 checks
    "Paging enabled, identity-mapped", "Paging: ON",
    "ATA disk: QEMU HARDDISK",
    "Hello from ring 3!", "(CPL=3)", "getpid()=1",
    "User program exited, code 7",
    "model:  QEMU HARDDISK", "16384 sectors",
    "QODORA-DISK-SIGNATURE-v2",
    "51 4F 44 4F 52 41",          # hex dump of "QODORA"
    "Timer ticks per task",
    # v3 checks: ELF loader
    "ELF loader ready",
    "exec: loaded hello.elf (ELF32,",
    "Hello from ELF program! Loaded by the Qodora ELF loader.",
    "hello.elf: running at CPL=3, getpid()=1",
    "hello.elf: data+bss OK, exiting with code 42",
    "exec: hello.elf exited, code 42",
    "exec: bad.elf: rejected: bad ELF magic",
    # v3 checks: ATA write + QodoraFS
    "writesec: sector 2 written + cache flushed, read-back verified: "
    "QODORA-WRITE-TEST",
    "51 4F 44 4F 52 41 2D 57",    # hex dump of "QODORA-W"
    "format: QodoraFS created, superblock sector 64",
    "QodoraFS mounted: magic QODORAFS v1",
    "fswrite: persist.txt saved to disk",
    "persist.txt",
    "Survives reboot - QodoraFS works",
]
checks2 = [
    # persistence across reboot: fresh kernel, same disk image
    "Qodora Kernel v3.0.0",
    "[ok] QodoraFS mounted from disk (persistent files ready)",
    "QodoraFS mounted: magic QODORAFS v1",
    "persist.txt",
    "Survives reboot - QodoraFS works",
    "Hello from ELF program!",
    "exec: hello.elf exited, code 42",
]
failed = [c for c in checks1 if c not in text1] + \
         ["BOOT2: " + c for c in checks2 if c not in text2]
total = len(checks1) + len(checks2)
print(f"BOOT TEST: {'PASS' if not failed else 'FAIL'} "
      f"({total - len(failed)}/{total} checks, 2 boots)")
if failed:
    print("missing:", failed)
sys.exit(1 if failed else 0)
