# RV32 单周期处理器核验证规格

## 1. 文档目的

本文档定义后续 RTL 开发阶段的验证范围、验证入口和验证约束。

适用基线：

- 实施主规格：`docs/rtl_spec.md`
- 第一版最小中断集合：`MEI + MTI`
- `MSI` 保留编码但实现可 tie-off
- AXI 采用 single-beat `AXI4` 子集

本文档用于指导 directed tests、Verilator 仿真、C++ memory model 和 DiffTest 的后续编写。

### 1.1 当前验证基线与后续扩展边界

当前验证基线与实施计划保持一致：

- Phase 0 到 Phase 8 对应当前第一版必须覆盖的验证阶段
- `Zicntr`、`riscv-tests`、`riscv-arch-test`、CoreMark 属于 AXI 之后的后续验证增强
- 后续验证阶段用于扩展覆盖深度，不改变当前第一版的 must 范围

## 2. 验证总体原则

- 以“精确架构行为”为主，不以内部实现技巧为目标
- 以提交点作为主要比对边界
- 所有 trap / interrupt 规则必须与 `rtl_spec.md` 保持一致
- AXI-on 与 AXI-off 的差异仅允许体现在延迟，不允许体现在 ISA 可见结果

## 3. directed tests 范围

### 3.1 基础整数与控制流

- `LUI/AUIPC`
- `ADDI/SLTI/SLTIU/XORI/ORI/ANDI`
- `ADD/SUB/SLL/SLT/SLTU/XOR/SRL/SRA/OR/AND`
- `JAL/JALR`
- `BEQ/BNE/BLT/BGE/BLTU/BGEU`
- `FENCE` 按 no-op 提交
- `WFI` 按合法 NOP 提交

### 3.2 寄存器与写回

- `x0` 恒为 0
- 普通 GPR 写回
- `rd = x0` 的 ALU / CSR 指令不写回
- `rd = x0` 的 load 仍然执行完整访存与异常检测

### 3.3 load / store

- `LB/LBU/LH/LHU/LW`
- `SB/SH/SW`
- little-endian 行为
- byte mask 正确性
- misaligned load/store 异常
- access fault 行为
- wait-state stall 行为

### 3.4 CSR

- `CSRRW/CSRRS/CSRRC/CSRRWI/CSRRSI/CSRRCI`
- `mstatus/misa/mie/mip/mtvec/mepc/mcause/mtval/mscratch`
- `misa` 读只读常量、写非法
- `mip` 已实现位只读反映、未实现位读 0 写忽略
- 未实现 CSR 访问非法

### 3.5 exception / trap / `MRET`

- Illegal Instruction
- `ECALL`
- `EBREAK`
- Instruction Address Misaligned
- Load Address Misaligned
- Store/AMO Address Misaligned
- Instruction Access Fault
- Load Access Fault
- Store/AMO Access Fault
- trap 进入时 `mstatus/mepc/mcause/mtval` 更新
- `MRET` 返回语义

### 3.6 interrupt

- `MEI`
- `MTI`
- `MSI` 若未实现则保持 deasserted
- `mstatus.MIE` 屏蔽
- `mie` 位屏蔽
- 多中断同时 pending：`MEI > MSI > MTI`
- 指令边界采样
- load/store wait 期间中断延迟
- 仅取指等待期间中断直接响应

### 3.7 AXI

- AXI-off 本地接口模式
- AXI-on single-beat `AXI4` 子集模式
- 两种模式下同程序、同中断脚本的架构结果一致

## 4. Verilator 仿真入口建议

### 4.1 推荐仿真入口

建议统一使用：

- RTL 顶层：`core_top`
- C++ 仿真入口：`sim/tb_main.cpp`

### 4.2 推荐构建组织

建议：

- 基础本地接口模式下先跑 `core_top + mem_model`
- 接入 DiffTest 后再增加 `difftest_ref`
- AXI 模式下通过 wrapper 或 `axi_adapter` 把本地接口桥接到总线模型

### 4.3 仿真输出建议

建议保留以下验证辅助输出：

- `commit_valid`
- `commit_pc`
- `commit_instr`
- `commit_rd_we`
- `commit_rd_idx`
- `commit_rd_data`
- `trap_taken`
- `trap_mcause`

这些输出用于：

- directed test 断言
- DiffTest 提交点同步
- trap / interrupt 行为检查

补充分层约定：

- `commit_* / trap_*` 是当前功能验证、提交级观测与 DiffTest 的主接口
- `Zicntr` 是后续性能计数、trace-like 观测与 benchmark 计量接口
- `riscv-tests` 是 ISA smoke / regression 层
- `riscv-arch-test` 是架构符合性检查层
- CoreMark 是 benchmark 与性能报告层

