# aura-sim 性能架构设计与自优化迭代规划（docs/perf_architecture.md）

> 本文档制定 `aura-sim` 利用 **Aura 原生能力**（`std/csub` → `.so` FFI、Unboxed `bytes`/`u64` Guest State、宏/Quasiquote 配置特化、`std/evo-*` RSI 栈与 `lib/contrib/aura-evo-algos` 智能进化算法库）稳步提升功能仿真与详细 OOO 时序仿真吞吐的总体架构、正确性保障、风险回退与分阶段迭代计划。**不引入任何第三方库、不依赖 FPGA/KVM，保持单一 Aura 源码真值（Single Source of Truth）。**

---

## 1. 当前瓶颈画像（实测基线，box x86_64 GCC Release -O3）

| 仿真层级 / 模式 | 当前实测吞吐 | 瓶颈根因 | 备注 |
|---|---:|---|---|
| 功能仿真（未缓存逐条解释） | `5,450 inst/s` (0.0055 MIPS) | 每条指令重复位域解码 + 闭包分派 + 寄存器向量装箱 | `cpu:step!` 基线 |
| 功能仿真（`bb_tcache` 基本块缓存） | `47,900–116,200 inst/s` (0.048–0.116 MIPS) | 消除逐指令解码，但寄存器读写与标志位计算仍在解释器内装箱执行 | 多 BB / 紧凑循环 |
| 功能仿真（`bb_jit`，interp / `--jit`） | `253,453 / 284,544 inst/s` (0.253 / 0.285 MIPS) | 仍存在动态 `eval` 编译闭包开销与解释器边界调用 | 较未缓存 52.2x |
| 详细 OOO 基线（`ooo:run!`） | `1,645 inst/s` (0.00165 MIPS) | 每周期 `sim:schedule` 堆调度 + 配置向量查找 + ROB 列表遍历 | 4-way ILP 1,203 insts |
| 详细 OOO（配置特化 + 精确空闲跳过） | `2,070 inst/s` (0.00207 MIPS) | 消除无总线事务时的事件队列开销（0.00% 周期误差），但 ROB/IQ/Cache/DRAM 检查仍在解释器内循环 | 较基线 +25.8% |
| 详细 OOO（BB 时序记忆化） | `46,158 inst/s` (0.0462 MIPS) | 稳态循环复用标定 CPI（3.49% IPC 误差，0% 架构误差），执行速度受限于功能侧解释器吞吐 | 较基线 28.1x |
| 静态平坦算术微内核（`aura --emit-binary`） | `150,000,000 inst/s` (**150.0 MIPS**) | **仅代表平坦整数循环微内核（`/tmp/test_jit_probe.aura`，600k 次整数累加）的原生 AOT 上限，并非完整仿真器吞吐** | 证明 Aura 原生 C 编译潜力 |

**核心结论**：
1. 解释器内逐指令/逐周期的**位域解码、TLB/Cache Tag 查找、DRAM 时序检查、寄存器与 NZCV 装箱**占据 85%+ CPU 时间。
2. 在不等待上游多模块全量 AOT（`#6364–#6366`/`#6369`）的前提下，Aura 已内置 `std/csub`（无运行时 C 子集）+ `std/cbuild`（内容寻址 `.so` 编译缓存）+ `std/ffi`（`c-load`/`c-func`），可将热点静态内核直接以原生 C 速度运行，同时保持 100% 纯 Aura 单一源码！

---

## 2. 目标架构

### 2.1 `std/csub` → `.so` FFI 批量静态内核与 ABI
- **单一源码双执行**：五个热点静态内核均使用 `std/csub` 编写为纯 Aura 文件（`lib/sim/csub_kernels.aura`）：
  1. **A64 批量译码（`csub:decode-batch`）**：一次将基本块内 `N` 条 32-bit 指令字批量译码为紧凑 `u32` 微操作描述符数组；
  2. **softmmu TLB 批量查找（`csub:tlb-lookup-batch`）**：直接映射软件 TLB 批量查表与命中掩码输出；
  3. **Cache Tag / LRU 批量查找（`csub:cache-probe-batch`）**：组相联 Tag 匹配、命中路号与 LRU 矩阵更新；
  4. **DRAM 时序检查（`csub:dram-check-batch`）**：行缓冲命中/冲突与 `tRCD`/`tRP`/`tRAS`/`tCAS` 周期判定；
  5. **位域批量提取（`csub:bitfield-extract-batch`）**：高频指令字段提取。
