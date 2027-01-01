# aura-sim 整体设计

> 用 [Aura](https://github.com/cybrid-systems/aura) 打造的下一代 CPU 全系统仿真平台：模块化能力组件，经 aura bus 互联，DRAM 与 PIM 是一等公民，设计空间探索由 AI 原生驱动。
>
> 文中标注 **（提议）** 的 API、语法和组件名是 aura-sim 计划新增的，目前并不存在；未标注的 Aura 原语和命令行选项是 Aura 现有的能力。所有性能数字都是**目标**，不是实测结果。

## 目录

1. [定位与差异化](#1-定位与差异化)
2. [总体架构](#2-总体架构)
3. [事件内核](#3-事件内核)
4. [aura bus](#4-aura-bus)
5. [组件模型与生命周期](#5-组件模型与生命周期)
6. [配置 DSL](#6-配置-dsl)
7. [统计与追踪](#7-统计与追踪)
8. [功能与时序分离](#8-功能与时序分离)
9. [全系统仿真](#9-全系统仿真)
10. [DRAM 子系统](#10-dram-子系统)
11. [PIM 与新硬件](#11-pim-与新硬件)
12. [设计空间探索与演化](#12-设计空间探索与演化)
13. [验证与精度](#13-验证与精度)
14. [性能目标](#14-性能目标)
15. [风险与对策](#15-风险与对策)
16. [工程约束](#16-工程约束)
17. [术语](#17-术语)

---

## 1. 定位与差异化

### 1.1 要解决的问题

gem5 是学界和工业界最常用的体系结构仿真器，但它的形态停留在上一代：

| 痛点 | 具体表现 |
|---|---|
| 三套语言叠加 | 模型用 C++，配置用 Python，ISA 用单独的 ISA DSL；改一条指令或一个配置项要跨三种语言 |
| 改模型要重编译 | 改一个分支预测器或替换策略，要重新编译 C++，常常要几十分钟 |
| 单线程事件队列 | 事件队列基本是单线程，多核全系统仿真难以利用多核宿主机 |
| DSE 靠外部脚本 | 设计空间探索靠外部脚本扫参数，只能调参数，不能自动探索“代码级”的新策略 |
| 内存与新硬件靠拼接 | DRAM 细节依赖外接 Ramulator/DRAMsim，PIM 等新硬件要自己打补丁拼接 |

Ramulator2、DRAMsim3 专注 DRAM，精度高但只是内存子系统；ChampSim 是 trace 驱动的 cache/预取研究工具，没有全系统；Sniper 快但精度和可扩展的模型体系有限；SST 强调组件化和并行，但组件仍是 C++，配置与模型分离；QEMU 是功能仿真，速度快但没有时序。

### 1.2 aura-sim 的定位

**一个用 Aura 写成的全系统仿真平台**：从 ISA 描述、微架构模型、DRAM/PIM 到实验配置，全部用同一种 Lisp 写；组件是带显式权限的沙箱模块；组件之间用 aura bus 传带时间戳的事务；微架构组件可以在仿真运行中热替换；LLM 可以在沙箱里直接演化组件代码。

### 1.3 差异化

1. **一套语言贯穿到底（Lisp 宏 DSL）。** ISA 描述、译码、流水线、一致性协议、DRAM 时序表、PIM 命令、实验配置都是 Aura 的 S 表达式，用宏（`define-syntax`）定义领域语法。代码即数据，所以模型可以被程序读取、改写和演化，不需要单独的 ISA DSL 和 Python 配置层。
2. **运行中热替换微架构组件。** 分支预测器、替换策略、预取器、内存调度器都是命名的策略函数，运行中用 `mutate:rebind` 换掉实现，不重启、不重编译；配合 `serialize-workspace` 检查点，可以在同一个现场上对比 N 个策略。Aura 标准库 `std/hot-strategy` 已经提供了“快照—替换—失败回滚”的模式，aura-sim 在此之上封装仿真组件的热替换。
3. **AI 原生的设计空间探索。** 用 Aura 的演化循环（`evo:trial` 对候选做 KEEP/ROLLBACK）让 LLM 生成预测器、预取器、内存调度器、PIM 卸载划分的**代码变体**，而不只是参数组合；按 IPC、MPKI、能耗、面积等目标打分。候选代码在能力沙箱中运行，只能使用被授予的能力，这是安全边界。
4. **开发期解释执行，长跑期 JIT/AOT。** 调模型时用解释器或 `--ir` 改完即跑；长跑实验用 `--jit`，或用 `emit-c`/`emit-binary` 做 AOT，让热路径逼近原生代码。
5. **并行仿真路径。** 每个核、每个组件是一个仿真实体，bus 传带时间戳的消息，后期用 Aura 的 fiber（`fiber:spawn`）和 channel（`channel:send`/`channel:recv`）做并行离散事件仿真（PDES），摆脱单线程事件队列的瓶颈。
6. **能力隔离的第三方 IP 模型。** 第三方组件以受限权限加载：Aura 的沙箱预设（`--preset dev|ci|prod`）加 `--grant` 显式授权（如 read、write、ffi、network）。IP 模型拿不到它不需要的能力，便于建立可信的组件库，也契合信创场景。
7. **DRAM 与 PIM 一等公民。** 周期级内存控制器和 DRAM 设备内建，DDR5/LPDDR5/HBM3 时序是数据表；PIM 单元作为 bus 组件挂在 bank 或 channel 上，可以和纯 CPU 方案在同一平台直接对比。

### 1.4 与现有工具对比

| 能力 | gem5 | Ramulator2 / DRAMsim3 | ChampSim | Sniper | SST | QEMU | aura-sim（目标） |
|---|---|---|---|---|---|---|---|
| 全系统启动 Linux | 是 | 否 | 否 | 部分 | 经集成 | 是 | 是（M4） |
| 详细时序核 | 是 | 否 | trace 驱动 | 是 | 经集成 | 否 | 是（M2） |
| 周期级 DRAM | 外接 | 是 | 简化 | 简化 | 经集成 | 否 | 内建（M3） |
| PIM 建模 | 补丁 | 部分 | 否 | 否 | 部分 | 否 | 内建（M5） |
| 模型语言 | C++ + Python + ISA DSL | C++ | C++ | C++ | C++/Python | C | Aura 一种 |
| 运行中换组件 | 否 | 有限 | 否 | 否 | 否 | 否 | 是 |
| LLM 演化组件代码 | 否 | 否 | 否 | 否 | 否 | 否 | 是（M6） |
| 并行事件仿真 | 有限 | 否 | 否 | 是 | 是 | 是（TCG 多线程） | 后期（M7） |
| 组件沙箱隔离 | 否 | 否 | 否 | 否 | 否 | 否 | 是 |

表中对其他工具的描述是概括性的，用于说明定位。

---

## 2. 总体架构

```mermaid
flowchart TB
  subgraph UX["实验与探索层"]
    CFG["配置 DSL<br/>(Aura S 表达式)"]
    EVO["演化 DSE<br/>evo:trial + LLM 提议"]
    STATS["统计 / 追踪 / 报告"]
  end

  subgraph K["仿真内核"]
    CLK["全局仿真时钟"]
    EQ["确定性事件队列<br/>(后期: PDES + fiber)"]
    CKPT["检查点 / 回放<br/>serialize-workspace"]
  end

  subgraph BUS["aura bus"]
    TXN["带时间戳事务"]
    PORT["类型化端口<br/>req / resp / snoop / dma"]
    BP["反压与信用"]
  end

  subgraph COMP["能力组件（沙箱模块）"]
    CORE["核: 顺序 / 乱序"]
    MMU["MMU / TLB / 页表遍历"]
    CACHE["cache 层级 + 一致性"]
    NOC["片上网络"]
    MC["内存控制器"]
    DRAM["DRAM 设备<br/>DDR5 / LPDDR5 / HBM3"]
    PIM["PIM 单元"]
    DEV["设备: PL011 / GICv3 / generic timer / virtio-mmio / DMA"]
  end

  subgraph EXEC["执行引擎"]
    ISA["AArch64 ISA DSL<br/>(后期: RV64GC)"]
    FUNC["功能模式<br/>解释 / JIT / AOT"]
    TIME["详细时序模式"]
  end

  CFG --> K
  CFG --> COMP
  EVO -->|mutate:rebind 热替换| COMP
  K --> BUS
  BUS --- COMP
  ISA --> FUNC
  ISA --> TIME
  FUNC <-->|切换| TIME
  COMP --> STATS
  CKPT --- COMP
```

分层原则：

- **内核只管时间和顺序**：时钟、事件队列、确定性、检查点。内核不理解任何硬件语义。
- **bus 只管传输**：事务、端口、延迟、带宽、反压。bus 不理解请求的含义。
- **组件只管行为**：每个组件是一个状态机，通过端口收发事务，通过统计接口上报。
- **DSL 只管描述**：ISA、配置、时序表、PIM 命令都是数据，由宏展开成组件和内核调用。

---

## 3. 事件内核

### 3.1 时间模型

- 全局仿真时钟以 **tick** 为单位，tick 是所有时钟域周期的最小公倍数的约数；每个时钟域（核、NoC、内存控制器、DRAM 命令总线）有自己的周期长度（以 tick 计）。**（提议）** `(sim:now)` 返回当前 tick。
- 事件是 `(tick, priority, seq, target, payload)`：`priority` 区分同一 tick 内的阶段（例如先处理响应、再处理请求、最后做状态提交），`seq` 是全局单调递增的入队序号，保证同一 tick、同一优先级的事件顺序完全确定。

### 3.2 确定性调度

- 事件队列用按 `(tick, priority, seq)` 排序的堆或分层时间轮实现，纯 Aura 编写。
- 确定性规则：
  1. 事件的执行顺序只由 `(tick, priority, seq)` 决定，与宿主机调度无关。
  2. 所有随机数来自显式种子的确定性 PRNG，每个组件有自己的子流（由全局种子和组件路径派生）。
  3. 组件不得依赖哈希表遍历顺序、指针地址或宿主时间。
  4. 同一配置、同一种子、同一输入，两次运行的统计和追踪逐字节一致。
- 串行内核是确定性的基准；并行内核（3.4）必须与串行内核产生相同结果。

### 3.3 事件与回调

- **（提议）** `(sim:schedule delay-ticks target event)` 调度事件；`(sim:schedule-at tick target event)` 在绝对时刻调度。
- **（提议）** `(sim:run until)` 运行到指定 tick 或结束条件；`(sim:stop reason)` 请求停止。
- 组件通过事件处理器响应事件，处理器内部不得阻塞宿主线程。

### 3.4 并行离散事件仿真（后期）

- 把系统划分为若干 **LP**（logical process），例如每个核加其私有 cache 为一个 LP，内存控制器和 DRAM channel 各为一个 LP。
- 每个 LP 由一个 fiber 驱动，LP 之间通过 channel 传递带时间戳的消息。
- 同步采用保守策略：每个链路声明 **lookahead**（最小传输延迟），LP 只推进到“所有输入链路上可能到达的最早消息时间”之前，避免回滚。必要时再评估乐观（Time Warp）方案。
- 同一 tick 内跨 LP 的消息按 `(源 LP 编号, seq)` 排序，保证与串行结果一致。
- 并行度自适应宿主机的 CPU 和内存，不写死固定线程数。

---

## 4. aura bus

> 说明：Aura 已有的 `std/bus` 是“本机工具总线”，用于同机多进程围绕活 AST 协同（共享映像、补丁发布、审计）。aura-sim 的 **aura bus** 是仿真组件之间的事务互联，两者名字相近但职责不同；aura-sim 的 bus 在仿真时钟上工作，不依赖宿主的套接字。

### 4.1 事务

一个事务是不可变记录：

| 字段 | 含义 |
|---|---|
| `id` | 全局唯一事务号，用于请求/响应配对和追踪 |
| `kind` | 事务类型：read、write、writeback、upgrade、snoop、invalidate、dma-read、dma-write、pim-cmd 等 |
| `addr` / `size` | 物理地址和大小 |
| `src` / `dst` | 源端口和目的端口 |
| `issue-tick` | 发出时刻 |
| `qos` | 优先级或服务质量类别 |
| `payload` | 数据或命令参数（可选） |
| `meta` | 追踪用的附加信息（PC、指令序号、发起组件） |

### 4.2 类型化端口

- **（提议）** `(defport name role kind)` 声明端口。`role` 是 master、slave 或 peer；`kind` 是端口类型：
  - `req`：请求端口（master 发出，slave 接收）
  - `resp`：响应端口
  - `snoop`：一致性探测端口（双向）
  - `dma`：设备 DMA 端口
  - `cmd`：命令端口（如 PIM 命令、DRAM 命令）
- 连接时做类型检查：`req` 只能连到接受 `req` 的端口，地址宽度、数据宽度、协议版本必须匹配；不匹配在配置阶段报错，而不是运行时出错。
- 端口可以一对一，也可以经交叉开关或 NoC 一对多。

### 4.3 时序与延迟

- 每条链路有固定延迟（tick）和带宽（每周期可传输的字节数或事务数）。
- 链路本身是一个 bus 组件，可以替换为带排队、仲裁的模型（例如 NoC 路由器）。

### 4.4 反压

- 接收方通过 **信用（credit）** 表示还能接收多少事务；发送方信用为零时不能发送，事务留在发送方队列。
- 接收方也可以返回 `retry`，发送方稍后重试；重试的时刻由确定性规则决定。
- 队列满、信用耗尽、重试都计入统计，用于分析瓶颈。

### 4.5 示例（提议语法）

```lisp
;; 提议：声明一个 L1D，带请求从端口和向下的请求主端口
(defcomponent l1d
  (port cpu-side  slave  req)
  (port mem-side  master req)
  (port snoop-in  peer   snoop)
  (param size "32KiB") (param assoc 8) (param line 64))

(connect core0.dmem  l1d.cpu-side  (latency 1))
(connect l1d.mem-side l2.cpu-side  (latency 4) (width 32))
```

---

## 5. 组件模型与生命周期

### 5.1 组件

组件是一个带状态的模块，包含：

- **参数**：配置阶段确定，运行中只读。
- **端口**：见 4.2。
- **状态**：寄存器、队列、表、状态机。
- **处理器**：对到达事务和定时事件的响应。
- **策略插槽**：可热替换的决策函数，例如分支预测、替换、预取、仲裁、内存调度。
- **统计**：计数器、直方图、分布。
- **能力声明**：组件需要的能力（例如读配置文件、写追踪文件），加载时按声明授权。

### 5.2 生命周期

```mermaid
stateDiagram-v2
  [*] --> 已声明: 配置 DSL 实例化
  已声明 --> 已连接: 端口连接与类型检查
  已连接 --> 已初始化: init（建表、复位状态）
  已初始化 --> 运行中: startup（注册起始事件）
  运行中 --> 运行中: 处理事务 / 事件 / 热替换策略
  运行中 --> 已暂停: 检查点 / 模式切换
  已暂停 --> 运行中: 恢复
  运行中 --> 已结束: drain（排空在途事务）
  已结束 --> [*]: 输出统计
```

- **（提议）** 生命周期钩子：`init`、`startup`、`drain`、`checkpoint`、`restore`。
- 层级：组件可以包含子组件，形成树；统计和检查点按树汇总。

### 5.3 策略插槽与热替换

- 策略插槽是一个命名函数，签名固定，例如替换策略 `(victim set-state access) -> way`。
- 热替换流程：
  1. 在 tick 边界（组件处于一致状态）暂停相关组件；
  2. 记录旧实现，用 `mutate:rebind` 绑定新实现；
  3. 调用策略的状态迁移函数，把旧策略的元数据转换为新策略需要的形式（例如 LRU 位转换为 RRIP 值），或按声明重置；
  4. 恢复运行，并在统计中打一个“替换点”标记。
- 新实现先经过契约检查（签名、返回值范围），失败则回滚到旧实现。
- 同一检查点可以恢复多次，每次换一个策略，得到“同一现场、不同策略”的对照实验。

### 5.4 能力隔离

- 第三方 IP 组件以独立模块加载，默认只授予它声明且被允许的能力。
- 生产场景用 `--preset prod` 加最小 `--grant`；CI 用 `--preset ci`（写入限制在 `out/`）。
- 演化产生的候选代码同样在受限能力下运行：不能访问网络、不能执行外部命令、只能写指定输出目录。

---

## 6. 配置 DSL

- 配置就是 Aura 源文件，可以定义变量、函数、循环和条件，天然支持参数化，不需要额外的配置语言。
- **（提议）** 主要形式：
  - `(defsystem name ...)`：定义一个系统，包含组件和连接。
  - `(defcomponent ...)`：定义组件类型。
  - `(instance type name (param value) ...)`：实例化组件。
  - `(connect a b options...)`：连接端口。
  - `(timing-table name ...)`：DRAM 等时序数据表。
  - `(experiment ...)`：实验设置，包括负载、种子、结束条件、输出目录、要扫的参数。
- 配置在加载时做完整检查：端口类型、参数范围、地址映射重叠、时钟域一致性。
- 配置可以被程序生成和修改，这是演化 DSE 的基础：演化循环可以直接生成新的配置或新的组件定义。

```lisp
;; 提议：一个最小的 SE 模式配置
(defsystem se-ooo
  (instance ooo-core core0 (width 4) (rob 128) (predictor tage-like))
  (instance cache l1d (size "32KiB") (assoc 8))
  (instance dram-ctrl mc (timing ddr5-4800) (scheduler fr-fcfs))
  (connect core0.dmem l1d.cpu-side)
  (connect l1d.mem-side mc.req))

(experiment
  (workload "tests/bin/coremark.elf")
  (seed 1)
  (stop-on-exit)
  (stats "out/stats.txt"))
```

---

## 7. 统计与追踪

### 7.1 统计

- 统计类型：标量计数器、累加器、直方图、分布、公式（由其他统计计算，如 IPC、MPKI、命中率）。
- 每个统计有名字、单位、描述，按组件树组织，名字形如 `system.core0.branch.mispred`。
- 支持统计区间：按阶段（例如启动、感兴趣区间）分别统计，热替换点自动切分区间。
- 输出格式：文本和 JSON，便于脚本和演化循环读取。

### 7.2 追踪

- 事件追踪记录 `(tick, 组件, 事件类型, 事务 id, 详情)`，可按组件、事务 id、地址范围过滤。
- 追踪格式自定义为紧凑文本或二进制；可视化导出为通用的 Chrome Trace Event 格式（JSON），可在 Perfetto 等工具中查看。这只是输出格式，不引入依赖。
- 追踪开关不影响仿真结果（只观察，不改变行为）。

### 7.3 调试

- 确定性使得任何问题都可以用相同输入重现；追踪加检查点用于定位。
- 组件可以声明断言（不变量），例如“同一 cache 行不会同时在两个核对同一地址处于 Modified”，在调试构建中检查。

---

## 8. 功能与时序分离

```mermaid
flowchart LR
  BOOT["启动 / fast-forward<br/>功能模式 (JIT/AOT)"] -->|到达感兴趣区间| WARM["预热<br/>功能模式 + 预热 cache/预测器状态"]
  WARM --> DETAIL["详细时序模式<br/>顺序核 / 乱序核 + cache + DRAM"]
  DETAIL -->|区间结束| BOOT
  CKPT["检查点"] -.-> BOOT
  CKPT -.-> DETAIL
  DETAIL -.->|保存| CKPT
```

### 8.1 功能模式

- 功能模式只保证体系结构状态正确（寄存器、内存、CSR、特权级），不计时序或只计粗略时序。
- 用于启动系统、fast-forward 到感兴趣区间、生成 trace。
- 速度路径：
  1. 解释执行：开发和小测试。
  2. 译码缓存：同一 PC 的译码结果缓存。
  3. 基本块 JIT：把基本块翻译成 Aura 的 JIT 代码（`--jit`），目标是接近 QEMU TCG 的速度。
  4. AOT：对固定负载用 `emit-c`/`emit-binary` 预编译。
- ISA 语义只写一份（ISA DSL），功能模式和时序模式共用，避免两套语义不一致。

### 8.2 详细时序模式

- 顺序核和乱序核按周期推进，访存经过 cache 层级、NoC、内存控制器和 DRAM。
- 时序模式的每条指令执行后，体系结构状态必须与功能模式一致；两者可以并行运行做锁步检查（见 13）。

### 8.3 切换

- 功能模式到时序模式：在指令边界切换，把功能状态交给时序核；可选择是否用功能模式期间的访存流预热 cache、TLB、分支预测器。
- 时序模式到功能模式：排空流水线，把体系结构状态交回功能引擎。
- 切换点由指令数、PC、符号、客户机触发（例如写一个 magic 地址）或 SimPoint 区间决定。

### 8.4 检查点、SimPoint 与回放

- **检查点**：保存体系结构状态、设备状态、组件微架构状态、事件队列、PRNG 状态和统计区间。Aura 的 `serialize-workspace`/`deserialize-workspace` 可以保存和恢复工作区，aura-sim 在其上定义仿真检查点格式（版本号、各组件分段）。宿主机文件的读写需要相应的 `read`/`write` 授权。
- **SimPoint 采样**：在功能模式下采集基本块向量，离线聚类得到代表区间（SimPoint 算法用 Aura 实现），再从检查点进入各代表区间做详细仿真，按权重汇总。
- **确定性回放**：记录种子、配置、输入事件（例如 virtio 输入的到达时刻）和热替换记录；回放时重现完全相同的执行。并行模式的回放也必须与串行一致。

---

## 9. 全系统仿真

### 9.1 ISA

- 首先支持 **ARM64（AArch64）**：以 ARMv8-A/v9-A 为基线，实现 A64 指令集；异常级别先做 EL0/EL1，EL2/EL3 作为后续工作。ARM64 是信创主流架构之一，也与 openEuler ARM64 等国产操作系统生态直接对接。
- ISA 用宏 DSL 描述：每条指令声明编码、汇编格式、操作数、语义函数和分类（访存、分支、乘除等）。译码器由描述自动生成。
- ISA 相关部分（译码、语义、特权/异常级别、中断控制器、启动流程）通过 ISA 接口隔离。**RISC-V RV64GC** 作为后续 ISA 以插件形式接入（见路线图 M8），复用同一套 DSL、内核、bus、cache、DRAM 和 PIM 组件。

```lisp
;; 提议：ISA DSL 描述一条 A64 指令（编码字段为示意）
(definst add-shifted-reg (rd rn rm shift imm6)
  (encoding (sf 1) (op 0) (S 0) (group #b01011) (shift shift) (imm6 imm6))
  (class alu)
  (semantics (set-reg rd (+ (reg rn) (shifted (reg rm) shift imm6)))))
```

### 9.2 系统调用模拟模式（SE）

- 早期步骤：不启动操作系统，直接加载静态链接的 AArch64 用户态 ELF，由仿真器代理 Linux 系统调用（`svc #0`，系统调用号在 x8；brk、mmap、write、exit 等）。
- SE 模式先做功能正确性（对照 QEMU aarch64 用户态模式的指令执行结果），再接时序核，用于跑 CoreMark 和 SPEC 片段。

### 9.3 MMU

- stage-1 地址翻译，4KB granule：TTBR0_EL1/TTBR1_EL1、TCR_EL1、MAIR_EL1 等系统寄存器。
- TLB（指令和数据分开，可配置大小和相联度）、页表遍历器（page table walker）、访问权限（AP/UXN/PXN）、访问标志（AF）检查，以及翻译、访问标志、权限 fault。
- TLB 维护指令（TLBI 系列）和屏障（DSB、ISB）。
- 页表遍历的访存也经过 cache 层级，计入时序。
- stage-2 翻译随 EL2 作为后续工作。

### 9.4 核

- **顺序核**：取指、译码、执行、访存、写回的简单流水线，带分支预测和停顿模型。先做顺序核，作为时序模型的基础和对照。
- **乱序核**：取指、译码、重命名、发射队列、ROB、执行单元、LSQ、提交；分支预测（基线 bimodal、gshare、TAGE 类）、BTB、RAS；预取器插槽。
- 核的各预测和替换策略都是策略插槽，可热替换、可演化。

### 9.5 cache 与一致性

- cache：可配置大小、相联度、行大小、延迟、MSHR 数量、写策略；替换策略（LRU、RRIP 类）和预取器是策略插槽。
- 层级：L1I/L1D、私有或共享 L2、共享 LLC。
- 一致性：先做 MESI，再扩展 MOESI；基于 snoop 的总线协议起步，多核后可扩展为目录协议。一致性协议用状态机表描述，便于检查和替换。

### 9.6 片上网络（NoC）

- 起步用交叉开关或总线；之后做 mesh 拓扑、路由器（虚通道、仲裁）、流控。
- NoC 是 bus 的一种实现，对上层组件透明。

### 9.7 设备

| 设备 | 作用 |
|---|---|
| PL011 UART | 控制台输出和输入 |
| GICv3 | 中断控制器：distributor、redistributor、CPU interface（系统寄存器接口） |
| ARM generic timer | 物理定时器和虚拟定时器 |
| PSCI | 电源状态协调接口（CPU_ON、CPU_OFF、SYSTEM_OFF、SYSTEM_RESET 等），由仿真器直接提供，无需固件 |
| virtio-blk | 块设备，加载根文件系统 |
| virtio-net | 网络设备（后期） |
| DMA 引擎 | 设备直接访存，经 `dma` 端口接入 bus |

- 设备通过 MMIO 暴露寄存器，通过中断控制器上报中断，通过 DMA 端口访问内存。
- 设备的外部输入（例如串口输入、网络包到达）作为带时间戳的输入事件记录，保证可回放。

### 9.8 启动

- 启动流程：按 ARM64 Linux 启动约定直接加载内核 `Image`，把设备树地址放入 x0，在 EL1 进入内核入口；不依赖固件。内核挂载 virtio-blk 根文件系统，进入用户态。
- TF-A、U-Boot 等固件启动作为后续可选工作（需要 EL2/EL3）。
- 启动阶段用功能模式加速，进入用户态或到达感兴趣区间后切换到时序模式。
- 固件和内核镜像作为外部输入，不提交到仓库。

### 9.9 地址映射

- 物理地址空间由配置 DSL 描述：内存、设备 MMIO、PIM 控制寄存器各自的地址范围；重叠在配置阶段报错。

---

## 10. DRAM 子系统

### 10.1 结构

```mermaid
flowchart LR
  LLC["LLC / DMA"] -->|req| MC["内存控制器<br/>地址映射 · 读写队列 · 调度器 · 刷新"]
  MC -->|DRAM 命令| CH0["channel 0"]
  MC -->|DRAM 命令| CH1["channel 1"]
  subgraph CH0D["channel"]
    R0["rank"] --> BG["bank group"] --> BK["bank<br/>状态机 · 打开行"]
  end
  CH0 --- R0
  BK -.-> PIMB["bank 级 PIM"]
  CH0 -.-> PIMC["channel 级 PIM"]
  MC -->|resp| LLC
```

### 10.2 内存控制器

- 请求队列（读队列、写队列）、地址映射（把物理地址映射到 channel、rank、bank group、bank、row、column，映射方案可配置）、调度器、刷新管理、读写切换。
- 写队列水位触发读写模式切换。
- 控制器向 DRAM 发出命令：ACT、PRE、RD、WR、REF 等，按命令总线时序约束安排。

### 10.3 DRAM 设备

- 层次：channel → rank → bank group → bank；每个 bank 有状态机（idle、activating、active、precharging、refreshing）和当前打开的行。
- 时序约束检查：tRCD、tRP、tRAS、tRC、tCL、tRRD、tFAW、tRFC、tREFI、tWTR、tRTP、tCCD 等，按 bank、bank group、rank、channel 不同层级检查。
- **时序参数是数据表**：DDR5、LPDDR5、HBM3 各有数据表，参数来自 JEDEC 标准和器件数据手册；换一个标准或速率只换数据表，不改代码。
- 数据表带出处字段（标准版本、速率档），便于审计。

```lisp
;; 提议：时序数据表（数值为占位，实际值以标准为准）
(timing-table ddr5-4800
  (standard "DDR5") (rate 4800)
  (tCK-ps ...) (tRCD-ns ...) (tRP-ns ...) (tRAS-ns ...)
  (tRFC-ns ...) (tREFI-ns ...)
  (source "JEDEC DDR5 SDRAM"))
```

### 10.4 刷新与 RowHammer 防护

- 刷新：按 tREFI 周期刷新，支持 all-bank 和 per-bank 刷新、刷新推迟（postpone）和提前（pull-in）。
- RowHammer 防护：实现 TRR 类和 RFM（refresh management）类机制的模型，统计激活次数，评估防护开销；可配置攻击模式负载用于评估。

### 10.5 能耗模型

- 按命令统计能耗：ACT、PRE、RD、WR、REF 的能量，加上背景功耗（激活、预充电状态下的功耗）、I/O 功耗。
- 参数来自公开的能耗模型（如 DRAMPower 一类方法）和器件数据，作为数据表。
- 输出每个 channel 的能量、平均功率，供 DSE 和 PIM 对比使用。

### 10.6 可热替换、可演化的调度器

- 调度器是策略插槽，基线实现 FCFS、FR-FCFS、PAR-BS 类策略。
- 调度器可以运行中热替换；演化循环可以生成新的调度策略代码，在沙箱中评估。

### 10.7 验证

- 用相同的 trace 和配置，对照 Ramulator2 和 DRAMsim3 的结果：平均延迟、带宽利用率、行命中率、各命令计数。
- 先做单元级对照（单个 bank 的时序），再做 trace 驱动的整体对照。

---

## 11. PIM 与新硬件

### 11.1 形态

- **bank 级 PIM**（参考 HBM-PIM 形态）：每个 bank 旁边有一个 PIM 单元，利用 bank 内部宽数据通路做简单运算（如乘加）。
- **channel / rank 级 PIM**（参考 UPMEM 形态）：每个处理单元有自己的指令流水和本地存储（类似 scratchpad 和 DRAM 主存储），主机通过 DMA 搬运数据。
- PIM 单元是 bus 组件，挂在 bank 或 channel 上，通过 `cmd` 端口接收命令。

### 11.2 PIM 命令与 ISA 扩展

- PIM 命令和 PIM 单元内部的指令用 DSL 定义，和 CPU ISA 用同一套描述机制。
- 新的 PIM 想法只需要写一份 DSL 描述和单元行为，就能接入全系统。

```lisp
;; 提议：PIM 命令描述
(defpim-cmd pim-mac (bank dst src0 src1)
  (operands (bank bank-id) (dst local-addr) (src0 row) (src1 row))
  (latency-cycles ...)
  (semantics (local-write dst (mac (row-read src0) (row-read src1) (local-read dst)))))
```

### 11.3 主机接口

- **MMIO**：主机写 PIM 控制寄存器，下发命令、查询状态。
- **自定义指令**：在 AArch64 的未分配编码空间中定义 PIM 指令，由核译码后转成 PIM 命令；后续接入 RV64GC 时可改用 RISC-V 的自定义指令编码空间。
- 运行时库：提供 Aura 侧的卸载接口，把 kernel 映射到 PIM 命令序列。

### 11.4 一致性与数据放置

- PIM 访问的数据如果在 CPU cache 中有脏副本，需要处理一致性：可选择在 PIM 操作前刷回相关地址范围，或把 PIM 区域标记为不可缓存。
- 数据放置：主机把数据放到 PIM 单元能访问的 bank；统计放置和搬运的开销。

### 11.5 计量与对比

- 统计：数据搬运量（主机与内存之间、内存内部）、有效带宽、能耗（DRAM 命令能耗加 PIM 单元能耗）、执行时间。
- 同一负载分别跑纯 CPU 方案和 PIM 方案，输出对比报告：加速比、搬运量减少、能耗节省。

### 11.6 演化搜索卸载划分

- 把“哪些 kernel、哪些数据放到 PIM”表示为可演化的划分描述。
- 演化循环搜索划分方案和 PIM 命令调度，目标是时间、能耗和搬运量的多目标优化。

---

## 12. 设计空间探索与演化

### 12.1 演化循环

```mermaid
flowchart TB
  SEED["基线组件<br/>(如 gshare 预测器)"] --> PROP["提议<br/>LLM 或变异算子生成候选代码"]
  PROP --> CHECK["静态检查<br/>签名 · 契约 · 能力声明"]
  CHECK -->|不通过| PROP
  CHECK --> SAND["沙箱试运行<br/>受限能力"]
  SAND --> EVAL["评估<br/>同一检查点 · 同一负载 · 同一seed"]
  EVAL --> TRIAL["evo:trial<br/>KEEP / ROLLBACK"]
  TRIAL -->|KEEP| KEEP["mutate:rebind 采纳<br/>记录谱系"]
  TRIAL -->|ROLLBACK| PROP
  KEEP --> PROP
  KEEP --> PARETO["Pareto 前沿<br/>IPC / MPKI / 能耗 / 面积"]
```

- 候选是组件策略的代码，不只是参数。
- 评估必须可比较：所有候选从同一检查点出发，使用同一负载、同一区间、同一种子。
- 候选代码先做静态检查（接口签名、返回值范围、禁止的操作），再在受限能力下运行；超时或出错的候选直接淘汰。

### 12.2 目标

- 单目标：IPC、MPKI、平均访存延迟、带宽利用率。
- 多目标：性能、能耗、面积（以表项数、存储位数估算）、复杂度；输出 Pareto 前沿。
- 目标函数写成配置的一部分，演化循环读取统计结果计算得分。

### 12.3 可复现

- 每次试验记录：候选源码、父代、配置、种子、Aura 版本、aura-sim 版本、统计结果、KEEP/ROLLBACK 决定。
- LLM 的输出本身不完全确定，但记录下候选源码后，评估过程完全可复现。
- 演化日志可以审计和回放。

---

## 13. 验证与精度

### 13.1 功能正确性

- ISA 单元测试：每条指令的边界情况。
- 对照 QEMU aarch64（用户态模式）：在 SE 模式下逐指令比较寄存器和内存变化（锁步或执行日志比对）。
- 全系统：对照 QEMU `virt` 机器（aarch64）直接启动 Linux，运行用户态测试集。

### 13.2 时序正确性

- 锁步检查：时序核与功能引擎并行执行，每条提交的指令比较体系结构状态。
- 一致性协议检查：不变量断言，随机并发访存压力测试，对照已知的协议状态转换表。
- 微基准：用已知延迟的访问模式（指针追逐、顺序流）检查 cache 和内存延迟是否符合配置。

### 13.3 DRAM 对照

- 与 Ramulator2、DRAMsim3 在相同 trace、相同时序参数下对照，给出误差。

### 13.4 与 gem5 对照

- 使用 gem5 的 ARM ISA 模型（ARM full-system 与 syscall-emulation），在相同配置（核宽度、ROB、cache 大小、内存）下运行相同负载，比较 IPC、MPKI、分支预测准确率。
- 比较“改一次预测器到出结果的时间”，体现热替换的价值。

### 13.5 真实硬件校准

- 在可获得的 ARM64 机器（例如 openEuler ARM64 服务器）上，通过 PMU 硬件性能计数器（perf）测量微基准和代表性负载，校准关键参数：周期、指令数、cache 缺失、分支误预测等。
- 校准是长期工作，结果记录误差范围。

### 13.6 确定性验证

- 同一输入运行两次，比较统计和追踪的哈希。
- 串行与并行模式比较结果。

---

## 14. 性能目标

以下都是**目标**，需要在实现后测量验证：

| 项目 | 目标 |
|---|---|
| 功能模式速度（JIT 后） | 接近 QEMU TCG 在同一负载上的速度 |
| 详细时序模式速度 | 与 gem5 同配置的 O3 模式相当或更快 |
| 热替换一个策略的开销 | 远小于重新编译模型的时间，目标在毫秒到秒级完成替换并继续运行 |
| 并行仿真扩展性 | 多 LP 时随宿主机核数获得明显加速，且结果与串行一致 |
| 确定性 | 同一输入重复运行，统计与追踪逐字节一致 |
| 对 GC 的影响 | 仿真长跑中 GC 停顿不影响结果，内存占用可控 |

---

## 15. 风险与对策

| 风险 | 说明 | 对策 |
|---|---|---|
| 速度 | 纯解释执行的 Aura 难以与 C++ 热循环竞争 | 热路径用 JIT/AOT；译码缓存；必要时把少量核心循环写成 Aura 可编译的紧凑形式；持续测量 |
| 全系统设备工作量 | 启动 Linux 需要完整的特权架构、中断、virtio 等设备模型 | 先做 SE 模式；设备按启动必需的最小集合逐步实现；对照 QEMU 的设备行为 |
| 精度校准 | 模型参数和真实硬件有差距 | 分层验证：单元、对照其他仿真器、真实硬件；公开误差 |
| 确定性与并行 | 并行仿真容易引入不确定性 | 串行为基准；保守同步加确定性的同 tick 排序；串行与并行结果比对作为回归测试 |
| 热替换的状态一致性 | 替换策略时旧状态可能不兼容 | 在一致点替换；声明状态迁移或重置；失败回滚 |
| LLM 候选质量 | 生成的代码可能错误或低效 | 静态检查、契约、沙箱、超时；`evo:trial` 只保留通过评估的候选 |
| 生态 | 缺少现成的负载和模型 | 支持标准 ELF 和 trace 格式；提供与 gem5 配置的对照说明 |

---

## 16. 工程约束

- **不引入第三方库**：aura-sim 用纯 Aura 编写，使用 Aura 自带的运行时和标准库；如确需原生部分，只用 C++26 标准库，并优先推动在 Aura 侧实现。对照用的 gem5（ARM）、Ramulator2、DRAMsim3、QEMU aarch64 只作为外部验证工具运行，不作为依赖链接或打包。
- **命名不带 issue 编号**：所有标识符、组件名、文件名只描述含义，不嵌入 issue 编号。
- **README 简洁**：只写定位、快速开始和链接，不堆状态，不放视频或 GIF。
- **构建与编译**：如涉及 Aura 运行时的原生部分，使用 GCC 编译。
- **外部镜像**：Linux 内核、设备树、根文件系统，以及后续的 TF-A/U-Boot、OpenSBI 等镜像不提交到仓库，由脚本下载或由使用者提供。

---

## 17. 术语

| 术语 | 含义 |
|---|---|
| aura bus | aura-sim 中组件之间传递带时间戳事务的互联 |
| 能力组件 | 声明所需能力、在沙箱中加载的仿真模块 |
| 策略插槽 | 组件中可热替换、可演化的决策函数 |
| SE 模式 | 系统调用模拟模式，不启动操作系统 |
| FS 模式 | 全系统模式，启动固件和操作系统 |
| tick | 仿真时钟的最小单位 |
| LP | 并行离散事件仿真中的逻辑进程 |
| PIM | 存内处理（processing in memory） |
| DSE | 设计空间探索（design space exploration） |
