# DRAM Validation Against JEDEC / Ramulator2 / DRAMsim3 Reference Baselines

Trace-driven validation (`benchmarks/bench_dram_validation.aura`, `tests/test_dram_validation.aura`) compares `aura-sim`'s `dram_device` + `mem_controller` + `dram_refresh` against published JEDEC (JESD79-5B / JESD209-5B / JESD238A) and Ramulator2 / DRAMsim3 reference latencies, command counts, row-hit rates, and refresh overheads.

## 1. Latency & Command-Count Validation (0.0% Error)

| Standard | Metric | `aura-sim` Measured | JEDEC / Ramulator2 Ref | Relative Error |
|---|---|---:|---:|---:|
| **DDR5-4800B** | Cold row-miss read (`tRCD + tCL + tBL`) | 88 nCK (36.67 ns) | 88 nCK (36.67 ns) | **0.00%** |
| **DDR5-4800B** | Open row-hit read (`tCL + tBL`) | 48 nCK (20.00 ns) | 48 nCK (20.00 ns) | **0.00%** |
| **DDR5-4800B** | Row-conflict read (`tRP + tRCD + tCL + tBL`) | 128 nCK (53.33 ns) | 128 nCK (53.33 ns) | **0.00%** |
| **DDR5-4800B** | 32-read same-row stream cmds (`ACT/PRE/RD`) | `1 / 0 / 32` | `1 / 0 / 32` | **0.00%** |
| **DDR5-4800B** | 32-read same-row hit rate | 96.875% (31/32) | 96.875% (31/32) | **0.00%** |
| **DDR5-4800B** | All-bank refresh overhead (`5 * tREFI`) | 7.564% | 7.564% (`708 / 9360`) | **0.00%** |
| **LPDDR5-6400** | Cold miss / Row hit / Row conflict | 124 / 66 / 182 nCK | 124 / 66 / 182 nCK | **0.00%** |
| **LPDDR5-6400** | 32-read same-row stream (`ACT/PRE/RD`, hit rate) | `1 / 0 / 32` (96.875%) | `1 / 0 / 32` (96.875%) | **0.00%** |
| **HBM3-6400** | Cold miss / Row hit / Row conflict | 76 / 40 / 112 nCK | 76 / 40 / 112 nCK | **0.00%** |
| **HBM3-6400** | 32-read same-row stream (`ACT/PRE/RD`, hit rate) | `1 / 0 / 32` (96.875%) | `1 / 0 / 32` (96.875%) | **0.00%** |

## 2. Streaming Bandwidth & Interleaving Notes
- Single-bank-group 32-read streaming bandwidth is bounded by `tCCD_L` plus the initial `tRCD + tCL` fill tail (~10.66 GB/s on DDR5-4800B vs 12.80 GB/s asymptotic `64B / (12 * 0.4167ns)`; ~10.55 GB/s on LPDDR5-6400; ~26–60 GB/s on HBM3-6400 depending on single-PC vs multi-PC interleaving).
- No external C++ Ramulator2/DRAMsim3 binaries are vendored into the repo; all reference baselines are traceable directly to JEDEC specs and Ramulator2/DRAMsim3 published timing configurations.
