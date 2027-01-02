# Issue #76 — Profile-Guided Guest-Block AOT/JIT Translation (ARM64 FS & RV64 FS)

## Clean Toolchain
- `AURA_BIN=/workspace/aura-v0318-clean/aura-0.3.18-linux-x86_64/bin/aura` (Aura v0.3.18, `cybrid-systems/aura` main `2bbd4c77`)
- Pipeline: pure-Aura guest-block translator (`lib/sim/arm64_dbt.aura`) -> `aura --emit-c --no-runtime` -> `std/cbuild` (`cbuild-object!` + `cbuild-link!`) -> `std/ffi`.
- Zero-FFI-overhead dispatch: `arm64_fs_cpu.o` declares `(c-extern dbt-run-block ...)`, linked with `dbt_router.o` + incremental `dbt_batch_0..K.o` (content-hash cached in `/tmp/aura-sim-dbt-cache/`).

## Current Status (2027-01-02 09:28 UTC+8)
### What Works
- **Full 1.15B ARM64 Linux FS boot with live online guest-block AOT compilation & dispatch is 100% bit-exact vs pure interpreter:**
  - `EXACT_UART #t` (14,668 bytes), `EXACT_EL0 #t` (31), `EXACT_PC #t` (2163159508), `EXACT_TRAPS #t` (20302).
  - Earlier `b0-k30/b0-k31` lockstep miscompare (at inst 2,211,838) was root-caused and fixed: stale `.o` in `/tmp/aura-sim-dbt-cache` from before fixing `(= nd 0) -> done` in `chain`. Added versioned cache key (`arm64_v5_b*`).
- **Invalidation (verified):**
  - `TLBI`: bumps `tlb-meta[0]` (`tgen`) and `tlb-meta[5]` (`bgen`); `chain` and `a64-bb-run-slice` immediately exit and re-walk VA->PA via TLB.
  - `IC` and code-page writes: per-page `dbt-code-bm (Array U32 2048)` in `Ram256` tracks physical pages with compiled DBT blocks; `IC` or any store (interpreter or DBT) to a DBT code page bumps `dbt-meta[7]` (`cgen`), invalidating DBT entries in O(1). Across 1.15B boot, `cgen` stays stable at `4` from 119M to 1,150M.
- **`bb-hits` / `hot-q` duplicate bug fixed:**
  - `a64-bb-fill` previously zeroed `bb-hits[blk]` on every `bgen` (`TLBI`) bump; fixed to zero `bb-hits[blk]` only when `bb-tag[blk]` actually changes.

### Current Bottlenecks & Next Steps
1. **Coverage (`dbt_insts = 104.5M / 1.15B = 9.1%`, target 65–80%):**
   - 79 of 168 compiled hot blocks bail out mid-block (`bail_mid`) due to unsupported `bop`s, breaking chaining and falling back to the interpreter.
   - Check and implement the top missing `bop`s + add cross-batch chaining in `dbt-run-block` + tune threshold/batching so all boot phases (0..1.15B) are covered.
2. **Cold compile time (`10,474 ms`, target `<= 1,000 ms`):**
   - Each memory op currently inlines ~180 lines of C (`68K` lines total across batches). Extract compact static `d-ld8/16/32/64`, `d-st8/16/32/64`, `d-ldp64/stp64` helpers to shrink generated C by ~10x and compile 64-block batches with `-O2` in ~150-250 ms.
3. **DBT execution speed (target ARM64 FS <= 9,467 ms cold end-to-end incl. compile vs 14,201 ms = >= 1.5x):**
   - Eliminate remaining `c-extern` calls on hot paths, enable cross-batch chaining, use native 64-bit `Int` arithmetic in hot loops, and verify ARM64+UB FS (15,136 UART bytes, 440 EL0 insts).
4. **RV64 FS Guest-Block DBT:**
   - Implement `lib/sim/rv64_dbt.aura` with the same incremental-batch `c-extern`/`c-export` pipeline, `SFENCE.VMA`/`FENCE.I`/code-page invalidation, lockstep check, and end-to-end speedup vs 13,187 ms.
5. **`--jit` path test, full regression suite, commit & push to main, update & close #76.**
