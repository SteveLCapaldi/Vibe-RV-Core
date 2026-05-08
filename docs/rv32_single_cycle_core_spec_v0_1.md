# RV32 单周期处理器核项目规格说明（v0.1）

## 1. 项目目标

本项目旨在实现一个**简单、清晰、可验证、可扩展**的 32 位 RISC-V 单周期处理器核，面向教学、实验和小型原型验证场景。

该处理器核应满足以下目标：

- 采用 **单周期执行模型** 作为核心微架构基础。
- 支持 **Machine Mode only**。
- 支持 **异常与中断处理**。
- 支持基础的 **低功耗机制**。
- 支持可选 **AXI 总线接口**，并通过宏定义控制是否启用。
- 代码实现应强调：
  - 模块化
  - 参数化
  - 良好的注释
  - 清晰的接口边界
  - 统一的编码风格
- 仿真采用 **Verilator**。
- 使用 **C++ 外部存储器模型** 模拟 IMEM / DMEM。
- 采用 **DiffTest 思想** 进行功能正确性验证。

---

## 2. 设计范围与非目标

### 2.1 第一阶段设计范围（必须实现）

第一阶段必须实现以下能力：

- 32 位整数处理器核
- 单周期核心数据通路
- RV32I 基础整数指令集
- Zicsr CSR 指令子集
- Machine Mode only
- 异常处理
- 中断处理
- 可选 AXI 接口接入
- Verilator 仿真与基础 DiffTest

### 2.2 第一阶段非目标（暂不实现）

以下内容明确不属于第一阶段目标：

- RV32M / A / C / F / D 扩展
- User Mode / Supervisor Mode
- MMU / 页表 / 虚拟内存
- PMP
- Debug Mode
- Cache
- Branch Predictor
- 非对齐访存的硬件拼接支持
- AXI Burst
- 多 outstanding transaction
- Out-of-order
- 多发射
- 流水线
- 硬件自动高级嵌套中断控制
- 复杂电源域管理 / DVFS / UPF 流程

---

## 3. ISA 与特权级定义

### 3.1 ISA 范围

本项目第一阶段目标 ISA 应定义为：

- **RV32I + Zicsr**
- 补充支持特权返回指令：
  - `MRET`
- 支持低功耗等待指令：
  - `WFI`

第一阶段关于 `WFI` 的实现约定：

- `WFI` 作为合法指令处理
- 第一版架构行为可按 no-op 实现
- 后续版本可在保持 ISA 可见兼容的前提下扩展为真正的等待 / idle 行为

> 注意：虽然项目表述可写为“基于 RV32I”，但由于需要支持 Machine Mode 异常/中断，因此实际实现应至少包含 Zicsr 以及 MRET。
### 3.1.1 后续增强：`Zicntr` 性能计数扩展

为支持后续性能分析、提交级 trace 辅助观测、benchmark 计时与更细粒度的功能验证，项目后续迭代计划引入 `Zicntr` 扩展。

后续阶段建议支持的最小 `Zicntr` 集合包括：

- `cycle` / `cycleh`
- `time` / `timeh`
- `instret` / `instreth`

说明：

- 在 RV32 上，上述计数器按 64 位语义实现。
- 软件读取时可通过低 32 位 / 高 32 位 CSR 组合得到完整 64 位值。
- `cycle` 用于统计处理器执行周期数。
- `instret` 用于统计已提交（retired）的指令数。
- `time` 作为平台提供的单调时间源，第一版默认由 testbench / 简单平台定时源模型驱动。
- `time` 与 `cycle` 不要求同频，也不要求等价。
- 后续如需更完整的平台模型，可再替换为独立 RTC / `mtime` 类来源。
- 建议在 `Zicntr` 第一版中同时实现最小 `mcountinhibit` 控制面：
  - `CY` 控制 `cycle`
  - `IR` 控制 `instret`
  - `time` 不受 inhibit 影响

第一阶段不强制实现 `Zicntr`，但建议在 AXI 与基础 DiffTest 稳定后，将其作为后续增强项加入实施计划。

