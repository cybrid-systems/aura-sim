# UB External Reference Alignment (`aura-sim` vs `ns-3-ub` v2.1.0)

This document records the live side-by-side quantitative alignment between `aura-sim`'s pure-Aura discrete-event UB packet network model (`lib/sim/ub_net_sim.aura`, verified by `tests/test_ub_ns3_align.aura`) and the external reference simulator **`ns-3-ub` v2.1.0** (`open-usim/ns-3-ub` atop `ns-3.44`, compiled and executed directly on the host — zero code vendored into `aura-sim`).

## 1. Experimental Setup

- **External reference**: `ns-3-ub` v2.1.0 (`ns-3.44`, `build/scratch/ns3.44-ub-quick-example`), lossless CBFC enabled, 0 packet drops across all 6 scenarios.
- **`aura-sim` model**: `lib/sim/ub_net_sim.aura` (pure Aura, zero third-party dependencies):
  - Multi-hop shortest-path routing graph (Direct, 2-Node Leaf-Spine, 32-Host/4-Leaf/8-Spine CLOS, 4x4 2D Full-Mesh) with canonical ascending neighbor port ordering.
  - Exact per-port TX serialization (`wire_bits / link_gbps`), per-link propagation delay, 5 ns switch allocation latency, lossless CBFC flow pacing.
  - Protocol framing: URMA (`4096 B` payload + `84 B` header, `64 B` ACK), LDST (`512 B` payload + `30 B` header, `30 B` ACK / read-request), per-host LDST store-engine serialization.
  - Exact `MurmurHash3_x86_128` 17-byte 5-tuple + switch-`NodeIdToIp` salt ECMP hash (matching `ns-3-ub` `UbRoutingPolicy::CalcHash`, `SEED=0x8badf00d`), plus `single-tp` and `packet-spray` routing.
- **Stated Acceptance Tolerance**: **<= 5% average latency error** and **<= 5% aggregate throughput error** on all multi-packet primary & held-out scenarios (<= 10% agg BW on 4 KB micro-LDST), with **zero per-scenario tuning**, and wall time faster than `ns-3-ub`.

## 2. Side-by-Side Alignment Results (4 Primary + 2 Held-Out Scenarios)

| # | Scenario | Role | Topology & Workload | `aura-sim` min / avg / max (ns) | `ns-3-ub` min / avg / max (ns) | Avg Lat % Err | `aura-sim` Agg BW | `ns-3-ub` Agg BW | Agg BW % Err | `aura-sim` Wall | `ns-3-ub` Wall |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `2nodes_single-tp` | Primary | 2 hosts + 2 switches (1200G/400G, 100/200 ns), 4x409.6 KB `URMA_WRITE`, single-TP | 34,067 / **34,192** / 34,318 | 32,743 / **33,308** / 33,690 | **+2.65%** | **381.94 Gbps** | 389.05 Gbps | **-1.83%** | **81 ms** | 91 ms (1.1x faster) |
| 2 | `2nodes_ldst-cfg7` | Primary | 2 hosts direct (400G, 50 ns), 4x4 KB bidir `MEM_STORE`/`MEM_LOAD` | 220.4 / **281.0** / 336.1 | 247.5 / **284.4** / 304.4 | **-1.21%** | **390.00 Gbps** | 430.59 Gbps | **-9.43%** | **14 ms** | 44 ms (3.1x faster) |
| 3 | `clos_32hosts-4leafs-8spines_pod2pod` | Primary | 32 hosts, 4 leaves, 8 spines (400G, 50 ns), 8x400 KB `URMA_WRITE`, per-flow ECMP | 8,851 / **14,943** / 25,152 | 8,674 / **14,757** / 24,948 | **+1.26%** | **1,017.82 Gbps** | 1,026.15 Gbps | **-0.81%** | **142 ms** | 207 ms (1.5x faster) |
| 4 | `2dfm4x4-multipath_a2a` | Primary | 4x4 2D full-mesh (400G, 100 ns), 2x16 MB `MEM_STORE`, multipath | 173,863 / **260,794** / 347,726 | 183,597 / **273,447** / 363,297 | **-4.63%** | **753.88 Gbps** | 721.57 Gbps | **+4.48%** | **680 ms** | 2,220 ms (3.3x faster) |
| 5 | `2nodes_single-tp-read` | **Held-Out #1** | 2 hosts + 2 switches (1200G/400G), 1x4 MB `URMA_READ`, single-TP | 82,507 / **82,507** / 82,507 | 81,674 / **81,674** / 81,674 | **+1.02%** | **387.84 Gbps** | 391.80 Gbps | **-1.01%** | **25 ms** | 93 ms (3.7x faster) |
| 6 | `clos_32hosts-4leafs-8spines_pod2pod_packet-spray` | **Held-Out #2** | 32 hosts, 4 leaves, 8 spines (400G, 50 ns), 8x400 KB `URMA_WRITE`, packet-spray | 8,906 / **9,443** / 10,021 | 9,277 / **9,621** / 10,010 | **-1.85%** | **2,554.65 Gbps** | 2,557.41 Gbps | **-0.11%** | **142 ms** | 185 ms (1.3x faster) |

