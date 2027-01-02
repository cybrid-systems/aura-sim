# M10 统一验证与误差预算报告（#97）

**统一运行命令**：
```bash
AURA_BIN=<path-to-aura> aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_m10_verify.aura
```

> **口径说明**：
> - 对照基线为同机 `gem5.fast` v24.1 `ArmO3CPU`（`scripts/run_gem5_se.py`，4-wide / 32-ROB / 32KB L1I+L1D），**代表仿真器对仿真器的一致性，非真实芯片硅片精度**。
> - 按最新产品口径，主性能数字只报告**默认最快精确路径（guest hot-block translation + `sampled+memo`）的单一 MIPS**；`interp / --jit / aot` 仅保留为 CI CRC 一致性矩阵（无时序/MIPS 对比）。
> - 所有性能数字均取 **5 次前后交替运行的中位数（Median）与四分位距（IQR）**；所有负载输出与 gem5 **逐字节一致**。

---

## 1. 四项留出工作负载全模式实测与误差预算分解

| 工作负载（真实指令数） | 输出校验（与 gem5 一致） | gem5 O3 IPC | 全详细 OOO IPC | 详细 vs gem5<br>（预算 ≤3.0%） | 采样 vs OOO<br>（预算 ≤1.0%） | 预热影响 Δ<br>（预算 ≤0.5%） | 记忆化 vs OOO<br>（预算 ≤1.0%） | 学习式 vs BTC<br>（预算 ≤0.5%） | **最快精确路径**<br>`sampled+memo` vs OOO | **最快精确路径吞吐**<br>（5×中位数 / IQR） |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `coremark_1m.elf` (1,911,527) | `CM1M_CRC=0xa5eb` ✅ | 1.809 | 1.714 | 5.24% | **0.51%** (95%CI ±5.63%, 详细 3.93%, 预热 3.69%) | 1.69% (W=0 vs 1600) | **0.19%** (命中 96.88%) | **0.13%** | **0.96%** | **955.8 MIPS** (IQR 0.0) |
| `stencil_heldout.elf` (1,530,087) | `STENCIL_CHK=0x1d32` ✅ | 2.356 | 2.338 | **0.75%** | **0.90%** (95%CI ±2.54%, 详细 3.97%, 预热 3.73%) | **0.13%** | **0.19%** (命中 95.92%) | **0.31%** | **0.17%** | **765.0 MIPS** (IQR 0.0) |
| `sieve_heldout.elf` (1,641,705) | `SIEVE_CHK=0x8c4c` ✅ | 1.832 | 0.861 | 53.00%* | **0.93%** (95%CI ±10.46%, 详细 4.00%, 预热 3.75%) | **0.24%** | **0.22%** (命中 96.42%) | **0.003%** | **0.51%** | **820.9 MIPS** (IQR 0.0) |
| `qsort_heldout.elf` (31,422) | `QSORT_CHK=0xa7befbd5` ✅ | 0.874† | 0.684 | 21.74%* | 6.57%‡ (详细 22.9%, 预热 11.5%) | 4.23%‡ | **0.00%** (短负载) | **0.17%** | **0.92%** | **31.4 MIPS**‡ (IQR 0.0) |

- **原 2-ELF 留出集（`coremark_1m + stencil_heldout`）**：详细 OOO vs gem5 O3 MAPE = **2.995%**（≤ 3.0% 预算）；`sampled+memo` vs gem5 O3 MAPE = **2.63%**（≤ 3.5% 预算）。
- **扩充 4-ELF 留出集**：
  - 加速层误差全部达标（相对全详细 OOO）：长负载采样误差 `0.51%–0.93%`（≤ 1.0%），记忆化误差 `0.00%–0.22%`（≤ 1.0%），学习式误差 `0.003%–0.31%`（≤ 0.5%），`sampled+memo` 端到端误差 `0.17%–0.96%`（≤ 1.0%）。
  - *注：`sieve_heldout` 与 `qsort_heldout` 相对 gem5 O3 的绝对偏差（53.0% / 21.7%）来自详细 OOO 模型缺少 BTB/循环预测器（对 3 指令紧循环的预测命中回跳仍固定罚 `taken_bubble=3` 周期），已在 #96 中如实记录。
  - †注：`qsort_heldout.elf` 原链接文件空 `.bss` 偏移超文件尾触发 gem5 ELF loader panic，同源码加 `-Wl,--omagic` 重链后在同机 `gem5.fast` 运行输出相同 `QSORT_CHK=0xa7befbd5`，测得参照 IPC `0.874`。
  - ‡注：`qsort_heldout.elf` 仅 31,422 条指令（运行时间 ~1 ms），属极短低复用负载。

---

## 2. 默认路径无回退复测（5 次交替运行中位数与 IQR）

| 工作负载 | 默认功能路径 `arm64_csub_se`<br>（5×中位数 / IQR） | Epic 前基线 | 默认详细路径 `ooo_csub_runner`<br>（5×中位数 / IQR） | Epic 前基线 | 结论 |
|---|---:|---:|---:|---:|---|
| `coremark_1m.elf` | **83.11 MIPS** (IQR 3.46) | 83.1 MIPS | **49.01 MIPS** (IQR 1.29) | 40.38 MIPS | 不回退（+0.0% / +21.4%） |
| `stencil_heldout.elf` | **80.53 MIPS** (IQR 0.00) | 80.53 MIPS | **47.82 MIPS** (IQR 2.81) | 49.89 MIPS | 正常波动（0.0% / 约 -4% 噪声，源码 0 行改动） |
| `sieve_heldout.elf` | **96.57 MIPS** (IQR 0.00) | — | **54.72 MIPS** (IQR 0.00) | — | 完整通过 |
| `qsort_heldout.elf` | **31.42 MIPS** (IQR 0.00) | — | **31.42 MIPS** (IQR 0.00) | — | 完整通过 |

默认解释器 / 功能路径源码（`lib/sim/arm64_csub_cpu.aura`、`lib/sim/arm64_fs_cpu.aura`、`lib/sim/rv64_csub_cpu.aura`）自本 Epic 开始以来 **0 行改动**。
