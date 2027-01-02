# Issue #76 — Profile-Guided Guest-Block AOT/JIT Translation (ARM64 FS & RV64 FS)

## Current Status (2027-01-02 11:08 UTC+8)
- **Opt-in default-OFF policy on `main`**: Live online guest-block AOT DBT (`lib/sim/arm64_dbt.aura`, `lib/sim/rv64_dbt.aura`) is wired into both ARM64 and RV64 FS boot paths behind `AURA_SIM_DBT=1` (and explicit `arm64fs:boot-real-dbt!` / `rv64fs:boot-real-initrd-dbt!`), keeping default `boot-real!` / `boot-real-initrd!` on the pure interpreter so `main` never regresses until DBT cold wall beats the interpreter.
- **Architecture**: Pure-Aura guest-block translator -> `aura --emit-c --no-runtime` -> `std/cbuild` (`cbuild-object!` + `cbuild-link!`) -> `std/ffi`, dispatched via `(c-extern dbt-run-block ...)` with incremental content-hash cached `dbt_batch_0..K.o` + cross-batch `dbt_router.o` in `/tmp/aura-sim-dbt-cache/`.
- **Exact invalidation**: `TLBI` / `SFENCE.VMA` via `tgen`; code-page writes via per-page `dbt-code-bm` scan (no false global invalidations of untouched code pages).
- **Portability**: Zero hardcoded `/workspace/...` paths; rebased cleanly on `origin/main` (`8c23dbb`) preserving `lib/sim/fs_images.aura` and CI portability fixes.

## Measured End-to-End Boot Numbers (Clean Aura v0.3.18)
### 1. ARM64 Linux 6.12.107 Full-System Boot (1.15B insts -> EL0 `/init` PID 1)
- Committed pure-interp baseline (`2dcd7a0`): `14,201 ms` (target cold wall <= `9,467 ms`)
- Current pure-interp (`arm64fs:boot-real-interp!`, 16K BB cache): `15,294 ms` (`75.19 MIPS`)
- **Live DBT (`AURA_SIM_DBT=1`, `thresh=2048` 1-in-16 sampled, `batch=32, max=4`, `-O2`):**
  - **COLD** (incl. compile): `15,832 ms` (`compile_ms 833`, `exec_ms 14,999`, `72.64 MIPS`, `dbt_insts 6.83M`, `dbt_blocks 120`)
  - **WARM** (cached `.o` + relink): `15,128 ms` (`compile_ms 213`, `exec_ms 14,915`, `76.02 MIPS`) — beats current interp (`15,294 ms`)
  - **Bit-exact lockstep vs interpreter**: `EXACT_UART #t` (14,668 B), `EXACT_EL0 #t` (31), `EXACT_PC #t` (2163159508), `EXACT_TRAPS #t` (20,302)
- **Live DBT high-coverage sweep (`max=12`, 287 blocks, `dbt_insts = 221.86M` = 19.3%, `-O2`):**
  - **COLD**: `29,439 ms` (`compile_ms 14,843`, `exec_ms 14,596` — `-638 ms` vs interp, ~`1.28x` per compiled guest inst)
  - **WARM**: `15,532 ms` (`compile_ms 695`, `exec_ms 14,837`), 4/4 `EXACT_* = #t`

### 2. RV64 Linux 6.12.107 Full-System Boot (1.35B insts -> U-mode `/init` PID 1)
- Committed pure-interp baseline: `13,187 ms`
- Current pure-interp (`rv64fs:boot-real-initrd-interp!`): `14,902 ms` (`90.59 MIPS`)
- **Live DBT (`AURA_SIM_DBT=1`, `thresh=65536, batch=16, max=8`, `-O1`, per-page invalidation):**
  - **COLD** (incl. compile): `16,762 ms` (`compile_ms 1,491`, `exec_ms 15,271`, `80.54 MIPS`, `dbt_insts 159.92M`, `dbt_blocks 116`)
  - **WARM**: `15,822 ms` (`compile_ms 399`, `exec_ms 15,423`, `85.32 MIPS`)
  - **Bit-exact lockstep vs interpreter**: `EXACT_UART #t` (15,369 B), `EXACT_UMODE #t` (16), `EXACT_PC #t` (2158340226), `EXACT_TRAPS #t` (84,747)

## Speed Work Bottleneck Analysis (Why Cold Wall Is Not Yet <= 9,467 ms)
1. **GCC compile-time physics**: `aura --emit-c --no-runtime` + `gcc -O2` costs ~`40-50 ms`/block (~`1.0-1.3 s` per 32-block batch); compiling 500-1,000 blocks for >50% kernel coverage costs 20-40 s online.
2. **`std/csub` per-instruction ceiling (~1.28x on real kernel code)**: `std/csub` models `Int` as 62-bit overflow-checked fixnums (`aura_sub_add`/`sub`/`fix`) and splits 64-bit guest registers across `gs[lo]/gs[hi]`.
3. **Next speed priorities**: restore 0-regression default interpreter speed (<= 14,201 ms ARM64 / <= 13,187 ms RV64), shrink generated C & compile time further, explore unchecked 64-bit / native JIT path for >= 1.5x cold wall.
