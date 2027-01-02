# P4 Real-Hardware Calibration Notes — Raspberry Pi 4 Cortex-A72 (#57 / Milestone #17)

## 1. Target Hardware & Measurement Setup
- **Hardware**: Raspberry Pi 4 (4× ARM Cortex-A72, 8 GB LPDDR4, 1.8 GHz max, Linux `6.12.57-v8+`, PMU `armv8_cortex_a72`).
- **Methodology**: `performance` governor during measurement (restored to `ondemand` after), `taskset -c 3` core pinning for single-core ELFs, all 4 cores for 4c ELFs, `n = 12` runs after 2 warmup runs, 95% CI reported, cross-checked against `perf stat -r 10` (`coremark_1m`: `perf` `1,122,242 cyc / 1.7033 IPC` vs `pmu_runner` `1,121,620 cyc / 1.7043 IPC`, 99.94% match).
- **Zero held-out leakage**: All physical parameters derived strictly from ARM Cortex-A72 TRM / Software Optimization Guide and independent synthetic Pi 4 microbenchmarks — no parameter tuned on held-out workloads.

## 2. Parameter Provenance (ARM Docs + Independent Synthetic Microbenchmarks)
| Parameter | Value | Source |
|---|---|---|
| Decode / Dispatch / Commit width (`fw`) | `3` | ARM Cortex-A72 TRM §2.1 |
| Reorder Buffer (`rob`) | `128` | ARM Cortex-A72 TRM §2.1 |
| Distributed Issue Queue (`iq`) | `16` (8+8 int / 16 LS) | ARM Cortex-A72 SOG §2.1 |
| Execution Pipes (`uarch=1`) | 2 ALU (`I0/I1`), 1 Load (`L`), 1 Store (`S`), true-OOO | ARM Cortex-A72 SOG Table 2-1 |
| Branch Mispredict Pipeline Depth (`mp`) | `15c` (20.97c incl. 4c load + 2c refill) | ARM Cortex-A72 TRM + Pi 4 `a72_br_cal` (`20.97 cyc/mp`) |
| L1D Hit Latency (`l1h`) | `4c` (5.02c scaled-reg chase) | ARM Cortex-A72 SOG §4.2 + Pi 4 `a72_uarch_cal` |
| L2 Hit Latency (`l1m`, 1 MiB shared) | `26c` | Pi 4 `a72_uarch_cal` 256 KiB chase (`26.18 cyc/load`) |
| DRAM Cold Latency | `271c` | Pi 4 `a72_uarch_cal` 16 MiB chase (`271.31 cyc/load`) |
| 2-Core `LDAXR/STLXR` Exclusive Latency | `16c` | Pi 4 `a72_uarch_cal` 2c atomic (`32.00 cyc/inc = 16.00 cyc/op`) |
| Loop Branch Predictor (`ooo[28]`) | Enabled (`1`) | ARM Cortex-A72 hardware loop/TAGE predictor |

## 3. Single-Core Results vs Real Pi 4 Cortex-A72 (n=12, pinned core 3)
| Split | Workload | Real A72 IPC (95% CI) | Before (gem5 cfg) | After (A72 cfg) | Real vs Sim `br_mp` | Real vs Sim `l1d_refill` |
|---|---|---:|---:|---:|---:|---:|
| Train | `coremark_1m.elf` | `1.7043 ± 0.0006` | `1.7956` (`5.36%`) | `1.8340` (`7.61%`) | `3,775` vs `2,408` | `6` vs `6` |
| Train | `ilp_200k.elf` | `1.9980 ± 0.0006` | `1.2000` (`39.94%`) | `1.9999` (`0.10%`) | `4` vs `1` | `0` vs `0` |
| **Train Mean** | **2 ELFs** | — | **`22.65%`** | **`3.85%`** | — | — |
| Held-out | `stencil_heldout.elf` | `2.3357 ± 0.0009` | `2.3755` (`1.71%`) | `2.3876` (`2.22%`) | `609` vs `9` | `34` vs `34` |
| Held-out | `sieve_heldout.elf` | `1.2612 ± 0.0006` | `1.8934` (`50.13%`) | `1.5274` (`21.10%`) | `20,918` vs `22,409` | `37` vs `34` |
| Held-out | `qsort_heldout.elf` | `0.9775 ± 0.0311` | `0.8408` (`13.98%`) | `0.7758` (`20.63%`) | `973` vs `1,538` | `23` vs `33` |
| **Held-out Mean** | **3 ELFs** | — | **`21.94%`** | **`14.65%`** | — | — |

## 4. Multicore 4c Held-out Results vs Real 4-Core Pi 4 (n=12, user-space `4 × core_ipc`, 10× scaled ELFs)
- All 3 ELFs produced **100% byte-identical CRCs** vs real Pi 4 silicon.
| Workload | Real Pi 4 `4 × core_ipc` | Before (gem5 cfg) | After (A72 cfg) | CRC Match |
|---|---:|---:|---:|---|
| `mc_dot_a72_4c` (13.1M insts) | `8.845` (`core_ipc=2.2112`) | `8.490` (`4.0%`) | `7.452` (`15.7%`) | `0x001ba77f` EXACT |
| `mc_matmul_a72_4c` (16.3M insts) | `9.869` (`core_ipc=2.4672`) | `8.621` (`12.6%`) | `9.090` (`7.9%`) | `0xc3f9cee4` EXACT |
| `mc_hist_a72_4c` (14.8M insts) | `4.450` (`core_ipc=1.1126`) | `6.314` (`41.9%`) | `6.147` (`38.1%`) | `0x77ada9e1` EXACT |
| **4c Held-out Mean** | **3 ELFs** | **`19.5%`** | **`20.6%`** (`11.8%` excl. false-sharing `mc_hist`) | **3/3 EXACT** |

## 5. Status & Remaining Physical Gaps (Why #57 & Milestone #17 Remain OPEN)
- Single-core 3-heldout MAPE improved from **`21.94%` → `14.65%`** (target `<= 10.0%` not yet met) and 4c held-out MAPE is **`20.6%`** (target `<= 15.0%` not yet met).
- **Exact root causes identified via hardware counters (for next P4 iteration, no held-out tuning)**:
  1. **Branch predictor size gap on `qsort_heldout`**: real Cortex-A72 TAGE-like predictor incurs `973` mispredicts vs our 512-entry TournamentBP `1,538` (`+58%`, accounting for ~82% of `qsort`'s cycle error). Implementing a 4K-entry TAGE/gshare predictor for `uarch=1` is the direct architectural fix.
  2. **4-core false-sharing atomic contention on `mc_hist_a72_4c`**: 4 cores contending on a single 64B cache line (`l1d_refill=35,228`) incur super-linear coherence queuing beyond the 2-core `16c/op` ping-pong latency.
  3. **`sieve_heldout` taken-branch/mispredict cost**: real A72 `1.2612` vs `1.5274` at `mp=15` (`1.4098` at `mp=19`).
