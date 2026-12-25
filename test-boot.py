#!/usr/bin/env python3
"""Qodora Kernel v2 automated QEMU boot test: serial shell + ATA test disk."""
import os, subprocess, sys, time, threading

if not os.path.exists("build/test-disk.img"):
    subprocess.run([sys.executable, "tools/make-test-disk.py"], check=True)

cmds = ["help", "sysinfo", "ls", "cat README.txt", "mem",
        "calc 25 + 17", "write note.txt Hello Qodora", "cat note.txt",
        "tasks", "paging", "usermode", "disk", "disksig", "readsec 1",
        "uptime", "about", "version"]
proc = subprocess.Popen(
    ["qemu-system-i386", "-kernel", "build/qodora-kernel.elf", "-m", "128M",
     "-drive", "file=build/test-disk.img,format=raw,if=ide,index=0",
     "-serial", "stdio", "-display", "none", "-monitor", "none"],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
out = []
def reader():
    while True:
        b = proc.stdout.read(1)
        if not b: break
        out.append(b)
threading.Thread(target=reader, daemon=True).start()
time.sleep(2)
for c in cmds:
    proc.stdin.write((c + "\n").encode()); proc.stdin.flush()
    time.sleep(0.7)
time.sleep(1)
proc.terminate()
text = b"".join(out).decode(errors="replace")
print(text)
checks = [
    # v1 checks
    "Qodora Kernel v2.0.0", "Shiboshree Roy", "qodora>",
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
]
failed = [c for c in checks if c not in text]
print(f"BOOT TEST: {'PASS' if not failed else 'FAIL'} "
      f"({len(checks)-len(failed)}/{len(checks)} checks)")
if failed:
    print("missing:", failed)
sys.exit(1 if failed else 0)
