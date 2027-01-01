# gem5 ARM 同机公平对照验证报告（#56 / #84 / #85）

## 1. 测试环境与公平对比口径
- **主机**：`x86_64` Linux（8 核、15 GiB RAM），`gem5.fast` 与 `aura-sim` 运行于**同一台机器**。
- **gem5**：`v24.1.0.1`（`/workspace/gem5-src/build/ARM/gem5.fast`），运行脚本 `scripts/run_gem5_se.py`（SE 模式，4-wide ArmO3CPU / 32-ROB / 32KB L1I+L1D）。
- **aura-sim**：GCC 16.2 Release `-O3` 构建的 Aura（`/workspace/ad310-ci/aura/build/aura`）+ 纯 Aura `std/csub` → `.so`（`lib/sim/arm64_csub_se.aura` 与 `lib/sim/ooo_csub_runner.aura`，首次编译后复用缓存 `.so`，与预编译的 `gem5.fast` 对等）。
- **双口径计量（均在同机实测）**：
  1. **稳态仿真吞吐（Steady-State MIPS）**：两端均**剔除**进程启动、配置解析、`.so` 编译与 ELF 加载开销——gem5 取 `stats.txt` 的 `hostInstRate`（`simInsts / hostSeconds`），`aura-sim` 取 `run_batch` / `ooo_run` 核心执行循环的实测耗时。
  2. **端到端墙钟吞吐（End-to-End Wall MIPS）**：两端均计入完整进程启动到退出墙钟时间（`simInsts / wall_seconds`；`aura-sim` 含 Aura 启动与 ELF 加载、复用已缓存 `.so`）。
- **工作负载选择说明**：`hello_libc.elf`（4,020 条指令）与 `ilp_loop.elf`（1,207 条指令）过短，受 gem5 ~600 ms Python/m5 启动开销影响会严重虚高倍率，**不作为主性能结论依据**；主对比采用 **≥120 万条指令** 的长工作负载（`ilp_200k.elf`、100 轮 `coremark_1m.elf` 及留出法 `stencil_heldout.elf`）。

> **标注说明**：M7.5 早期 `tests/test_csub_ffi.aura`（#79/#80）中的 `1,293.1 MIPS` 与 `52.51 M decodes/s` 是**独立 6 指令 ILP 微内核 / 合成译码缓冲区的上限测试**，不是完整仿真器运行真实 ELF 的吞吐。

---

## 2. 长工作负载同机公平实测（≥1.2M 指令，Steady-State + End-to-End Wall）

所有工作负载均由 `aarch64-linux-gnu-gcc -static -nostdlib -O2 -ffreestanding -fno-builtin -mgeneral-regs-only` 编译为真实静态 AArch64 ELF，且 `aura-sim` 与 `gem5.fast` 输出校验码**逐字节一致**。

### 2.1 功能模拟对比（`arm64_csub_se` vs `gem5.fast AtomicSimpleCPU`）
| 工作负载（真实指令数） | 输出校验 | gem5 Atomic 稳态 (MIPS) | aura-sim 稳态 (MIPS) | **稳态倍率** | gem5 端到端墙钟 | aura-sim 端到端墙钟 | **端到端倍率** |
|---|---|---:|---:|---:|---:|---:|---:|
| `ilp_200k.elf` (1,200,009) | exit 0 | 3.200 (`0.37s`) | **100.00** (`12 ms`) | **31.3x** | 959 ms (1.251 MIPS) | **198 ms** (6.06 MIPS) | **4.84x** |
| `coremark_1m.elf` (1,911,527, 100 iter) | `CM1M_CRC=0xa5eb` | 3.158 (`0.61s`) | **83.11** (`23 ms`) | **26.3x** | 955 ms (2.002 MIPS) | **221 ms** (8.65 MIPS) | **4.32x** |
| `stencil_heldout.elf` (1,530,087, 留出) | `STENCIL_CHK=0x1d32` | 2.656 (`0.58s`) | **80.53** (`19 ms`) | **30.3x** | 973 ms (1.573 MIPS) | **233 ms** (6.57 MIPS) | **4.18x** |

- **结论**：功能模拟稳态吞吐达 **80.5–100.0 MIPS**，为同机 `gem5.fast` Atomic 稳态（2.66–3.20 MIPS）的 **26.3x–31.3x**（远超 ≥10x 目标）；端到端墙钟因 Aura 进程启动固定约 ~180–210 ms，在 1.2M–1.9M 指令规模下为 **4.2x–4.8x**，指令规模越大越接近稳态倍率。