### 3.2 编译目标建议

建议软件编译参数如下：

```bash
-march=rv32i_zicsr -mabi=ilp32 -ffreestanding -nostdlib
```

### 3.3 RV32I 指令支持范围

第一阶段应支持 **完整 RV32I 基础整数指令集**，不建议自行裁剪基础指令。

应支持以下类型：

- U-type:
  - `LUI`
  - `AUIPC`
- J-type:
  - `JAL`
- I-type jump:
  - `JALR`
- Branch:
  - `BEQ`
  - `BNE`
  - `BLT`
  - `BGE`
  - `BLTU`
  - `BGEU`
- Load:
  - `LB`
  - `LH`
  - `LW`
  - `LBU`
  - `LHU`
- Store:
  - `SB`
  - `SH`
  - `SW`
- Immediate ALU:
  - `ADDI`
  - `SLTI`
  - `SLTIU`
  - `XORI`
  - `ORI`
  - `ANDI`
  - `SLLI`
  - `SRLI`
  - `SRAI`
- Register ALU:
  - `ADD`
  - `SUB`
  - `SLL`
  - `SLT`
  - `SLTU`
  - `XOR`
  - `SRL`
  - `SRA`
  - `OR`
  - `AND`
- System / sync:
  - `FENCE`
  - `ECALL`
  - `EBREAK`

其中 `FENCE` 在第一版中的处理约定为：

- 作为合法指令处理
- 在单 hart、顺序执行、无 Cache、无 store buffer、无投机、无外部可观察重排、且不存在依赖 `FENCE` 保证顺序的 MMIO 语义时，可按 no-op 实现
- 若后续平台能力增强，需要重新评估 `FENCE` 的实现

### 3.4 CSR 指令支持范围

第一阶段必须支持以下 CSR 指令：

- `CSRRW`
- `CSRRS`
- `CSRRC`
- `CSRRWI`
- `CSRRSI`
- `CSRRCI`

### 3.5 特权指令支持范围

第一阶段必须支持：

- `MRET`

第一阶段同时支持：

- `WFI`

---

## 4. 特权级与 CSR 最小集合

### 4.1 特权级定义

本项目仅支持：

- `M-mode`

不支持：

- `U-mode`
- `S-mode`

### 4.2 必须实现的 CSR

第一阶段至少应实现以下 CSR：

- `mstatus`
- `misa`
- `mie`
- `mip`
- `mtvec`
- `mepc`
- `mcause`
- `mtval`
- `mscratch`

### 4.3 `misa` 规则

第一阶段实现只读 `misa`：

- `misa` 读返回只读常量
- 最简实现可返回 `0`
- 对 `misa` 的写入不支持
- 写 `misa` 的 CSR 指令触发 `Illegal Instruction`

### 4.4 CSR 行为要求

需要明确并实现以下语义：

- `mstatus.MIE`：Machine 全局中断使能
- `mstatus.MPIE`：Trap 返回使用的中断使能保存位
- `mstatus.MPP`：保存 trap 前特权级
- `mepc`：保存 trap 对应 PC
- `mcause`：记录 trap 原因
- `mtval`：记录相关错误信息（如非法指令值或 fault 地址）
- `mtvec`：trap 入口地址

---

## 5. 异常与中断规格

### 5.1 第一阶段必须支持的异常

建议第一阶段至少支持以下异常：

- Illegal Instruction
- Environment Call from M-mode (`ECALL`)
- Breakpoint (`EBREAK`)
- Instruction Address Misaligned
- Load Address Misaligned
- Store/AMO Address Misaligned

若外部存储器模型支持 fault 返回，也建议加入：

- Instruction Access Fault
- Load Access Fault
- Store/AMO Access Fault

### 5.2 第一阶段必须支持的中断

建议第一阶段至少支持以下 Machine 中断源中的MEI或多个：

- Machine External Interrupt (`MEI`)
- Machine Timer Interrupt (`MTI`)
- Machine Software Interrupt (`MSI`, 可选)

推荐最小实现：

