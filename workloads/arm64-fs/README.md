# ARM64 Real Full-System Linux Boot Assets (#35)

Reproducible inputs for `tests/test_arm64_fs.aura`:
- `virt.dts`: QEMU-virt compatible Device Tree (256 MB RAM @ `0x40000000`, PL011 @ `0x09000000`, GICv3 Dist @ `0x08000000` + Redist @ `0x080A0000`, ARMv8 Generic Timer, PSCI 0.2 `hvc`, initrd @ `0x48100000`).
- `init.c`: Minimal static AArch64 ELF PID 1 `/init` that opens `/dev/kmsg` and writes `<1>AURA-SIM ARM64 USERSPACE /init OK\n`, then calls `exit_group(0)`.
- Kernel: Official Debian 13 `linux-image-6.12.107+deb13-arm64` uncompressed `Image` staged at `/workspace/arm64-images/Image`.

Compile DTB & initramfs:
```bash
dtc -I dts -O dtb -o /workspace/arm64-images/virt.dtb workloads/arm64-fs/virt.dts
aarch64-linux-gnu-gcc -static -nostdlib -Os -o /tmp/init workloads/arm64-fs/init.c
```
