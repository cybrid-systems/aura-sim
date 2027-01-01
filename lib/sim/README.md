# lib/sim

aura-sim 核心库模块划分（纯 Aura 实现，无第三方依赖）：

| 模块 | 路径 | 职责 |
|---|---|---|
| `test` | `lib/sim/test.aura` | 最小测试断言与汇总辅助（配合 `aura test`） |
| `kernel` | `lib/sim/kernel.aura` | 确定性事件内核、4 叉堆事件队列、时钟域、每组件 PRNG 子流 |
| `bus` | `lib/sim/bus.aura` | aura bus：带时间戳事务、类型化端口、链路延迟与带宽、信用/重试反压 |
| `component` | `lib/sim/component.aura` | 组件模型、组件树、生命周期状态机、策略插槽与契约检查 |
| `dsl` | `lib/sim/dsl.aura` | 配置 DSL（`defcomponent`、`defsystem`、`instance`、`connect`、`experiment`） |
| `stats` | `lib/sim/stats.aura` | 统计（计数器、累加器、直方图、分布、公式）与事件追踪 / Chrome Trace JSON |
| `determinism` | `lib/sim/determinism.aura` | 确定性哈希与多轮回归校验 |
| `isa` | `lib/sim/isa.aura` | 指令集接口与译码/执行框架（M1 ARM64 / M8 RV64GC） |
| `dram` | `lib/sim/dram.aura` | 周期级内存控制器与 DRAM 模型（M3） |
| `pim` | `lib/sim/pim.aura` | PIM 计算单元与命令接口（M5） |
| `dse` | `lib/sim/dse.aura` | 演化式设计空间探索框架（M6） |

> 注：`lib/sim/bus.aura` 是仿真时钟上的组件事务互联总线，与 Aura 标准库的本机工具总线 `std/bus` 无关。
