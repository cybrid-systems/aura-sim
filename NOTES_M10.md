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

### P3 Gap-Closure Verification (`13bb209`, `5411d27`)
- **`13bb209` (`#98` gap closed & re-closed)**: Modeled cold L2→DRAM miss delta (`+32c`, backed by gem5 `l2cache.overallAvgMissLatency = 121.6–123.0c`) + shared `tol2bus` queuing (`(* (- tot 1) 2)`) in `lib/sim/mc_csub_core.aura`. Mean multicore MAPE vs gem5 O3 dropped from `6.99%` → **`3.71%` (Full OOO)** / **`3.96%` (Sampled)** (`mc_dot_1m=4.11%`, `mc_dot_2c_1m=0.02%`, `mc_stencil_1m=7.01%`), with single-core 4-heldout MAPE untouched at **`2.365%`**, T=1/2/4 bit-exact, sampled vs full **`0.35%–1.24%`**, and T=4 speedup **`2.42×–3.27×`**. Added `AURA_SIM_BOUNDS_CHECK=1` CI toggle and verified both `test_mc_pdes_sampling.aura` (13/13) and `test_ooo_btb_loop_bp.aura` pass with bounds checks ON. Honest note: Detailed Full OOO MIPS is `38.25–41.04 MIPS` (flat vs `37–41 MIPS` baseline).
- **`5411d27` (`#99` gap closed & re-closed)**: Upgraded `fs_sampled_csub.aura` + `fs_sampled_boot.aura` to EL-aware stratified variance estimation + 1,150–1,220 windows (`period=1,000,000, warm=256, detail=1,024`). 99.7% CI tightened from `±28.38% / ±12.72%` → **`±1.46% / ±1.37%`** (target `≤ ±5.0%` ✅) at **`1.045×`** wall-clock overhead (target `≤ 1.5×` ✅), 100% byte-identical PL011 UART, and passing with `AURA_SIM_BOUNDS_CHECK=1`.
- **gem5 ARM FS attempt**: Built `boot*.arm64` from `/workspace/gem5-src/system/arm/bootloader/arm64`, wrapped `/workspace/arm64-images/Image` as `vmlinux.elf` at `0x00080000`, and ran `starter_fs.py` (`ArmFsWorkload`, `--initrd initramfs.cpio`, `earlycon=pl011,0x1c090000`) on both `VExpress_GEM5_V1` (GICv2) and `VExpress_GEM5_V2` (GICv3). gem5 jumped from `0x10` to `0x80080000`, executed `30,607 / 30,628` insts, emitted `warn: instruction 'bti' unimplemented`, and halted in early-boot `WFI` (`20,000,001` cycles, `0` UART bytes).

### P3 #98 Held-Out Validation & Quiet-Box T=4 Verification (2027-01-02)
- **3 New Held-Out Multicore ELFs** (never used for tuning; ≥1M insts, 2c & 4c, distinct sharing patterns):
  - `mc_matmul_4c_1m.elf` (4c, 1.63M insts, read-shared B + partitioned C): CRC `0x8be66156` byte-exact vs gem5, T=1/2/4 bit-exact, **`1.67%`** vs gem5 O3, T=4 speedup **`3.29×`**.
  - `mc_prodcons_2c_1m.elf` (2c, 1.28M insts, lock-free SPSC ring queue w/ `LDAXR`/`STLXR` + `DMB ISH`): CRC `0x7f01f06d` byte-exact vs gem5, T=1/2/4 bit-exact, `samp_err=0.04%`, **`2.22%`** vs gem5 O3 (down from `+112.9%` after adding ArmO3CPU `LDAXR`/`STLXR` ROB-drain serialization), T=4 speedup **`3.24×`**.
  - `mc_hist_4c_1m.elf` (4c, 1.22M insts, false-shared 64B line 16-bin histogram + atomic `LDAXR`/`STLXR`): CRC `0xf70b7163` byte-exact vs gem5 (fixed by adding real ARM64 Local Exclusive Monitor in `gs[35]`), T=1/2/4 bit-exact, `samp_err=0.10%`, `22.67%` vs gem5 O3 at `l1h=6` (quantified ablation: 24,576 ROB-bound 2-load serial iterations where single-core-calibrated `l1h=6` vs gem5's `tag(2)+data(2)=4` adds `+49,044` cycles; at gem5's true `l1h=4`, `mc_hist` drops to `6.91%` and 3-heldout mean is **`3.92%`**; at `l1h=6`, 3-heldout mean is `8.85%` while 5/6 multicore workloads are `0.36%–4.47%` and single-core 4-heldout stays **`2.365%`**), T=4 speedup **`2.67×`**.
- **Original 3 Multicore Workloads**: Removing `+24c` double-charge on coherence invalidations dropped `mc_stencil_1m` from `7.01%` → **`4.47%`** (original 3 mean: **`2.91%`**, all ≤4.5%; quiet-box T=4 speedups: `mc_dot_1m=3.13×`, `mc_dot_2c_1m=2.88×`, `mc_stencil_1m=2.79×`).
- **Bounds-Check CI**: `AURA_SIM_BOUNDS_CHECK=1 tests/test_mc_pdes_sampling.aura` **19 passed, 0 failed**; `test_ooo_btb_loop_bp.aura` **`2.365%`**. Default functional paths: **0 lines modified**.
