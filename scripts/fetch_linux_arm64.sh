#!/usr/bin/env bash
# scripts/fetch_linux_arm64.sh — Fetch/prepare ARM64 Linux Image & rootfs for direct boot
# Images are downloaded into /tmp/aura-sim-linux (never committed to the repository).
set -euo pipefail

OUT_DIR="${1:-/tmp/aura-sim-linux}"
mkdir -p "$OUT_DIR"

echo "[aura-sim] Target image directory: $OUT_DIR"
echo "[aura-sim] Expected artifacts:"
echo "  - $OUT_DIR/Image      (ARM64 Linux kernel Image, magic 0x644D5241)"
echo "  - $OUT_DIR/rootfs.img (raw ext4/initrd virtio-blk disk image)"
echo ""
echo "To build a minimal ARM64 Linux Image with GCC only:"
echo "  make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig"
echo "  make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc) Image"
echo ""
echo "Reference QEMU virt direct boot command for cross-checking:"
echo "  qemu-system-aarch64 -M virt,gic-version=3 -cpu cortex-a53 -m 128M -nographic \\"
echo "    -kernel $OUT_DIR/Image \\"
echo "    -append 'console=ttyAMA0 root=/dev/vda rw earlycon=pl011,0x09000000' \\"
echo "    -drive file=$OUT_DIR/rootfs.img,if=none,format=raw,id=hd0 \\"
echo "    -device virtio-blk-device,drive=hd0"
