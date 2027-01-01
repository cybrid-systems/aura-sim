# aura-sim Functional Performance Benchmarks

Runtime: `aura dev` (`b60aa38e3`, with upstream `#6362`, `#6363`, and `#6367` landed) and `aura-6440snap` (`--preset dev`, Release `-O3 -DNDEBUG`).
- **Interpreter mode**: Active and fully verified (all 30 test suites, Capstone 100k, QEMU 10.0.13 diff, CoreMark 5/5 CRCs bit-exact).
- **`--jit` mode**: Unblocked by [cybrid-systems/aura#6367](https://github.com/cybrid-systems/aura/issues/6367) (`b60aa38e3`); full M1 imports, `hello_libc.elf`, and CoreMark 1-iter & 3-iter now complete with bit-exact CRCs when `cpu_a64_ext` is required after `decode_cache` (working around newly filed [cybrid-systems/aura#6369](https://github.com/cybrid-systems/aura/issues/6369): diamond `require` re-evaluates shared module top-level definitions under `--jit`). Currently `0.67x–1.10x` of interpreter speed due to `exec_jit` type warnings on `Vector<Any>`/`Bool` joins and dynamic closure dispatch.
- **AOT mode**: Currently blocked by open upstream `#6364`, `#6365`, and `#6366`.

Reference AArch64 guest binaries were compiled natively on Debian 13 ARM64 using conda-forge **GCC 16.2.0** (`aarch64-conda-linux-gnu-gcc 16.2.0 -static -O2`, conda sysroot static glibc).

---

## 1. Before / After Summary (Interpreter Mode, `aura-6440snap --preset dev`)

| Benchmark | Guest Instructions | Baseline (`2ea786f`) | Pass 1 (`1ff0063`) | Pass 2 (Current) | Speedup vs Baseline | Correctness |
|---|---:|---:|---:|---:|---:|---|
| Tight loop (`benchmarks/bench_decode_cache.aura`, `dcache` ON) | 60,003 | 7,606 inst/s (7,888 ms) | 120,006 inst/s (500 ms) | **119,053–120,006 inst/s** (500–504 ms) | **15.65x–15.78x** | `sum=200010000` exact |
| Static glibc `hello_libc.elf` (GCC 16.2.0 `-static -O2`) | 90,372 | 6,846 inst/s (13,199 ms) | 18,431 inst/s (4,903 ms) | **20,181 inst/s** (4,478 ms) | **2.95x** | `LIBC_OK: argc=3 sum=44 f=1.50` (exact native match) |
| Official EEMBC CoreMark 1-iter (`coremark_1.elf 0x0 0x0 0x66 1`, GCC 16.2.0) | 409,206 | 6,460 inst/s (63,341 ms, 0.0158 iter/s) | 21,458–22,841 inst/s (17,915–19,070 ms) | **26,898 inst/s** (15,213 ms, **0.0657 iter/s**) | **4.16x** | All 5 CRCs bit-exact (`0xe9f5 / 0xe714 / 0x1fd7 / 0x8e3a / 0xe714`) |
| Official EEMBC CoreMark 3-iter (`coremark_1.elf 0x0 0x0 0x66 3`, GCC 16.2.0) | 996,314 | ~6,460 inst/s | — | **29,433 inst/s** (33,850 ms; steady-state iters 2–3 ≈ **31,500–33,175 inst/s**) | **4.56x** (steady-state **4.88x–5.14x**) | All 5 CRCs bit-exact |

Verification gates kept 100% green after all optimizations:
- All 30 test suites (`tests/test_*.aura`, M0–M3): **0 failures**.
- Capstone 5.0.7 100,000 random A64 encodings: **27,133 / 27,133 matched, 0 false positives, 0 mnemonic mismatches**.
- Live `qemu-aarch64 10.0.13 -d in_asm,cpu,nochain` diff on GCC 16.2.0 `trace_prog.elf`: **24/24 TBs, 218/218 instructions, 0 divergences**.

---

## 2. Per-Mode Re-Measurement on `aura b60aa38e3` (`#6362`, `#6363`, `#6367` Landed)

Apples-to-apples comparison on the exact same Release `-O3` `aura dev (b60aa38e3)` binary:

| Benchmark | Guest Insts | Interp (`--preset dev`) | JIT (`--jit --preset dev`) | JIT / Interp | Correctness |
|---|---:|---:|---:|---:|---|
| Tight loop (`bench_decode_cache.aura`, `dcache` ON) | 60,003 | **110,911 inst/s** (541 ms) | **112,155 inst/s** (535 ms) | **1.01x** | `sum=200010000` exact |
| Tight loop (`bench_decode_cache.aura`, `dcache` OFF) | 60,003 | **4,487 inst/s** (13,371 ms) | **4,931 inst/s** (12,167 ms) | **1.10x** | `sum=200010000` exact |
| Static glibc `hello_libc.elf` (GCC 16.2.0) | 90,372 | **19,426 inst/s** (4,652 ms) | **17,541 inst/s** (5,152 ms) | **0.90x** | `LIBC_OK: argc=3 sum=44 f=1.50` |
| Official EEMBC CoreMark 1-iter (GCC 16.2.0) | 409,206 | **26,472 inst/s** (15,458 ms, 0.0647 iter/s) | **25,195 inst/s** (16,241 ms, 0.0616 iter/s) | **0.95x** | All 5 CRCs bit-exact (`0xe9f5 / 0xe714 / 0x1fd7 / 0x8e3a / 0xe714`) |
| Official EEMBC CoreMark 3-iter (GCC 16.2.0) | 996,314 | **29,878 inst/s** (33,346 ms; steady-state iters 2–3 ≈ **32,835 inst/s**) | **20,005 inst/s** (49,803 ms) | **0.67x** | All 5 CRCs bit-exact |
| AOT (`--emit-binary`) | — | — | — | — | Blocked by open upstream `#6364`, `#6365`, `#6366` |

### Observations on `--jit` (`b60aa38e3`)
- `#6367` fix resolved the FlatAST > 65,535 assertion crash; full `aura-sim` programs now run under `--jit` and produce bit-exact CoreMark CRCs.
- Discovered and filed [cybrid-systems/aura#6369](https://github.com/cybrid-systems/aura/issues/6369): under `--jit`, a diamond `require` (`main` -> `A`, `B` -> `A`, `C` -> `A`) re-evaluates `A`'s top-level definitions when `C` loads, wiping mutable registrations made by `B` (`cpu_a64_ext` handlers). Moving `(require "lib/sim/cpu_a64_ext" all:)` after `decode_cache` works around it for benchmarking.
- Hot functions that return either a `Vector` or `#f` (e.g. `dcache` lookups) emit `type warning (exec_jit): if branches join Vector<Any> and Bool under production typing`, causing JIT bailouts to the interpreter and keeping `--jit` throughput near interpreter parity (`0.67x–1.10x`).

---

## 3. Profiling Breakdown & Interpreter Ceiling

### Baseline Hotspots (60,000-op micro-profile on `aura-6440snap` interp)
| Component | Time (60k ops) | Throughput | Share of 7,888 ms Baseline |
|---|---:|---:|---:|
| `isa:operand` alist scan (5 lookups/inst) | 2,525 ms | 23,762 ops/s | 32.0% |
| `u64:add-with-carry` (per-op `#(lo hi nzcv)` alloc) | 1,659 ms | 36,166 ops/s | 21.0% |
| `mem:read-u32` per-inst fetch (1-page / 2-page thrash) | 1,148 / 1,387 ms | 52,264 / 43,258 ops/s | 14.6%–17.6% |
| `cpu:step!` + `dcache-lookup` + per-step `vector-set!` | ~2,550 ms | — | 32.4% |

### Aura Interpreter Primitive Costs (60,000 ops)
| Primitive | Time (60k ops) | Throughput | Cost / op |
|---|---:|---:|---:|
| Empty loop | 14 ms | 4,285,714 ops/s | 0.23 µs |
| `vector-ref` | 13 ms | 4,615,384 ops/s | 0.22 µs |
| `bitwise-and` | 122 ms | 491,803 ops/s | 2.03 µs |
| `vector-set!` | 194 ms | 309,278 ops/s | 3.23 µs |
| `bytes-ref 'u32le` | 209 ms | 287,081 ops/s | 3.48 µs |
| `bytes-set! 'u32le` | 215 ms | 279,069 ops/s | 3.58 µs |
| Closure call | 221 ms | 271,493 ops/s | 3.68 µs |

### Documented Interpreter Ceiling on CoreMark
- **97.4%** of CoreMark dynamic instructions (**398,467 / 409,206**; only 10,739 fallback) run specialized zero-allocation closures with inlined 64-entry page cache, precomputed ISA extractors, general `(subs + b.cond)` TB fusion, and direct TB chaining.
- Steady-state CoreMark averages **~30–32 µs/inst** (~31,500–33,175 inst/s, **~5x** baseline), bounded directly by the Aura interpreter's per-primitive costs (~3.7 µs/closure call, ~3.2 µs/`vector-set!`, ~3.5 µs/`bytes-ref`, ~2.0 µs/`bitwise-and`).
- Reaching **≥10x CoreMark (≥64,600 inst/s)** requires either upstream interpreter primitive speedups ([aura#6368](https://github.com/cybrid-systems/aura/issues/6368)), JIT compilation without `Vector<Any>/Bool` type bailouts, or AOT (`#6364–#6366`).

---

## 4. Optimizations Applied

1. **Precomputed ISA field extractors (`lib/sim/isa.aura`)**:
   - `isa-compile-fields` precomputes `#(name neg-shift mask)` vectors at ISA load time, eliminating per-operand `isa-extract` / `isa-bit-width-mask` helper calls during decode.
2. **Inlined 64-entry direct-mapped page cache + 64-byte line SMC tracking (`lib/sim/memory.aura`, `lib/sim/decode_cache.aura`, `lib/sim/se_linux.aura`)**:
   - Replaced the thrashing 1-entry hot page cache with a 64-entry direct-mapped page cache inlined directly into `mem:read-*`, `mem:write-*`, and compiled `ldr/str/ldrsh/ldp/stp` closures (1 page lookup for 64-bit `ldr` and 128-bit `ldp/stp`; `(< bhi 65536)` fast path avoids `bitwise-and` on stack/heap addresses).
   - 64-byte cache-line SMC tracking + code-page-aware `munmap`/`mprotect` invalidation (`mem:has-code-page-in-range?`) dropped CoreMark invalidations from **195 → 0** and decode misses from **32,296 → 7,377** while preserving exact SMC detection.
3. **Specialized zero-allocation closures + general TB fusion + direct TB chaining (`lib/sim/decode_cache.aura`, `lib/sim/cpu_a64.aura`)**:
   - Pre-extracts all static operands, branch targets, `u64:decode-bit-masks`, and inlined all 14 `b.cond` predicates once at cache fill time; added zero-alloc 64-bit `ubfm`, fast no-borrow `subs-shifted-reg`, and 32-bit + 64-bit counted self-loop fusion.
   - General `(subs-imm / subs-shifted-reg + b.cond)` fusion for all straight-line TBs.
   - Direct 2-way TB chaining (`tb[4..7]`) inside `cpu:run!` eliminates `arithmetic-shift` + `bitwise-and` + `tbk`/`tbv` lookups across ~93,000 CoreMark TB transitions.
   - Decoded-entry reuse across overlapping TBs in `dcache-build-tb!`.

---

## 5. Release `-O3` Interpreter Primitive Verification ([cybrid-systems/aura#6368](https://github.com/cybrid-systems/aura/issues/6368))
Confirmed `aura-6440snap` is a genuine Release build (`CMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`) and compared side-by-side against the official `aura v0.3.17` (`linux-x86_64`) release binary (`N = 200,000` tight loop):

| Primitive | `aura v0.3.17` Release (`--preset dev`) | `aura 6440e12` (`--preset dev`) | `aura 6440e12` (default) |
|---|---:|---:|---:|
| `empty-loop` | 250 ns/op | 165 ns/op | 155 ns/op |
| `vector-ref` | 360 ns/op | 225 ns/op | 230 ns/op |
| `vector-set!` | 3,760 ns/op | 2,445 ns/op | 2,670 ns/op |
| `bitwise-and` | 2,215 ns/op | 2,135 ns/op | 2,720 ns/op |
| `bytes-ref 'u32le` | 2,870 ns/op | 2,695 ns/op | 2,950 ns/op |
| `closure-call` | 3,030 ns/op | 4,525 ns/op | 3,220 ns/op |

Filed upstream perf issue [cybrid-systems/aura#6368](https://github.com/cybrid-systems/aura/issues/6368).
