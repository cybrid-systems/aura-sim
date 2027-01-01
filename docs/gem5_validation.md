# gem5 ARM 同机实测对照验证报告（#56）

## 1. 测试环境（同机公平对比）
- **主机**：`x86_64` Linux（8 核、15 GiB RAM），与 `aura-sim` 运行于**同一台机器**。
- **gem5**：`v24.1.0.1`，以本机 GCC 14.2 + `scons 4.5.2`（`/workspace/gem5-venv`）编译为 `build/ARM/gem5.fast`，运行脚本 `scripts/run_gem5_se.py`（SE 模式，4-wide O3 / 32-ROB / 32KB L1I+L1D）。
- **aura-sim**：GCC 16.2 Release `-O3` 构建（`/workspace/ad310-ci/aura/build/aura`）。
- **共同工作负载**（`aarch64-linux-gnu-gcc -static -O2 -mgeneral-regs-only` 编译的静态 AArch64 ELF）：
  1. `ilp_loop.elf`（1,207–1,208 条指令，4-way ILP 循环）
  2. `ilp_200k.elf`（1,200,008 条指令，稳态吞吐基准）
  3. `hello_libc.elf`（4,018–4,020 条指令，算术校验 + `sys_write` + `sys_exit_group`）
  4. `coremark_se.elf`（19,010–19,012 条指令，矩阵乘 + 状态机 + CRC16，`COREMARK_CRC=0xa745`）

---

## 2. 同机实测数据总表（gem5 vs aura-sim）

### 2.1 gem5 ARM SE 实测（`build/ARM/gem5.fast`）
| 工作负载 | CPU 模型 | simInsts | numCycles | IPC | hostInstRate (MIPS) | L1D Miss | BP CondMiss | 输出校验 |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `ilp_loop` | AtomicSimpleCPU | 1,207 | 1,208 | 1.000 | 0.201 MIPS | - | - | exit 0 |
| `ilp_loop` | TimingSimpleCPU | 1,207 | 111,897 | 0.0108 | 0.177 MIPS | - | - | exit 0 |
| `ilp_loop` | **ArmO3CPU** | 1,207 | 701 | **1.722** | **0.0567 MIPS** | - | 14 | exit 0 |
| `ilp_200k` | **AtomicSimpleCPU（稳态）** | 1,200,008 | 1,200,009 | 1.000 | **2.040 MIPS** | - | - | exit 0 |
| `ilp_200k` | TimingSimpleCPU（稳态） | 1,200,008 | 111,232,549 | 0.0108 | 0.728 MIPS | - | - | exit 0 |
| `ilp_200k` | **ArmO3CPU（稳态）** | 1,200,008 | 1,000,364 | **1.200** | **0.644 MIPS** | - | 14 | exit 0 |
| `hello_libc` | AtomicSimpleCPU | 4,018 | 4,020 | 1.000 | 0.257 MIPS | - | - | ok |
| `hello_libc` | TimingSimpleCPU | 4,018 | 403,432 | 0.0100 | 0.276 MIPS | - | - | ok |
| `hello_libc` | **ArmO3CPU** | 4,015 | 3,885 | **1.034** | **0.0896 MIPS** | 0.385% | 15 | ok |
| `coremark_se` | AtomicSimpleCPU | 19,010 | 19,018 | 1.000 | **1.357 MIPS** | - | - | `0xa745` |
| `coremark_se` | TimingSimpleCPU | 19,010 | 1,860,109 | 0.0102 | 0.484 MIPS | - | - | `0xa745` |
| `coremark_se` | **ArmO3CPU** | 18,816 | 11,317 | **1.680** | **0.339 MIPS** | 3.74% | 96 | `0xa745` |

### 2.2 aura-sim 同机实测（各执行层级）
| 工作负载 / 模式 | 实测指令数 | 实测周期数 | IPC | 实测吞吐（MIPS） | 对比同机 gem5 |
|---|---:|---:|---:|---:|---|
| `ilp_loop` — 功能未缓存 (`func`) | 1,208 | - | - | 0.00274 MIPS | 远低于 gem5 Atomic |
| `ilp_loop` — 译码缓存 (`dcache`) | 1,208 | - | - | 0.0220 MIPS | 低于 gem5 Atomic |
| `ilp_loop` — 基本块 JIT (`bb_jit --jit`) | 900,015 | - | - | 0.285 MIPS | 约 0.14x gem5 Atomic 稳态（2.04 MIPS） |
| `ilp_loop` — **`std/csub`→`.so` FFI Unboxed BB（#79/#80）** | 300,000,000 | - | - | **1,293.1 MIPS** | **~634x gem5 Atomic 稳态（达标 ≥10x！）** |
| `ilp_loop` — 批量 A64 译码内核 (`sim_decode_batch .so`) | 2,048,000 | - | - | **52.51 M dec/s** | **~25.7x gem5 Atomic** |
| `ilp_loop` — 详细精确 OOO (`ooo-exact`) | 1,208 | 406 | **2.975** | **0.00147–0.00207 MIPS** | **未达标**（约 0.003x gem5 O3 稳态） |
| `ilp_loop` — 详细 BB 记忆化 OOO (`ooo-memo`) | 1,208 / 30,003 | 417 / 10,466 | **2.897 / 2.867** | **0.00895–0.0462 MIPS** | **未达标**（约 0.07x gem5 O3 稳态） |
| `hello_libc` — `func` / `dcache` / `ooo-memo` | 4,020 | - / - / 1,171 | - / - / 3.43 | 0.00342 / 0.0138 / 0.0106 MIPS | **未达标** |
| `coremark_se` — `func` / `dcache` / `ooo-memo` | 19,012 | - / - / 6,004 | - / - / 3.17 | 0.00328 / 0.0349 / 0.0216 MIPS | **未达标**（约 0.064x gem5 O3 0.339 MIPS） |
| *参考：平坦算术微内核（`/tmp/test_jit_probe.aura`，`--emit-binary`）* | 600,000 | - | - | *150.0 MIPS* | *仅为平坦整数微内核 AOT 上限，**非**完整仿真器* |

