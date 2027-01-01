# ARM64 Direct Linux Boot (`lib/sim/full_system.aura`)

## Boot Convention Alignment with QEMU `virt` (`aarch64`)

| Boot Stage | QEMU `virt` (`-M virt,gic-version=3`) | `aura-sim` (`lib/sim/full_system.aura`) |
|---|---|---|
| Kernel Image | Raw ARM64 `Image` (64B header, magic `0x644D5241`) | Validated by `fs:parse-linux-image-header` (`0x644D5241`) |
| Load Address | `0x40000000 + text_offset` | `VIRT_RAM_BASE (0x40000000) + text_offset` |
| Device Tree | FDT v17 (`0xD00DFEED`) passed in `x0`, `x1=x2=x3=0` | `fdt:build-virt-dtb` v17 loaded at `0x44000000`, `x0=0x44000000`, `x1=x2=x3=0` |
| Entry Exception Level | `EL1h`, `SCTLR_EL1.M=0`, `DAIF=0xF` | `EL1h`, `SCTLR_EL1.M=0`, `DAIF=0xF` |
| Serial Console | PL011 UART @ `0x09000000` (SPI 33) | `lib/sim/devices.aura` PL011 @ `0x09000000` (SPI 33) |
| Interrupt Controller | GICv3 (`GICD 0x08000000`, `GICR 0x080A0000`, `ICC_*`) | `lib/sim/devices.aura` GICv3 (`GICD` + `GICR` + `ICC_*`) |
| Timer | ARM Generic Timer (PPI 30 / PPI 27) | `lib/sim/devices.aura` Generic Timer (PPI 30 / PPI 27) |
| Root Block Device | VirtIO-MMIO v2 @ `0x0A000000` (SPI 48) | `lib/sim/virtio_blk.aura` VirtIO-MMIO v2 + typed `'dma` bus port (SPI 48) |
| Power Management | PSCI v1.1 via `HVC #0` | `psci:make-handler` (`CPU_ON`, `CPU_OFF`, `SYSTEM_OFF`, `SYSTEM_RESET`) |

Images are never committed to the repository; use `scripts/fetch_linux_arm64.sh` to prepare external kernel/rootfs images.
