# ARM64 Direct Linux Boot (`lib/sim/full_system.aura`)

## Current Scope & Real Upstream Linux Kernel Limitation

> **Important**: The end-to-end test in `tests/test_full_system.aura` boots a **minimal synthetic AArch64 image (169 instructions)** that exercises the ARM64 Linux boot protocol (`Image` header magic `0x644D5241`, `x0 = dtb_addr`, `EL1h` entry, PL011 MMIO, `virtio-blk` DMA, `ERET` to EL0, `SVC` syscalls, and `PSCI SYSTEM_OFF`). It does **not** boot a real upstream Linux kernel.

Booting a real upstream ARM64 Linux kernel (`defconfig`) to userspace is currently **blocked on simulator execution speed**:

| Execution Path | Current Measured Throughput | Est. Real Linux Boot Insts (minimal `defconfig` to shell) | Est. Wall Time |
|---|---:|---:|---:|
| Cached functional mode (`decode_cache`, CoreMark steady-state interp) | ~26,500–30,000 inst/s | ~3×10^8 – 1×10^9 insts | **~2.8 – 10.5 hours** |
| Cached functional mode (`--jit` on `aura b60aa38e3`) | ~20,000–25,200 inst/s | ~3×10^8 – 1×10^9 insts | **~3.3 – 13.9 hours** |
| Uncached step-by-step full-system loop (`fs:run!`) | ~580 inst/s | ~3×10^8 – 1×10^9 insts | **~6 – 20 days** |

Unblocking practical real-kernel boot requires:
1. Upstream Aura AOT (`cybrid-systems/aura#6364–#6366`) and/or JIT speedup (`#6369` + eliminating `exec_jit` type bailouts) to reach ≥10^6 inst/s; and
2. Attaching `decode_cache` to the full-system `fs:run!` loop with MMU-aware TB tagging.

---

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
