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

## 3. Issue #90 — SMARTS Systematic Sampling, Functional Warmup & Confidence Intervals (DONE)
- Added `lib/sim/sampler.aura` (`sampler:systematic`, `sampler:plan`, `sampler:detailed-fraction`).
- Added `lib/sim/warmup.aura` (`warm:functional!`, `warm:adaptive-length` MRRL reuse-distance estimator, `warm:sufficiency-check` W vs 2W < 0.5%).
- Added `lib/sim/sampled_run.aura` (`sampled:run!`, `sampled:aggregate`, `sampled:confidence` 95%/99.7% ratio-estimator CI, unified `sample-result` schema, `sampled:parse-cli-args`) backed by single-call C driver `a64-smarts-run-all` in `lib/sim/ooo_csub_core.aura` (default `arm64_csub_cpu.aura` / `arm64_fs_cpu.aura` / `rv64_csub_cpu.aura` still 0 bytes modified).
- Added `tests/test_smarts_sampled.aura` (3/3 pass; `k=40000, u=1600, w=1500`):
  - `coremark_1m.elf` (1.91M): gold IPC `1.7143`, est `1.7056`, err **`0.51%`**, in 99.7% CI `[1.570, 1.866]`, det `3.93%`, **`79.65 MIPS`**, `CM1M_CRC=0xa5eb`
  - `stencil_heldout.elf` (1.53M): gold IPC `2.3383`, est `2.3172`, err **`0.90%`**, in 99.7% CI `[2.231, 2.411]`, det `3.97%`, **`80.53 MIPS`**, `STENCIL_CHK=0x1d32`
  - `sieve_heldout.elf` (1.64M): gold IPC `0.8610`, est `0.8530`, err **`0.93%`**, in 99.7% CI `[0.735, 1.016]`, det `4.00%`, **`96.57 MIPS`**, `SIEVE_CHK=0x8c4c`
  - Warmup sufficiency: W=1500 vs 2W=3000 delta = **`0.395%`** (<0.5%), MRRL adaptive W = `2580`.

