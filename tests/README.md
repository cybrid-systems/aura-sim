# tests

运行全部测试：

```sh
bash scripts/ci_setup.sh                          # 准备 C 编译器与启动镜像（CI 容器里需要）
aura test --grant ffi,exec,write:/tmp/            # 与 CI 相同的命令
```

测试文件放在 `tests/test_*.aura`，使用 `lib/sim/test.aura` 断言并在失败时返回非零退出码。

## 运行条件

- `aura.toml` 的 `preset = "ci"` 只授予 `mutate,read,write:out/`。std/csub 测试要加载 `.so`（`ffi`）、调用编译器（`exec`），并把编译缓存、checkpoint、trace 写到 `/tmp`，所以要加 `--grant ffi,exec,write:/tmp/`。
- 编译 `.so` 需要 C 编译器（`cc`，可用 `AURA_CC` 指定）。`aura` 的路径可用 `AURA_BIN` 指定，默认 `aura`。
- 全系统启动测试的内核与 OpenSBI 固件由 `scripts/ci_setup.sh` 下载到 `images/<arch>/`（已 gitignore，sha256 固定）；DTB 与 initramfs 体积小，放在 `tests/fixtures/<arch>/`。查找顺序见 `lib/sim/fs_images.aura`，也可用 `AURA_SIM_IMAGES=<dir>` 指定。
- SE 负载 ELF（`workloads/arm64/*.elf`）已提交。

## 新增的覆盖

| 文件 | 内容 |
|---|---|
| `test_a64_semantics_edges.aura` | AArch64 标志位（进位、借位、有符号溢出）、跨 32 位边界的 64 位加减、移位 31/63、W 寄存器零扩展、条件选择、扩展寄存器、movz/movk/movn、访存宽度与符号扩展、除法边界、乘法高位、未定义指令异常 |
| `test_rv64_semantics_edges.aura` | RV64 逻辑/算术右移、移位量掩码、有符号/无符号比较与除法、除零结果、余数符号、访存宽度、x0 恒为零 |
| `test_decode_cache_edges.aura` | 同一组边界指令分别经解释器、decode cache + TB 融合、BB 翻译缓存执行，结果必须一致；自循环快路径一致；重复运行确定 |
| `test_fs_smoke.aura` | ARM64 与 RV64 csub 全系统引擎的快速冒烟：裸机程序经 MMIO 输出 `OK`、PSCI 停机、指令预算、两次运行逐项一致；不需要内核镜像 |

完整的 Linux 启动测试（`test_arm64_fs`、`test_arm64_ub_fs`、`test_rv64_fs`）每个约 15–20 秒。
| `test_rv64_bit63.aura` | RV64 寄存器按 (lo32, hi32) 存储后的精确 64 位行为：bit 63 置位的值（`srli -1,1 = 0x7fffffffffffffff`、负数的 sra/srl）、加减溢出回绕、MULH/MULHU/MULHSU 已知向量、DIV/REM 溢出、SLTU/SLTIU、OP-32/OP-IMM-32 的 W 指令与 DIVW/REMW 边界、64 位 ld/sd |

`test_a64_semantics_edges.aura` 另含 pre/post-index 写回保留基址寄存器 bits 63:48 的用例。
