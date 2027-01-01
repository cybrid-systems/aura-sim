# 真实 ARM64 硬件校准报告（#57）

## 1. 现状与阻塞项诚实说明（保持 OPEN）
- **参数拟合 ≠ 硬件验证**：`lib/sim/hw_calibrate.aura` 中将参数拟合到公开 ARM Neoverse-N1 / Kunpeng-920 TRM 参考值得到 0.00% MAPE，**仅属于参数拟合（fitting），不是真实硬件验证（validation）**。真正的校准与验证必须在真实 ARM64 硬件上采集 `perf` PMU 计数，并在**训练集（拟合工作负载）与留出集（held-out 验证工作负载）分离**的条件下报告留出集误差。
- **Parallels ARM64 VM 实测结果（2027-01-01）**：
  已在用户的 Apple Silicon Parallels Debian ARM64 虚拟机（`Linux debian-13-6 6.12.123+deb13-arm64 aarch64`，`perf_event_paranoid = 1`）上实测：
  ```
  $ perf stat -e cycles,instructions,branch-misses,L1-dcache-load-misses -- /bin/true
    <not supported>      cycles
    <not supported>      instructions
    <not supported>      branch-misses
    <not supported>      L1-dcache-load-misses
  ```
  Parallels 虚拟化环境**未向 Linux guest 透传硬件 PMU 计数器**，因此无法在当前 VM 上获取真实硬件 `cycles` / `instructions` / `branch-misses` / `L1-dcache-load-misses` 计数。
- **结论**：**#57 保持 OPEN**，待具备硬件 PMU 访问能力的裸机 ARM64 服务器/开发板（如 Kunpeng / Neoverse / Raspberry Pi 5 / Graviton 等）可用时，执行真实 `perf stat` 采集并完成训练集拟合 + 留出集误差验证。
