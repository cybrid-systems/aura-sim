# M10 Iteration 1 — Accurate Fast Simulation (#88 / #89 / #90 / #91)

## 1. OOO Csub ISA Parity Fix (unblocks all 4 real ARM64 ELFs)
- Fixed 4 functional parity gaps in `lib/sim/ooo_csub_core.aura` vs `lib/sim/arm64_csub_cpu.aura` (added extended-register ADD/SUB, 2-source UDIV/SDIV/shift, BFM BFXIL/BFI `opc=1`, and exact RET/BR/BLR mask).
- Verified all 4 real ARM64 ELFs bit-exact (`out_match=YES`) between SE fast-forward and full detailed OOO:
  - `coremark_1m.elf`: 1,911,527 insts | SE 81.9 MIPS | OOO IPC 1.7143 (49.0 MIPS) | `CM1M_CRC=0xa5eb`
  - `stencil_heldout.elf`: 1,530,087 insts | SE 82.0 MIPS | OOO IPC 2.3383 (47.8 MIPS) | `STENCIL_CHK=0x1d32`
  - `sieve_heldout.elf`: 1,641,705 insts | SE 96.6 MIPS | OOO IPC 0.8610 (50.8 MIPS) | `SIEVE_CHK=0x8c4c`
  - `qsort_heldout.elf`: 31,422 insts | SE 94.3 MIPS | OOO IPC 0.6840 (47.1 MIPS) | `QSORT_CHK=0xa7befbd5`

## 2. Issue #89 — Interval Feature Profiling & Microarchitectural State Checkpoint (DONE)
- Added `lib/sim/feature_csub.aura` (`a64-bbv-only-run-batch`, `a64-bbv-collect-all`, `a64-bbv-run-batch`, `a64-warm-run-batch`, `a64-ooo-reset-window`, `mckpt-pack-ram`, `mckpt-unpack-ram`).
- Added `lib/sim/feature_profile.aura` (`feat:collect-bbv!`, `feat:collect-bbv-interp!`, `feat:collect-memtrace!`, `feat:reuse-distance-stats`, `feat:interval-signature`, `feat:sig-l1-distance`).
- Added `lib/sim/micro_checkpoint.aura` (`mckpt:capture`, `mckpt:restore!`, `mckpt:save-file!`, `mckpt:load-file!`, `MCKPT_VERSION=2`, legacy `CKPT_VERSION=1` compat).
- Added `tests/test_feature_micro_ckpt.aura` (4/4 pass; full repo `85 passed, 0 failed`).
- Real measurements:
  - 0-diff BBV vs interpreter across all intervals + exact instruction-boundary exit.
  - `coremark_1m.elf`: plain fast-forward `79.6–83.1 MIPS`, BBV-enabled `65.9–76.5 MIPS` (**`82.8%–92.0%`**, bar `>=70%`). Default interpreter/fast-forward files `arm64_csub_cpu.aura`, `arm64_fs_cpu.aura`, `rv64_csub_cpu.aura` **0 bytes changed** (`0.0%` drop).
  - Micro-checkpoint on `coremark_1m.elf` at 500k insts: `save = 7–8 ms`, `load = 4–5 ms` (bar `<=50 ms`), **0-cycle divergence** (`ref_cyc = 582,464 == res_cyc = 582,464`), exact BP/L1D misses & `CM1M_CRC=0xa5eb`.
