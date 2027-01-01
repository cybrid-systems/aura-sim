# aura-sim

下一代 CPU 全系统仿真平台，用 [Aura](https://github.com/cybrid-systems/aura) 构建，首先支持 ARM64（AArch64）：模块化能力组件经 aura bus 互联，内建 DRAM 与 PIM 模型，支持运行中热替换微架构组件和 AI 原生的设计空间探索。

## 快速开始

```sh
git clone https://github.com/cybrid-systems/aura-sim.git && cd aura-sim && aura run
```

运行全部测试：

```sh
aura test
```

## 文档

- [整体设计](docs/design.md)
- [路线图](docs/roadmap.md)
- [模块划分](lib/sim/README.md)
