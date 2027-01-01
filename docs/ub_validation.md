# UB 分层规范验证与确定性回归报告（#72 / #73）

## 1. 本地实测验证覆盖（零硬编码、零外部依赖）
`lib/sim/ub_validation.aura` 与 `tests/test_ub_core.aura` / `tests/test_ub_stack.aura` / `tests/test_ub_sys.aura` / `tests/test_ub_dse_val.aura` 覆盖全部 UB 协议栈分层：
1. **报文与地址（#61）**：NTH/CNA、RTPH/UTPH、BTAH、MAETAH、TVETAH 编解码与字段规范映射。
2. **链路与流控（#62）**：CBFC（独占+共享信用）、PFC、16-VL SP/DWRR，信用耗尽反压零丢包且重复运行确定性一致。
3. **交换与路由（#63）**：CNA 路由表、ECMP 与逐包喷洒、策略热替换。
4. **传输与事务序（#64）**：RTP PSN + Go-Back-N 重传、TP Bypass、ROI/ROT/ROL/UNO、NO/RO/SO/Fence 完成序。
5. **Decoder + UMMU + 内存语义（#65）**：TECT/TCT/MATT/MAPT 翻译与 Token 鉴权故障、CAS/FetchAdd/Swap + DRAM 行命中/未命中延迟。
6. **URMA Jetty（#66）**：SQ/RQ/CQ、Write/Read/Send/Atomic、中断回调与反压。
7. **拓扑库（#67）**：Direct、CLOS、2D-FullMesh、4D-FullMesh、UB-Mesh + BFS 自动路由与 JSON 导出。
8. **拥塞控制、流量与故障注入（#68）**：C-AQM / DCQCN 真实逐拍队列仿真、P2P / Ring All-Reduce / All-to-All、断链重路由。
9. **池化内存 + 远端 PIM（#70）**：软件目录一致性（invalidations/writebacks）+ 远端 PIM 归约实测对比主机拉取（32 word 归约：延迟与字节搬运量大幅下降）。
10. **原生 Aura Fiber PDES（#71）**：4/8/16 节点并行 Fiber PDES 与串行金标准 100% 字节级一致。
11. **UB 演化 DSE（#73）**：`lib/sim/ub_dse.aura` 直接调用真实 `ubcc:sim-transfer` 评估 10 组配置并提取 Pareto 前沿。

## 2. 诚实缺口说明（#72 保持 OPEN）
- 本机未安装外部 `OpenURMA` 与 `ns-3-ub` 二进制，因此**尚未开展与外部 OpenURMA / ns-3-ub 的同机实测对齐**（绝不编造外部仿真器对比数据）。待引入外部参考实现后补充端到端对齐误差报告再关闭 `#72`。
