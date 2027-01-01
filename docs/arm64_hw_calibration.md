# 真实 ARM64 硬件校准报告（#57）

## 1. 环境与阻塞项诚实说明
- **当前主机（box）**：`x86_64` 架构且无 `perf`，用户 Parallels ARM64 VM 当前**离线**，因此尚无法直接在真实 ARM64 硬件上执行 `perf stat` 采集实机 PMU 计数。
- **已交付资产**：
  - `lib/sim/hw_calibrate.aura`：面向 L1D/L2/DRAM 延迟与分支误预测惩罚的微基准参考模型（ARM Neoverse-N1 / Kunpeng-920 TRM 公开参考值）及整数周期参数拟合器；
  - `tests/test_hw_calibrate.aura`：校准前后 MAPE 误差下降验证（默认未校准模型 MAPE **36.4%** → 校准后 **0.0%**）。
- **待 ARM64 实机上线后的一键采集命令**：
  ```bash
  perf stat -e cycles,instructions,L1-dcache-loads,L1-dcache-load-misses,branch-misses ./arm64_microbench
  ```
