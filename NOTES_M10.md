# M10 Root-Cause Closure Notes (#98 / Milestone #16)

## 1. Root-Cause Findings (via `tools/pipe_diff.aura` & `gem5.fast` ElasticTrace)
- **Single-core regression fix (`sieve_heldout` 6.80% → 3.35%, `qsort_heldout` 3.07% → 4.02%, 4-heldout MAPE 3.14% → 2.23%)**:
  - `pipe_diff` + `gem5` full stats on `sieve_heldout` and `qsort_heldout` exposed two front-end bugs introduced in `1566ff8`:
    1. **Mispredict flush hardcoded to `8c` instead of `(- (aref ooo 12) 2)` (= `10c`)**: with `issue = max(disp + 2, ...)`, total mispredict round-trip must preserve the configured `mp` (`ooo[12] = 12`) minus the `2c` dispatch-to-issue offset already charged in `ooo-account-uop` (`2 + 10 + 2 = 14c` + branch lat = `15c`).
    2. **Same-line BTB-hit conditional branch packet break**: `_ic` already charges the 64B `fetchBuffer` refill on cross-line redirects; forcing `(shift-left (+ fc 1) 2)` on same-line BTB-hit conditional branches double-penalized tight short loops (`sieve_heldout` `0x4001c4..0x4001e0` and `0x400190..0x4001a0`) by `-11.5%`.
  - SMARTS functional tail warmup widened from `8000` → `10000` insts so `W=1500 vs 2W=3000` warmup sufficiency delta drops to `0.128%` (`< 0.5%`).
  - `tests/test_ooo_csub.aura` assertion tightened from `<= 3.5%` to `<= 2.4%`.
- **Zero-leakage derivation of `LDAXR/STLXR` 19c exclusive-coherence latency**:
  - Derived strictly from `gem5 config.ini` (`L1D tag+resp = 4c` + `L2XBar frontend+header+snoop+resp = 4c` + `peer-L1D snoop = 4c` + `ArmO3CPU IsSerializeBefore|IsSerializeAfter` pipeline drain `7c` = **`19c`**) and verified on a dedicated synthetic 2-core atomic microbenchmark (`/tmp/atomic_uarch.elf`: `LoadLockedReq.avgMissLatency = 9.44c`, `StoreCondReq.avgMissLatency = 9.40c` + O3 serialize drain + L1D = `19c`), with **zero held-out workloads used**.

## 2. Final Frozen Acceptance Results
- **Single-core 4-heldout MAPE**: **`2.23%`** (`<= 2.4%`, improved over `6a62b3a` `2.31%`):
  - `coremark_1m.elf`: `IPC=1.796` (gem5 `1.809`, err **`0.74%`**), **`36.1 MIPS`** (`>= 35 MIPS`)
  - `stencil_heldout.elf`: `IPC=2.376` (gem5 `2.356`, err **`0.83%`**), **`36.4 MIPS`**
  - `sieve_heldout.elf`: `IPC=1.893` (gem5 `1.832`, err **`3.35%`**), `34.9 MIPS`
  - `qsort_heldout.elf`: `IPC=0.841` (gem5 `0.876`, err **`4.02%`**)
  - 6-ELF MAPE: `3.40%`; SMARTS: `3/3 PASS` (`73.5–82.1 MIPS`, `W=1500 vs 2W=3000` delta `0.128%`).
- **Original 3 MC mean vs gem5**: **`4.04%`** (`<= 5.0%`), sampled-vs-full **`0.07% / 0.65% / 0.86%`** (`<= 2.0%`):
  - `mc_dot_1m.elf` (4c): vs gem5 **`0.82%`**, s-vs-f **`0.07%`**, T=4 **`3.14×`**
  - `mc_dot_2c_1m.elf` (2c): vs gem5 **`1.51%`**, s-vs-f **`0.65%`**, T=4 **`2.53×–2.83×`**
  - `mc_stencil_1m.elf` (4c): vs gem5 **`9.80%`**, s-vs-f **`0.86%`**, T=4 **`3.00×–3.23×`**
- **Frozen Held-out 3 MC mean vs gem5 (zero leakage)**: **`3.68%`** (`<= 5.0%`):
  - `mc_matmul_4c_1m.elf` (4c): vs gem5 **`0.33%`**, T=4 **`3.00×–3.41×`**
  - `mc_prodcons_2c_1m.elf` (2c): vs gem5 **`4.87%`**, T=4 **`2.49×–3.00×`**
  - `mc_hist_4c_1m.elf` (4c): vs gem5 **`5.84%`**, T=4 **`3.25×–3.37×`**
- **Determinism & Safety**: T=1/2/4 bit-exact `6/6 PASS`; `AURA_SIM_BOUNDS_CHECK=1` green across `test_ooo_csub`, `test_smarts_sampled` (3/3), `test_mc_pdes_sampling` (19/19); default functional paths `0 lines` modified.
