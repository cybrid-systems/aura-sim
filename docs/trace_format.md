# aura-sim Trace Formats (`lib/sim/trace_io.aura`)

## 1. Binary ChampSim `input_instr` Format (64 bytes / record, little-endian)

Compatible with standard ChampSim trace-driven cache/branch studies:

| Byte Offset | Size | Type | Field |
|---:|---:|---|---|
| 0 | 8 | `u64le` | `ip` (instruction pointer) |
| 8 | 1 | `u8` | `is_branch` (0 or 1) |
| 9 | 1 | `u8` | `branch_taken` (0 or 1) |
| 10 | 2 | `u8[2]` | `destination_registers[2]` |
| 12 | 4 | `u8[4]` | `source_registers[4]` |
| 16 | 16 | `u64le[2]` | `destination_memory[2]` (store addresses; 0 = unused) |
| 32 | 32 | `u64le[4]` | `source_memory[4]` (load addresses; 0 = unused) |

API: `traceio:encode-champsim`, `traceio:decode-champsim`, `traceio:write-champsim!`, `traceio:read-champsim`, `traceio:replay-champsim-on-hierarchy!`.

## 2. Compact Text Memory Trace Format

One event per line:

```
R <addr> <size> <pc>
W <addr> <size> <pc>
```

API: `traceio:format-mem-trace`, `traceio:parse-mem-trace`, `traceio:replay-mem-on-hierarchy!`.
