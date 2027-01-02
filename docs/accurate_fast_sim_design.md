# aura-sim 精确 + 高速模拟设计：周期级精度与功能模拟器速度兼得

> 目标：回答「周期精确和模拟器级性能能否兼得」。结论是**可以大体兼得**：不要求每条指令都跑详细周期模型，而是只在有代表性的片段上跑详细模型，其余部分用最快的功能模式推进；详细片段内部再把时序模型按基本块编译或记忆化；最后用 Aura 的 RSI 自演化把参数校准到基线。整体误差控制在几个百分点以内，速度接近功能模拟器。
>
> 本文是设计与规划文档。除第 1 节明确标注「实测」的数字外，其余性能与精度数字都是**目标**，需要在对应 issue 中实测验证。所有结果必须来自真实运行，不允许硬编码或脚本化输出。
>
> 约束：纯 Aura / 纯 C++26，不引入第三方库；静态内核允许经 \`std/csub\` → \`.so\` FFI；使用 Aura 自身能力（\`--jit\`/AOT、stdlib RSI 自演化与智能算法）；基础架构稳固，性能不回退；gem5 是对照基线；ARM64 是第一 ISA。标识符不带 issue 编号。

## 目录

1. [现状与问题](#1-现状与问题)
2. [学界与业界调研](#2-学界与业界调研)
3. [分层架构](#3-分层架构)
4. [数据结构与 Aura 接口](#4-数据结构与-aura-接口)
5. [误差预算](#5-误差预算)
6. [验证方法](#6-验证方法)
7. [性能与精度目标](#7-性能与精度目标)
8. [迭代规划与 issue 拆分](#8-迭代规划与-issue-拆分)
9. [风险与对策](#9-风险与对策)
10. [参考文献](#10-参考文献)

---

## 1. 现状与问题

### 1.1 实测基线（同机 x86_64 box，gem5 v24.1）

| 场景 | aura-sim 实测 | 对照 | 精度 |
|---|---:|---:|---|
| ARM64 Debian 6.12 全系统启动到 EL0 /init | 14,586 ms / **78.84 MIPS** | — | UART 输出为客户机真实输出 |
| ARM64 + ub_urma 驱动启动 | 14,980 ms / **81.44 MIPS** | — | 同上 |
| RV64 OpenSBI → Linux 启动 | 16.8–17.7 s / **76–80 MIPS** | — | 同上 |
| SE 功能模式（≥1.2M 指令 ELF） | **80–100 MIPS** | gem5 Atomic 2.6–3.2 MIPS（26–31×） | 输出校验逐字节一致 |
| SE 详细 OOO 模式（≥1.2M 指令 ELF） | **40–58 MIPS** | gem5 O3 0.59–0.69 MIPS（59–88×） | 留出集 IPC MAPE **3.00%**（coremark_1m 5.23%，stencil_heldout 0.76%） |

全系统启动目前是「解码基本块缓存 + 解释执行」，详细 OOO 由 \`std/csub\` → \`.so\` 内核执行。详见 [perf_architecture.md](perf_architecture.md) 与 [gem5_validation.md](gem5_validation.md)。

### 1.2 已有积木

| 能力 | 模块 | 现状与缺口 |
|---|---|---|
| 热点基本块 \`--jit\`/AOT | \`lib/sim/hot_block_jit.aura\` | #76 正在实现，是本设计第 0 层的前提 |
| 功能态快进 → 检查点 → 详细 ROI | \`fast_forward.aura\`、\`checkpoint.aura\` | 检查点保存架构状态、内存、设备；**不含微架构状态**（cache/TLB/分支预测器/MSHR） |
| 功能 ↔ 详细切换与预热 | \`mode_switch.aura\` | 支持按指令数预热 cache/TLB/BP；没有 live-points 式的架构状态预热，也没有预热长度的误差评估 |
| SimPoint | \`simpoint.aura\` | BBV 采集 + 纯 Aura k-means + 代表区间加权；BBV 采集走逐条解释，**没有置信区间**，没有系统抽样（SMARTS）与在线抽样（Pac-Sim） |
| 基本块时序记忆化 | \`ooo_opt.aura\` 的 \`ooo-opt:run-memoized!\` | 预热后测一个**全局稳态 CPI**，之后所有指令都按这个 CPI 累加周期。它不是按基本块、按微架构状态区分的记忆化，遇到相位变化会失真 |
| RSI 自优化 | \`rsi_opt.aura\`、\`evo_algos_opt.aura\` | 已用于热路径 MIPS 优化，有 \`std/gate\` 留出集门禁；尚未用于时序参数校准 |
| PDES | \`pdes.aura\` | 基于 fiber/channel 的保守 lookahead 并行，已用于 UB 多节点；尚未接入多核 CPU 时序 |
| 硬件校准 | \`hw_calibrate.aura\` | #57：VM 不透传 PMU，真实 ARM64 硬件校准仍阻塞 |

### 1.3 核心矛盾

- 详细 OOO 已经比 gem5 O3 快约两个数量级，但它的精度依赖逐指令的流水线模拟；要再提速，只能减少详细模拟的指令数，或者降低每条指令的时序计算成本。
- 全系统启动只跑功能模式，没有周期信息。要让全系统研究也能给出 IPC/周期，需要在启动过程中插入详细片段，同时不能把启动拖慢一个数量级。
- 精度口径目前是「与同配置 gem5 O3 的一致性」，不是真实硅片精度；真实硬件校准依赖 #57。

---

## 2. 学界与业界调研

### 2.1 调研表

「精度」「速度」两列只摘录论文或项目公开报告的数字，未摘录的标「—」。

| 类别 | 工作 | 核心思想 | 公开精度 | 公开速度 | 对 aura-sim 的适用性 |
|---|---|---|---|---|---|
| 统计抽样 | SMARTS（ISCA 2003）[1] | 系统性周期抽样：短详细片段 + 其间功能推进，用置信区间给出误差界 | 以置信区间控制 CPI 误差 | 详细模拟量降到很小比例 | **高**：适合作为默认抽样器，天然给出置信区间 |
| 相位抽样 | SimPoint（ASPLOS 2002）[2]、SimPoint 3.0（JILP 2005）[3] | 按 BBV 聚类找相位，每个相位选代表区间 | — | — | **高**：已有 \`simpoint.aura\`，需接到 JIT 快进与置信区间 |
| 检查点抽样 | TurboSMARTS（SIGMETRICS 2006）[4] | 为抽样点保存检查点，功能预热微架构状态，抽样点可并行 | — | 抽样仿真缩短到分钟级 | **高**：检查点可并行恢复，适合多配置 DSE |
| 预热 | MRRL（ISPASS 2003）[5] | 按内存引用重用距离决定预热长度 | — | 缩短预热 | 中：作为自适应预热长度的依据 |
| 预热 | live-points（ISPASS 2006）[6] | 在检查点里保存 cache/BP 等微架构状态，恢复即热 | — | 省去预热 | **高**：检查点格式扩展微架构状态 |
| 多线程抽样 | BarrierPoint（ISPASS 2014）[7] | 以 barrier 划分多线程区间 | — | — | 中：多核阶段参考 |
| 多线程抽样 | LoopPoint（HPCA 2022）[8] | 以循环/区域为单位的多线程检查点抽样 | — | — | 中：多核阶段参考 |
| 在线抽样 | Pac-Sim（2023）[9] | 无需预先分析，在线识别代表片段，支持动态调度与硬件事件 | 平均抽样误差 1.63%（静态调度）/ 3.81%（动态调度） | 最高 523.5×，SPEC CPU2017 train 平均 210.3× | **高**：全系统启动阶段未知，适合在线抽样 |
| 跨程序复用 | SemanticBBV（2025）[10] | 用语义嵌入代替 BBV，跨程序复用代表点 | 14 个通用代表点估计 10 个 SPEC 基准，平均准确率 86.3% | 7,143× | 低到中：精度不够做验收，可作 DSE 粗筛 |
| 抽象时序 | Sniper 区间模拟（SC 2011）[11] | 在缺失事件之间解析推进，区间级建模 | 对真实硬件平均绝对误差 25% 以内 | 8 核主机模拟 16 核最高 2.0 MIPS | 中：可作为详细 OOO 与功能模式之间的中间层 |
| DBT + 并行 | ZSim（ISCA 2013）[12] | Pin DBT 驱动指令级时序模型，bound-weave 两阶段并行 | 对真实 Westmere 验证 | 16 核主机模拟 1024 核：简单核最高 1,500 MIPS，OOO 核最高 300 MIPS | **高**：指令驱动时序 + 并行化思路可借鉴；Pin 是第三方，不引入 |
| 硬件虚拟化快进 | gem5 KVM CPU [13] | 用宿主机虚拟化原生执行客户机，再切回模拟 | 功能等价 | 快进接近原生 | 不适用：依赖宿主机 KVM 与同 ISA，且不是 Aura 自身能力 |
| 功能模拟 + 插件 | QEMU TCG 插件 [14]、缓存建模插件 [15] | TCG 翻译执行，插件回调采集访存/指令事件 | 插件只做 cache 统计，不是周期模型 | 功能模拟量级 | 中：说明「功能快进 + 事件回调喂时序模型」的接口形态 |
| 并行离散事件 | SST [16]、Graphite [17] | 组件化 PDES，多主机并行 | — | — | 中：aura-sim 已有 fiber PDES，可扩展到多核 |
| FPGA | FireSim（ISCA 2018）[18] | FPGA 上周期精确建模，云端扩展 | 周期精确 | — | 不适用：依赖 FPGA，违反纯软件约束；作为精度上限参照 |
| 商业全系统 | Simics [19] | 快速功能全系统模拟，时序模型可挂接 | — | — | 低：参照其功能/时序分离接口 |
| 功能优先解耦 | 功能优先模拟中的错误路径（ISPASS 2023）[20] | 功能先行，时序模型消费功能流，补建错误路径取指 | — | — | 中：JIT 功能模式驱动时序时需考虑错误路径 |
| JIT 时序建模 | JIT DBT 指令集模拟器中的周期建模 [21] | 在 JIT 生成代码中插入时序计算 | — | — | **高**：对应「编译时序」层 |
| 学习式基本块吞吐 | Ithemal（ICML 2019）[22] | 层次 LSTM 预测基本块稳态吞吐 | 误差不到 llvm-mca 与 IACA 的一半 | 与分析工具相当 | 中：基本块级预测可作记忆化未命中时的估计器 |
| 分析式基本块吞吐 | uiCA（ICS 2022）[23] | 参数化流水线模拟预测基本块吞吐 | 通常在实测 1% 以内，已有模型误差 9–36% | — | 中：说明细致的流水线资源模型能把基本块吞吐误差压到 1% |
| 编译器分析 | llvm-mca [24] | 基于调度模型的静态吞吐分析 | — | — | 低：参照 |
| 学习式指令延迟 | SimNet（POMACS 2022）[25] | 预测指令延迟，GPU 并行推理 | 多数模型程序级误差低于 3% | 显著快于传统模拟器 | 中：思路可用，GPU/深度学习框架不可引入；用纯 Aura 小模型替代 |
| 学习式模拟 | Tao（POMACS 2024）[26] | 只需功能 trace，自注意力预测 CPI 及分支/访存指标，微架构无关嵌入 | 多数情况下接近 SimNet | 推理吞吐以 MIPS 计 | 中：功能 trace 作为输入的设计适合 JIT 快进 |
| 表示学习 | PerfVec（2024）[27] | 分别学习程序与微架构表示 | — | — | 低到中：跨配置泛化的参考 |
| 解析 + ML 融合 | Concorde（2025）[28] | 用各部件的解析性能分布作为特征，预测 CPI | 平均 CPI 误差约 2% | 比参考周期级模拟器快五个数量级以上 | 中：适合 DSE 粗筛；不能替代详细片段，因为缺少逐事件细节 |
| 自动校准 | Gem5Tune（IEEE TC 2024）[29] | 自动调参框架，降低 gem5 与目标的误差 | 降低误差 | — | **高**：对应 RSI 校准层，目标换成 gem5 O3 或真实 PMU |

### 2.2 调研结论

1. **采样是收益最大、最稳的一层。** SMARTS、SimPoint、TurboSMARTS、Pac-Sim 都表明：只详细模拟很小比例的指令，配合预热或 live 状态，就能把整体误差控制在 1–4%，同时获得两个数量级以上的加速。aura-sim 已有 SimPoint 与检查点，缺的是 JIT 快进上的特征采集、微架构状态检查点、预热误差评估和置信区间。
2. **详细片段本身还能再快。** ZSim 的指令驱动时序、JIT 中插入时序计算的做法，以及已有的基本块记忆化，都指向同一件事：把一个基本块在某种微架构状态下的周期数算一次、存起来、复用，或者直接编译进 JIT 生成的块。当前 \`ooo-opt:run-memoized!\` 只记一个全局 CPI，需要改成按块、按状态区分。
3. **学习式模型适合做估计器和 DSE 粗筛，不适合单独承担精度。** Concorde、SimNet、Tao 的程序级误差在 2–3% 左右，但它们不输出完整的逐事件细节。aura-sim 的做法是：学习式模型只在记忆化未命中、或 DSE 需要快速估计时使用，并且必须由详细片段校正；模型用纯 Aura 实现（线性/小型 MLP/梯度提升树），不引入深度学习框架。
4. **校准要区分「拟合」与「验证」。** Gem5Tune 类方法在训练集上调参，必须在留出集上报告误差。真实硬件校准仍受 #57 阻塞，现阶段以同配置 gem5 O3 为基线。
5. **多核需要把采样和 PDES 结合起来。** 多线程采样（BarrierPoint、LoopPoint、Pac-Sim）解决「选哪些片段」，PDES/bound-weave 解决「多核怎么并行」。

---

## 3. 分层架构

\`\`\`
┌──────────────────────────────────────────────────────────────────────┐
│ L4 多核 / 全系统：多线程采样（区域/在线） + fiber PDES 并行详细片段       │
├──────────────────────────────────────────────────────────────────────┤
│ L3 学习式 / RSI 校准：纯 Aura 小模型估计未命中块；RSI + 智能算法校准参数  │
├──────────────────────────────────────────────────────────────────────┤
│ L2 编译 / 记忆化时序：按 (基本块, 入口微架构状态签名) 缓存周期与出口状态 │
├──────────────────────────────────────────────────────────────────────┤
│ L1 采样详细模拟：SMARTS 系统抽样 / SimPoint 相位 / Pac-Sim 在线抽样      │
│     + 预热（功能预热 / live 微架构状态） + 置信区间                     │
├──────────────────────────────────────────────────────────────────────┤
│ L0 JIT 功能快进（#76）：热点基本块经 Aura --jit/AOT 编译，事件回调       │
└──────────────────────────────────────────────────────────────────────┘
\`\`\`

### 3.1 L0：JIT 功能快进（#76，进行中，不重复）

- 热点基本块计数、阈值提升，生成与 \`--jit\`/AOT 兼容的翻译闭包。
- 本设计对 L0 的**额外要求**（在后续 issue 中以接口形式对接，不改 #76 的目标）：
  1. 每个编译块在出口处维护精确的**指令计数**，供采样器按指令数切换；
  2. 可选的**事件回调**：记录基本块入口 PC、访存地址序列（用于 BBV 与功能预热），关闭时零开销；
  3. 支持在指定指令数或 PC 处**精确退出**编译块，回到调度器，保证采样边界落在指令边界上；
  4. 架构状态与解释器锁步 0 差异。

### 3.2 L1：采样详细模拟

**三种采样器，统一输出「采样计划」：**

| 采样器 | 选点方式 | 适用 |
|---|---|---|
| \`sampler-systematic\`（SMARTS） | 每 K 条指令取一个长度 U 的详细片段，片段前 W 条指令预热 | 默认；误差可用置信区间界定 |
| \`sampler-simpoint\` | BBV 聚类，每相位取代表区间，按权重汇总 | 相位明显的长负载 |
| \`sampler-online\`（Pac-Sim 思路） | 运行中按 BBV 相似度在线决定是否详细模拟，不需要预先分析 | 全系统启动、相位未知的负载 |

**预热策略：**

- **功能预热**：详细片段前 W 条指令以功能模式执行，但更新 cache/TLB/分支预测器/预取器状态（\`mode_switch.aura\` 已有雏形）。
- **live 状态检查点**：检查点额外保存微架构状态，恢复后直接进入详细模拟，W 可以很小。
- **自适应预热长度**：按 MRRL 思路，用访存重用距离估计所需预热长度；并用「预热长度加倍后 IPC 变化 < 阈值」作为预热充分的判据。

**统计汇总：**

- 系统抽样：总体 IPC = Σ详细片段指令数 / Σ详细片段周期数；置信区间用片段间方差估计（SMARTS 的思路），报告 95% 与 99.7% 置信区间。
- SimPoint：按代表区间权重加权。
- 每个采样结果同时输出：详细模拟指令占比、预热指令占比、采样误差估计。

### 3.3 L2：编译 / 记忆化的按块时序

- **键**：\`(bb-id, state-sig)\`。\`bb-id\` 是基本块的物理地址 + 代码版本；\`state-sig\` 是入口微架构状态的离散签名：各访存的 L1I/L1D/L2 命中层级、分支预测结果、ROB/IQ 占用分桶、前一条分支是否误预测。
- **值**：该块的周期数、出口微架构状态签名、命中计数。
- **填充**：未命中时，用详细 OOO 核真实执行该块，记录周期与出口状态后写入缓存。
- **使用**：命中时，功能模式执行该块（架构状态精确），周期直接累加缓存值，微架构状态推进到缓存的出口签名。
- **失效**：微架构配置改变、代码页写入、上下文切换导致签名语义变化时整体失效；用代数（generation）一步作废，沿用解码块缓存的做法。
- **编译时序**：对命中率高的块，把「查签名 → 累加周期 → 更新签名」生成进 JIT 块本身，避免回到调度器。签名计算保持简单（位运算），保证零额外分配。
- **正确性边界**：记忆化只改变周期计数，不改变架构状态；架构状态始终由功能执行给出，并与解释器锁步。
- **误差来源**：状态签名的离散化会把不同状态合并。签名粒度是精度/命中率的旋钮，由 L3 调优。

### 3.4 L3：学习式 / RSI 校准

- **学习式块时序估计器**：纯 Aura 实现的小模型（岭回归 → 小型 MLP 或梯度提升树），输入为基本块静态特征（指令类别计数、依赖距离、访存数、分支数）与入口状态签名，输出周期数。只在记忆化未命中且该块不值得详细执行时使用；每个采样片段内用详细执行校正偏差（记录估计值与详细值的比值）。
- **RSI 校准**：
  - 参数：详细 OOO 的前端气泡、误预测惩罚、各级 cache 延迟、MSHR 数、记忆化签名粒度、预热长度、采样参数 K/U/W。
  - 搜索：\`lib/contrib/aura-evo-algos\` 中的 PSO/ABC、贝叶斯优化式代理（\`surrogate.aura\`）、MOEA/D 多目标（IPC 误差 ↓、速度 ↑）。
  - 目标函数：训练集上与同配置 gem5 O3 的 IPC MAPE；速度作为第二目标。
  - 门禁：\`std/gate\` 是唯一 KEEP/ROLLBACK 入口；留出集只读，由 \`std/evo-meta\` 保护；架构锁步 0 差异、CoreMark CRC 精确是硬不变量。
- **硬件校准接口**：预留 PMU 计数输入格式，#57 解除阻塞后把目标从 gem5 O3 换成真实 ARM64 PMU。

### 3.5 L4：多核 / 全系统

- **多核采样**：以全局提交指令数或时间为轴选片段；多线程负载参考 LoopPoint/BarrierPoint 的区域划分，动态调度场景参考 Pac-Sim 在线抽样。
- **并行**：详细片段内多核之间用现有保守 lookahead PDES（fiber + channel）并行；多个独立采样点/检查点之间天然并行，用 Aura fiber 分派到多个 worker。
- **全系统**：功能模式启动过程中按在线采样插入详细片段；详细片段需要包含内核态与用户态，BBV 需要区分 EL。设备与中断的时序在详细片段内建模，功能推进期间按指令计数推进时钟。
- **UB**：多节点场景复用 UB 的 PDES；CPU 片段与网络事件按时间戳对齐。

---

## 4. 数据结构与 Aura 接口

以下名称均为**提议**，实现时可以调整，但不得带 issue 编号。

### 4.1 数据结构

\`\`\`
sample-plan     = (sampler kind seed intervals)        ; intervals: list of sample-interval
sample-interval = (start-inst length warmup-len weight region-id)
micro-state     = bytes                                ; cache tags/LRU、TLB、BP 表、MSHR、ROB/IQ 占用，紧凑编码
timing-key      = u64                                  ; hash(bb-id, state-sig, config-gen)
timing-entry    = (cycles exit-sig hits last-used)
timing-cache    = bytes                                ; 开放寻址定长表，csub 内核可直接读写
feature-trace   = bytes                                ; 每区间 BBV + 访存地址流（可选）
sample-result   = (ipc ci95 ci99 detailed-frac warmup-frac per-interval)
\`\`\`

### 4.2 接口

| 模块（提议） | 接口（提议） | 说明 |
|---|---|---|
| \`lib/sim/feature_profile.aura\` | \`feat:collect-bbv!\`、\`feat:collect-memtrace!\`、\`feat:interval-signature\` | 在 L0 快进上采集 BBV/访存流，回调关闭时零开销 |
| \`lib/sim/micro_checkpoint.aura\` | \`mckpt:capture\`、\`mckpt:restore!\`、\`mckpt:save-file!\`、\`mckpt:load-file!\` | 在现有 \`ckpt:*\` 之上追加微架构状态段，带版本号 |
| \`lib/sim/sampler.aura\` | \`sampler:systematic\`、\`sampler:simpoint\`、\`sampler:online\`、\`sampler:plan\` | 生成 \`sample-plan\`，确定性（固定种子） |
| \`lib/sim/warmup.aura\` | \`warm:functional!\`、\`warm:adaptive-length\`、\`warm:sufficiency-check\` | 功能预热、自适应长度、预热充分性检查 |
| \`lib/sim/sampled_run.aura\` | \`sampled:run!\`、\`sampled:aggregate\`、\`sampled:confidence\` | 执行采样计划，汇总 IPC 与置信区间 |
| \`lib/sim/block_timing_cache.aura\` | \`btc:make\`、\`btc:lookup\`、\`btc:insert!\`、\`btc:invalidate-all!\`、\`btc:state-signature\` | 按块按状态的时序记忆化 |
| \`lib/sim/timing_kernel.aura\`（csub） | \`tk:signature-batch\`、\`tk:accumulate-batch\` | 签名计算与周期累加的批量静态内核 |
| \`lib/sim/learned_timing.aura\` | \`lt:train!\`、\`lt:predict\`、\`lt:correct!\` | 纯 Aura 小模型与片段内校正 |
| \`lib/sim/timing_calibrate.aura\` | \`tcal:objective\`、\`tcal:search!\`、\`tcal:holdout-report\` | RSI + 智能算法校准，留出集报告 |
| \`lib/sim/multicore_sampled.aura\` | \`mcs:plan\`、\`mcs:run-parallel!\` | 多核采样与 PDES 并行 |

### 4.3 模式开关（提议）

\`\`\`
--timing=functional | detailed | sampled | sampled+memo | sampled+memo+learned
--sampler=systematic | simpoint | online
--sample-k=K --sample-u=U --warmup=W
--checkpoint-micro=live | none
\`\`\`

默认模式保持现状，新模式只在显式开启时生效，保证已有路径性能不回退。

---

## 5. 误差预算

总体 IPC 相对基线（同配置 gem5 O3）的误差，按来源拆分。各项是**预算上限**，不是实测值。

| 误差来源 | 预算 | 控制手段 | 测量方法 |
|---|---:|---|---|
| 详细模型本身与 gem5 O3 的差异 | ≤ 3.0% | 保持现有详细 OOO 精度，RSI 校准继续压低 | 全详细模式在留出集上对比 gem5 O3 |
| 采样误差 | ≤ 1.0% | 增加采样点数；报告置信区间 | 采样结果 vs 同一 aura-sim 全详细结果 |
| 预热不足 | ≤ 0.5% | live 状态检查点、自适应预热、预热充分性检查 | 预热长度加倍前后 IPC 变化 |
| 记忆化签名离散化 | ≤ 1.0% | 签名粒度调优；低命中块回退详细执行 | 记忆化详细片段 vs 纯详细片段 |
| 学习式估计 | ≤ 0.5% | 只用于少量未命中块；片段内校正 | 开启/关闭学习式估计的 IPC 差异 |
| **合计（目标）** | **≤ 3.5%**（留出集 MAPE） | 各项并非完全独立，按实测合成误差验收 | 留出集端到端对比 |

说明：采样模式的首要精度参照是**同一 aura-sim 的全详细模式**（隔离采样、预热、记忆化引入的误差），其次才是 gem5 O3（包含详细模型本身的差异）。

---

## 6. 验证方法

1. **工作负载划分**
   - 训练集（允许调参）：\`ilp_200k\`、\`coremark_se\`。
   - 留出集（只读，禁止调参）：\`coremark_1m\`、\`stencil_heldout\`、\`sieve_heldout\`、\`qsort_heldout\`。留出集至少 4 个，覆盖计算密集、访存密集、分支密集。
   - 全系统：ARM64 Debian 启动到 EL0 /init，RV64 作为第二 ISA 回归。
   - 每个负载 ≥ 1M 条指令；短负载不作为性能结论依据。
2. **基线**
   - 速度：同机 gem5 v24.1 O3 与 Atomic，沿用 [gem5_validation.md](gem5_validation.md) 的稳态与端到端口径。
   - 精度：同配置 gem5 O3 的 IPC；同时报告相对 aura-sim 全详细模式的误差。
3. **置信区间**
   - 采样结果报告 95% 与 99.7% 置信区间。
   - 性能测量每个配置至少重复 5 次，报告中位数与四分位距；前后对比交替运行，避免机器负载漂移。
4. **正确性**
   - 架构状态与解释器锁步 0 差异；CoreMark CRC 精确匹配；输出校验与 gem5 逐字节一致。
   - 同一输入重复运行结果确定（固定种子）。
5. **真实性**
   - 所有数字来自真实运行输出；测试必须断言真实结果，不允许硬编码或脚本化输出。
6. **回归**
   - 每个迭代都要重测已有功能模式与详细模式的 MIPS，确认默认路径不回退。

---

## 7. 性能与精度目标

以下均为**目标**，以 issue 实测为准。gem5 O3 稳态按 0.59–0.69 MIPS 计。

| 模式 | 速度目标 | 精度目标 |
|---|---|---|
| L0 JIT 功能快进（#76） | SE ≥ 150 MIPS；全系统启动 ≥ 120 MIPS | 架构状态与解释器 0 差异 |
| L1 采样详细（系统抽样 / SimPoint） | 有效吞吐 ≥ 70 MIPS（≥ 100× gem5 O3），详细模拟指令占比 ≤ 5% | 相对全详细 IPC 误差 ≤ 1.5%，99.7% 置信区间半宽 ≤ 1.5% |
| L1 + L2 记忆化详细片段 | 有效吞吐 ≥ 100 MIPS | 留出集相对 gem5 O3 MAPE ≤ 3.5% |
| L1 + L2 + L3 学习式 + RSI 校准 | 有效吞吐 ≥ 100 MIPS，不回退 | 留出集相对 gem5 O3 MAPE ≤ 3.0%，且不高于校准前 |
| L4 多核（4 核） | 并行详细片段相对串行 ≥ 2.5× | 与串行结果逐事件一致；留出集 MAPE ≤ 4% |
| 全系统采样启动（ARM64） | 启动墙钟 ≤ 纯功能启动的 1.5× | 输出详细片段 IPC 及置信区间 |

---

## 8. 迭代规划与 issue 拆分

所有迭代排在 #76 之后。#57 独立，解除阻塞后接入 L3 的硬件校准接口。

| 迭代 | 内容 | 依赖 |
|---|---|---|
| 迭代 0 | #76 JIT 功能快进（进行中） | 上游 Aura JIT/AOT 修复 |
| 迭代 1 | 快进特征采集与微架构状态检查点；SMARTS 系统抽样 + 预热 + 置信区间；SimPoint 接入 JIT 快进 | #76 |
| 迭代 2 | 在线抽样（Pac-Sim 思路）；按块按状态的时序记忆化；记忆化时序编译进 JIT 块 | 迭代 1 |
| 迭代 3 | 纯 Aura 学习式块时序估计；RSI + 智能算法校准；统一验证与误差预算报告 | 迭代 2 |
| 迭代 4 | 多核采样 + PDES 并行；全系统 ARM64 采样启动 | 迭代 1–3 |

Epic：[#88 周期精确 + 功能模拟器速度——采样、编译时序与 RSI 校准的分层设计](https://github.com/cybrid-systems/aura-sim/issues/88)，里程碑「M10 精确与高速模拟」。

| 顺序 | Issue | 迭代 | 依赖 |
|---|---|---|---|
| 0 | #76 热点基本块经 Aura --jit/AOT 编译加速（进行中） | 迭代 0 | 上游 Aura |
| 1 | [#89 JIT 快进上的区间特征采集与微架构状态检查点](https://github.com/cybrid-systems/aura-sim/issues/89) | 迭代 1 | #76 |
| 2 | [#90 SMARTS 式系统抽样、功能预热与置信区间](https://github.com/cybrid-systems/aura-sim/issues/90) | 迭代 1 | #89、#76 |
| 3 | [#91 SimPoint 相位抽样接入 JIT 快进，并与系统抽样统一汇总](https://github.com/cybrid-systems/aura-sim/issues/91) | 迭代 1 | #89、#90 |
| 4 | [#92 在线抽样（Pac-Sim 思路）](https://github.com/cybrid-systems/aura-sim/issues/92) | 迭代 2 | #89–#91 |
| 5 | [#93 按基本块、按微架构状态签名的时序记忆化](https://github.com/cybrid-systems/aura-sim/issues/93) | 迭代 2 | #90 |
| 6 | [#94 把记忆化时序编译进 JIT 基本块](https://github.com/cybrid-systems/aura-sim/issues/94) | 迭代 2 | #93、#76 |
| 7 | [#95 纯 Aura 学习式基本块时序估计器](https://github.com/cybrid-systems/aura-sim/issues/95) | 迭代 3 | #93 |
| 8 | [#96 RSI 自演化与智能算法校准](https://github.com/cybrid-systems/aura-sim/issues/96) | 迭代 3 | #90、#92–#94 |
| 9 | [#97 统一验证与误差预算报告](https://github.com/cybrid-systems/aura-sim/issues/97) | 迭代 3 | #89–#96 |
| 10 | [#98 多核采样与 fiber PDES 并行详细片段](https://github.com/cybrid-systems/aura-sim/issues/98) | 迭代 4 | #89–#97 |
| 11 | [#99 ARM64 全系统启动的采样详细模拟](https://github.com/cybrid-systems/aura-sim/issues/99) | 迭代 4 | #92、#89–#97 |

#57（真实 ARM64 硬件校准）独立推进，解除阻塞后接入 #96 预留的 PMU 输入。

---

## 9. 风险与对策

| 风险 | 影响 | 对策 |
|---|---|---|
| #76 的 JIT 快进未达到预期速度 | L1 以上的整体速度受限 | 采样收益与 L0 速度相乘；L0 不达标时仍可用 csub 功能模式快进，单独报告 |
| 采样边界落在编译块中间 | 指令计数不准，采样区间错位 | L0 支持精确退出；边界处回退解释执行 |
| 预热不足导致 cache/BP 冷启动误差 | 采样 IPC 偏差 | live 状态检查点；预热充分性检查；报告预热长度敏感性 |
| 记忆化签名过粗 | 精度下降 | 签名粒度可调；命中但置信低的块回退详细；误差预算单独测量 |
| 记忆化签名过细 | 命中率低，速度无收益 | 统计命中率；RSI 在精度/速度间调优 |
| 学习式模型过拟合训练集 | 留出集误差变大 | 留出集只读；\`std/gate\` 门禁；学习式只做少量估计并片段内校正 |
| 全系统中内核态/用户态、中断改变相位 | 在线抽样失准 | BBV 区分 EL；中断处强制详细或重新预热 |
| 多核 PDES 并行引入不确定性 | 结果不可复现 | 沿用 \`(tick, src-lp, seq)\` 确定性排序，与串行逐事件比对 |
| 与 gem5 O3 的一致性被误读为真实硬件精度 | 结论误导 | 报告中明确口径；#57 解除阻塞后补真实 PMU 校准 |
| 新模式影响默认路径性能 | 回退 | 新模式显式开启；每迭代重测默认路径 |

---

## 10. 参考文献

1. Wunderlich et al., *SMARTS: Accelerating Microarchitecture Simulation via Rigorous Statistical Sampling*, ISCA 2003. https://www.computer.org/csdl/proceedings-article/isca/2003/19450084/12OmNzw8j1H
2. Sherwood, Perelman, Hamerly, Calder, *Automatically Characterizing Large Scale Program Behavior*, ASPLOS 2002. https://cseweb.ucsd.edu/~calder/abstracts/ASPLOS-02-SimPoint.html
3. *SimPoint 3.0: Faster and More Flexible Program Phase Analysis*, JILP 2005. https://cseweb.ucsd.edu/~calder/papers/JILP-05-SimPoint3.pdf
4. Wenisch, Wunderlich, Falsafi, Hoe, *TurboSMARTS: Accurate Microarchitecture Simulation Sampling in Minutes*, SIGMETRICS 2005. https://www.eecg.toronto.edu/~moshovos/ACA05/read/turbosmarts.pdf
5. Haskins, Skadron, *Memory Reference Reuse Latency: Accelerated Warmup for Sampled Microarchitecture Simulation*, ISPASS 2003. https://www.computer.org/csdl/proceedings-article/ispass/2003/7756195/12OmNzFv4cO
6. Wenisch, Wunderlich, Falsafi, Hoe, *Simulation Sampling with Live-Points*, ISPASS 2006. https://infoscience.epfl.ch/handle/20.500.14299/36959
7. Carlson, Heirman, Van Craeynest, Eeckhout, *BarrierPoint: Sampled Simulation of Multi-Threaded Applications*, ISPASS 2014. https://www.computer.org/csdl/proceedings-article/ispass/2014/06844456/12OmNxRnvQ2
8. Sabu, Patil, Heirman, Carlson, *LoopPoint: Checkpoint-driven Sampled Simulation for Multi-threaded Applications*, HPCA 2022. https://www.computer.org/csdl/proceedings-article/hpca/2022/202700a604/1Ds07vnNbgI
9. Liu, Sabu, Chaudhari, Kang, Carlson, *Pac-Sim: Simulation of Multi-threaded Workloads using Intelligent, Live Sampling*, 2023. https://arxiv.org/abs/2310.17089
10. Liu, Shi, Ding, Xu, *SemanticBBV: A Semantic Signature for Cross-Program Knowledge Reuse in Microarchitecture Simulation*, 2025. https://arxiv.org/abs/2512.10231
11. Carlson, Heirman, Eeckhout, *Sniper: Exploring the Level of Abstraction for Scalable and Accurate Parallel Multi-Core Simulations*, SC 2011. https://snipersim.org/w/Paper:Sc2011Carlson
12. Sanchez, Kozyrakis, *ZSim: Fast and Accurate Microarchitectural Simulation of Thousand-Core Systems*, ISCA 2013. https://mast.stanford.edu/pubs/zsim_fast_and_accurate_microarchitectural_simulation_of_thousand_core_systems/
13. gem5, *Setting Up and Using KVM*. https://www.gem5.org/documentation/general_docs/using_kvm/
14. QEMU, *TCG Plugins*. https://www.qemu.org/docs/master/devel/tcg-plugins.html
15. QEMU, *Cache Modelling TCG Plugin*, 2021. https://www.qemu.org/2021/08/19/tcg-cache-modelling-plugin/
16. *The Structural Simulation Toolkit*. https://sstsimulator.github.io/sst-docs/
17. MIT, *Graphite: A Distributed Parallel Simulator for Multicores*. https://github.com/mit-carbon/Graphite
18. Karandikar et al., *FireSim: FPGA-Accelerated Cycle-Exact Scale-Out System Simulation in the Public Cloud*, ISCA 2018. https://www.computer.org/csdl/proceedings-article/isca/2018/598401a029/12OmNAoDihy
19. Intel, *Simics Simulator Performance*. https://intel.github.io/simics/docs/simics-user-guide/simulation-performance.html
20. *Simulating Wrong-Path Instructions in Decoupled Functional-First Simulation*, ISPASS 2023. https://www.computer.org/csdl/proceedings-article/ispass/2023/973900a124/1OddDPTdtja
21. *Cycle-accurate Performance Modelling in an Ultra-Fast Just-In-Time Dynamic Binary Translation Instruction Set Simulator*. https://www.researchgate.net/publication/224197142_Cycle-accurate_performance_modelling_in_an_ultra-fast_just-in-time_dynamic_binary_translation_instruction_set_simulator
22. Mendis et al., *Ithemal: Accurate, Portable and Fast Basic Block Throughput Estimation using Deep Neural Networks*, ICML 2019. https://arxiv.org/abs/1808.07412
23. Abel, Reineke, *uiCA: Accurate Throughput Prediction of Basic Blocks on Recent Intel Microarchitectures*, ICS 2022. https://arxiv.org/abs/2107.14210
24. LLVM, *llvm-mca - LLVM Machine Code Analyzer*. https://llvm.org/docs/CommandGuide/llvm-mca.html
25. Li et al., *SimNet: Accurate and High-Performance Computer Architecture Simulation using Deep Learning*, POMACS 2022. https://arxiv.org/abs/2105.05821
26. Pandey, Yazdanbakhsh, Liu, *Tao: Re-Thinking DL-based Microarchitecture Simulation*, POMACS 2024. https://arxiv.org/abs/2404.10921
27. Li, Flynn, Hoisie, *Learning Generalizable Program and Architecture Representations for Performance Modeling (PerfVec)*, 2024. https://arxiv.org/abs/2310.16792
28. Nasr-Esfahany et al., *Concorde: Fast and Accurate CPU Performance Modeling with Compositional Analytical-ML Fusion*, 2025. https://arxiv.org/abs/2503.23076
29. Qiu et al., *Gem5Tune: A Parameter Auto-Tuning Framework for Gem5 Simulator to Reduce Errors*, IEEE Transactions on Computers, 2024. https://dl.acm.org/doi/10.1109/TC.2023.3347675
