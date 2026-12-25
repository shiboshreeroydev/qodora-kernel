#!/usr/bin/env bash
# Terminal mode: shell over serial (Ctrl-A x to exit QEMU)
set -e
cd "$(dirname "$0")"
[ -f build/qodora-kernel.elf ] || ./build.sh
[ -f build/test-disk.img ] || python3 tools/make-test-disk.py
exec qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M \
  -drive file=build/test-disk.img,format=raw,if=ide,index=0 \
  -serial stdio -display none -monitor none
