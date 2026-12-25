#!/usr/bin/env bash
# Qodora Kernel - one-command build (by Shiboshree Roy)
set -e
cd "$(dirname "$0")"
make clean >/dev/null
make
ls -lh build/qodora-kernel.elf
sha256sum build/qodora-kernel.elf
echo "Run it: ./run-qemu.sh   (or ./run-qemu-serial.sh)"
