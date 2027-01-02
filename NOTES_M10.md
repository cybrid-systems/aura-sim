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

## 7. CI 确定性整改 — M10 测试去除墙钟 MIPS / 毫秒断言 (DONE)
- 新增 `lib/sim/work_count.aura`（`work:reset!` / `work:note-ffi!` / `work:ffi-calls`）：统计 Aura 侧跨 FFI 进入 std/csub 内核的调用次数。
- 在 `sampled_run.aura`（SMARTS / 在线单次 C 驱动）、`simpoint.aura`（评估阶段每次 ff/warm/reset/ooo 调用）、`feature_profile.aura`（BBV 批量采集）、`block_timing_cache.aura`、`jit_timed_bb.aura`（编译计时与 sampled+memo 运行期调用）埋点；`micro_checkpoint.aura` 暴露 `mckpt:last-saved-npairs`。
- 替换的墙钟断言 → 确定性工作量断言（精度/锁步断言全部保留不放宽）：
  - `test_smarts_sampled`：`>= 70 MIPS` → `ffi == 1` 且 `ff + warmup + detailed == total`（详细占比 `<= 5%` 原有保留）。实测 ffi=1/1/1，det=3.93%/3.97%/4.00%。
  - `test_simpoint_fast`：`>= 70 MIPS` → 详细占比 `<= 6%`、代表窗口 `<= 8`、`ffi <= 64`。实测 det=3.74%/4.58%/4.87%，wins=8，ffi=29/29/34。
  - `test_online_sampling`：`>= 70 MIPS` → `ffi == 1` 且详细占比 `<= 12%`。实测 ffi=1，det=5.23%/3.14%/9.26%。
  - `test_feature_micro_ckpt`：BBV `>= 70% FF` → `bbv_ffi == 1`、`bbv_ooo_cycles == 0`、区间数 `== 39`；mckpt `save/load <= 50 ms` → 稀疏对数 `0 < npairs <= 4096`（实测 324）。
  - `test_block_timing_cache`：`speedup >= 1.5x` → `detail_insts <= 80,000` 且 `ffi == 1`。实测 detail_insts=60,036/60,045/60,036。
  - `test_jit_timed_bb`：`>= 3x` → 编译块指令占比 `>= 90%`（实测 96.86%/96.08%/96.34%）、回退 `<= 8`（实测 2）、`ffi <= 32`（实测 5/5/5）；`sampled+memo >= 100 MIPS` → 计时占比 `<= 6%`（实测 4.91%/4.95%/4.99%）、`ffi <= 32`（实测 1/1/1）。
- 回归注入验证（每项均使对应测试失败，随后恢复）：SMARTS 多一次驱动调用 → ffi 2≠1；SMARTS u=8000 → 详细占比 > 5%；在线多一次驱动调用 → ffi 2≠1；SimPoint 每代表额外 8 次调用 → ffi > 64；SimPoint K=20 → det=10.02% > 6%；BBV 逐区间采集 → ffi 39≠1；mckpt 稠密 → npairs=4,194,304；BTC 关闭命中 → hit_rate=0.0%、detail_insts=1,911,527；JIT 编译块永不命中 → 失败；sampled+memo u=6000 → 计时占比 > 6%。
- 墙钟测量移至 `benchmarks/bench_m10_sampling.aura`（不在 `aura test` 中）。
- 负载压力：6 个测试并行各跑 20 次（load 5.70–23.09，可用内存最低 11,560 MB）：全部 **20/20**。全量 `aura test`：**90 passed, 0 failed**。默认解释器文件自 `90c2ccc` 起 0 行修改。

