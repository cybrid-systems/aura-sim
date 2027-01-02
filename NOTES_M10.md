# aura-sim Execution Notes (Resume State)

## Completed Milestones
- **P1 (`#103` + `#96`, commit `1eeb89b`)**: CLOSED.
  - 4-heldout MAPE vs same-config `gem5.fast` v24.1 ArmO3CPU: Full OOO **2.37%**, `sampled+memo` **2.43%** (both `<= 3.5%`), RSI+PSO/ABC+surrogate calibrated **2.85%** (`holdout-reads == 0`).
- **Quiet Interleaved A/B (`a075a95` vs `1eeb89b`) + SMARTS Warmup Recovery**: DONE.
  - `sampled+memo` 10× batched run-only: **NO regression** (`723.7 / 807.5 / 632.4` → `831.1 / 805.3 / 656.7 MIPS`); apparent single-run drop was 1 ms clock quantization.
  - SMARTS: split `ff` in `a64-smarts-run-all` into pure `a64-ff-run-batch` (`ff - 8000`) + `a64-smarts-warm-batch` (tail `8000 + w`), recovering `66.5–70.8` → **`73.5 / 76.5 / 91.2 MIPS`** while preserving all accuracy tests.
  - Detailed OOO: `48–55 → 37–41 MIPS` justified by BTB + 4-table TournamentBP + IQ/SQ/2-port LSU (8.5× lower MAPE).
- **P2 (`milestone/15`: `#95` + `#100`)**: DONE.
  - `#95` Functional-Once / Timing-Many DSE sweep (`lib/sim/dse_sweep_csub.aura`, `lib/sim/dse_timing_sweep.aura`, `tests/test_dse_relative_fidelity.aura`, `benchmarks/bench_dse_sweep.aura`):
    - 12 configs × 4 held-out ELFs: vs Full OOO Spearman **0.957–1.000**, direction **100%**, delta magnitude **4/4 PASS**, Top-3 **4/4 identical**; vs same-machine `gem5.fast` v24.1 O3 Spearman **0.957–0.996** (mean **0.984**), direction **96.9%–100%** (mean **98.3%**, 226/230).
    - Total 4-ELF 12-config sweep time: **407 ms** (**9.40%** of 12× Full OOO, **0.40%** of same-machine 12× gem5 `101.3 s` — 249× faster).
    - Reuse-rate auto-gating (`lt:run-auto!` in `lib/sim/learned_timing.aura`): enables on high-reuse `coremark_1m` (`probe_reuse=0.350`), disables overhead on low-reuse `qsort_heldout` (`probe_reuse=0.0`).
  - `#100` Single-entry zero-flags API & CLI (`lib/sim/run.aura`, `bin/aura-sim.aura`, `bin/aura-sim`, `tests/test_single_entry.aura`, `tests/test_host_crc_matrix.aura`, `tests/host_crc_probe.aura`):
    - Outputs IPC/CPI breakdown (compute / branch_stall / mem_stall), L1D hit rate, BP mispred rate, gem5 O3 error bar (95% CI), single fastest-path MIPS, bit-exact guest stdout/CRC.
    - Host 3-mode (`interp` / `--jit` / `aot`) CI CRC consistency matrix: `interp == --jit` 0-diff exact match, explicit `[SKIP/GUARD]` for standalone AOT in Aura v0.3.18.

## Next Milestone (Do NOT start until authorized / next phase)
- **P3 (`milestone/16`: `#98` + `#99`)**: Dual-engine cross-ISA RV64 + ARM64 & Full-System (FS) Linux boot sampling.
- **P4 (`milestone/17`: `#57`, deferred)**: Real-HW ARM64 PMU calibration on Raspberry Pi 5 Cortex-A76 / Pi 4 A72.


## P3 (Milestone 16: #98, #99) — Completed & Verified (2027-01-02)
- **Commits pushed to `origin/main`**:
  - `e4f05ab`: OOO csub hot-path recovery (`ooo-account-alu` + `-O3 -march=native -DAURA_SUB_NO_BOUNDS_CHECKS`) + multicore ISA ops (`DMB`, `LDAXR`, `STLXR`, `ROR`, `SVC #220 clone`, `#94 exit_group`). 4-heldout MAPE preserved at **2.365% / 2.426%**; Detailed Full OOO at **38.25–41.04 MIPS**.
  - `4d55cea`: `#98` pure-Aura/csub multicore sampling + Aura native `fiber:spawn`/`fiber:join` parallel detailed segments (`lib/sim/mc_csub_core.aura`, `lib/sim/mc_pdes_sim.aura`, `tests/test_mc_pdes_sampling.aura` 13/13 PASS, `benchmarks/bench_mc_pdes.aura` 2.82×–3.04× on T=4, byte-exact CRCs vs gem5 v24.1, 0.56%–1.73% sampled vs full OOO error). Issue `#98` closed.
  - `19ba543`: `#99` pure-Aura/csub ARM64 FS boot online EL-aware sampled detailed OOO (`lib/sim/fs_sampled_csub.aura`, `lib/sim/fs_sampled_boot.aura`, `tests/test_fs_sampled_boot.aura` 6/6 PASS, `benchmarks/bench_fs_sampled_boot.aura` 1.035×–1.037× overhead, 100% byte-identical PL011 UART on standard + `ub_urma.ko`, RV64 FS boot PASS). Issue `#99` closed.
- **Default functional paths**: 0 lines modified in `arm64_csub_cpu.aura`, `arm64_fs_cpu.aura`, `rv64_csub_cpu.aura`.
- **Next**: P4 (`#57`) remains deferred per user direction.
