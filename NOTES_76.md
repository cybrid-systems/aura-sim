# Issue #76 — Profile-Guided Guest-Block AOT/JIT Translation (ARM64 FS & RV64 FS)

## Current Status (2027-01-02 12:15 UTC+8)
- **Default interpreter path (`AURA_SIM_DBT` unset): ZERO regression proven by `0`-line `objdump -d` `.text` diff vs `2dcd7a0` on BOTH ARM64 and RV64** (`0444f00`), using dual-target `@DBT-ONLY` / `@INTERP-ONLY` single source of truth + lazy DBT engine build.
- **DBT cold-compile & dispatch optimization pass (this commit)**:
  - **Adaptive parallel K-chunk compilation + `ld -r`** in `lib/sim/arm64_dbt.aura` and `lib/sim/rv64_dbt.aura`: checks `/proc/meminfo` `MemAvailable` (`>=4 GB` -> 4 chunks, `>=2 GB` -> 2 chunks, else 1) so the shared 16 GB box never OOMs, compiles chunks + dispatcher concurrently via `aura --emit-c --no-runtime && gcc -c -O2`, and merges via `ld -r` into one content-hash cached `.o`.
  - **Hybrid helper split**: cold/rare helpers (`mul64/mulhu64/shift/ld8/st8/ld16/st16/ldsw/ldp/stp`) precompiled ONCE into cached `arm64_helpers_v25.o` / `rv64_helpers_v5.o` (`-O3`); hot `ld64/st64/ld32/st32` kept inline in batch TUs (`-O2`) after A/B measurement proved cross-TU `c-extern` ld/st + `-O1` cost `+708 ms` on RV64.
  - **Content-hash cached `router.o` and final linked `.so`** across runs under `/tmp/aura-sim-dbt-cache/`.
  - **Fixed RV64 slice-exit bug** in `rv64_csub_cpu.aura` (`@DBT-ONLY`): after `rv-dbt-run-block` returns `jdone > 0`, continue `bstep` inside `rv-bb-run-slice` instead of exiting the entire slice on every DBT block (`-1,546 ms` on RV64 `exec_ms`).
  - **Fixed ARM64 1-in-16 `done` sampling gate bug** in `arm64_fs_cpu.aura` (`@DBT-ONLY`) and bumped batch size to `64` (2 links instead of 4–8).

## Measured End-to-End Boot Numbers (Clean Aura v0.3.18, Shared Box)
### 1. ARM64 Linux 6.12.107 Full-System Boot (1.15B insts -> EL0 `/init` PID 1)
- **Default pure-interp (`AURA_SIM_DBT` unset)**: `0`-line `.text` diff vs `2dcd7a0` (`14,182–14,401 ms` median; target cold wall `<= 9,467 ms`).
- **Live DBT (`AURA_SIM_DBT=1`, 127 blocks, 2 batches of 64, parallel 4-chunk + `ld -r` + hybrid helpers + cached `.so`)**:
  - **COLD**: `16,657 ms` (`compile_ms 2,242`, `exec_ms 14,415`, `dbt_insts 15.04M`, `uart_len 14,668` bit-exact) — cold compile cut from `4,865 ms` -> `2,242 ms` (`-54%`, `17.7 ms/block` vs `40.5 ms/block`).
  - **WARM**: `14,997 ms` (`compile_ms 175`, `exec_ms 14,822`).

### 2. RV64 Linux 6.12.107 Full-System Boot (1.35B insts -> U-mode `/init` PID 1)
- **Default pure-interp (`AURA_SIM_DBT` unset)**: `0`-line `.text` diff vs `2dcd7a0` (`13,042–13,110 ms` median; target cold wall `< 13,187 ms`).
- **Live DBT (`AURA_SIM_DBT=1`, 105 blocks, `thresh=65536`, 2 batches of 64, parallel 4-chunk + `ld -r` + hybrid helpers + slice-exit fix + cached `.so`)**:
  - **COLD**: `16,275 ms` (`compile_ms 2,550`, `exec_ms 13,725`, `dbt_insts 103.14M`, `uart_len 15,369` bit-exact) — `exec_ms` improved `-1,546 ms` vs prior `15,271 ms`.
  - **WARM**: `14,037 ms` (`compile_ms 164`, `exec_ms 13,873`) — improved `-1,785 ms` vs prior `15,822 ms`.

## Why `#76` Remains Open (Awaiting `cybrid-systems/aura#6371`)
- `cybrid-systems/aura#6371` (native `U64`/`I64` in `std/csub`) is still `OPEN`.
- Without native unchecked `U64`/`I64`, every 64-bit guest instruction in `std/csub` emits 32-bit `lo`/`hi` split arithmetic + `aura_sub_add/sub` 62-bit overflow checks (~280 lines of C per basic block, ~18 ms/block cold compile even with 4-chunk parallel `ld -r`, and ~1.0–1.28x per-instruction speed ceiling).
- Once `aura#6371` lands on `main`, switching DBT-emitted guest blocks to native `U64`/`I64` will both shrink generated C by ~5–8x (cutting cold compile to <400 ms) and unlock >=2–4x per-instruction execution speed to hit cold ARM64 `<= 9,467 ms` and RV64 `< 13,187 ms`.
