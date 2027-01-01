# aura-sim 路线图

整体设计见 [design.md](design.md)。每个里程碑对应一组 GitHub issue，issue 中写明目标、范围、验收标准和依赖。

| 里程碑 | 目标 | 交付 |
|---|---|---|
| M0 骨架、事件内核与 aura bus | 搭好仓库骨架、确定性事件内核、aura bus、组件模型、配置 DSL、统计与追踪 | 能用配置 DSL 搭一个由若干玩具组件经 bus 互联的系统，重复运行结果逐字节一致 |
| M1 ARM64 功能 SE 模式 | AArch64（ARMv8-A/v9-A 基线，A64）ISA DSL、ELF 加载、系统调用代理、功能执行 | SE 模式正确运行静态链接的 AArch64 程序，结果对照 QEMU aarch64 |
| M2 时序核与 cache 层级 | 顺序核、乱序核、cache、MESI/MOESI、策略插槽与热替换 | 时序模式跑通 SE 负载，输出 IPC/MPKI，运行中热替换预测器 |
| M3 DRAM 子系统 | 周期级内存控制器与 DRAM 设备、时序数据表、刷新、RowHammer 防护、能耗、可演化调度器 | 接入 cache 层级，与 Ramulator2/DRAMsim3 对照 |
| M4 ARM64 全系统 | EL0/EL1 异常模型、stage-1 MMU/TLB（4KB granule）、PL011、GICv3、generic timer、PSCI、virtio-mmio、设备树、直接启动 Linux、功能/时序切换、检查点 | ARM64 Linux 直接启动到用户态，支持检查点和模式切换 |
| M5 PIM | bank/channel 级 PIM 单元、PIM 命令 DSL、主机接口、计量与对比 | PIM 与纯 CPU 方案在同一负载上对比 |
| M6 演化 DSE | 演化循环、LLM 提议、沙箱评估、多目标、实验记录 | LLM 自动演化预测器/预取器/调度器并给出 Pareto 前沿 |
| M7 性能与验证 | 功能模式 JIT/AOT、PDES 并行、SimPoint、确定性回放、与 gem5 ARM 对照、ARM64 硬件性能计数器校准 | 达到性能目标，给出与 gem5 ARM 和真实 ARM64 硬件的对照报告 |
| M8 RISC-V RV64GC 支持 | 通过 ISA 接口以插件形式接入 RV64GC：ISA DSL、SE 模式、特权架构与 Sv39、CLINT/PLIC、OpenSBI + Linux 启动 | RV64GC 程序在 SE 模式下运行，并能启动 OpenSBI + Linux，复用 cache、DRAM、PIM 组件 |
| M9 灵衢 UB 总线仿真 | 参考华为灵衢（UnifiedBus）规范：UB 协议栈各层作为 aura bus 组件、内存语义远端访问与 URMA、UMMU、交换机与 nD-FullMesh/UB-Mesh 拓扑、接入 ARM64 全系统与内存池化、多节点 PDES、对照 OpenURMA 与 ns-3-ub | 两节点 ARM64 系统经 UB 完成远端 load/store 与 URMA 访问，给出延迟分解，并与参考实现和公开数字对照 |

## 依赖关系

```mermaid
flowchart LR
  M0 --> M1 --> M2 --> M3
  M2 --> M4
  M3 --> M4
  M3 --> M5
  M2 --> M6
  M4 --> M7
  M5 --> M6
  M6 --> M7
  M4 --> M8
  M4 --> M9
  M3 --> M9
  M7 --> M9
  M6 -.->|UB 路由、拥塞控制、拓扑 DSE| M9
```

## 贯穿各里程碑的要求

- 纯 Aura 实现，不引入第三方库。
- 标识符不带 issue 编号。
- 每个里程碑都有确定性回归测试：同一输入重复运行结果一致。
- 性能相关的改动附带前后测量数据。