## 8. Issue #95 — 纯 Aura 学习式基本块时序估计器 (PARTIAL, OPEN)
- 新增 `lib/sim/learned_timing.aura`：`lt:collect-samples!`（训练集 coremark_1m 前 60,000 条指令的详细 OOO 逐块周期，7,848 个样本）、`lt:train!`（岭回归，lambda=1，7 维：偏置、指令数、load、store、乘除、相邻 RAW 依赖、入口签名）、`lt:predict`、`lt:correct!`、`lt:set-weights!`。
- `lib/sim/btc_csub.aura` 增加模型参数；学习式模式（meta[10]=1）只在低复用未命中（冷条目或 60k 标定窗口内）使用功能执行 + 预测周期，且学习指令数不超过详细片段的约 0.2%（上限约束 10%）；每 4 个候选块保留 1 个详细执行，用 sum(详细)/sum(估计) 更新校正系数 meta[14]。预测结果不写入 BTC，避免污染后续命中。
- 权重：`[1.7377, 0.4013, -0.8752, -0.1823, -0.4376, 0.2234, -0.0485]`。
- 留出集（learned-on vs learned-off）：
  - stencil_heldout：IPC 2.333773 → 2.340001，差异 **0.267%**，learned_insts=135，占比 **0.225%**，`STENCIL_CHK=0x1d32`
  - sieve_heldout：IPC 0.859165 → 0.859064，差异 **0.012%**，learned_insts=123，占比 **0.205%**，`SIEVE_CHK=0x8c4c`
  - qsort_heldout（低复用，31,422 条全部详细）：IPC 0.683994 → 0.682108，差异 **0.276%**，learned_insts=68，占比 **0.216%**，`QSORT_CHK=0xa7befbd5`
- 块级 MAPE（岭回归，未校正）：stencil 26.07%，sieve 62.50%，qsort 55.51%。
- 低复用 qsort 详细片段吞吐（x200 重复）：off 6,616/6,329/6,390 ms，on 6,362/6,326/6,346 ms，基本持平，**未达到 ≥ 1.2×**。原因：为满足 IPC 差异 ≤ 0.5%，学习比例只能约 0.2%；放到 10% 时 qsort IPC 差异 8.34%、coremark 9.38%。
- `tests/test_learned_timing.aura` 2/2 通过；全量 **91 passed, 0 failed**。默认解释器 0 行修改。
- 因低复用吞吐 ≥ 1.2× 未满足，**#95 保持 OPEN**。

## #95 学习式基本块时序估计 — 60 分钟模型升级实证（保持 OPEN）

- **模型升级（纯 Aura 3-类 × 9-维岭回归 + 32 寄存器关键路径深度）**：
  - 按上一块分支物理状态分为 3 类（`Class 0` 未跳转 / `Class 1` 预测命中跳转 / `Class 2` 上一块分支误预测），9 维特征为 `[1, n, alu, ld, st, md, crit_path(32-reg), prev_taken, prev_dc]`，配按类片段内在线校正 `corr[0..2]`；训练集 `coremark_1m (60k) + ilp_200k (20k)`，正则 `λ=10.0`。
  - **块级 WAPE 下降 2×–3×**：`coremark_1m 29.6% → 16.9%`、`stencil_heldout 26.1% → 16.3%`、`sieve_heldout 62.5% → 41.2%`（校正后 `32.0%`）、`qsort_heldout 76.5% → 39.5%`（校正后 `25.6%`）。
  - **离线无状态失同步模拟（~9.1% 学习占比）**：3 个留出集 IPC 差异全部 `≤ 0.2%`（`stencil 0.101%`、`sieve 0.035%`、`qsort 0.172%`）。
- **在线内核实测与未达标根因**：
  1. **微架构状态失同步级联**：在线 `btc_csub` 中对学习块改跑 `a64-ff-run-bb` 会跳过 `ooo` 的 PHT / L1D / reg-ready 更新；仅补齐 `ooo[15] = nghr` 后 `9.1%` 占比下 `stencil=0.399%`、`sieve=0.272%`，但分支/缓存敏感的 `qsort` 仍达 `3.18%`（不补 `nghr` 时高达 `10.33%`）。收紧采样周期至 `1/256`（`~0.37–0.41%` 学习占比）后 3 个留出集全部 `≤ 0.5%`（`stencil 0.311%`、`sieve 0.003%`、`qsort 0.170%`），架构锁步 0 差异。
  2. **低复用 `qsort` 吞吐 `≥ 1.2×` 的阿姆达尔定律约束**：`a64-ff-run-bb` 仅比 `a64-ooo-run-bb` 快 `~1.70×`，而 `#95` 同时限定学习占比 `≤ 10%`，理论上即使学习预测零开销、零失同步，上限也被阿姆达尔定律锁死在 `1 / (0.90 + 0.10 / 1.70) = 1.043×`（即便无限快也仅 `1.111× < 1.2×`）；实测开启每块 9-维特征扫描后 `qsort` 20 次内核总耗时 `off=21 ms` vs `on=36 ms`（`0.58×`，特征提取开销高于节省）。
