#!/usr/bin/env python3
"""Debug-only per-instruction pipeline trace emitter for aura-sim (off by default, 0 cost when off).

Instruments a temporary copy of lib/sim/ooo_csub_core.aura (leaving the default hot path
100% untouched), runs an ELF (1-core or N-core PDES) and emits a TSV of:
  seq, pc, op_class, fetch, dispatch, issue, complete, commit
for [start_inst, start_inst + count) on target_core.

Usage:
  python3 tools/ooo_pipe_trace.py <elf> <ncores> <target_core> <start_inst> <count> <out_tsv>
"""
import os, sys, ctypes, subprocess, struct

AURA_BIN = os.environ.get(
    "AURA_BIN",
    "/workspace/adb-v24/aura-nightly/aura-nightly-linux-x86_64/bin/aura",
)
CACHE_DIR = "/tmp/aura-sim-trace-cache"


def build_trace_so():
    os.makedirs(CACHE_DIR, exist_ok=True)
    with open("lib/sim/ooo_csub_core.aura") as f:
        src = f.read()

    # Record current PC at top of a64-ooo-run-batch
    src = src.replace(
        "(let* ((pc  (aref gs 32))",
        "(let* ((pc  (aref gs 32)) (_tpc (begin (aset! ooo 2040 pc) 0))",
        1,
    )
    # Record ALU stage cycles before return
    src = src.replace(
        "      (aset! ooo 8 disp)\n      (aset! ooo 16 nused)\n      0)))",
        "      (aset! ooo 8 disp)\n      (aset! ooo 16 nused)\n"
        "      (aset! ooo 2041 0)\n      (aset! ooo 2042 disp0)\n"
        "      (aset! ooo 2043 disp)\n      (aset! ooo 2044 issue)\n"
        "      (aset! ooo 2045 done-c)\n      (aset! ooo 2046 retire-c)\n"
        "      (aset! ooo 2047 1)\n      0)))",
        1,
    )
    # Record UOP stage cycles (2nd occurrence of retire-c max is inside ooo-account-uop)
    marker = "      (if (> retire-c (aref ooo 0)) (aset! ooo 0 retire-c) 0)"
    idx1 = src.find(marker)
    idx2 = src.find(marker, idx1 + len(marker))
    assert idx2 != -1, "Could not find ooo-account-uop retire-c line"
    uop_hook = (
        marker + "\n"
        "      (aset! ooo 2041 is-mem)\n      (aset! ooo 2042 disp0)\n"
        "      (aset! ooo 2043 disp)\n      (aset! ooo 2044 issue)\n"
        "      (aset! ooo 2045 done-cyc)\n      (aset! ooo 2046 retire-c)\n"
        "      (aset! ooo 2047 1)"
    )
    src = src[:idx2] + uop_hook + src[idx2 + len(marker):]

    trace_aura = os.path.join(CACHE_DIR, "ooo_csub_core_trace.aura")
    trace_c = os.path.join(CACHE_DIR, "ooo_csub_core_trace.c")
    trace_so = os.path.join(CACHE_DIR, "libooo_trace.so")
    with open(trace_aura, "w") as f:
        f.write(src)
    subprocess.run([AURA_BIN, "--emit-c", "--no-runtime", trace_aura, trace_c], check=True)

    with open(trace_c) as f:
        c_src = f.read()

    hook_decl = r'''
#include <stdio.h>
#include <stdint.h>
static FILE* g_trace_fp = NULL;
static uintptr_t g_trace_core_ooo = 0;
static long long g_trace_start = 0;
static long long g_trace_end = 0;
static long long g_trace_seq = 0;
void aura_pipe_trace_open(const char* path, void* target_ooo, long long start_inst, long long count) {
    if (g_trace_fp) fclose(g_trace_fp);
    g_trace_fp = fopen(path, "w");
    if (g_trace_fp) fprintf(g_trace_fp, "seq\tpc\top_class\tfetch\tdispatch\tissue\tcomplete\tcommit\n");
    g_trace_core_ooo = (uintptr_t)target_ooo;
    g_trace_start = start_inst;
    g_trace_end = start_inst + count;
    g_trace_seq = 0;
}
void aura_pipe_trace_close(void) {
    if (g_trace_fp) { fclose(g_trace_fp); g_trace_fp = NULL; }
}
static inline void aura_pipe_trace_emit(int64_t* ooo) {
    if (!g_trace_fp || (uintptr_t)ooo != g_trace_core_ooo) return;
    long long seq = ++g_trace_seq;
    if (seq >= g_trace_start && seq < g_trace_end) {
        int op = (int)ooo[2041];
        const char* op_s = (op == 1) ? "LOAD" : ((op == 2) ? "STORE" : "COMP");
        fprintf(g_trace_fp, "%lld\t0x%llx\t%s\t%lld\t%lld\t%lld\t%lld\t%lld\n",
            seq, (unsigned long long)ooo[2040], op_s,
            (long long)ooo[2042], (long long)ooo[2043],
            (long long)ooo[2044], (long long)ooo[2045], (long long)ooo[2046]);
    }
}
'''
    c_src = hook_decl + c_src
    # Match generated C assignment to ooo[2047] = 1 (with optional int64_t cast or LL)
    import re
    c_src, nrep = re.subn(r"(p_ooo\[aura_sub_index\(INT64_C\(2047\), INT64_C\(2048\)\)\] = INT64_C\(1\);)", r"\1 aura_pipe_trace_emit(p_ooo);", c_src)
    assert nrep >= 2, f"Expected >=2 trace hooks in emitted C, got {nrep}"
    with open(trace_c, "w") as f:
        f.write(c_src)
    subprocess.run(["gcc", "-O2", "-shared", "-fPIC", trace_c, "-o", trace_so], check=True)
    return trace_so


