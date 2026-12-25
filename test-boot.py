#!/usr/bin/env python3
"""Automated QEMU boot test: drive the serial shell and check responses."""
import subprocess, sys, time, threading

cmds = ["help", "sysinfo", "ls", "cat README.txt", "mem",
        "calc 25 + 17", "write note.txt Hello Qodora", "cat note.txt",
        "tasks", "uptime", "about"]
proc = subprocess.Popen(
    ["qemu-system-i386", "-kernel", "build/qodora-kernel.elf", "-m", "128M",
     "-serial", "stdio", "-display", "none", "-monitor", "none"],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
out = []
def reader():
    while True:
        b = proc.stdout.read(1)
        if not b: break
        out.append(b)
t = threading.Thread(target=reader, daemon=True); t.start()
time.sleep(2)
for c in cmds:
    proc.stdin.write((c + "\n").encode()); proc.stdin.flush()
    time.sleep(0.7)
time.sleep(1)
proc.terminate()
text = b"".join(out).decode(errors="replace")
print(text)
checks = ["Qodora Kernel v1.0.0", "Shiboshree Roy", "qodora>",
          "Qodora Shell commands", "RAM total", "README.txt",
          "Frames: total", "25 + 17 = 42", "Hello Qodora",
          "[task A]", "[task B]", "All tasks finished"]
failed = [c for c in checks if c not in text]
print("BOOT TEST:", "PASS" if not failed else f"FAIL missing {failed}")
sys.exit(1 if failed else 0)