## 4. Issue #91 — SimPoint on Fast-Forward + Unified `sample-result` (DONE)
- Extended `lib/sim/simpoint.aura` with `simpoint:select-fast`, `simpoint:evaluate-fast!`, and `simpoint:run-fast!` using `feat:collect-bbv!` (#89), functional warmup (#90), single-pass fast-forward evaluation, and unified `sample-result` output (100% backward compatible with legacy `tests/test_simpoint.aura`).
- Added `tests/test_simpoint_fast.aura` (2/2 pass; full repo `87 passed, 0 failed`):
  - Head-to-head SimPoint (`interval=detail=10000, dim=32, K=8, warm=1500`) vs SMARTS (`k=40000, u=1600, w=1500`):
    - `coremark_1m.elf`: gold `1.7143` | SimPoint `1.7144` (**`0.010%`**, eval `73.52 MIPS`, bbv `70.80 MIPS`) | SMARTS `1.7056` (**`0.508%`**, `79.65 MIPS`)
    - `stencil_heldout.elf`: gold `2.3383` | SimPoint `2.3234` (**`0.634%`**, eval `76.50 MIPS`, bbv `76.50 MIPS`) | SMARTS `2.3172` (**`0.898%`**, `80.53 MIPS`)
    - `sieve_heldout.elf`: gold `0.8610` | SimPoint `0.8541` (**`0.811%`**, eval `86.41 MIPS`, bbv `91.21 MIPS`) | SMARTS `0.8530` (**`0.934%`**, `96.57 MIPS`)
    - `qsort_heldout.elf` (31k insts): deterministic, bit-exact `QSORT_CHK=0xa7befbd5`.

## 5. Issue #92 — Online Sampling (Pac-Sim Style, EL-Aware) (DONE)
- Added `sampler:online`, `sampler:el-sig-make`, `sampler:el-sig-distance`, `sampler:online-lib-*` in `lib/sim/sampler.aura`.
- Added single-pass C driver `a64-online-run-all` (BBV probe + online EL-aware L1 library + periodic running-average recalibration + trapezoidal midpoint attribution on miss) in `lib/sim/ooo_csub_core.aura` (default interpreter files still 0 bytes changed).
- Added `sampled:run-online!` and `sampled:online-classify-intervals` in `lib/sim/sampled_run.aura` (unified `sample-result` schema + `library-size`, `reuse-rate`, `detailed-fraction`).
- Added `tests/test_online_sampling.aura` (3/3 pass; full repo `88 passed, 0 failed`):
  - Single-pass SE held-out results (`iv=12000, dim=32, threshold=0.06, w=1500, u=4000`):
    - `coremark_1m.elf`: Gold `1.7143` vs Online `1.6965` (**`1.04%`**, **`76.46 MIPS`**, lib=20, reuse=82.4%, det=5.23%, `CM1M_CRC=0xa5eb`)
    - `stencil_heldout.elf`: Gold `2.3383` vs Online `2.3000` (**`1.64%`**, **`76.50 MIPS`**, lib=2, reuse=89.4%, det=3.14%, `STENCIL_CHK=0x1d32`)
    - `sieve_heldout.elf`: Gold `0.8610` vs Online `0.8535` (**`0.87%`**, **`82.09 MIPS`**, lib=37, reuse=67.5%, det=9.26%, `SIEVE_CHK=0x8c4c`)
  - Real ARM64 Linux 6.12.107 FS boot trial (`1.15B insts, 14,233 ms, 80.80 MIPS, 14,668B UART, 20,302 traps, EL1->EL0 /init`): 12 segments, lib=5, reuse=58.3% (7/12), 2 EL switches + 1 IRQ-dense segment forced detailed.

## 6. Issue #93 — Per-Basic-Block, Microarch-State-Signature Timing Memoization (DONE)
- Added `lib/sim/btc_csub.aura` (`a64-btc-run-batch`, `a64-ooo-run-bb`, `a64-ff-run-bb`, `tk-signature-batch`, `tk-accumulate-batch`; live `(prev_pc, ghr)` signature driven identically on HIT and MISS with zero state-machine drift, exact telescoping delta cycles in x256 fixed-point, contiguous 60k-inst OOO calibration).
- Added `lib/sim/block_timing_cache.aura` (`btc:make`, `btc:lookup`, `btc:insert!`, `btc:invalidate-all!`, `btc:state-signature`, `tk:signature-batch`, `tk:accumulate-batch`, `btc:run-memoized!`).
- Added `tests/test_block_timing_cache.aura` (3/3 pass; full repo `89 passed, 0 failed`):
  - `coremark_1m.elf`: Gold `1.7143` (49.0 MIPS) vs Memo `1.7111` (**73.5 MIPS, 1.50x**), err **`0.188%`**, hit rate **`96.88%`**, `CM1M_CRC=0xa5eb`
  - `stencil_heldout.elf`: Gold `2.3383` (43.7 MIPS) vs Memo `2.3338` (**76.5 MIPS, 1.75x**), err **`0.192%`**, hit rate **`95.92%`**, `STENCIL_CHK=0x1d32`
  - `sieve_heldout.elf`: Gold `0.8610` (51.3 MIPS) vs Memo `0.8592` (**78.2 MIPS, 1.52x**), err **`0.218%`**, hit rate **`96.42%`**, `SIEVE_CHK=0x8c4c`
  - Granularity sweep on `coremark_1m.elf`: `gran=0` 0.651% (96.81% hit) -> `gran=1` 0.188% (96.88% hit) -> `gran=2` 0.104% (96.73% hit).
  - Config switch invalidation (`btc:invalidate-all!`) matches cold start with 0-cycle diff.

### #94 — Compile Memoized Timing into JIT Basic Blocks (`--timing=sampled+memo`, CLOSED)
- **Files**: `lib/sim/jit_timed_bb.aura`, `tests/test_jit_timed_bb.aura`, `lib/sim/btc_csub.aura` (`meta[8]` exact `mcyc256` & `gs[33] >= 60000` boundary calibration), `lib/sim/block_timing_cache.aura` (`btc:reset-run-counters!`).
- **Mechanism**: Pure-Aura AArch64→C native JIT compiler via `std/cbuild` + `gcc -O3` (zero third-party libs); discovers reachable BBs via BFS, emits straight-line native x86_64 C `jit_tbb_run_timed` (inlined `(prev_pc, ghr)` signature + BTC lookup + `mcyc256` accumulation + inline `SVC`), `jit_tbb_run_ff` (maintains live `(prev_pc, ghr)`), and single-call `jit_tbb_run_sampled_memo` (`--timing=sampled+memo`), plus wrong-path fetch stats (`jit-tbb:wrong-path-stats`).
- **Real measurements (held-out ARM64 SE ELFs, 4-wide ROB64 OOO)**:
  - `coremark_1m`: OOO `23.89 MIPS` → JIT compiled-timing **`617.16 MIPS` (`25.83×`)**, `cyc_unc=1,117,166` vs `cyc_jit=1,117,166` (**`0`-cycle diff**), `38` BBs, `fb_exits=2`, `CM1M_CRC=0xa5eb`.
  - `stencil_heldout`: OOO `22.84 MIPS` → JIT compiled-timing **`183.76 MIPS` (`8.05×`)**, `cyc_unc=655,628` vs `cyc_jit=655,628` (**`0`-cycle diff**), `14` BBs, `fb_exits=2`, `STENCIL_CHK=0x1d32`.
  - `sieve_heldout`: OOO `25.65 MIPS` → JIT compiled-timing **`527.22 MIPS` (`20.55×`)**, `cyc_unc=1,910,815` vs `cyc_jit=1,910,815` (**`0`-cycle diff**), `16` BBs, `fb_exits=2`, `SIEVE_CHK=0x8c4c`.
  - `--timing=sampled+memo` (`k=40000, u=2000, w=1000`): `coremark_1m` **`637.18 MIPS`** (IPC `1.7307`, vs gem5 O3 `1.809` = `4.33%`), `stencil_heldout` **`255.01 MIPS`** (IPC `2.3342`, vs gem5 O3 `2.356` = `0.93%`), `sieve_heldout` **`547.24 MIPS`** (IPC `0.8566`). Held-out mean MAPE vs same-config gem5 v24.1 O3 = **`2.63%`** (bar `<= 3.5%`).
  - Default interpreter files (`arm64_csub_cpu.aura`, `arm64_fs_cpu.aura`, `rv64_csub_cpu.aura`): **`0` lines modified** since `90c2ccc`.
  - `cybrid-systems/aura#6371`: still `OPEN` (updated `2027-01-01T16:43:43Z`); `#76` remains `OPEN`.
