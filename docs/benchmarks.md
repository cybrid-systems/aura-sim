# aura-sim Performance Benchmarks

## 1. Reported Throughput (Fastest Accurate Path Only)

Reports show **one MIPS figure** — the default fastest accurate path (guest hot-block translation + `sampled+memo`, 5× interleaved median, same-machine Linux `x86_64` 8-core / 16 GiB, GCC 16.2 Release `-O3`), verified byte-exact against `gem5.fast` v24.1 `ArmO3CPU`:

| Workload (AArch64 ELF) | Insts | Byte-Exact Output | Fastest Accurate Path (MIPS) | IPC Diff vs Full OOO |
|---|---:|---|---:|---:|
| `coremark_1m.elf` | 1,911,527 | `CM1M_CRC=0xa5eb` | **955.8 MIPS** | 0.96% |
| `sieve_heldout.elf` | 1,641,705 | `SIEVE_CHK=0x8c4c` | **820.9 MIPS** | 0.51% |
| `stencil_heldout.elf` | 1,530,087 | `STENCIL_CHK=0x1d32` | **765.0 MIPS** | 0.17% |

Detailed error-budget decomposition and gem5 v24.1 O3 comparison: see [docs/m10_error_budget_report.md](m10_error_budget_report.md) and [docs/gem5_validation.md](gem5_validation.md).

Reproduce locally:
```bash
AURA_BIN=<path-to-aura> aura --grant macro,ffi,exec,read:/tmp/,read:/workspace/,write:/tmp/ benchmarks/bench_m10_verify.aura
```

---

## 2. Host Mode CI CRC-Consistency Matrix (Correctness Only, No Timing)

`interp`, `--jit`, and `aot` are **not** performance tiers; they are tracked solely as a **CI CRC-consistency matrix** to ensure identical guest checksums across Aura host modes and catch host compiler bugs (e.g., `cybrid-systems/aura#6369`). `aura --jit` is not made the host default unless measured faster than `interp`.

| Aura Host Mode | Status | CRC Consistency Check (`coremark_se.elf` → `COREMARK_CRC=0xa745`) |
|---|---|---|
| `interp` (default host) | Active | ✅ Bit-exact (verified in `tests/test_m10_verify.aura`) |
| `--jit` | Active (CI guard) | ✅ Bit-exact (verified in `tests/test_m10_verify.aura`) |
| `aot` | Blocked upstream (`#6364`–`#6366`) | Guarded until upstream AOT blockers land |
