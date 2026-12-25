#!/usr/bin/env python3
"""Create build/test-disk.img: 8 MB raw ATA disk, signature at sector 1."""
import os
SIG = b"QODORA-DISK-SIGNATURE-v2 sector-1 read OK by ATA PIO driver"
os.makedirs("build", exist_ok=True)
img = bytearray(8 * 1024 * 1024)
img[512:512 + len(SIG)] = SIG
with open("build/test-disk.img", "wb") as f:
    f.write(img)
print("created build/test-disk.img (8 MB, signature at sector 1)")