- 必做：`MEI`
- 建议：`MTI`
- 可选：`MSI`

当多个 machine interrupt 同时 pending 且同时满足使能条件时，固定优先级定义为：

- `MEI > MSI > MTI`

### 5.3 Trap 响应原则

第一阶段应采用**精确异常 / 精确中断**语义：

- 当前指令要么完整提交，要么不提交。
- 中断应在**指令提交边界**响应。
- 异常应与对应触发指令精确关联。

### 5.4 Trap 进入行为

当异常或中断发生时，应满足：

- 保存 `mepc`
- 更新 `mcause`
- 根据 trap 类型更新 `mtval`
- 更新 `mstatus` 中 trap 相关字段
- `PC` 跳转到 `mtvec`

### 5.5 MRET 行为

执行 `MRET` 时应满足：

- `PC <= mepc`
- `mstatus.MIE <= mstatus.MPIE`
- `mstatus.MPIE <= 1'b1`
- 在本项目的 M-mode only 实现中，`mstatus.MPP` 对软件可见值固定为 `2'b11`

### 5.6 第一阶段嵌套中断策略

第一阶段建议策略如下：

- 默认**不支持硬件自动嵌套中断**。
- 进入 trap 后，硬件自动关闭全局中断：
  - `MIE <= 0`
- 软件可在 ISR 中通过 CSR 手动重新开启中断，实现**受控嵌套**。
- 第一版不承诺支持并验证嵌套中断；若软件重新开中断，需要自行保存可能被覆盖的 trap 上下文

### 5.7 第二阶段增强项

以下能力可作为增强项在后续阶段加入：

- 更复杂或可配置的中断优先级仲裁
- 自动嵌套中断
- 向量中断入口
- 更细粒度中断屏蔽策略

### 5.8 后续验证与性能评估方向

在当前第一阶段功能完成后，建议按以下方向继续增强项目：

- 引入 `Zicntr`，支持 `cycle/time/instret` 基础性能计数
- 接入 `riscv-tests`，作为 ISA smoke / regression 测试
- 接入 `riscv-arch-test`，作为更严格的架构符合性验证
- 移植并运行 CoreMark，输出：
  - 总周期
  - 总指令数
  - CPI
  - CoreMark/MHz
  - AXI-off 与 AXI-on 的性能对比

其中：

- `riscv-tests` 更适合做基础 ISA 回归测试
- `riscv-arch-test` 更适合做规范符合性验证
- CoreMark 更适合做性能评估，而不是替代 ISA 功能验证
---

## 6. 微架构约束

### 6.1 核心执行模型

核心内部采用**单周期执行模型**：

- 取指
- 译码
- 执行
- 访存
- 写回

在逻辑上属于同一条指令执行路径。

### 6.2 关于“单周期”与总线等待的关系

需要特别说明：

- **Core 内部采用单周期数据通路模型**。
- 当存储器或 AXI 总线不能在一个周期内完成响应时，允许核心进入 **stall**。
- 因此，“单周期”指的是核心主体控制和数据通路风格，而不是系统级外部访问严格零等待。

### 6.3 Stall 行为

至少应支持以下 stall 场景：

- 指令存储器未就绪
- 数据存储器未就绪
- AXI 适配层等待握手完成
- trap / interrupt 进入前后的必要控制停顿

补充规则：

- 等待中的 load/store 不得被中断抢占
- 若当前无未完成架构指令、仅等待下一条取指响应，则允许直接响应已使能的 pending interrupt

### 6.4 PC 更新优先级

建议 PC 更新优先级定义如下：

1. Reset
2. Trap / Interrupt target
3. `MRET` return target
4. Jump / Branch target
5. 顺序执行 `PC + 4`

该优先级必须在文档与 RTL 中保持一致。

---

## 7. 存储器与总线接口规格

### 7.1 存储器模型

仿真环境采用 C++ 模拟外部存储器模型：

- `IMEM`：指令存储器
- `DMEM`：数据存储器

逻辑上采用 Harvard 风格：

- IFU 访问 IMEM
- LSU 访问 DMEM