- **构建与加载**：经 `aura --emit-c --no-runtime` 生成无运行时 ISO C17 源码，由 `std/cbuild` 按内容哈希编译缓存为 `.so`，通过 `std/ffi`（`c-load`/`c-func`，需 `ffi` 权限）加载。
- **批量跨 FFI 边界 ABI（严禁逐指令跨 FFI）**：
  - 每次 FFI 调用处理 **整个基本块（BB）或一批 `N` 次访问（如 `N = 64–1024`）**；
  - 所有输入/输出与持久化状态（TLB 表、Cache Tag/LRU、Guest 寄存器）均以连续 `bytes` 缓冲区指针（`u8*` / `u64*`）传入，避免逐次拷贝与装箱。

### 2.2 Unboxed Guest State 布局（Aura 与 `csub` 共享）
将 AArch64 架构状态放入单个固定 384 字节对齐的 `bytes` 缓冲区（little-endian `u64` 槽位）：
| 字节偏移 | 槽位 | 说明 |
|---:|---|---|
| `0..247` | `X0..X30`（31 × `u64`） | 通用寄存器，零装箱 |
| `248..255` | `SP`（`u64`） | 栈指针 |
| `256..263` | `PC`（`u64`） | 当前程序计数器 |
| `264..271` | `INST_COUNT`（`u64`） | 已执行指令计数 |
| `272..279` | `HALT_FLAG`（`u64`） | 停机与退出码标志 |
| `280..287` | `NZCV_LAZY_OP`（`u64`） | 惰性标志类型（0=有效、1=SUBS、2=ADDS、3=ANDS） |
| `288..295` | `NZCV_LHS`（`u64`） | 惰性标志左操作数 |
| `296..303` | `NZCV_RHS`（`u64`） | 惰性标志右操作数 |
| `304..311` | `NZCV_RES`（`u64`） | 惰性标志结果（仅在 `B.cond`/`CSEL` 时按需物化） |
| `312..319` | `NZCV_MATERIALIZED`（`u64`） | 缓存的 4-bit `NZCV` 掩码 |

### 2.3 宏 / Quasiquote 配置特化
- 通过 Aura 宏与 quasiquote（`lib/sim/spec_macro.aura`）在代码生成期将 `width`、`rob-cap`、`alu/mul/mem-cap`、`cache sets/ways/line-bits` 等微架构配置直接展开为内联常量、定长循环展开与特化掩码，消除热路径所有配置结构体查询与动态分支；与通用模型保证 **0.00% 周期误差**。

### 2.4 分层执行路径（Tiered Execution Path）
```
Tier 0: 解释器逐条执行 (cpu:step!) — 冷代码 / 首次执行 / 异常精确回退
   ↓ (执行次数 >= hot-bb-threshold)
Tier 1: 基本块翻译缓存 (bb_tcache / decode_cache) — 缓存译码 + 直接块链接
   ↓ (启用 FFI & 批处理阈值满足)
Tier 2: std/csub → .so 批量原生内核 — 共享 Unboxed bytes 状态，整块/整批跨 FFI
   ↓ (上游 #6364–#6366/#6369 合入后自动解锁)
Tier 3: Aura --jit / --emit-binary 全模块原生编译
```
详细时序侧叠加 **精确配置特化 + 空闲周期跳过**（0% 误差）、**BB 时序记忆化**（<5% IPC 误差，0% 架构误差）与 **SimPoint 采样**（长程序代表区间加权仿真）。

---

## 3. 自优化与智能进化算法闭环

以 **`std/gate` 为唯一 `KEEP`/`ROLLBACK` 决策入口**，结合 `std/evo-*` 与 `lib/contrib/aura-evo-algos` 形成受控演化闭环：

| 算法模块 | 优化目标 / 旋钮 | 作用机制 |
|---|---|---|
| `std/proposer`（grammar + 固定种子 LLM） | 热路径策略函数变体（译码派发、预取、调度、ROB 扫描） | 在语法约束下生成候选变体 |
| `std/evo-core` (`evo:trial`) | 候选沙箱试跑 | 记录目标势能（MIPS）与约束违背计数 |
| `std/evo-meta` | 搜索策略元参数（变异率、探索权重） | 演化搜索本身，**评估器与留出集只读受保护** |
| `std/evo-lifecycle` + `std/hot-strategy` | 胜出变体生命周期（`fast → consolidating → stable`） | 经 `mutate:rebind` 在 tick 边界无中断热替换 |
| `surrogate.aura` | 候选预筛代理模型 | 基于历史评估拟合代理分数，过滤劣质候选，大幅减少全量仿真次数 |
| `pso.aura` / `abc.aura` / `fss.aura` (`std/swarm`) | 连续/整数旋钮：`tcache-size`、`memo-warmup`、`hot-bb-thresh`、`ffi-batch-n`、`pdes-epoch` | 群体智能寻优，输出最优运行参数组合 |
| `hyper-heuristic.aura` | 算子选择（FRRMAB）+ 多种子竞赛（irace 风格） | 动态把算力分配给当前高收益变异算子并淘汰统计显著较差配置 |
| `moead.aura` + `pareto.aura` | 多目标权衡：**MIPS ↑、IPC 误差 ↓、内存占用 ↓** | MOEA/D 分解搜索 + Hypervolume 指标量化前沿提升 |
| `qd.aura` (MAP-Elites) | 工作负载类别特化变体档案库（ILP / 依赖链 / 访存密集 / 分支密集） | 在行为特征网格中为每类工作负载保留最优特化仿真器变体 |
| `algo-select.aura` / `portfolio.aura` | 运行期自动变体选择 | 根据工作负载 BBV/指令混合特征自动路由至最优变体 |
| `negative.aura` | 行为向量异常检测 | 在锁步硬不变量之外，拒绝周期分布/缓存行为发生异常漂移的候选 |

