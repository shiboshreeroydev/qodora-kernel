#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
[ -f build/qodora-kernel.elf ] || ./build.sh
exec qemu-system-i386 -kernel build/qodora-kernel.elf -m 128M