### 2.2 详细乱序对比（`ooo_csub_runner` vs `gem5.fast ArmO3CPU`）
| 工作负载（真实指令数） | gem5 O3 稳态 (MIPS) | aura-sim OOO 稳态 (MIPS) | **稳态倍率** | gem5 O3 墙钟 | aura-sim OOO 墙钟 | **端到端倍率** | gem5 O3 IPC | aura-sim OOO IPC | **与 gem5 O3 偏差** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `ilp_200k.elf` (1,200,009) | 0.662 (`1.81s`) | **58.06** | **87.7x** | 2,435 ms | **235 ms** | **10.4x** | 1.200 | 1.500 | 25.00% |
| `coremark_1m.elf` (1,911,527, **留出**) | 0.688 (`2.75s`) | **40.38** | **58.7x** | 3,279 ms | **225 ms** | **14.6x** | 1.809 | 1.714 | **5.23%** |
| `stencil_heldout.elf` (1,530,087, **留出**) | 0.587 (`2.60s`) | **49.89** | **85.0x** | 3,120 ms | **283 ms*** | **11.0x+** | 2.356 | 2.338 | **0.76%** |

**注：`stencil_heldout.elf` 墙钟 283 ms 含 3 次重复执行（459 万条指令），单次墙钟更低。*

---

## 3. OOO 精度口径、参数调优说明与已知局限
1. **精度定义（非真实芯片硅片精度）**：上表中的 IPC 偏差衡量的是 `aura-sim` 详细 OOO 模型与**同配置 `gem5 ArmO3CPU` 模型之间的一致性（simulator-to-simulator agreement）**，**不代表对真实 ARM 硬件硅片（如 Neoverse/Cortex）的周期精度**。
2. **参数校准与留出法验证（Held-Out Validation）**：
   - `ooo_csub_runner` 默认配置 `(fetch_width=4, rob_size=64, taken_bubble=3, mispred_pen=14, l1d_hit=4, l1d_miss=14)` 在 #85 中对照 4 个原始短/中工作负载（`ilp_loop`、`ilp_200k`、`hello_libc`、`coremark_se`，4 项均值 MAPE 14.21%）进行了前端气泡与惩罚校准。
   - **未做任何重新调参**，直接在两个全新的 ≥150 万条指令留出工作负载上验证：`coremark_1m.elf` 与 gem5 O3 的 IPC 偏差为 **5.23%**（1.714 vs 1.809），`stencil_heldout.elf`（2D 5 点模板卷积 + 饱和裁剪 + 哈希）与 gem5 O3 的 IPC 偏差为 **0.76%**（2.338 vs 2.356），两项留出工作负载均值 MAPE 为 **3.00%**。
3. **已知指令集覆盖缺口（诚实记录）**：
   - 在额外尝试构建 `qsort_heldout.c` 与 `sieve_heldout.c` 时，发现 `arm64_csub_cpu.aura` / `ooo_csub_core.aura` 尚缺部分寄存器变址访存指令（如 `STRB [Xn, Xm]` / `LDRSW [Xn, Xm, LSL #2]`），导致这两个额外测试提前停机；后续补齐 AArch64 寄存器变址 load/store 编码后即可覆盖。

---

## 4. 附录：历史短工作负载与解释器层级对照（仅供参考，非主性能口径）
| 工作负载 / 层级 | 指令数 | 实测吞吐 | 备注 |
|---|---:|---:|---|
| `coremark_se.elf` — `arm64_csub_se` / `ooo_csub_runner` | 19,012 | 77.60 / 47.53 MIPS | 0-diff 锁步 vs 解释器；IPC 1.723 vs gem5 O3 1.680 (2.58%) |
| `hello_libc.elf` — `arm64_csub_se` / `ooo_csub_runner` | 4,020 | 47.86 / 30.92 MIPS | 过短，gem5 端到端受启动开销主导 |
| `ilp_loop.elf` — 纯解释器 `func` / `dcache` / `ooo-exact` | 1,208 | 0.0027 / 0.022 / 0.0021 MIPS | 纯解释器基线 |
| `tests/test_csub_ffi.aura` — 6 指令 ILP 微内核（#79/#80） | 300,000,000 | 1,293.1 MIPS / 52.51 M dec/s | **独立微内核上限，非真实 ELF** |
