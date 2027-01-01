# DSE Area Estimation Model (`lib/sim/dse_pareto.aura`)

`dse-mo:estimate-area-mm2` provides a fast, transparent analytical silicon-area proxy (in mm², calibrated to a **7nm FinFET** process node) for multi-objective microarchitecture DSE:

```
area_mm2 = sram_bits * 4.32e-8 + cam_entries * 1.2e-4 + logic_kgates * 1.0e-4
```

## Components & Rationale

1. **SRAM Arrays (`sram-bits`)**: `4.32e-8 mm²/bit`
   - Based on 7nm 6T SRAM bit-cell density (~0.032 µm²/bit) multiplied by a 1.35× peripheral/wordline/sense-amp overhead factor (~0.0432 µm²/bit).
   - Covers branch-predictor tables (bimodal/gshare/TAGE counters), cache data/tag SRAMs, and stride-prefetcher tables.
2. **CAM / Associative Structures (`cam-entries`)**: `1.2e-4 mm²/entry`
   - Approximates content-addressable entries (BTB, TLB, MSHR, memory-controller scheduling queues) that require parallel tag comparators.
3. **Control & Arithmetic Logic (`logic-kgates`)**: `1.0e-4 mm²/kilo-gate`
   - Approximates synthesized random logic (~10 MGE/mm² effective density at 7nm with routing overhead).

## Limitations

This model is an **analytical DSE ranking proxy**, not a post-synthesis physical layout sign-off model (it does not model clock-tree routing congestion, dark-silicon thermal limits, or macro aspect-ratio floorplanning). It is intended to expose genuine accuracy-vs-area and throughput-vs-area Pareto trade-offs during evolutionary search.
