# gem5 ARM 对照验证报告（#56）

## 1. 环境与阻塞项诚实说明
- **当前主机（box）**：`x86_64` Linux（8 核、15 GiB RAM），未安装 `gem5` 或 `scons`。
- **用户卸载主机（MacBook Pro / Parallels ARM64 VM / `angel`）**：截至 2027-01-01 处于**离线状态（`connected: false`）**，因此本轮无法在用户 VM 或 `angel` 上编译运行真实 gem5 二进制并采集同机实测数据。
- **已交付资产**：
  - `lib/sim/gem5_validate.aura`：对齐的 gem5 ARM O3 配置模型、标准 `stats.txt` 解析器与 IPC/MIPS 对比引擎；
  - `tests/test_gem5_validate.aura`：端到端对比验证测试；
  - 待用户 MacBook Pro 重新上线后，可按单机卸载规范（仅在 VM 或 `angel` 其中一台使用 GCC 与自适应 `-j` 构建 gem5）运行对齐的 ARM SE 脚本并直接将真实 `m5out/stats.txt` 导入 `gem5:parse-stats-text` 生成同机实测表。

## 2. aura-sim 实测数据与目标差距（诚实汇报）
在 box（GCC Release `-O3`）上实测的 aura-sim 各模式吞吐与 gem5 典型同级参考量级对比如下：

| 仿真模式 | aura-sim 实测吞吐 | 目标（vs gem5） | 当前状态与差距说明 |
|---|---:|---|---|
| 功能仿真 `bb_jit`（interp / `--jit`） | **0.253 / 0.285 MIPS** | ≥10x gem5 Atomic（约 20–100 MIPS） | **未达标**（解释器/动态 eval 开销）；但静态 `aura --emit-binary` 原生 AOT 实测已达 **150.0 MIPS**，待上游 `#6364–#6366`/`#6369` 合入解锁完整模块 AOT 后可达标 |
| 详细 OOO（基线 `ooo:run!`） | 0.00165 MIPS (1,645 inst/s) | ≥3x gem5 O3（约 0.3–1.5 MIPS） | **未达标** |
| 详细 OOO（配置特化 + 精确空闲跳过） | **0.00207 MIPS** (2,070 inst/s, 0% 误差) | ≥3x gem5 O3 | **未达标**（较基线 +26%，仍受解释器循环主导） |
| 详细 OOO（BB 时序记忆化） | **0.0462 MIPS** (46,158 inst/s, 3.49% IPC 误差) | ≥3x gem5 O3 | **未达标**（较基线 **28.1x**，距原生 C++ gem5 O3 仍有约 1 个数量级差距，需完整模块 AOT 消除解释器开销） |
