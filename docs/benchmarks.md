# M0 基准测试记录

纯 Aura 实现（SoA 平行 `vector` 4 叉最小堆 + 整数 handler 槽位分发 + 定长事务/端口 `vector`），运行环境：`aura dev 098c7a433`（Linux x86_64）。

## 事件内核吞吐（`benchmarks/bench_kernel.aura`，5,063 事件 / 64 并发事件链）

| 模式 | 优化前 | 优化后（内联 tick 优先比较 + 延迟读 prio/seq） | 变化 |
|---|---:|---:|---:|
| interp | 2,477 events/sec (2044 ms) | 2,683 events/sec (1887 ms) | +8.3% |
| `--jit` | 1,105 events/sec (4580 ms) | 1,509 events/sec (3354 ms) | +36.6% |
| `--emit-binary` (AOT) | 9,008 events/sec (562 ms) | **9,516 events/sec (532 ms)** | +5.6% |
| `--ir` | >20s 超时 | >20s 超时 | — |

## aura bus 事务吞吐（`benchmarks/bench_bus.aura`，2,515 往返 = 5,030 事务）

| 模式 | 吞吐 | 耗时 | 备注 |
|---|---:|---:|---|
| interp | 2,516 txns/sec | 1999 ms | — |
| `--jit` | 1,484 txns/sec | 3387 ms | — |
| `--emit-binary` (AOT，无反压) | **9,228 txns/sec** | 545 ms | 相对裸内核开销约 3% |
| `--emit-binary` (AOT，含反压分支) | **8,918 txns/sec** | 564 ms | 未启用反压走快路径 |

## 复现命令

```sh
aura --preset ci benchmarks/bench_kernel.aura
aura --preset ci --emit-binary benchmarks/bench_kernel.aura /tmp/bench_kernel && /tmp/bench_kernel
aura --preset ci --emit-binary benchmarks/bench_bus.aura /tmp/bench_bus && /tmp/bench_bus
```
