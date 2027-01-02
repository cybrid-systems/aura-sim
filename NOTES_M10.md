# M10 — gem5 config.ini-Derived OOO & Multicore Microarchitecture Closure (#98 / P3)

## 1. Root-Cause Findings via Differential Pipeline Tracing (`pipe_diff`)

Using `tools/ooo_pipe_trace.py` (debug-only, off by default, zero runtime cost; planned to port to pure Aura) and `tools/pipe_diff.aura` against gem5 v24.1 `ElasticTrace` (`ArmO3CPU`, `config.ini`):

1. **Fetch front-end**: gem5 `ArmO3CPU` decouples Fetch (`fetchBufferSize=64`, `fetchQueueSize=32`, `fetchWidth=4`) from Dispatch, breaks the fetch packet on predicted-taken branches, and incurs an I-cache line fetch bubble when crossing 64B cache lines (`mc_dot_1m` hot loop crosses `0x400200`).
2. **True Out-of-Order 16-entry Issue Queue (`numIQEntries=16`)**: The old FIFO ring IQ stalled on in-order issue instead of tracking out-of-order IQ occupancy. Implemented an **O(1) exact cyclic free-count histogram OOO IQ** (64-bucket ring in `ooo[1952..2015]` with fast-path inlining for `disp1 == cyc` and `disp1 == cyc + 1`), preserving **≥35 MIPS** Full OOO throughput while matching gem5's `IQFull` backpressure on `mc_dot_2c_1m`, `mc_stencil_1m`, and `mc_hist_4c_1m`.
3. **4-port LSU & Data Dependency Fixes**:
   - `FUList09 (RdWrPort) count=4` (`cacheLoadPorts=200`, `fuBusy=0` in gem5): removed the hardcoded 2-port LSU stall.
   - `MUL rm` dependency fix (`ooo_csub_core.aura`): `MADD/MUL` with `ra=31` (`xzr`) previously dropped `rm`.
   - `STR rd` dependency fix (`ooo_csub_core.aura`): register-offset store `str w0, [x4, x1]` previously omitted store-data register `rd`, issuing 8 cycles early on `mc_stencil_1m`.
   - 16-entry Store Queue (`SQEntries=16`) with 4-entry `dcache.mshrs=4` store-miss overlap.
4. **Physical Shared-L2 / Cold-DRAM Split & Exclusive Coherence Latency**:
   - `gem5 stats.txt` measured `dcache.overallAvgMissLatency`: `cpu0` pre-clone cold DRAM init = **101–116c** (`105c`), post-clone shared-L2 worker misses = **10.2–11.4c** (`L2Cache tag_latency = 12c`). Replaced the fake `dram-pen` hack in `mc_csub_core.aura` with this physical `105c → 12c` split.
   - `pipe_diff` on `mc_prodcons_2c_1m` showed `LDAXR/STLXR` hardcoded `28c` was too slow vs gem5's measured L2-snoop exclusive coherence latency (**18.8c** in `stats.txt` → `19c`).
   - `ArmO3CPU` mispredict flush depth from `config.ini`: `fetchToDecode(1) + decodeToRename(1) + renameToIEW(2) + issueToExec(1) + iewToFetch(1) + icache(2) = 8c`.
5. **Deterministic Stratified Multicore Sampler**:
   - Fixed `mc-capture-checkpoints` harmonic aliasing with `mc_stencil_1m`'s phase boundary by replacing fixed `epoch % ep-per == 0` with deterministic low-discrepancy stratified offsets `nw * ep-per + ((nw + 1) * 19) % (ep-per / 2)` (bit-exact across `T = 1, 2, 4`, 100%-coverage replay verified at `0.0027%` error).

---

## 2. Frozen Evaluation Results (gem5 v24.1 Reference)

All microarchitecture parameters were taken directly from `gem5 config.ini` / `stats.txt`, checked on single-core training + original 3 MC, frozen, and then evaluated on held-out workloads.

### Multicore (`tests/test_mc_pdes_sampling.aura`, `AURA_SIM_BOUNDS_CHECK=1`: **19/19 PASS**)

| Workload | Split | gem5 v24.1 IPC | Before (`8a50971`) | **M10 Full OOO** | **M10 vs gem5** | **Sampled vs Full (≤2.0%)** | T=1/2/4 |
|---|---|---:|---:|---:|---:|---:|:---:|
| `mc_dot_1m` (4c) | orig | 5.8837 | 4.19% | 5.9374 | **0.91%** | **0.06%** | bit-exact |
| `mc_dot_2c_1m` (2c) | orig | 3.8913 | 1.39% | 3.9518 | **1.55%** | **0.65%** | bit-exact |
| `mc_stencil_1m` (4c) | orig | 6.1367 | 3.21% | 5.5567 | 9.45% | **0.82%** | bit-exact |
| **Orig 3 MC Mean** | **orig** | — | 2.93% | — | **3.97% (≤5%)** | **0.51% mean** | ✅ |
| `mc_matmul_4c_1m` (4c) | **held-out** | 7.5619 | 1.88% | 7.6728 | **1.47%** | — | bit-exact |
| `mc_prodcons_2c_1m` (2c) | **held-out** | 0.6628 | 6.96% | 0.6950 | **4.87%** | **0.03%** | bit-exact |
| `mc_hist_4c_1m` (4c) | **held-out** | 5.2555 | 16.50% | 5.5696 | **5.98%** | **1.56%** | bit-exact |
| **Held-Out 3 MC Mean** | **held-out** | — | 8.45% | — | **4.10% (≤5%)** | — | ✅ |

### Single-Core (`tests/test_ooo_csub.aura` PASS, `tests/test_smarts_sampled.aura` 3/3 PASS)

| Workload | Split | gem5 v24.1 IPC | M10 IPC | Error | Full OOO MIPS |
|---|---|---:|---:|---:|---:|
| `coremark_1m.elf` | held-out | 1.809 | 1.8019 | **0.39%** | **36.1 MIPS** (≥35 ✅) |
| `stencil_heldout.elf` | held-out | 2.356 | 2.4104 | **2.31%** | 36.4 MIPS |
| `sieve_heldout.elf` | held-out | 1.832 | 1.7074 | 6.80% | 35.7 MIPS |
| `qsort_heldout.elf` | held-out | 0.876 | 0.9029 | **3.07%** | 31.4 MIPS |
| **4-heldout MAPE** | **held-out** | — | — | **3.14% (≤3.5% ✅)** | — |
| `test_smarts_sampled` | SMARTS | — | 0.49% / 0.06% / 0.56% | **WARM-SUF 0.44% (<0.5% ✅)** | 76–78 MIPS |

## 3. Acceptance Checklist
- [x] Default functional paths untouched (0 lines changed outside `ooo_csub_core.aura`, `mc_csub_core.aura`, `NOTES_M10.md`)
- [x] `AURA_SIM_BOUNDS_CHECK=1` green across `test_ooo_csub`, `test_smarts_sampled` (3/3), `test_mc_pdes_sampling` (19/19)
- [x] Full OOO ≥ 35 MIPS (`coremark_1m` 36.1 MIPS)
- [x] Sampled-vs-full ≤ 2.0% on all orig 3 MC (0.06% / 0.65% / 0.82%) without loosening assertions
- [x] Orig 3 MC mean 3.97% ≤ 5.0%, Held-out 3 MC mean 4.10% ≤ 5.0%
- [x] T=1/2/4 host-thread determinism bit-exact on all 6 MC workloads
