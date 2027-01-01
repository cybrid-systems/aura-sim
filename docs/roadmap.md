# aura-sim 路线图

整体设计见 [design.md](design.md)。每个里程碑对应一组 GitHub issue，issue 中写明目标、范围、验收标准和依赖。

| 里程碑 | 目标 | 交付 |
|---|---|---|
| M0 骨架、事件内核与 aura bus | 搭好仓库骨架、确定性事件内核、aura bus、组件模型、配置 DSL、统计与追踪 | 能用配置 DSL 搭一个由若干玩具组件经 bus 互联的系统，重复运行结果逐字节一致 |
| M1 RV64 功能 SE 模式 | RV64GC ISA DSL、ELF 加载、系统调用代理、功能执行 | SE 模式正确运行静态链接的 RV64 程序，结果对照 spike/QEMU |
| M2 时序核与 cache 层级 | 顺序核、乱序核、cache、MESI/MOESI、策略插槽与热替换 | 时序模式跑通 SE 负载，输出 IPC/MPKI，运行中热替换预测器 |
| M3 DRAM 子系统 | 周期级内存控制器与 DRAM 设备、时序数据表、刷新、RowHammer 防护、能耗、可演化调度器 | 接入 cache 层级，与 Ramulator2/DRAMsim3 对照 |
| M4 全系统 | MMU、设备、OpenSBI + Linux 启动、功能/时序切换、检查点 | 启动 Linux 到用户态，支持检查点和模式切换 |
| M5 PIM | bank/channel 级 PIM 单元、PIM 命令 DSL、主机接口、计量与对比 | PIM 与纯 CPU 方案在同一负载上对比 |
| M6 演化 DSE | 演化循环、LLM 提议、沙箱评估、多目标、实验记录 | LLM 自动演化预测器/预取器/调度器并给出 Pareto 前沿 |
| M7 性能与验证 | 功能模式 JIT/AOT、PDES 并行、SimPoint、确定性回放、与 gem5 对照 | 达到性能目标，给出与 gem5 的对照报告 |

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
```

## 贯穿各里程碑的要求

- 纯 Aura 实现，不引入第三方库。
- 标识符不带 issue 编号。
- 每个里程碑都有确定性回归测试：同一输入重复运行结果一致。
- 性能相关的改动附带前后测量数据。