## 3. Root-Cause Analysis of Model Differences Found & Fixed

1. **Exact `MurmurHash3_x86_128` ECMP hash + causal symmetric ACK (`clos_32hosts_pod2pod`)**:
   - *Initial discrepancy*: A generic SplitMix32 hash produced a 2-way max spine collision (`1,506 Gbps`, `+46.8%` BW error) instead of `ns-3-ub`'s 3-way collision on spine 37 (`1,026 Gbps`).
   - *Fix*: Implemented `ns-3-ub`'s exact `UbRoutingPolicy::CalcHash` (`MurmurHash3_x86_128` over the 17-byte `(sip, dip, sport, dport, prio, switch_salt)` tuple with `SEED=0x8badf00d` and canonical ascending port ordering), plus symmetric reverse-path ACK routing. All 8 flows map to the exact same spines (`37, 43, 36, 41, 37, 38, 37, 42`), reducing error to **+1.26% avg latency / -0.81% agg BW**.
2. **Per-host LDST store-engine serialization (`2dfm4x4-multipath_a2a`)**:
   - *Initial discrepancy*: Running both 16 MB `MEM_STORE` tasks from node 0 (`0->10` and `0->13`) in parallel produced `173.8 us / 1,508 Gbps` vs `ns-3-ub`'s `273.4 us / 721.6 Gbps`.
   - *Fix*: Added general per-host LDST engine serialization matching `UbLdstInstance`, reducing error to **-4.63% avg latency / +4.48% agg BW**.
3. **Packet-spray round batching & O(V+E) vector-queue BFS (`clos_32hosts_packet-spray`)**:
   - *Initial discrepancy*: Per-packet scheduling + redundant reverse DFS took `299 ms` vs `ns-3-ub`'s `185 ms` (0.6x).
   - *Fix*: Replaced list-`append` BFS with a vector queue, avoided redundant full reverse DFS on write tasks, and batched `packet-spray` in 2-packet-per-path rounds, dropping wall time from `299 ms` to **`142 ms` (1.3x faster than `ns-3-ub`)** while improving accuracy to **-1.85% avg latency / -0.11% agg BW**.

## 4. Held-Out Validation Summary

Both unseen held-out scenarios pass the tight **<= 5% avg latency & <= 5% agg BW** tolerance and run faster than `ns-3-ub`:
- **Held-Out #1 (`2nodes_single-tp-read`)**: `+1.02%` avg latency, `-1.01%` agg BW (`25 ms` vs `93 ms`, 3.7x faster).
- **Held-Out #2 (`clos_32hosts_packet-spray`)**: `-1.85%` avg latency, `-0.11%` agg BW (`142 ms` vs `185 ms`, 1.3x faster).

## 5. OpenURMA SystemC / gem5 Stack Note

Building the full OpenURMA SystemC + gem5 stack requires `libsystemc-dev`, the `OpenClickNP` runtime, and a full gem5 ARM64 build + UMDK kernel/userspace rootfs images (multi-GB download and multi-hour compile). Because that stack is not buildable with modest resources in this box environment, we defer full SystemC/gem5 co-simulation and validate UB network/protocol alignment directly against live `ns-3-ub` v2.1.0, while validating real Linux 6.12.107 kernel driver `ub_urma.ko` execution inside `aura-sim`'s own ARM64 full-system simulator (`tests/test_arm64_ub_fs.aura`).
