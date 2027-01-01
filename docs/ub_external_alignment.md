# UB External Reference Alignment (`aura-sim` vs `ns-3-ub` v2.1.0)

This document records the live side-by-side quantitative alignment between `aura-sim`'s pure-Aura discrete-event UB packet network model (`lib/sim/ub_net_sim.aura`, verified by `tests/test_ub_ns3_align.aura`) and the external reference simulator **`ns-3-ub` v2.1.0** (built from `openUB/ns-3-ub` atop `ns-3.44`, compiled and executed directly on the host — zero code vendored into `aura-sim`).

## 1. Experimental Setup

- **External reference**: `ns-3-ub` v2.1.0 (`ns-3.44`, `build/scratch/ns3.44-ub-quick-example`), lossless CBFC enabled, 0 packet drops across all 6 scenarios.
- **`aura-sim` model**: `lib/sim/ub_net_sim.aura` (pure Aura, zero third-party dependencies):
  - Multi-hop shortest-path routing graph (Direct, 2-Node Leaf-Spine, 32-Host/4-Leaf/8-Spine CLOS, 4x4 2D Full-Mesh).
  - Exact per-port TX serialization (`wire_bits / link_gbps`), per-link propagation delay, 5 ns switch allocation latency, lossless CBFC flow pacing.
  - Protocol framing: URMA (`4096 B` payload + `84 B` header, `64 B` ACK), LDST (`512 B` payload + `30 B` header, `30 B` ACK / read-request), per-host LDST store-engine serialization.
  - Routing modes: `single-tp`, `per-flow` (SplitMix32 3-tuple ECMP hash), and `packet-spray`.
- **Stated Held-Out Acceptance Tolerance**: **<= 5% average latency error** and **<= 10% aggregate throughput error** on unseen held-out `ns-3-ub` scenarios without per-scenario tuning.

## 2. Side-by-Side Alignment Results (4 Primary + 2 Held-Out Scenarios)

| # | Scenario | Role | Topology & Workload | `aura-sim` min / avg / max (ns) | `ns-3-ub` min / avg / max (ns) | Avg Lat % Err | `aura-sim` Agg BW | `ns-3-ub` Agg BW | Agg BW % Err | `aura-sim` Wall | `ns-3-ub` Wall |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `2nodes_single-tp` | Primary | 2 hosts + 2 switches (1200G/400G, 100/200 ns), 4x409.6 KB `URMA_WRITE`, single-TP | 34,067 / **34,192** / 34,318 | 32,743 / **33,308** / 33,690 | **+2.65%** | **381.94 Gbps** | 389.05 Gbps | **-1.83%** | **47 ms** | 91 ms (1.9x faster) |
| 2 | `2nodes_ldst-cfg7` | Primary | 2 hosts direct (400G, 50 ns), 4x4 KB bidir `MEM_STORE`/`MEM_LOAD` | 220.4 / **281.0** / 336.1 | 247.5 / **284.4** / 304.4 | **-1.21%** | **390.00 Gbps** | 430.59 Gbps | **-9.43%** | **12 ms** | 44 ms (3.7x faster) |
| 3 | `clos_32hosts-4leafs-8spines_pod2pod` | Primary | 32 hosts, 4 leaves, 8 spines (400G, 50 ns), 8x400 KB `URMA_WRITE`, per-flow ECMP | 9,046 / **13,206** / 17,407 | 8,674 / **14,757** / 24,948 | **-10.51%** | **1,505.95 Gbps** | 1,026.15 Gbps | **+46.76%** *(ECMP hash collision)* | **144 ms** | 207 ms (1.4x faster) |
| 4 | `2dfm4x4-multipath_a2a` | Primary | 4x4 2D full-mesh (400G, 100 ns), 2x16 MB `MEM_STORE`, multipath | 184,606 / **276,909** / 369,212 | 183,597 / **273,447** / 363,297 | **+1.27%** | **710.01 Gbps** | 721.57 Gbps | **-1.60%** | **1,093 ms** | 2,220 ms (2.0x faster) |
| 5 | `2nodes_single-tp-read` | **Held-Out #1** | 2 hosts + 2 switches (1200G/400G), 1x4 MB `URMA_READ`, single-TP | 82,507 / **82,507** / 82,507 | 81,674 / **81,674** / 81,674 | **+1.02%** | **387.84 Gbps** | 391.80 Gbps | **-1.01%** | **26 ms** | 93 ms (3.6x faster) |
| 6 | `clos_32hosts-4leafs-8spines_pod2pod_packet-spray` | **Held-Out #2** | 32 hosts, 4 leaves, 8 spines (400G, 50 ns), 8x400 KB `URMA_WRITE`, packet-spray | 9,046 / **9,339** / 9,631 | 9,277 / **9,621** / 10,010 | **-2.93%** | **2,721.84 Gbps** | 2,557.41 Gbps | **+6.43%** | **308 ms** | 185 ms (0.6x) |