- **硬不变量（`std/gate` 强制）**：
  1. 架构状态锁步误差 = **0**；
  2. CoreMark CRC16 校验值 = **100% 精确匹配**；
  3. 留出集（held-out workloads：独立于训练基准的验证程序集）上势能（MIPS）不退化且异常检测通过。

---

## 4. 正确性保障策略
1. **双执行锁步（Dual-Run `csub`）**：同一份 `std/csub` 源码既可由 Aura 解释器直接执行，又可编译为 `.so` 经 FFI 执行，所有单元测试强制逐项比对两者输出 **0 差异**。
2. **功能/时序锁步（Lockstep）**：详细 OOO 与特化/记忆化模型均与参考功能 CPU 逐指令比对寄存器与内存写入。
3. **端到端工作负载 CRC**：静态 AArch64 `coremark_se.elf`、`hello_libc.elf`、`ilp_loop.elf` 在所有优化层级与 gem5 SE 模式下输出完全一致的校验和与退出码。

---

## 5. 风险与回退机制
| 风险 | 缓解与回退方案 |
|---|---|
| `std/ffi` 在受限沙箱下未授予 `ffi` 权限或 `.so` 编译失败 | 自动降级回纯 Aura 解释器执行同一份 `csub` 源码（零功能缺失，仅性能回落） |
| FFI 批大小过小导致跨边界开销抵消原生加速 | 通过 `pso`/`abc` 调优 `ffi-batch-n`，仅在批大小 ≥ 阈值时走 FFI 路径 |
| 自优化候选在训练集上过拟合 | 强制在独立留出集评估并通过 `std/gate` + `negative.aura`，未通过即 `ROLLBACK` |
| 上游 AOT/JIT 问题（`#6364–#6366`/`#6369`）尚未合入 | 不依赖多模块 AOT，Tier 2（`csub`→`.so`）独立可交付；上游合入后无缝叠加 Tier 3 |

---

## 6. 迭代计划与对标 gem5 可量化目标（Milestone M7.5）

| 迭代 | 对应 Issue | 核心交付 | 验收标准与预期 MIPS（对标同机 gem5） |
|---|---|---|---|
| **Iter 1** | **#79 + #80** | `std/csub`→`.so` 5 大批量静态内核 + Unboxed `bytes`/`u64` Guest State + 惰性 NZCV | 双执行 0 差异；CoreMark CRC 精确；批量内核吞吐较解释器 **≥10x**；功能仿真向 **≥1–5 MIPS** 推进，详细模式向 **≥0.05–0.15 MIPS** 推进 |
| **Iter 2** | **#81** | 宏/Quasiquote 配置特化 OOO 与 Cache 模型生成器 | 与通用模型 **0.00% 周期误差**；详细精确 OOO 吞吐在 Iter 1 基础上再提升 **≥1.3–2.0x** |
| **Iter 3** | **#82** | `std/proposer` + `std/gate` + `std/evo-core`/`meta`/`lifecycle` + `std/hot-strategy` RSI 闭环 | 训练集与留出集 0 锁步差异、CoreMark CRC 精确；留出集实测正向 MIPS 增益 |
| **Iter 4** | **#83** | `lib/contrib/aura-evo-algos` 全栈集成（`surrogate`/`pso`/`abc`/`fss`/`hyper-heuristic`/`moead`+`pareto`/`qd`/`algo-select`/`portfolio`/`negative`） | 逐算法量化实测收益（代理筛减评估次数、群体旋钮 MIPS 增益、Hypervolume 提升、MAP-Elites 覆盖率、异常拦截率），全量通过 `std/gate` 留出集验证 |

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
