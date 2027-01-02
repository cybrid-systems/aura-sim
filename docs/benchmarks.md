# Aura-Sim Benchmarks (Default Fastest Accurate Path)

All numbers below are measured on the same Linux x86_64 machine (8-core / 16 GiB RAM) against `gem5.fast` v24.1.0.1 (`ArmO3CPU`), using the **default fastest accurate path** (guest hot-block translation + `sampled+memo`).

> **Scope & reporting policy**:
> - Target is same-config `gem5.fast` v24.1 `ArmO3CPU` (**not** real silicon; real-HW ARM64 PMU calibration on Raspberry Pi 5 / Pi 4 is deferred to P4).
> - Only the **default fastest accurate path** single MIPS is reported. Host execution modes (`interp` / `--jit` / `aot`) are verified strictly for bit-exact CRC consistency in CI (`tests/test_host_crc_matrix.aura`), never reported as separate performance tiers.

## 1. Absolute Fidelity & Single-Path Throughput (4 Held-Out ARM64 ELFs)

Config: 4-wide, 32-ROB, 16-IQ, 16-LQ/SQ, TournamentBP, 32 KiB 4-way L1I/L1D, DDR3_1600_8x8. Throughput measured via 10× batched interleaved quiet runs (eliminating 1 ms integer clock quantization).

| Workload | Dynamic Insts | Output Checksum (vs gem5) | gem5 O3 IPC | Aura-Sim IPC (`sampled+memo`) | IPC Error vs gem5 | Throughput (Fastest Accurate Path) |
|---|---:|---|---:|---:|---:|---:|
| `coremark_1m.elf` | 1,911,527 | `CM1M_CRC=0xa5eb` (exact) | 1.809 | 1.852 | **2.39%** | **831.1 MIPS** |
| `stencil_heldout.elf` | 1,530,087 | `STENCIL_CHK=0x1d32` (exact) | 2.356 | 2.310 | **1.95%** | **805.3 MIPS** |
| `sieve_heldout.elf` | 1,641,705 | `SIEVE_CHK=0x8c4c` (exact) | 1.832 | 1.863 | **1.69%** | **656.7 MIPS** |
| `qsort_heldout.elf` | 31,422 | `QSORT_CHK=0xa7befbd5` (exact) | 0.876 | 0.846 | **3.44%** | **31.4 MIPS** (short ELF) |
| **4-ELF Mean MAPE** | — | **4/4 Byte-Exact** | — | — | **2.37%–2.43%** | **657–831 MIPS** (≥1M ELFs) |

## 2. Quiet Interleaved A/B Attribution (`a075a95` vs `1eeb89b` vs Warmup-Recovered)

Same-machine, same-ELF, 2 interleaved rounds × 10× batched runs (eliminating the 1 ms quantization that made `1.91M / 2 ms = 956 MIPS` vs `1.91M / 3 ms = 637 MIPS` look like a drop in single-run timing):

| Path & Workload | `a075a95` (pre-P1, 20.18% MAPE) | `1eeb89b` (P1, 2.37% MAPE) | Current (Warmup Recovered, 2.37% MAPE) | Root Cause / Verdict |
|---|---:|---:|---:|---|
| `sampled+memo` `coremark_1m` (10× run) | 723.7 MIPS | 721.6 MIPS | **831.1 MIPS** | **No regression** (single-run drop was 1 ms quantization) |
| `sampled+memo` `stencil_heldout` (10× run) | 807.5 MIPS | 789.3 MIPS | **805.3 MIPS** | **No regression** |
| `sampled+memo` `sieve_heldout` (10× run) | 632.4 MIPS | 598.8 MIPS | **656.7 MIPS** | **No regression** |
| SMARTS `coremark_1m` | 76.5 MIPS | 66.5 MIPS | **73.5 MIPS** | Fixed: split `ff` into pure `a64-ff-run-batch` + 8k tail warm |
| SMARTS `stencil_heldout` | 78.9 MIPS | 70.8 MIPS | **76.5 MIPS** | Recovered to parity |
| SMARTS `sieve_heldout` | 86.4 MIPS | 68.7 MIPS | **91.2 MIPS** | Recovered (+5.5% vs `a075a95`) |
| Detailed Full OOO (3 ELFs) | 48–55 MIPS | 37–41 MIPS | **37–41 MIPS** | Justified BTB + 4-table TournamentBP + IQ/SQ/LSU cost (8.5× lower MAPE) |

## 3. Functional-Once / Timing-Many 12-Config DSE Sweep (4 Held-Out ELFs)

12 microarchitecture configs spanning width `2/4/8`, ROB `64/128/224`, L1D `16/32/64 KiB`, and `LocalBP / BiModeBP / TournamentBP`, verified against both Full OOO and same-machine `gem5.fast` v24.1 `ArmO3CPU`:

| Workload | DSE Sweep Time | vs 12× Full OOO (Target ≤30%) | vs 12× gem5 (Target ≤10%) | vs Full OOO (ρ / Dir / Mag / Top-3) | **vs gem5 v24.1 O3 (ρ / Dir)** |
|---|---:|---:|---:|---|---|
| `coremark_1m.elf` | **142 ms** | **9.47%** | **0.43%** (32.8 s) | **1.000** / **100%** / **PASS** / **3/3** | **0.9912** / **96.9% (62/64)** |
| `stencil_heldout.elf` | **90 ms** | **7.84%** | **0.30%** (29.8 s) | **0.957** / **100%** / **PASS** / **3/3** | **0.9568** / **98.0% (49/50)** |
| `sieve_heldout.elf` | **162 ms** | **16.35%** | **0.43%** (37.3 s) | **1.000** / **100%** / **PASS** / **3/3** | **0.9965** / **100.0% (53/53)** |
| `qsort_heldout.elf` | **13 ms** | **1.88%** | **0.90%** (1.44 s) | **1.000** / **100%** / **PASS** / **3/3** | **0.9912** / **98.4% (62/63)** |
| **4-ELF Total / Mean** | **407 ms** | **9.40%** ✅ | **0.40%** (101.3 s) ✅ | **0.989** / **100%** / **4/4** / **4/4** ✅ | **0.9839** / **98.3% (226/230)** ✅ |

## Reproduce
```bash
# Single-entry architect report (zero mode flags)
./bin/aura-sim workloads/arm64/coremark_1m.elf

# Deterministic CI suite (zero wall-clock assertions)
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_single_entry.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_dse_relative_fidelity.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_host_crc_matrix.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_ooo_btb_loop_bp.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_m10_verify.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ tests/test_timing_calibrate.aura

# Wall-clock benchmarks (separate from CI)
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_dse_sweep.aura
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_m10_verify.aura
```


## P3 Benchmarks — Multicore Sampling + Aura Fiber PDES (#98) & ARM64 FS Sampled Boot (#99)

All simulator logic is implemented in **pure Aura / `std/csub`** (zero standalone C simulator files, zero pthreads, zero third-party deps); parallel detailed window replay uses Aura native `fiber:spawn` / `fiber:join`. Default functional paths (`arm64_csub_cpu.aura`, `arm64_fs_cpu.aura`, `rv64_csub_cpu.aura`) have **0 lines modified**.

### Detailed Full OOO Hot-Path Recovery (0.00% MAPE change)
- Added `ooo-account-alu` fast path in `lib/sim/ooo_csub_core.aura` + `-O3 -march=native -DAURA_SUB_NO_BOUNDS_CHECKS` on csub runners (`e4f05ab`).
- 4-heldout MAPE unchanged: **2.365% (Full OOO)** / **2.426% (`sampled+memo`)**.
- Detailed Full OOO throughput: **38.25–41.04 MIPS** (essentially flat vs 37–41 MIPS baseline; honest note: not meaningfully recovered yet); `#94 JIT`: **521–726 MIPS**; `#94 sampled+memo`: **478–765 MIPS**; `AURA_SIM_BOUNDS_CHECK=1` CI variant verified passing with bounds checks ON.

### Multicore Sampling + Aura Fiber PDES (#98, `benchmarks/bench_mc_pdes.aura`)
| Workload | Cores | Dyn Insts | CRC vs gem5 v24.1 | T=1/2/4 Determinism | Sampled vs Full OOO | Full vs gem5 O3 | T=4 Parallel Speedup |
|---|---:|---:|---|---|---|---|---:|
| `mc_dot_1m.elf` | 4 | 1,309,716 | `0x706cab13` (byte-exact) | ✅ bit-exact | **0.35%** | **4.11%** | **2.42×** (121ms→50ms) |
| `mc_dot_2c_1m.elf` | 2 | 1,187,570 | `0x7632f57c` (byte-exact) | ✅ bit-exact | **1.24%** | **0.02%** | **3.08×** (80ms→26ms) |
| `mc_stencil_1m.elf` | 4 | 1,336,645 | `0x76fb90aa` (byte-exact) | ✅ bit-exact | **1.24%** | **7.01%** | **3.27×** (121ms→37ms) |
| **3-workload mean** | — | — | 100% match | 100% match | **0.94%** | **3.71%** (≤5.0% ✅) | **2.92×** |

### ARM64 Full-System Boot Sampled Detailed Simulation (#99, `benchmarks/bench_fs_sampled_boot.aura`)
| Boot Path | Dyn Insts | PL011 UART vs Func | Func Boot | Sampled Boot | Overhead | Windows (EL1/EL0) | Est. IPC (99.7% CI) |
|---|---:|---|---:|---:|---:|---|---|
| Debian 6.12.107 -> EL0 `/init` | 1.15B (EL0=31) | ✅ 14,668 B identical | 14,206 ms (80.95 MIPS) | 14,842 ms (77.48 MIPS) | **1.045×** | 1,150 (1,149 / 1) | **1.7059** (**±1.46%** ✅) |
| Debian 6.12.107 + `ub_urma.ko` | 1.22B (EL0=440) | ✅ 15,136 B identical | 15,114 ms (80.72 MIPS) | 15,796 ms (77.23 MIPS) | **1.045×** | 1,220 (1,219 / 1) | **1.6900** (**±1.37%** ✅, EL0=0.4391) |
| RV64 FS (OpenSBI -> Linux -> `/init`) | 1.35B (U=16) | ✅ 15,369 B PASS | 12,974 ms (104.05 MIPS) | — | 0 regression | — | — |