仿真底层可以映射到统一的内存数组，但接口逻辑建议分离。

### 7.2 端序

处理器使用：

- **Little Endian**

### 7.3 对齐策略

第一阶段要求：

- `LW / SW` 需 4 字节对齐
- `LH / SH` 需 2 字节对齐
- 非对齐访存触发异常
- 第一阶段不支持硬件自动拼接非对齐读写

### 7.4 LSU 数据扩展要求

读访存需正确支持：

- `LB`：符号扩展
- `LBU`：零扩展
- `LH`：符号扩展
- `LHU`：零扩展
- `LW`：直接读 32 位

补充规则：

- 对于 `rd = x0` 的 load，仍必须执行完整访存并进行异常 / 错误检测，只是不写回 GPR

写访存需支持：

- `SB`
- `SH`
- `SW`

并正确生成字节写掩码（byte write mask）。

### 7.5 Core 内部建议使用的本地访存接口

推荐 Core 内部统一使用简化本地接口，而不是直接在各模块中耦合 AXI。

建议本地接口至少包含：

- `req`
- `addr`
- `wdata`
- `wmask`
- `wen`
- `rdata`
- `ready`
- `err`

### 7.6 AXI 接口策略

AXI 是否启用可由宏定义控制，但建议保持核心本体始终暴露本地访存接口；
AXI 仅通过外部 adapter / wrapper 接入，而不是在核心顶层直接切换两套完全不同的端口形态。

### 7.7 AXI 实现建议

第一阶段推荐采用**简化单笔事务模型**：

- 不支持 burst
- 不支持多个 outstanding transaction
- 不支持 out-of-order
- 不支持复杂 ID 管理
- 不支持高级 QoS / cache / lock 等特性

建议将 AXI 功能封装为**AXI Adapter 模块**，避免污染核心主体逻辑。

---

## 8. 模块划分建议

建议至少包含以下模块：

- `ifu`
- `idu`
- `exu`
- `lsu`
- `wbu`
- `regfile`
- `csr_trap`
- `axi_adapter`（可选）
- `core_top`

### 8.1 IFU（Instruction Fetch Unit）

职责：

- 根据当前 PC 发起取指
- 接收指令返回
- 支持 trap / jump / branch / return 导致的 PC 重定向
- 支持取指 stall

建议输入：

- `pc_next`
- `pc_redirect_valid`
- `pc_redirect_target`
- `stall`
- `imem_ready`
- `imem_rdata`

建议输出：

- `pc_curr`
- `instr`
- `imem_req`
- `imem_addr`

### 8.2 IDU（Instruction Decode Unit）

职责：

- 解析指令字段
- 生成立即数
- 生成执行控制信号
- 识别非法指令
- 识别 CSR/system/trap 类指令

建议输出：

- `rs1_idx`
- `rs2_idx`
- `rd_idx`
- `imm`
- `alu_op`
- `lsu_op`
- `wb_sel`
- `branch_op`
- `jump_op`
- `csr_op`
- `illegal_instr`

### 8.3 EXU（Execution Unit）

职责：

- 完成 ALU 运算
- 完成比较运算
- 生成 branch 判断结果
- 生成 jump target
- 生成地址计算结果

### 8.4 LSU（Load-Store Unit）

职责：

- 生成访存地址
- 生成写掩码
- 发起读写请求
- 完成读数据扩展
- 检查地址对齐
- 产生访存异常信息

### 8.5 CSR Unit

职责：

- 管理 CSR 读写
- 支持 CSR 指令执行
- 向 trap 单元提供状态支持

### 8.6 Trap Unit

职责：

- 统一处理异常与中断
- 决定是否 take trap
- 生成 trap target
- 更新相关 CSR
- 处理 `MRET`

> 建议对外保持集中的 `csr_trap` 架构边界，内部可进一步拆分为 `csr_file` 与 `trap_ctrl`，避免过度耦合进 IDU 或 WBU。

### 8.7 WBU（Write Back Unit）

职责：