def load_elf_into_ram(elf_path, ram_buf):
    with open(elf_path, "rb") as f:
        data = f.read()
    e_entry = struct.unpack_from("<Q", data, 24)[0]
    e_phoff = struct.unpack_from("<Q", data, 32)[0]
    e_phentsize = struct.unpack_from("<H", data, 54)[0]
    e_phnum = struct.unpack_from("<H", data, 56)[0]
    base_va = None
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align = struct.unpack_from("<IIQQQQQQ", data, off)
        if p_type == 1:  # PT_LOAD
            for j in range(p_filesz):
                addr = p_vaddr + j
                widx = addr >> 2
                sh = (addr & 3) * 8
                old = ram_buf[widx]
                msk = (~(0xFF << sh)) & 0xFFFFFFFF
                ram_buf[widx] = (old & msk) | (data[p_offset + j] << sh)
    return e_entry


def run_trace(elf_path, ncores, target_core, start_inst, count, out_tsv):
    so_path = build_trace_so()
    lib = ctypes.CDLL(so_path)
    lib.a64_ooo_init.argtypes = [ctypes.c_void_p] + [ctypes.c_int64]*6
    lib.a64_ooo_init.restype = ctypes.c_int64
    lib.a64_ooo_run_batch.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int64]
    lib.a64_ooo_run_batch.restype = ctypes.c_int64
    lib.aura_pipe_trace_open.argtypes = [ctypes.c_char_p, ctypes.c_void_p, ctypes.c_longlong, ctypes.c_longlong]

    # 32 MiB RAM (4194304 int64s)
    ram = (ctypes.c_int64 * 4194304)()
    outbuf = (ctypes.c_uint8 * 65536)()
    entry = load_elf_into_ram(elf_path, ram)

    gs_list = [(ctypes.c_int64 * 96)() for _ in range(ncores)]
    ooo_list = [(ctypes.c_int64 * 2048)() for _ in range(ncores)]

    # cfg = (4 32 3 12 4 60)
    for i in range(ncores):
        lib.a64_ooo_init(ooo_list[i], 4, 32, 3, 12, 4, 60)
        gs_list[i][31] = 15728640 - i * 65536  # SP
        gs_list[i][32] = entry
        gs_list[i][34] = 0 if i == 0 else 1  # only core 0 active initially

    os.makedirs(os.path.dirname(os.path.abspath(out_tsv)), exist_ok=True)
    lib.aura_pipe_trace_open(
        out_tsv.encode("utf-8"),
        ctypes.cast(ooo_list[target_core], ctypes.c_void_p),
        ctypes.c_longlong(start_inst),
        ctypes.c_longlong(count),
    )

    # Run quantum-interleaved multicore SE (clone syscall spawns cores 1..ncores-1, matching mc_pdes_sim!)
    quantum = 64
    next_spawn = 1
    for _step in range(200000):
        any_active = False
        for c in range(ncores):
            if gs_list[c][34] == 0:
                any_active = True
                lib.a64_ooo_run_batch(ram, outbuf, gs_list[c], ooo_list[c], quantum)
                # Handle clone syscall (status == 2 in ooo_csub_core)
                if gs_list[c][34] == 10 and next_spawn < ncores:
                    child = next_spawn
                    next_spawn += 1
                    for r in range(36):
                        gs_list[child][r] = gs_list[c][r]
                    gs_list[child][0] = 0
                    if gs_list[c][1] != 0:
                        gs_list[child][31] = gs_list[c][1]
                    gs_list[child][34] = 0
                    gs_list[c][0] = child + 100
                    gs_list[c][34] = 0
                    # Sync child start cycle to parent
                    ooo_list[child][0] = ooo_list[c][0]
                    ooo_list[child][8] = ooo_list[c][8]
                elif gs_list[c][34] == 11:
                    # exit_group stops all
                    for k in range(ncores):
                        gs_list[k][34] = 1
                    any_active = False
                    break
        if not any_active:
            break

    lib.aura_pipe_trace_close()
    print(f"Traced {elf_path} core{target_core} -> {out_tsv} (total_insts={ooo_list[target_core][1]}, total_cyc={ooo_list[target_core][0]})")


if __name__ == "__main__":
    if len(sys.argv) < 7:
        print("Usage: ooo_pipe_trace.py <elf> <ncores> <target_core> <start_inst> <count> <out_tsv>")
        sys.exit(1)
    run_trace(sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]), sys.argv[6])