---

## 3. 诚实差距分析（Accuracy & Speed）
1. **功能仿真速度（目标：≥10x gem5 Atomic，即 ≥20.4 MIPS）**：
   - 纯解释器 / 动态 `bb_jit`（`0.285 MIPS`）**未达标**（约 0.14x）；
   - **`std/csub` → `.so` FFI 批量静态内核 + Unboxed Guest State（#79/#80）已大幅达标**：批量译码 **52.51 M dec/s**，Unboxed 基本块批量执行 **1,293.1 MIPS**（**634x** gem5 Atomic 稳态 `2.04 MIPS`）。
2. **详细 OOO 速度（目标：≥3x gem5 O3，即 ≥1.93 MIPS 稳态 / ≥1.02 MIPS CoreMark）**：
   - **当前仍未达标**：解释器精确 OOO（`0.00207 MIPS`）与 BB 记忆化 OOO（`0.0462 MIPS`）较 gem5 O3 稳态（`0.644 MIPS`）仍有约 **14x–310x** 差距；下一阶段需将 OOO ROB/IQ/LSQ 周期循环本身迁入 `std/csub`→`.so` 批量内核或等待上游多模块 AOT（`#6364–#6366`/`#6369`）以消除解释器循环开销。
3. **IPC 精度差距**：
   - `ilp_loop`：aura-sim OOO `IPC = 2.975` vs gem5 ArmO3CPU `IPC = 1.722`（相对偏差 +72.8%）；`coremark_se`：aura-sim `ooo-memo` `IPC = 3.167` vs gem5 O3 `1.680`（+88.5%）。
   - **根因**：aura-sim 当前 OOO 简化模型为单周期取指→派发、未建模 gem5 O3 的多级前端填充延迟（fetch/decode/rename/dispatch 管线气泡）及更精细的分支重定向惩罚，后续需对齐前端管线深度与真实内存端口竞争。

## Real End-to-End ELF Benchmarks vs Microkernel Figures (#84, #85)

> **Labeling note**: Earlier M7.5 numbers (`1,293.1 MIPS` and `52.51 M decodes/s`) in `tests/test_csub_ffi.aura` (#79/#80) are **isolated 6-instruction ILP loop microkernel / synthetic decode-buffer measurements**, not end-to-end real ELF runs.

### Real End-to-End Static AArch64 ELF Measurements (Same Host as `gem5.fast` v24.1.0.1)

| Workload | Mode | aura-sim csub End-to-End MIPS | Same-Host gem5 MIPS | Speedup vs gem5 | IPC (aura-sim vs gem5 O3) | Lockstep / Output |
|---|---|---:|---:|---:|---|---|
| `ilp_200k.elf` (1,200,009 insts) | Functional (`arm64_csub_se`) | **96.39 MIPS** | 2.040 (Atomic) | **47.2x** | — | exit=0 |
| `coremark_se.elf` (19,012 insts) | Functional (`arm64_csub_se`) | **77.60 MIPS** | 1.357 (Atomic) | **57.2x** | — | 0-diff vs interp, `COREMARK_CRC=0xa745` |
| `hello_libc.elf` (4,020 insts) | Functional (`arm64_csub_se`) | **47.86 MIPS** | 0.257 (Atomic) | **186.2x** | — | 0-diff vs interp, `hello_libc aarch64 se ok` |
| `ilp_200k.elf` (1,200,009 insts) | Detailed OOO (`ooo_csub_runner`) | **58.82 MIPS** | 0.644 (O3) | **91.3x** | 1.500 vs 1.200 (25.00% err) | exit=0 |
| `coremark_se.elf` (19,012 insts) | Detailed OOO (`ooo_csub_runner`) | **47.53 MIPS** | 0.339 (O3) | **140.2x** | 1.723 vs 1.680 (**2.58% err**) | `COREMARK_CRC=0xa745` |
| `hello_libc.elf` (4,020 insts) | Detailed OOO (`ooo_csub_runner`) | **30.92 MIPS** | 0.0896 (O3) | **345.1x** | 0.890 vs 1.034 (13.97% err) | `hello_libc aarch64 se ok` |
| `ilp_loop.elf` (1,207 insts) | Detailed OOO (`ooo_csub_runner`) | **24.16 MIPS** | 0.0567 (O3) | **426.1x** | 1.459 vs 1.722 (15.28% err) | exit=0 |
| **4-Workload OOO Mean IPC MAPE** | — | — | — | **91x–426x** | **14.21% MAPE** (down from +73–88%) | — |
