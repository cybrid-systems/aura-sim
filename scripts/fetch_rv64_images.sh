#!/usr/bin/env bash
# Fetch upstream OpenSBI (fw_jump.bin) & RISC-V Linux kernel/rootfs images (not committed to repo)
set -euo pipefail
OUT="${1:-/tmp/aura-sim-rv64-images}"
mkdir -p "$OUT"
echo "Fetch target directory: $OUT"
echo "Download OpenSBI fw_jump.bin from https://github.com/riscv-software-src/opensbi/releases"
echo "Download RISC-V Linux Image & rootfs.ext4 from Debian/Buildroot riscv64 releases"
