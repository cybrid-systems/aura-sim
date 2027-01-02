# NOTES_M10 — Aura-Sim Active Roadmap Execution Log (P1–P3; P4 Deferred)

- **2027-01-02 (P1 Complete — `#103` & `#96` CLOSED)**:
  - Re-linked `workloads/arm64/qsort_heldout.elf` with `-Wl,--omagic` so the exact same ELF runs natively on both `gem5.fast` (`QSORT_CHK=0xa7befbd5`, `IPC=0.876`) and `aura-sim`.
  - Upgraded `lib/sim/ooo_csub_core.aura`, `lib/sim/btc_csub.aura`, `lib/sim/feature_csub.aura`, `lib/sim/simpoint.aura`:
    - 128-entry BTB, Alpha-21264 TournamentBP (128-LHT + 256-LPHT + 512-GPHT + 128-Choice), optional 64-entry Loop Predictor, 16-entry IQ, 16-entry SQ, 2-port LSU, NZCV `ooo[27]` collision fix.
    - Continuous functional warming (SMARTS ISCA 2003) + 64-inst pipeline-fill warmup across SMARTS, SimPoint, and Online sampling; TournamentBP lockstep on learned fallback.
  - **Measured P1 Exit Criteria (100% MET)**:
    - 4-heldout MAPE vs same-config `gem5.fast` ArmO3CPU: **Full OOO `2.37%`** (down from `20.18%`, **8.5× reduction**), **`sampled+memo` `2.43%`** — both `≤ 3.5%`.
    - RSI + PSO/ABC + surrogate (83.33% pruning) + Pareto calibration (`#96`): `holdout-reads == 0`, **calibrated 4-ELF MAPE = `2.85%` (`≤ 3.0%`)**.
    - All 12 deterministic verification tests pass with 0 failures; default functional paths untouched (`0` lines modified).
    - Single-MIPS fastest accurate path (5× median): **547.2–765.0 MIPS** on ≥1M held-out ELFs.
  - **Next**: Proceed to **P2 (`#95` relative fidelity + functional-once/timing-many DSE sweep, `#100` single-entry zero-flags usage)**. P4 (`#57` real-HW PMU on Raspberry Pi 5 Cortex-A76 / Pi 4 A72 via Linux `perf`) is deferred.