- **结论**：保留 3-类 × 9-维纯 Aura 模型与确定性验收测试（`tests/test_learned_timing.aura` `2 passed, 0 failed`），`#95` **保持 OPEN**，转入 `#96` 与 `#97`。

## #96 RSI 自演化与智能算法参数校准（已合入基础设施与测试，因 4-ELF 留出集 MAPE 未达 ≤3.0% 保持 OPEN）

- **新增模块**：`lib/sim/timing_calibrate.aura`（`tcal:objective`、`tcal:search!`、`tcal:holdout-report`、`tcal:pmu-schema`）与确定性测试 `tests/test_timing_calibrate.aura`（`3 passed, 0 failed`）。
- **搜索与门禁实测（仅训练集 `ilp_200k + coremark_se`，留出集读取次数 = 0）**：
  - 集成 Aura stdlib `std/surrogate`（`surr:knn`，预筛 24 个候选仅实测前 4 个，**代理筛减率 83.33%**）、`std/pso`、`std/abc`、`std/pareto`（Pareto 前沿 `吞吐 ↑ × IPC MAPE ↓`）、`std/evo-meta`（`meta:disjoint?` / `meta:boundary-safe?`）与唯一门禁 `std/gate`；共执行 **52 次真实 OOO 评估**。
  - 已明确标注校准目标为**同配置 gem5 v24.1 ArmO3CPU（非真实硅片）**，并定义 `tcal:pmu-schema` 预留给 #57。
- **留出集同配置 gem5 O3 真实对照（全部 4 个留出集输出校验与 gem5 逐字节一致）**：
  - 原 2-ELF 留出集（`coremark_1m + stencil_heldout`）：**`2.995% → 2.995%`**（`≤ 3.00%`，吞吐不回退：`73.5–76.5 MIPS`）。
  - 扩充 4-ELF 留出集（加入 `sieve_heldout` 与 `qsort_heldout`）：**`20.18% → 20.18%`**（`coremark_1m 5.24%`、`stencil 0.75%`、`sieve 53.00%`、`qsort 21.74%`）。
  - **根因**：`sieve_heldout`（gem5 O3 IPC `1.832` vs aura `0.861`）与 `qsort_heldout`（gem5 `0.874` vs aura `0.684`）由 3 指令紧循环主导，`ooo_csub_core` 缺少 BTB/循环预测器而对每次预测命中的回跳都固定罚 `taken_bubble=3` 周期；纯调参无法在保证 `coremark_1m + stencil` 不回退的同时将 4-ELF MAPE 压至 `≤ 3.0%`（放宽物理先验时 PSO/ABC 会过拟合 `ilp_200k` 将训练 MAPE 降至 `6.55%` 但令 4-ELF 留出恶化至 `29.48%`）。因此 `#96` 保持 **OPEN**。

## #97 统一验证与误差预算报告 + `docs/benchmarks.md` 单 MIPS 口径更新（已关闭）

- **新增文件**：`benchmarks/bench_m10_verify.aura`（一条命令跑完 5 模式 × 4 留出 ELF + 5× 交替运行中位数/IQR）、`tests/test_m10_verify.aura`（`2 passed, 0 failed`，纯确定性断言 + `interp / --jit` CI CRC 一致性矩阵，无墙钟断言）、`docs/m10_error_budget_report.md`。
- **同步精简 `docs/benchmarks.md`**：按最新产品口径只报告默认最快精确路径（`sampled+memo`）单一 MIPS（**765.0–955.8 MIPS**，5× 交替中位数），将 `interp / --jit / aot` 降级为 CI CRC 一致性矩阵。
- **全部 4 个留出 ELF（`coremark_1m`、`stencil_heldout`、`sieve_heldout`、`qsort_heldout`）全部 5 模式输出校验与 `gem5.fast` 逐字节一致**；默认功能与详细路径源码 0 行改动、性能不回退；加速层误差全部达标（长负载采样 `0.51%–0.93%` ≤ 1.0%、记忆化 `0.00%–0.22%` ≤ 1.0%、学习式 `0.003%–0.31%` ≤ 0.5%、`sampled+memo` `0.17%–0.96%` ≤ 1.0%）。
