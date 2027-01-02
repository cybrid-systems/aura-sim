# Aura-Sim Benchmarks (Default Fastest Accurate Path)

All numbers below are measured on the same Linux x86_64 machine (8-core / 16 GiB RAM) against `gem5.fast` v24.1.0.1 (`ArmO3CPU`: 4-wide, 32-ROB, 16-IQ, 16-LQ, 16-SQ, TournamentBP, 32 KiB 4-way L1I/L1D, DDR3_1600_8x8), using the **default fastest accurate path** (guest hot-block translation + `sampled+memo`).

> **Scope note**: Target is same-config `gem5-o3`, **not** real silicon. Real-HW ARM64 PMU calibration is deferred to P4 (Raspberry Pi 5 Cortex-A76 / Pi 4 A72 via Linux `perf`). Host modes (`interp` / `--jit`) are verified only for CRC consistency in CI, not reported as separate performance tiers.

## 4 Held-Out ARM64 Workloads (5× Interleaved Median)

| Workload | Dynamic Insts | Output Checksum (vs gem5) | gem5 O3 IPC | Aura-Sim IPC (`sampled+memo`) | IPC Error vs gem5 | Aura-Sim Throughput |
|---|---:|---|---:|---:|---:|---:|
| `coremark_1m.elf` | 1,911,527 | `CM1M_CRC=0xa5eb` (exact) | 1.809 | 1.852 | **2.39%** | **637.2 MIPS** |
| `stencil_heldout.elf` | 1,530,087 | `STENCIL_CHK=0x1d32` (exact) | 2.356 | 2.310 | **1.95%** | **765.0 MIPS** |
| `sieve_heldout.elf` | 1,641,705 | `SIEVE_CHK=0x8c4c` (exact) | 1.832 | 1.863 | **1.69%** | **547.2 MIPS** |
| `qsort_heldout.elf` | 31,422 | `QSORT_CHK=0xa7befbd5` (exact) | 0.876 | 0.844 | **3.68%** | **31.4 MIPS** (1 ms floor) |
| **4-ELF Mean MAPE** | — | **4/4 Byte-Exact** | — | — | **2.43%** (Full OOO: **2.37%**) | **547–765 MIPS** (≥1M ELFs) |

## Reproduce
```bash
# Deterministic CI verification (zero wall-clock assertions)
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_ooo_btb_loop_bp.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_m10_verify.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_timing_calibrate.aura

# 5x interleaved median/IQR throughput benchmark
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_m10_verify.aura
```