- 从 ALU / LSU / CSR / `PC+4` 中选择写回数据
- 控制寄存器堆写回
- 统一输出提交结果信息，方便 DiffTest

### 8.8 Regfile

职责：

- 提供 32 个通用寄存器
- 两读一写接口
- `x0` 永远为 0

---

## 9. 编码规范

### 9.1 总体原则

代码应满足：

- 模块化
- 参数化
- 可读性强
- 注释充分
- 风格统一

### 9.2 组合逻辑规范

组合逻辑优先使用：

- `assign`

当组合逻辑较复杂且使用 `assign` 难以保持可读性时，可使用：

- `always @(*)`

要求：

- 必须避免锁存器推断
- 所有输出在所有分支中必须有定义

### 9.3 时序逻辑规范

时序逻辑统一使用：

- `always @(posedge clk)`
  或
- `always @(posedge clk or negedge rst_n)`

具体复位风格需全项目统一。

### 9.4 begin / end 规范

所有需要分组的语句必须显式使用 `begin ... end`，包括但不限于：

- `if / else`
- `case`
- `for`
- 多条顺序执行语句块

即使某个分支当前只有一条语句，也要求写 `begin ... end`。

### 9.5 注释规范

必须提供详细注释，包括：

- 模块功能说明
- 接口信号说明
- 关键状态机说明
- 关键组合控制逻辑说明
- trap / interrupt / CSR 语义说明
- 宏定义开关说明

### 9.6 命名建议

建议统一命名风格：

- 模块名小写下划线
- 参数大写下划线
- 局部信号小写下划线
- 控制信号带语义前缀，如：
  - `ifu_`
  - `idu_`
  - `exu_`
  - `lsu_`
  - `csr_`
  - `trap_`
  - `wb_`

---

## 10. 参数化要求

建议支持以下参数：

- `XLEN = 32`
- `RESET_PC`
- `MTVEC_RESET_VALUE`
- `ENABLE_AXI`
- `ENABLE_NESTED_IRQ`
- `HAS_EXT_IRQ`
- `HAS_TIMER_IRQ`
- `IMEM_ADDR_WIDTH`
- `DMEM_ADDR_WIDTH`

注意：

- 第一阶段不建议对基础 ISA 做任意裁剪参数化。
- 第一阶段不建议将 CSR 集合过度参数化。
- 参数化应以“接口规模”和“可选功能开关”为主。

---

## 11. 低功耗要求

### 11.1 第一阶段低功耗目标

第一阶段低功耗能力以**减少无效翻转**为主，不涉及复杂电源管理。

### 11.2 建议实现项

建议包括：

- 支持 `WFI`
  - 第一版先按合法 no-op 处理
  - 后续版本可增强为真正的等待 / idle 行为
- 对无效写回进行门控
- 对无效访存请求进行门控
- 对无效 ALU 操作翻转进行一定抑制
- 预留时钟门控接口，但不强制第一阶段综合级实现

### 11.3 非目标

第一阶段不要求实现：

- 多电源域
- 电源关断
- 状态保持寄存器
- DVFS
- 完整时钟门控单元库集成

---

## 12. 复位与启动要求

### 12.1 复位风格

项目当前统一采用：

- 异步低有效复位

这是本项目第一版的实现约定，不允许模块间混用不同风格。

### 12.2 复位后的关键状态

至少应定义：

- `PC <= RESET_PC`
- `mtvec <= MTVEC_RESET_VALUE` 或指定默认值
- `mstatus` 中断相关位复位为既定状态
- `mie / mip / mepc / mcause / mtval` 清零或按规格初始化
- 通用寄存器初始化策略明确

---

## 13. 验证方案

### 13.1 仿真工具

仿真采用：

- `Verilator`

测试平台采用：

- `C++ testbench`

### 13.2 外部存储器模型

由 C++ 实现：

- `IMEM`
- `DMEM`

建议支持：

- 基本读写
- 地址越界检查
- 可选 fault 注入
- 程序镜像加载

### 13.3 DiffTest 思想

采用“每条指令提交后对比”的思路进行验证。

