# aura-sim

下一代 CPU 全系统仿真平台，用 [Aura](https://github.com/cybrid-systems/aura) 构建，首先支持 ARM64（AArch64）：模块化微架构组件、默认最快精确路径（**4-heldout vs gem5 v24.1 O3 MAPE 2.37%–2.43%，599–831 MIPS**）与 AI 原生设计空间探索（**12 配置 × 4 留出集 0.41 s，比同机 gem5 快 249×，Spearman 0.984**）。

## 快速开始（零模式标志单入口）

```sh
# CLI 一键运行（默认最快精确路径，输出 IPC/CPI 分解、Cache/BP 统计、gem5 误差带与单一 MIPS）
./bin/aura-sim workloads/arm64/coremark_1m.elf
```

Aura API：

```scheme
(require "lib/sim/run" all:)
(display (sim:format-report (sim:run "workloads/arm64/coremark_1m.elf")))
```

## 12 配置 DSE 扫描（Functional-Once / Timing-Many）

```sh
aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_dse_sweep.aura
```

## 验证与文档

- 确定性 CI 测试（零墙钟断言）：`tests/test_single_entry.aura`、`tests/test_dse_relative_fidelity.aura`、`tests/test_host_crc_matrix.aura`、`tests/test_ooo_btb_loop_bp.aura`
- [基准数据与 gem5 对标报告](docs/benchmarks.md)
- [整体设计](docs/design.md)
- [路线图](docs/roadmap.md)
- [模块划分](lib/sim/README.md)
