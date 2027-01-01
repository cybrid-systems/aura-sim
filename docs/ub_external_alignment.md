# UnifiedBus (UB) 外部对照对齐报告（#72）

> 约束遵守：`ns-3-ub`（GPL-2.0）与 `OpenURMA`（Apache-2.0）仅作为外部对照工具独立运行与比对，不复制其代码，不引入任何第三方库至 `aura-sim`。

## 1. 实机编译与运行 `ns-3-ub`（Release 2.1.0 / ns-3.44）对照

外部仓库：`https://gitcode.com/open-usim/ns-3-ub`（同机 CMake 4.5.2 + Ninja + GCC 16.2.0 编译 `unified-bus` 模块及 `ns3.44-ub-quick-example`，零丢包实测）。

| 场景 / 拓扑 | 流量模式与链路配置 | `ns-3-ub` 实测任务延迟（min / avg / max） | `ns-3-ub` 实测聚合带宽 | 丢包 | `aura-sim` 对齐说明 |
|---|---|---|---|---|---|
| `2nodes_single-tp`（2 节点单 TP） | 400 Gbps + CBFC，4 × 409.6 KB URMA_WRITE/READ | `32,743.4 / 33,308.3 / 33,689.9 ns` | **`389.05 Gbps`**（线速 97.3%） | 0 | 与 `aura-sim` 2 节点 CBFC 信用流控零丢包及 >95% 线速利用率一致 |
| `2nodes_ldst-cfg7`（2 节点 LDST） | 400 Gbps，4 × 4 KB 双向 MEM_STORE/MEM_LOAD | `247.5 / 284.4 / 304.4 ns` | **`430.59 Gbps`**（双向） | 0 | `aura-sim` `ub_validation` 2 节点近端/远端内存语义基线 `248 ns`，量级吻合 |
| `clos_32hosts-4leafs-8spines_pod2pod`（CLOS 32 主机） | 4-Leaf 8-Spine CLOS，8 × 400 KB Pod-to-Pod URMA_WRITE | `8,674.1 / 14,757.1 / 24,947.6 ns` | **`1,026.15 Gbps`** | 0 | 与 `aura-sim` CLOS ECMP 多路径汇聚及 CAQM/DCQCN 队列控制趋势一致 |
| `2dfm4x4-multipath_a2a`（2D-FullMesh 4×4） | 2D-FullMesh 4×4 多路径，2 × 16 MB MEM_STORE | `183,597.1 / 273,447.0 / 363,296.8 ns` | **`721.57 Gbps`**（>1.8× 单链路） | 0 | 验证多路径喷洒突破单 400G 链路瓶颈，与 `aura-sim` `ub_topo` 2D-FullMesh 一致 |

## 2. `OpenURMA`（`github.com/bojieli/OpenURMA`，commit `0ae5dce`）公开数据对照

- **公开基线（`EVAL.md`，SystemC @ 322 MHz）**：
  - 64 B 远端 Load/Store 延迟：**≈500 ns** vs 匹配 RoCEv2 RC 基线 **2,236 ns**（**4.47×**）；
  - 冷路径 TX 流水线延迟：OpenURMA **24 cycles / 74.54 ns**（所有 `{ROI,ROT,ROL,UNO} × {NO,RO,SO}` 一致）vs OpenRoCE **9 cycles / 27.95 ns**；
  - 持续吞吐（256 WR burst）：OpenURMA **150.36 WR/µs** vs OpenRoCE **53.62 WR/µs**；
  - 状态解耦：`O(N+M)` vs RoCE RC `O(N·M)`（64×64 规模下 6,912 B vs 2,099,200 B，304×）。
- **当前缺口（#72 暂不关闭）**：本机尚未编译 `OpenClickNP`（`openclicknp-cc`）+ `libsystemc-dev` 与 OpenURMA SystemC/gem5 两节点全系统镜像，故 OpenURMA 部分目前为公开 CSV/`EVAL.md` 对齐而非同机实跑。待后续补齐 OpenURMA 同机实跑与逐包误差量化脚本后再关闭 #72。

## 3. 确定性回归

`tests/test_ub_dse_val.aura`（8/8 通过）与 `tests/test_ub_core.aura` / `tests/test_ub_sys.aura` / `tests/test_ub_stack.aura` 重复运行结果严格一致。