## 5. C++ IMEM / DMEM 模型约束

### 5.1 基本接口约束

模型必须支持：

- IMEM 与 DMEM 逻辑分离
- `ready` 响应
- `rdata` 返回
- `err` 错误返回

可以采用：

- 底层共享一块内存数组
- 上层分别暴露 IMEM / DMEM 逻辑接口

### 5.2 行为约束

- little-endian
- 支持按字节寻址
- 支持 `wmask[3:0]`
- 允许零等待或有限等待
- 支持可控 fault 注入

### 5.3 错误与等待约束

- `ready=0` 时，请求视为尚未完成
- 完成周期由 `req && ready` 定义
- `err=1` 只在完成周期生效
- `err=1` 时仍视为本次访问完成，但返回 fault

### 5.4 确定性约束

- 同一测试输入必须得到确定性响应
- wait-state 与 fault 注入脚本必须可重复
- 中断注入脚本必须可重复

## 6. DiffTest 对比点

### 6.1 对比边界

采用“每条指令提交后对比”的策略。

### 6.2 最小对比集合

- `pc`
- 32 个 GPR
- `mstatus`
- `mie`
- `mip`
- `mtvec`
- `mepc`
- `mcause`
- `mtval`
- 必要时 `mscratch`
- 内存写行为
- trap 进入 / `MRET` 返回行为

### 6.3 对比注意事项

- faulting instruction 不提交正常副作用
- interrupt 在指令边界响应
- `rd = x0` 的 load 不写回，但仍可能产生 trap / 访存副作用
- AXI-on 与 AXI-off 比对的是架构结果，不是周期数

## 7. trap / interrupt 注入规则

### 7.1 同步异常

同步异常由执行路径自然产生，不单独注入。

### 7.2 外部中断注入

推荐使用“按提交边界脚本注入”规则：

- 在第 `N` 条指令提交后拉高某中断输入
- 保持到被环境撤销或测试脚本清除

### 7.3 必须遵守的中断采样语义

- 中断仅在指令边界采样
- 等待中的 load/store 不得被中断抢占
- 若当前无未完成架构指令、仅等待下一条 IMEM 响应，则允许直接转入 trap

### 7.4 多中断同时 pending

固定优先级：

- `MEI > MSI > MTI`

第一版建议：

- 若 `MSI` 未实现，测试中保持 `soft_irq_i = 0`

## 8. AXI 开关两种模式下的验证建议

### 8.1 AXI-off

验证重点：

- 本地 IMEM/DMEM 接口语义正确
- zero-wait 与 finite-wait 都可工作
- trap / interrupt / CSR 行为稳定

### 8.2 AXI-on

验证重点：

- `axi_adapter` 正确桥接本地接口
- single-beat `AXI4` 子集握手正确
- AXI wait-state 正确转化为核心 stall
- error 返回正确转化为 access fault

### 8.3 一致性验证

对同一程序、同一内存初始化、同一中断脚本：

- AXI-off 与 AXI-on 应得到相同的架构结果
- 允许周期数不同
- 不允许提交序列、trap 序列、CSR 结果不同

## 9. `Zicntr` 验证建议

### 9.1 覆盖范围

Phase 9 实施细化口径建议以：

- `docs/zicntr_phase9_spec.md`

作为直接编写 RTL 与 directed tests 的补充参考。

后续若引入 `Zicntr`，建议至少验证：

- `cycle/cycleh`
- `time/timeh`
- `instret/instreth`

默认实现口径：

- `time/timeh` 由 testbench / 简单平台定时源模型驱动
- `time` 作为平台提供的单调时间源
- `time` 与 `cycle` 不要求同频，也不要求等价
- 第一版 `Zicntr` 同时实现最小 `mcountinhibit`
  - `CY` 控制 `cycle`
  - `IR` 控制 `instret`
  - `time` 不受 inhibit 影响

### 9.2 最小验证点

- `cycle` 单调递增
- `time` 单调递增
- `time` 由 testbench / 平台模型驱动，而非 core 内部自增
- `instret` 仅在指令真正提交时递增
- trap / `MRET` / interrupt 边界上的计数语义正确
- faulting instruction 不错误增加 `instret`
- RV32 下高低半组合读取一致
- 建议采用“高-低-高重读”策略验证 64 位读取一致性
- `mcountinhibit.CY` inhibit 生效
- `mcountinhibit.IR` inhibit 生效
- `time` 不受 inhibit 影响
- `time_i[63:0]` 或等效平台输入接口接入正确

### 9.3 与 DiffTest 的关系