建议至少对比：

- `PC`
- 32 个 GPR
- 关键 CSR：
  - `mstatus`
  - `mie`
  - `mip`
  - `mtvec`
  - `mepc`
  - `mcause`
  - `mtval`
- 内存写行为
- trap / return 行为

### 13.4 参考模型建议

可选参考模型：

- Spike
- NEMU
- 自研简化 ISA 模拟器

第一阶段只要对比接口和时序约定清楚，也可以先使用自研参考模型。

### 13.5 中断注入规则

为保证 DiffTest 可重复性，应明确中断注入时机，例如：

- 在第 N 条指令提交后注入中断
- 或在第 N 个周期末注入中断

并保证 DUT 与参考模型采用同一注入规则。

---

## 14. 开发建议顺序

建议实现顺序如下：

1. `regfile`
2. `ifu`
3. `idu`
4. `exu`
5. `lsu`
6. `wbu`
7. 打通 RV32I 基础整数指令
8. 加入 `csr_trap`
9. 如需要，在内部细分 `CSR Unit` 与 `Trap Unit`
10. 支持异常
11. 支持中断
12. 将 `WFI` 从合法 no-op 增强为真正的等待 / idle 语义
13. 增加 AXI Adapter
14. 接入 DiffTest
15. 引入 `Zicntr`
16. 接入 `riscv-tests`
17. 接入 `riscv-arch-test`
18. 移植并运行 CoreMark
19. 补充随机测试与回归测试

---

## 15. 第一阶段验收标准

第一阶段完成时，应至少满足以下条件：

- 能运行使用 `-march=rv32i_zicsr -mabi=ilp32` 编译出的裸机基础程序
- 支持 RV32I 基础整数指令
- 支持 CSR 基本读写
- 支持 `MRET`
- 能正确进入和退出异常处理流程
- 能正确进入和退出中断处理流程
- 非对齐访问能够正确触发异常
- `x0` 恒为 0
- IMEM / DMEM 基础访问正确
- 在关闭 AXI 宏定义时可直接连接本地存储器接口
- 在开启 AXI 宏定义时可通过 AXI 适配层完成功能访问
- 能通过基础 ISA 测试与自定义回归测试
- 具备基础 DiffTest 能力

---

## 16. 对实现 Agent 的额外说明

为便于 Codex 等 Agent 自动生成代码，建议实现时遵循以下额外原则：

- 每个模块单独成文件
- 顶层模块统一汇总参数和接口
- 所有宏定义集中管理
- 所有 CSR 地址定义集中管理
- 所有 `localparam` 编码集中管理
- trap cause 编码集中管理
- 提供统一的头文件 / include 文件保存常量
- 在模块头部写清楚：
  - 功能
  - 输入
  - 输出
  - 时序关系
  - 注意事项
- 对关键控制信号优先写注释，再写逻辑

建议目录结构如下：

```text
rtl/
  core_top.v
  ifu.v
  idu.v
  exu.v
  lsu.v
  wbu.v
  regfile.v
  csr_trap.v
  // optional internal split:
  // csr_file.v
  // trap_ctrl.v
  axi_adapter.v
  include/
    core_defines.vh
    csr_defines.vh
    trap_defines.vh
sim/
  tb_main.cpp
  mem_model.cpp
  mem_model.h
  difftest_ref.cpp
  difftest_ref.h
```

---

## 17. 总结

本项目第一阶段应将目标收敛为：

> 一个支持 `RV32I + Zicsr`、`Machine Mode only`、具备基础异常/中断处理能力、可选 AXI 接口、采用单周期核心数据通路、可通过 Verilator + C++ 存储器模型进行仿真和 DiffTest 验证的 32 位 RISC-V 处理器核。

该收敛定义兼顾了：

- 可实现性
- 可验证性
- 后续扩展性
- 工程结构清晰度

建议后续在此 v0.1 规格基础上，再补充：

- CSR 位级定义表
- trap cause 编码表
- 模块接口时序图
- AXI Adapter 时序约束
- 测试计划文档
