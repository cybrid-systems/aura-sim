# aura-sim Functional Performance Benchmarks

Runtime: `aura-6440snap` (`--preset dev`, interpreter mode; `--jit` currently blocked on full M1 imports by upstream [cybrid-systems/aura#6367](https://github.com/cybrid-systems/aura/issues/6367), where FlatAST node count > 65,535 triggers `dce_elided_deopt_meta.h:31 result_slot <= 0xFFFFu`; no AOT binary compiler mode is present in `aura-6440snap`).

Reference AArch64 guest binaries were compiled natively on Debian 13 ARM64 using conda-forge **GCC 16.2.0** (`aarch64-conda-linux-gnu-gcc 16.2.0 -static -O2`, conda sysroot static glibc).

---

## 1. Before / After Summary (Commit `2ea786f` → Performance Pass)

| Benchmark | Guest Instructions | Baseline (`2ea786f`) | After Perf Pass | Speedup | Correctness |
|---|---:|---:|---:|---:|---|
| Tight loop (`benchmarks/bench_decode_cache.aura`, `dcache` ON) | 60,003 | 7,606 inst/s (7,888 ms) | **120,006 inst/s** (500 ms) | **15.78x** | `sum=200010000` exact |
| Static glibc `hello_libc.elf` (GCC 16.2.0 `-static -O2`) | 90,372 | 6,846 inst/s (13,199 ms) | **18,431 inst/s** (4,903 ms) | **2.69x** | `LIBC_OK: argc=3 sum=44 f=1.50` (exact native match) |
| Official EEMBC CoreMark (`coremark_1.elf 0x0 0x0 0x66 1`, GCC 16.2.0 `-static -O2`) | 409,206 | 6,460 inst/s (63,341 ms, **0.0158 iter/s**) | **21,458–22,841 inst/s** (17,915–19,070 ms, **0.0524–0.0558 iter/s**) | **3.32x–3.54x** | All 5 CRCs bit-exact (`0xe9f5 / 0xe714 / 0x1fd7 / 0x8e3a / 0xe714`) |

Verification gates kept 100% green after all optimizations:
- All 15 test suites (`tests/test_*.aura`, 48/48 cases): **0 failures**.
- Capstone 5.0.7 100,000 random A64 encodings: **27,133 / 27,133 matched, 0 false positives, 0 mnemonic mismatches**.
- Live `qemu-aarch64 10.0.13 -d in_asm,cpu,nochain` diff on GCC 16.2.0 `trace_prog.elf`: **24/24 TBs, 218/218 instructions, 0 divergences**.

---

## 2. Profiling Breakdown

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

### CoreMark Dynamic Instruction Profile (409,206 instructions)
Top dynamic instructions: `b.cond` (56k), `ldr-imm` (39k), `orr-shifted-reg`/`mov` (34k), `subs-imm` (27k), `and-imm` (23k), `add-imm` (23k), `subs-shifted-reg` (22k), `str-imm` (16k), `add-shifted-reg` (15k), `cbnz` (14k), `ubfm` (14k), `cbz` (13k), `ldrsh-reg` (12k), `sub-imm` (10k), `eor-shifted-reg` (10k), `madd` (10k), `movz` (8k), `sbfm` (7k).

---

## 3. Optimizations Applied

1. **Inlined 64-entry direct-mapped page cache + 64-byte line SMC tracking (`lib/sim/memory.aura`)**:
   - Replaced the thrashing 1-entry hot page cache with a 64-entry direct-mapped page cache inlined directly into `mem:read-u8/u16/u32/u64` and `mem:write-u8!/u16!/u32!/u64-lohi!` (eliminates 1 closure call per memory access).
   - Replaced per-fetch `mem:read-u32` SMC polling with 64-byte cache-line SMC tracking (`mem:mark-code-page!` + `mem-check-smc!`): data writes near `.text` no longer cause false cache invalidations (dropped CoreMark invalidations from **195 → 1** and decode misses from **32,296 → 8,165**), while real self-modifying code still invalidates immediately.
2. **Specialized zero-allocation compiled closures (`lib/sim/decode_cache.aura`)**:
   - Pre-extracts all static operands, branch targets, `u64:decode-bit-masks`, and condition predicates once at cache fill time for all hot A64 instruction families (ALU imm/shifted-reg, logical imm/reg, `movz/n/k`, `adr/adrp`, branches, `ldr/str/ldrsh/ldp/stp`, `ubfm/sbfm`, `madd/msub`, `csel`).
   - Eliminated per-instruction `#(lo hi nzcv)` allocations, runtime `rn/rm == 31` checks, redundant `rhi` `vector-set!` when already 0, and `bitwise-and` on no-carry/no-borrow fast paths.
3. **Hoisted `cpu:run!` loop + Translation Block (TB) fusion (`lib/sim/cpu_a64.aura`, `lib/sim/decode_cache.aura`)**:
   - Hoisted `mem`, `rlo`, `rhi`, and cache arrays out of `cpu:step!`; kept `pc`, `n`, and `hits` in loop locals (zero per-step `vector-set!` bookkeeping).
   - Fused up to 16 straight-line instructions into unrolled TBs (up to 8 unrolled), with tight self-looping TB execution and exact `subs-imm + b.ne` flag fusion while preserving exact `max-steps` budgets and SMC checks.

---

## 4. Upstream Runtime Limits
- [cybrid-systems/aura#6367](https://github.com/cybrid-systems/aura/issues/6367): `--jit` crashes with `dce_elided_deopt_meta.h:31 result_slot <= 0xFFFFu` when imported modules expand past 65,535 FlatAST nodes. Once fixed upstream, re-benchmarking under `--jit` is expected to yield an additional multiplier on top of these algorithmic speedups.
