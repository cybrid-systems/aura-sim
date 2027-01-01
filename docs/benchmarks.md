# aura-sim M0 Benchmarks & Performance Root-Cause Analysis

Measured on Linux x86_64 inside `/workspace/aura-ci-root` with `aura dev 098c7a433` (`--preset ci`).

## 1. Before vs After Summary

### Event Kernel (`benchmarks/bench_kernel.aura`, 64 concurrent chains)

| Benchmark | Mode | Before (M0 4-ary `while` heap) | After (TCO O(1) Timing Wheel + Cached Sub-Vectors) | Speedup |
|---|---|---:|---:|---:|
| `bench_kernel_wheel` (50k events) | `interp` | 2,683 events/s | **6,162 events/s** (8,114 ms) | **2.3x** |
| `bench_kernel_wheel` (50k events) | `--jit` | 1,509 events/s | 1,093–4,406 events/s *(see Aura #6359)* | — |
| `bench_kernel_wheel` (50k events) | **AOT (`--emit-binary`)** | 9,516 events/s | **27,397 events/s** (1,825 ms) | **2.9x** |
| `bench_kernel_wheel` (**1,000,000 events**) | **AOT (`--emit-binary`)** | — | **24,787 events/s** (40,343 ms, flat O(1)) | — |
| `bench_kernel_heap` (50k, 4 priorities) | `interp` | 2,683 events/s | 2,075 events/s (24,091 ms) | — |
| `bench_kernel_heap` (50k, 4 priorities) | **AOT (`--emit-binary`)** | 9,516 events/s | 8,259 events/s (6,054 ms) | — |
| Standalone inline TCO wheel (200k events, no callback) | `--jit` | — | **333,889 events/s** (599 ms) | **221x** |
| Minimal 2-file wheel (`mw_2file`, 50k events) | `interp` / **AOT** | — | **18,860** / **33,624 events/s** | — |
| `bench_kernel` (5k events) | `--ir` | >20,000 ms (<250 events/s) | >20,000 ms *(Aura IR ceiling)* | — |

### Transaction Bus (`benchmarks/bench_bus.aura`, 16 in-flight roundtrips)

| Benchmark | Mode | Before | After | Speedup |
|---|---|---:|---:|---:|
| `bench_bus` (5,030 txns) | `interp` | 2,516 txns/s | **4,000 txns/s** (1,257 ms) | **1.6x** |
| `bench_bus` (5,030 txns) | `--jit` | 1,484 txns/s | **5,924 txns/s** (849 ms, now **1.5x faster than interp**) | **4.0x** |
| `bench_bus` (5,030 txns) | **AOT (`--emit-binary`)** | 8,918 txns/s | **14,664 txns/s** (343 ms) | **1.65x** |
| `bench_bus` (**50,030 txns**) | **AOT (`--emit-binary`)** | — | **14,168 txns/s** (3,531 ms, flat scaling) | — |

---

## 2. Micro-Benchmark Breakdown (Per-Operation Cost in Aura)

| Micro-benchmark | `interp` | `--jit` | AOT (`--emit-binary`) | Cost / op (AOT) |
|---|---:|---:|---:|---:|
| Fixnum `+` `while` loop (5M iters) | 39.7M ops/s | 90.9M ops/s | 5.7M ops/s | 175 ns |
| `vector-ref` (TCO, 200k ops) | 2.35M ops/s | 2.90M ops/s | **1.05M ops/s** | **~950 ns** |
| `vector-set!` (TCO, 200k ops) | 0.73M ops/s | 3.33M ops/s | **0.90M ops/s** | **~1,110 ns** |
| Nested `while` + `let` + `set!` (800k ops) | 3.57M ops/s | **0.123M ops/s (29x slower!)** | 1.29M ops/s | 775 ns |
| Local function call (50k ops) | 178k ops/s | 685k ops/s | 3.13M ops/s | 320 ns |
| Indirect vector handler call (100k ops) | 101k ops/s | 943k ops/s | 317k ops/s | 3,150 ns |
| Closure capturing local + `number?` (50k ops) | 159k ops/s | 781k ops/s | 254k ops/s | 3,940 ns |
| `sim:prng-range!` (old 7-op xorshift, 50k ops) | 100k ops/s | 116k ops/s | 86k ops/s | 11,600 ns |

---

## 3. Root-Cause Proof: Why 1M events/sec Is Currently Blocked by Aura Runtime

### A. `aura-sim`-Side Fixes Landed
1. **Pure TCO Hybrid O(1) Timing Wheel (256 slots, intrusive free-list) + TCO Binary Overflow Heap**: Eliminated all `while` / local `set!` loops on the hot path (avoiding Aura's `aura_c_cell_new()` heap-boxing in AOT and the 29x nested-`while` penalty in `--jit`).
2. **Module-level cached sub-vectors (`*k-wh*`, `*k-wt*`, `*k-wnext*`, `*k-wseq*`, `*k-wtgt*`, `*k-wpay*`, `*k-handlers*`) + 8-slot `*k-ctrl*`**: Cut per-event `vector-ref`/`vector-set!` operations from ~50 down to ~18–20.
3. **Inlined wheel fast-path in `sim-run-wheel-fast` and `sim:schedule`**, plus `qos == 0` fast-path in `bus-wire-transmit!`.
4. **Pure fixnum 32-bit LCG PRNG** replacing 7 `bitwise-*` ops per call (avoiding the `--jit` `bitwise-and` cliff).
5. **Consistent `if`-branch return types** eliminating `eval_ir` `Any`/`Int` type-join warnings in `lib/sim/kernel.aura`.

### B. Proven Aura Runtime Ceilings (Upstream Issues Filed)
1. **AOT (`--emit-binary`) Ceiling — [cybrid-systems/aura#6358](https://github.com/cybrid-systems/aura/issues/6358)**:
   - Inspecting `--emit-c` output shows every primitive except `abs` (`AURA_C_PT_ABS`) emits `aura_c_prim_apply_tag(0u, "vector-ref", ...)` → `aura_c_prim_name()`, which runs a **linear chain of ~80 `strcmp()` calls** on every `vector-ref`, `vector-set!`, `modulo`, `quotient`, and `bitwise-*`.
   - At ~1,000 ns per `vector-ref`/`vector-set!`, even the theoretical leanest O(1) timing wheel (~19–22 vector ops/event: pop + free-list + handler lookup + push) has a **hard mathematical AOT ceiling of ~33k–45k events/sec** (`1,000,000 / 22`). Our `aura-sim` kernel hits **27.4k events/sec** (81% of the minimal 2-file ceiling of 33.6k events/sec).
   - Once Aura lowers `vector-ref`/`vector-set!`/`modulo` to inline C ops (bringing them from ~1,000 ns to ~5–10 ns), this exact `aura-sim` TCO timing wheel architecture will scale past **1M–5M+ events/sec** with zero changes to `aura-sim`.
2. **`--jit` & `--ir` Cliffs and Miscompilation — [cybrid-systems/aura#6359](https://github.com/cybrid-systems/aura/issues/6359)**:
   - Even in pure TCO, `vector-ref`/`vector-set!` is ~300–345 ns/op (~3.0M ops/s vs 90.9M ops/s for fixnum `+`), capping a single-file inline timing wheel at **333,889 events/sec** under `--jit`.
   - Nested `while`+`let` is 29x slower than `interp` (`0.123M` vs `3.57M` ops/s); `bitwise-and` in a TCO loop causes a >40x cliff; and a clean 60-line 2-file timing wheel (`mw_2file`) crashes under `--jit` with `error: type error: vector-ref: not a vector` while passing in both `interp` and AOT.
   - `--ir` remains >20s for 5k events.
3. **Default Evaluator Stateful Inline Arg Re-evaluation — [cybrid-systems/aura#6357](https://github.com/cybrid-systems/aura/issues/6357)**:
   - Worked around in `aura-sim` via explicit `let*` bindings.

## 4. Reproducing

```bash
# Event kernel (50k wheel + 50k heap)
aura --preset ci benchmarks/bench_kernel.aura
aura --preset ci --emit-binary benchmarks/bench_kernel.aura /tmp/bench_kernel && /tmp/bench_kernel

# Transaction bus (5k txns)
aura --preset ci benchmarks/bench_bus.aura
aura --preset ci --jit benchmarks/bench_bus.aura
aura --preset ci --emit-binary benchmarks/bench_bus.aura /tmp/bench_bus && /tmp/bench_bus
```

## 5. Re-measurement on Aura `6440e12aa` (fixes for #6357, #6358, #6359)

Measured 2027-01-01 (Asia/Shanghai) inside `/workspace/aura-ci-root`, `aura dev 6440e12aab27`, `--preset ci`. The box was shared with other builds (load average 5–15), so each figure is the best of 3 runs unless noted. "Before" is aura-sim `12093fc` (with the `let*` workaround) on the same runtime; "After" is the current tree with the `let*` workaround reverted and the bus JIT fix below.

### Event kernel (`benchmarks/bench_kernel.aura`)

| Benchmark | Mode | M0 doc (098c7a433) | 12093fc on 6440e12aa | Current on 6440e12aa |
|---|---|---:|---:|---:|
| `bench_kernel_wheel` (50k) | interp | 6,162 events/s | 6,264 | 6,360 |
| `bench_kernel_wheel` (50k) | `--jit` | 1,093–4,406 | **182,481** | **183,823** |
| `bench_kernel_wheel` (50k) | AOT | 27,397 | 390,625 | 390,625 |
| `bench_kernel_wheel` (1M) | AOT | 24,787 | 400,320 | 394,632 |
| `bench_kernel_heap` (50k, 4 prios) | interp | 2,075 | 2,444 | 2,514 |
| `bench_kernel_heap` (50k, 4 prios) | `--jit` | — | fails (see below) | fails (see below) |
| `bench_kernel_heap` (50k, 4 prios) | AOT | 8,259 | 131,926 | 133,333 |
| `bench_kernel_heap` alone (50k) | `--jit` | — | fails: recursion depth / stack overflow | same |
| Minimal 2-file wheel (50k) | interp / `--jit` / AOT | 18,860 / — / 33,624 | — | 20,096 / 260,416 / 510,204 |

### Transaction bus (`benchmarks/bench_bus.aura`)

| Benchmark | Mode | M0 doc (098c7a433) | 12093fc on 6440e12aa | Current on 6440e12aa |
|---|---|---:|---:|---:|
| `bench_bus` (5,030 txns) | interp | 4,000 txns/s | 4,040 | 4,098 |
| `bench_bus` (5,030 txns) | `--jit` | 5,924 | 5,862 | **67,066** |
| `bench_bus` (5,030 txns) | AOT | 14,664 | 218,694 | 218,694 |
| `bench_bus` (50,030 txns) | interp | — | 4,006 | 4,088 |
| `bench_bus` (50,030 txns) | `--jit` | — | **826** (gets slower with size) | **68,628** (flat) |
| `bench_bus` (50,030 txns) | AOT | 14,168 | 227,408 | 219,428–228,446 |

### Root causes found on 6440e12aa

1. **`bench_bus` `--jit` ~6k txns/s was an aura-sim problem, fixed here.** `lib/sim/bus.aura` called `symbol->string` in four error messages. The JIT only compiles primitive calls whose result is consumed in a whitelisted way, and `symbol->string` is not on that list, so the trace showed `[jit] scan: refused primitive value format` / `[jit] fallback: refused primitive value call` and the whole bus ran on the IR fallback, which also slowed down as the run grew (50k txns: 826 txns/s). The error messages now pass the symbol as an `error` irritant instead of converting it, so the message still names the bad role/kind. After that the bus JIT-compiles (67 functions) and `--jit` reaches ~67–69k txns/s, flat with size.
2. **`bench_kernel_heap` `--jit` failure is an Aura runtime problem (not changed in aura-sim).** Filed as [cybrid-systems/aura#6360](https://github.com/cybrid-systems/aura/issues/6360) (closure allocation) and [cybrid-systems/aura#6361](https://github.com/cybrid-systems/aura/issues/6361) (tail calls not eliminated). Two separate upstream defects show up:
   - In `bench_kernel.aura`, `bench_kernel_wheel` runs first and prints ~180k events/s; the following `bench_kernel_heap` call then fails with `resource exhausted: allocation capacity exhausted`. The same happens for any second call of `run-bench`, even with 100 events. Reduced trigger: a `--jit` program that loads `lib/sim/kernel.aura` (the failure disappears if `sim:prng-range!` is removed from the kernel), defines the benchmark's `seed-chains` and `run-bench` (whose handler is a `lambda` created on each call), and then calls a function that returns a fresh `lambda`. Creating lambdas at top level, or registering a named top-level handler, works repeatedly. Registering a named top-level handler instead of a lambda would hide the bug, so aura-sim keeps the lambda.
   - Running the heap benchmark alone under `--jit` fails with `internal error: recursion depth exceeded (>2048)` when the stack is unlimited, and with SIGSEGV stack exhaustion on the default 8 MB stack. The heap path runs through the tail-recursive `sim-run-general`, which the interpreter executes in constant stack (1M events succeed), so `--jit` is not eliminating these tail calls. AOT hits the same non-TCO behaviour at 1M heap events (`recursion depth exceeded (>1048576)`), while 50k heap events pass on AOT. This matches the recursion-depth regression reported on aura main 6440e12aa; it will be re-checked once the upstream fix lands. Driving the kernel with `sim:step` in a `while` loop does complete under `--jit` (heap ~60k events/s), but that is a workaround for the runtime bug and was not adopted.
3. **Correctness on 6440e12aa.** All 8 test files pass in interp, including `test_kernel` after reverting the `let*` workaround for #6357. Under `--jit`, `test_component` stops with `arity mismatch: fn expects 1 argument, got 2` (the deliberately wrong-arity policy that `try` is supposed to reject) and `test_dsl` fails 3 cases with `runtime type mismatch: expected String, got Value`. Under AOT, `test_kernel` fails `cancel-event` and `repeat-10-runs-identical`, `test_component` fails 1 case, `test_dsl` fails 2 cases, and `test_determinism` / `test_stats_trace` do not emit C (`cannot emit C: hashes` / `json-encode` / `json-parse`). The unmodified `12093fc` tree fails exactly the same cases, so these come from the runtime, not from the aura-sim changes.

## 6. M1 Functional-Mode ISA Decoder & Decode Cache (aura dev 6440e12aa)

| Benchmark | Interpreter | `--jit` | Notes |
|---|---|---|---|
| `isa:decode` (50k mixed A64 instructions, 64-bucket dispatch table, 215 descriptions) | 14,619 decodes/s | 21,195 decodes/s | O(k) operand extraction; 0/100,000 mismatches vs capstone 5.0.7 |
| `benchmarks/bench_decode_cache.aura` (60,003 insts) — cache OFF | 5,447 inst/s (11,015 ms) | 5,844 inst/s (10,267 ms) | Identical result (`sum = 200010000`) |
| `benchmarks/bench_decode_cache.aura` (60,003 insts) — cache ON | 7,693 inst/s (7,799 ms) | 7,853 inst/s (7,640 ms) | **1.41x** interp / **1.34x** `--jit`, 99.99% hit rate (59,997 hits / 6 misses) |

Notes:
- AOT (`--emit-binary`) does not currently support runtime `defmacro` (`definst`), so M1 ISA/CPU modules run in interpreter and `--jit` modes.
- Importing all 5 M1 modules together under `--jit` hits an upstream Aura JIT contract violation (`dce_elided_deopt_meta.h:31: result_slot <= 0xFFFFu`); each individual test suite runs cleanly under both interpreter and `--jit`.