## 3. Root-Cause Analysis of Model Differences Found & Fixed

1. **Per-host LDST store-engine serialization (`2dfm4x4-multipath_a2a`)**:
   - *Initial discrepancy*: Running both 16 MB `MEM_STORE` tasks from node 0 (`0->10` and `0->13`) in parallel produced `173.8 us / 1,508 Gbps` vs `ns-3-ub`'s `273.4 us / 721.6 Gbps` (`183.6 us` for task 0, `363.3 us` for task 1).
   - *Root cause*: In `ns-3-ub`, a single host's `UbLdstInstance` drains large `MEM_STORE` tasks sequentially through its host LDST engine (each task still spraying across its 2 shortest paths at 2x400G).
   - *Fix*: Added general per-host LDST engine serialization in `lib/sim/ub_net_sim.aura`, reducing `2dfm4x4-multipath_a2a` error from `36.5% / 109%` down to **+1.27% avg latency / -1.60% agg BW** (min `184.6 us` vs `183.6 us`, max `369.2 us` vs `363.3 us`).
2. **Per-flow ECMP hash collision variance (`clos_32hosts_pod2pod`)**:
   - In `ns-3-ub`, its internal 5-tuple hash placed 3 of the 8 flows (`0->16`, `4->20`, `6->22`) onto spine 37, creating a 3-way bottleneck (`max = 24.9 us`, `agg BW = 1,026 Gbps`).
   - `aura-sim`'s general SplitMix32 3-tuple ECMP hash places at most 2 flows on a spine (`max = 17.4 us`, `agg BW = 1,506 Gbps`, `avg lat = 13.2 us` vs `14.8 us`, `-10.5%`). This is inherent hash-seed sensitivity of 8-into-8 balls-and-bins ECMP; when routing is deterministic (**Held-Out #2 `packet-spray`** on the exact same 44-node CLOS topology), `aura-sim` matches `ns-3-ub` to **-2.93% avg latency** and **+6.43% agg BW**.
3. **Small bidirectional LDST interleaving (`2nodes_ldst-cfg7`)**:
   - Using 1-packet interleaving for flows `< 64 KB` matches `ns-3-ub`'s average latency to **-1.21%** (`281.0 ns` vs `284.4 ns`); the remaining `-9.43%` aggregate BW difference comes from `ns-3-ub`'s prioritized 30 B read-request channel overlapping slightly tighter with opposite-direction 512 B store frames (`max 304.4 ns` vs `336.1 ns`).

## 4. Held-Out Validation Summary

Both unseen held-out scenarios pass the stated tolerance (**<= 5% avg latency, <= 10% agg BW**):
- **Held-Out #1 (`2nodes_single-tp-read`)**: `+1.02%` avg latency, `-1.01%` agg BW (3.6x faster wall time).
- **Held-Out #2 (`clos_32hosts_packet-spray`)**: `-2.93%` avg latency, `+6.43%` agg BW.

## 5. OpenURMA SystemC / gem5 Stack Note

Building the full OpenURMA SystemC + gem5 stack requires `libsystemc-dev`, the `OpenClickNP` runtime, and a full gem5 ARM64 build + UMDK kernel/userspace rootfs images (multi-GB download and multi-hour compile). Because that stack is not buildable with modest resources in this box environment, we defer full SystemC/gem5 co-simulation and validate UB network/protocol alignment directly against live `ns-3-ub` v2.1.0, while validating real Linux 6.12.107 kernel driver `ub_urma.ko` execution inside `aura-sim`'s own ARM64 full-system simulator (`tests/test_arm64_ub_fs.aura`).
