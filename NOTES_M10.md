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
