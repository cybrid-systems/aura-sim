# M10 / P1 Unified Verification & Error Budget Report

**Environment**: Linux x86_64 (8-core / 16 GiB RAM), Aura v0.3.18, same-machine `gem5.fast` v24.1.0.1 (`ArmO3CPU`: 4-wide, 32-ROB, 16-IQ, 16-LQ, 16-SQ, TournamentBP, L1I/L1D 32 KiB 4-way, DDR3_1600_8x8).  
**Target Scope**: Same-config `gem5-o3` (explicitly **NOT** real silicon; real-HW PMU calibration is deferred to P4 on Raspberry Pi 5 Cortex-A76 / Pi 4 A72 via Linux `perf`).  
**Default Path Non-Regression**: `lib/sim/arm64_csub_cpu.aura`, `lib/sim/arm64_fs_cpu.aura`, `lib/sim/rv64_csub_cpu.aura` — **0 lines modified**.

## 1. P1 Microarchitecture Upgrade (`#103`) & Unified 4-Heldout Binary Set
- `workloads/arm64/qsort_heldout.elf` re-linked with `-Wl,--omagic` so the **exact same ELF binary** runs natively on both same-machine `gem5.fast` (`QSORT_CHK=0xa7befbd5`, `IPC=0.876`) and `aura-sim` (`QSORT_CHK=0xa7befbd5`).
- Upgraded `lib/sim/ooo_csub_core.aura` & `lib/sim/btc_csub.aura` with **128-entry BTB**, **Alpha-21264 TournamentBP** (128-entry 8-bit LHT + 256-entry LPHT + 512-entry GPHT + 128-entry Choice), optional **64-entry Loop Predictor**, **16-entry IQ** (`rob/2`), **16-entry SQ**, **2-port LSU**, NZCV `ooo[27]` collision fix, continuous functional warming (Wunderlich et al. ISCA 2003 SMARTS), and 64-inst detailed pipeline-fill warmup.
- **4-Heldout MAPE vs same-config `gem5.fast` ArmO3CPU dropped from `20.18%` → `2.37%` (Full OOO) and `2.43%` (`sampled+memo`) — an 8.5× reduction, well under the `≤ 3.5%` P1 exit bar.**

## 2. Error Budget Breakdown (All 4 Held-Out ELFs, Same-Config `gem5.fast` ArmO3CPU)

| Held-out ELF | Insts | CRC / Checksum | gem5 O3 IPC | Detailed OOO IPC (vs gem5) | SMARTS vs OOO | Warmup Delta | BTC Memo vs OOO | `sampled+memo` vs OOO (vs gem5) | Learned vs BTC |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| `coremark_1m.elf` | 1,911,527 | `CM1M_CRC=0xa5eb` | 1.809 | 1.858 (**2.73%**) | 0.35% | 0.23% | 0.77% | 0.33% (**2.39%**) | 0.03% |
| `stencil_heldout.elf` | 1,530,087 | `STENCIL_CHK=0x1d32` | 2.356 | 2.311 (**1.93%**) | 0.02% | 0.64% | 0.01% | 0.02% (**1.95%**) | 0.04% |
| `sieve_heldout.elf` | 1,641,705 | `SIEVE_CHK=0x8c4c` | 1.832 | 1.889 (**3.12%**) | 0.83% | 0.27% | 0.98% | 1.39% (**1.69%**) | 0.43% |
| `qsort_heldout.elf` | 31,422 | `QSORT_CHK=0xa7befbd5` | 0.876 | 0.861 (**1.69%**) | 2.84% (short) | 0.42% | 0.00% | 2.03% (**3.68%**) | 0.18% |
| **4-ELF Mean MAPE** | — | **4/4 Byte-Exact** | — | **2.37%** (bar `≤ 3.5%`) | **0.40%** (3 long) | **0.39%** | **0.44%** | **2.43%** vs gem5 (bar `≤ 3.5%`) | **0.17%** |

## 3. RSI + PSO/ABC + Surrogate + Pareto Timing Calibration (`#96`)
- `tests/test_timing_calibrate.aura` (**3 passed, 0 failed**):
  - `target = gem5-o3` (explicitly labeled NOT real silicon; `tcal:pmu-schema` reserved for P4).
  - `std/evo-meta` disjointness & `holdout-reads-during-search == 0`.
  - `std/surrogate` KNN pre-screening pruned **83.33%** of candidate evaluations (`evals = 51`, `pareto_n = 3`, `std/gate = KEEP`).
  - Training MAPE (`coremark_se.elf`): `6.82% → 6.26%`.
  - Calibrated 4-heldout MAPE vs gem5 O3: **`2.85%`** (`≤ 3.0%` bar), all 4 CRCs byte-exact.

## 4. Fastest Accurate Path Throughput (5× Interleaved Median / IQR, Single MIPS Figure)
Measured by `benchmarks/bench_m10_verify.aura` (`sampled+memo` with compiled hot basic blocks):
- `coremark_1m.elf`: **637.2 MIPS** (IQR 318.6; vs gem5 O3 ~0.34 MIPS → **~1,870×**)
- `stencil_heldout.elf`: **765.0 MIPS** (IQR 546.5; vs gem5 O3 ~0.41 MIPS → **~1,860×**)
- `sieve_heldout.elf`: **547.2 MIPS** (IQR 273.6; vs gem5 O3 ~0.37 MIPS → **~1,480×**)
- `qsort_heldout.elf` (31.4k insts, 1 ms wall-clock floor): **31.4 MIPS**

Host execution modes (`interp` / `--jit`) are verified solely as a **CI CRC-consistency matrix** (`tests/test_m10_verify.aura`), never as separate performance modes.
