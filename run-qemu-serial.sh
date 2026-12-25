#!/usr/bin/env bash
# Terminal mode: shell over serial (Ctrl-A x to exit QEMU)
set -e
cd "$(dirname "$0")"
[ -f build/qodora-kernel.elf ] || ./build.sh
exec qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M -serial stdio -display none -monitor none
