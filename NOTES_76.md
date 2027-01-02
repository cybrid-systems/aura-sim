# Issue #76 — Profile-Guided Guest-Block AOT/JIT Translation (ARM64 FS & RV64 FS)

## Clean Toolchain & Portability
- `AURA_BIN` (clean Aura v0.3.18, `cybrid-systems/aura` main `2bbd4c77`)
- Pipeline: pure-Aura guest-block translator (`lib/sim/arm64_dbt.aura`, `lib/sim/rv64_dbt.aura`) -> `aura --emit-c --no-runtime` -> `std/cbuild` (`cbuild-object!` + `cbuild-link!`) -> `std/ffi`.
- Zero-FFI-overhead dispatch: `arm64_fs_cpu.o` / `rv64_csub_cpu.o` declare `(c-extern dbt-run-block ...)`, linked with `dbt_router.o` + incremental `dbt_batch_0..K.o` (content-hash cached in `/tmp/aura-sim-dbt-cache/`).
- Portability rule: no hardcoded `/workspace/...` paths; rebase on `origin/main` before pushing to preserve CI portability fixes (`lib/sim/fs_images.aura`, `aura test --grant ffi,exec,write:/tmp/`).

## Current Status (2027-01-02 10:18 UTC+8)
### Committed Locally (`28b5ed7`, ahead of `origin/main` `2dcd7a0`)
- Live profile-guided ARM64 guest-block AOT DBT (`lib/sim/arm64_dbt.aura`, `arm64_fs_cpu.aura`, `arm64_fs.aura`).
- **100% bit-exact lockstep** on full 1.15B ARM64 Linux 6.12.107 boot (`EXACT_UART #t` 14,668 B, `EXACT_EL0 #t` 31, `EXACT_PC #t` 2163159508, `EXACT_TRAPS #t` 20302) and 1.22B ARM64+UB boot (15,136 B, 440 EL0).
- Exact invalidation: `TLBI` bumps `tgen`/`bgen`; `IC` and code-page writes on `dbt-code-bm` pages bump `cgen`.

### Uncommitted WIP (Verified Bit-Exact)
- **ARM64**: upgraded BB capacity to 32 ops (`bb-code/bb-imm 131072`), direct `b0` fast path in `ram-get32/ram-set32`, 3-batch super-hot DBT (`thresh=65536, batch=32, max=3`):
  - 1.15B ARM64 boot: `DBT_COLD 18,719 ms` (`compile_ms 3,336`, `exec_ms 15,383`, `dbt_insts 43.48M`, `dbt_blocks 74`), `DBT_WARM 15,559 ms` (`compile_ms 152`), `INTERP 14,938 ms`, all 4 `EXACT_* = #t`.
- **RV64**: added `lib/sim/rv64_dbt.aura` (all 45 RISC-V bops, RVC 2/4B `ilen`, `b0` fast path, self-loop fast path, `FENCE.I`/`SFENCE.VMA`/`dbt-code-bm` invalidation, RAM-verified re-registration) + wired into `rv64_csub_cpu.aura` / `rv64_fs.aura`:
  - 1.35B RV64 Linux 6.12.107 boot: `RV_COLD 16,606 ms` (`compile_ms 1,755`, `exec_ms 14,851`, `dbt_insts 206.6M`, `dbt_blocks 111`), `RV_WARM 15,488 ms` (`compile_ms 445`), `RV_INTERP 14,412 ms`, all 4 `EXACT_* = #t` (15,369 B UART, 16 U-mode, 84,747 traps).

### Priority Next Steps
1. **ARM64 FS end-to-end COLD wall <= 9,467 ms vs 14,201 ms** (keeping bit-exact lockstep):
   - Profile where the 1.15B ARM64 instructions actually go (BB hit distribution, BB vs slow-path split, hot-block coverage).
   - Eliminate profiling/lookup overhead on interpreter blocks (sampled profiling, inline `bb-jit-id` check).
   - Raise DBT coverage well above 9.1% while shrinking generated C & compile time (`-O1`, compact helpers, cross-batch chaining, native 64-bit register ops in DBT).
2. **RV64 FS DBT speedup vs 13,187 ms**, bit-exact.
3. Add lockstep + invalidation regression test, run full `aura test --grant ffi,exec,write:/tmp/`, rebase & ff-push to `origin/main`, close #76 with Chinese comment + real boot numbers.