若引入 `Zicntr`，建议：

- 提交级 DiffTest 继续以 `pc/GPR/CSR/trap` 为主
- `cycle/time/instret` 作为扩展对比项
- `commit_* / trap_*` 与 `Zicntr` 保持分层，不将计数器语义混入当前提交级主接口
- 在 benchmark 与性能测试阶段，优先使用 `cycle/instret` 输出统计结果

## 10. `riscv-tests` 与 `riscv-arch-test` 验证建议

### 10.1 `riscv-tests`

建议将 `riscv-tests` 作为 ISA smoke / regression 测试层，重点用于：

- 基础整数指令回归
- trap/CSR 基本行为回归
- AXI-off / AXI-on 两种模式的快速一致性检查

建议产出：

- 测试筛选脚本
- pass/fail 约定
- 最小启动代码与链接脚本
- 每个失败 case 的可重复运行命令

### 10.2 `riscv-arch-test`

建议将 `riscv-arch-test` 作为更正式的架构符合性验证层，重点用于：

- 与当前支持的 ISA/特权配置匹配的架构测试
- signature 导出与结果比对
- 对失败用例进行定点回归

说明：

- `riscv-tests` 不能替代 `riscv-arch-test`
- `riscv-arch-test` 也不能替代 directed test、DiffTest 与系统级回归
- 三者应同时保留，各自承担不同验证角色

## 11. CoreMark 与性能评估建议

### 11.1 目标

CoreMark 主要用于：

- 基础性能评估
- AXI-off / AXI-on 性能对比
- 后续 `Zicntr` 与提交级 trace 的性能统计验证

### 11.2 运行建议

建议分别运行：

- validation 配置
- performance 配置

建议至少输出：

- 总周期
- 总指令数
- CPI
- CoreMark/MHz
- AXI-off 与 AXI-on 的结果对比

### 11.3 计量建议

若已实现 `Zicntr`，优先使用：

- `cycle`
- `instret`

进行性能计量。

若尚未实现 `Zicntr`，则由 testbench 外部统计：

- 仿真周期数
- 提交指令数

### 11.4 注意事项

- CoreMark 不能替代 ISA 功能验证
- 在 CoreMark 阶段之前，应先完成：
  - directed tests
  - DiffTest
  - `riscv-tests`
  - `riscv-arch-test`
- benchmark 结果应与实现配置一并记录，例如：
  - AXI-on / AXI-off
  - wait-state 配置
  - 是否启用 `Zicntr`
  - 编译参数

## 12. 分阶段验证动作建议

| 实现阶段 | 最小验证 |
| --- | --- |
| ALU / Decode | directed tests，验证立即数与 ALU 运算 |
| PC / 控制流 | branch/jump/pc redirect tests |
| LSU | load/store/mask/misaligned/wait tests |
| CSR | CSR 指令 + 位级检查 |
| exception | illegal/ecall/ebreak/fault tests |
| interrupt | mask/priority/sampling tests |
| DiffTest | 提交点对比 |
| AXI | on/off 双模式一致性验证 |
| `Zicntr` | counter/inhibit directed tests |
| `riscv-tests` | ISA smoke / regression |
| `riscv-arch-test` | arch-test / signature 比对 |
| CoreMark | benchmark / 性能报告 |

补充说明：

- `Zicntr` 验证属于后续增强，不是当前第一版必须实现的验证前置项
- `riscv-tests` 与 `riscv-arch-test` 在角色上互补，前者偏 ISA 回归，后者偏架构符合性
- CoreMark 必须排在功能验证、DiffTest、ISA regression 与架构符合性验证之后

## 13. 推荐最小测试集合

建议优先准备如下最小测试集：

1. `alu_basic`
2. `branch_jump_basic`
3. `load_store_basic`
4. `load_store_misaligned`
5. `csr_basic`
6. `csr_illegal`
7. `trap_exception_basic`
8. `mret_basic`
9. `irq_mei_basic`
10. `irq_mti_basic`
11. `irq_priority`
12. `irq_during_dmem_wait`
13. `irq_during_imem_wait`
14. `axi_basic`
15. `axi_vs_local_consistency`
16. `zicntr_basic`
17. `zicntr_inhibit`
18. `riscv_tests_smoke`
19. `arch_test_smoke`
20. `coremark_validation`
21. `coremark_perf_axi_off`
22. `coremark_perf_axi_on`

## 14. 注意事项

- 验证必须服从 `docs/rtl_spec.md` 的语义，不允许 testbench 自行发明规则
- 若实现中发现新歧义，先修文档再补测试
- 在 AXI 阶段之前，不应让 AXI 相关复杂性阻塞核心 bring-up
