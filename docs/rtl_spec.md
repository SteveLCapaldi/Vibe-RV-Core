# RV32 单周期处理器核 RTL 实施级规格

## 1. 文档目的与范围

本文档基于当前源规格整理，目标是给后续 RTL 实现提供一份可直接执行的实施级规格。

- 核心风格：核心内部单周期数据通路，外部等待通过显式 stall 处理
- 特权级：仅支持 `M-mode`
- ISA 基线：`RV32I + Zicsr`
- 必需特权行为：trap、interrupt、`MRET`
- 明确非目标：流水线、Cache、MMU、PMP、Debug Mode、`M/A/C/F/D`、`S/U-mode`

本文术语约定：

- `must`：第一版 RTL 必须满足
- `may`：可选增强项，当前不要求
- `ASSUMPTION`：为收敛规格而做的临时假设；对应问题同步列在 `docs/open_questions.md`

## 2. 架构范围

### 2.1 支持的 ISA

第一版 RTL 必须实现：

- 完整 `RV32I`
- `Zicsr` 指令：
  - `CSRRW`
  - `CSRRS`
  - `CSRRC`
  - `CSRRWI`
  - `CSRRSI`
  - `CSRRCI`
- 特权返回指令：
  - `MRET`

以下指令的语义明确如下：

- `FENCE`：合法指令，在本项目中按 no-op 提交
  - 前提：平台为单 hart、顺序执行、无 Cache、无 store buffer、无投机、无外部可观察重排、且不存在依赖 `FENCE` 保证顺序的 MMIO 语义
  - 若后续平台能力增强，上述前提不再成立时，必须重新评估 `FENCE` 的实现
- `ECALL`：触发 `Environment Call from M-mode`
- `EBREAK`：触发 `Breakpoint`

### 2.2 `WFI` 处理规则

- 第一版将 `WFI` 作为合法特权指令处理
- 第一版中 `WFI` 的架构行为按 no-op 处理
- 从低功耗演进角度，后续版本可以在保持 ISA 可见兼容的前提下，将 `WFI` 扩展为真正的等待 / idle 行为

### 2.3 明确不支持的内容

第一版 RTL 不得引入：

- `RV32M`、`RV32A`、`RV32C`、`RV32F`、`RV32D`
- `S-mode`、`U-mode`
- MMU、页表、虚拟内存
- PMP
- Debug Mode
- Cache、Branch Predictor
- 非对齐访存的硬件拆分/拼接
- AXI burst、多 outstanding、out-of-order

## 3. 精确执行模型

### 3.1 “单周期”的定义

本项目中的“单周期”含义为：

- 任意时刻最多只有一条架构指令处于活动状态
- 取指、译码、执行、访存决策、trap 决策、写回在逻辑上属于同一条指令路径
- 核心可以因为 IMEM、DMEM 或总线适配层等待而 stall
- stall 不得演化为流水线或多条指令在飞

### 3.2 提交规则

核心必须满足精确架构更新语义：

- 一条指令要么完整提交，要么完全不提交
- 同步异常会阻止该指令的正常架构状态更新
- 中断只能在指令边界、且当前指令已经提交之后被响应

这里的“架构状态更新”包括：

- `pc`
- `x1..x31`
- 已实现 CSR
- 对外可见的内存写副作用

### 3.3 stall 期间的提交规则

对于访存指令：

- 只有在对应内存事务成功完成，或返回错误后，指令才算完成
- 事务未完成时，核心保持 stall，并保持请求信号稳定
- 等待中的访存指令不得被中断抢占

对于仅取指等待的情况：

- 若当前不存在未完成的架构指令，只是等待下一条取指响应，则允许直接响应已使能的 pending interrupt
- 在这种情况下，不必等待当前这次 IMEM 访问完成
- 被放弃的取指返回不得产生任何架构副作用

## 4. trap 与 interrupt 语义

### 4.1 必须支持的 trap 来源

第一版 RTL 必须支持以下同步异常：

| 异常 | code |
| --- | ---: |
| Instruction address misaligned | 0 |
| Instruction access fault | 1 |
| Illegal instruction | 2 |
| Breakpoint | 3 |
| Load address misaligned | 4 |
| Load access fault | 5 |
| Store/AMO address misaligned | 6 |
| Store/AMO access fault | 7 |
| Environment call from M-mode | 11 |

第一版中断编码空间为：

| 中断 | code |
| --- | ---: |
| Machine software interrupt | 3 |
| Machine timer interrupt | 7 |
| Machine external interrupt | 11 |

`mcause[31] = 1` 表示 interrupt，`mcause[31] = 0` 表示 exception。

### 4.2 中断支持范围

- `ASSUMPTION`：第一版至少实现 `MEI` 和 `MTI`
- `ASSUMPTION`：`MSI` 先在架构规格中保留，但实现上可以 tie-off

对于未实现的中断源：

- `mie` 对应 bit 读为 `0`
- `mip` 对应 bit 读为 `0`
- 对应 `mie` bit 的写入被忽略
- 该中断源不得触发 trap

当多个 machine interrupt 同时 pending 且同时满足使能条件时，固定优先级为：

- `MEI > MSI > MTI`
- 即使第一版 `MSI` 在实现上 tie-off，上述架构优先级定义仍然保留

### 4.3 trap 优先级

第一版优先级定义如下：

1. Reset
2. 当前指令的同步异常
3. 当前指令边界上的 pending interrupt
4. `MRET`
5. jump / branch 重定向
6. 顺序执行 `PC + 4`

补充说明：

- 同一边界上，同步异常优先于中断
- 只有当前指令不存在同步异常时，才检查是否 take interrupt
- `MRET` 本身也是普通指令；它可以先完成提交，然后在返回后的第一条指令执行前立即响应 pending interrupt

### 4.4 `mepc` 的精确定义

`mepc` 写入规则必须固定如下：

- 同步异常：`mepc =` 触发异常的那条指令的 `PC`
- 中断：`mepc =` 被打断执行流的“下一条架构 PC”

对于 interrupt，`下一条架构 PC` 定义为：

- 普通指令：`PC + 4`
- 被采纳的 branch：branch target
- `JAL` / `JALR`：jump target
- load / store：访存完成后的顺序下一条 `PC`
- `MRET`：返回目标 `mepc`，如果该 `MRET` 提交后立刻响应中断

`mepc[1:0]` 必须恒为 `2'b00`。

### 4.5 `mcause` 的精确定义

每次 take trap 时必须更新 `mcause`：

- `mcause[31] = 0`：exception
- `mcause[31] = 1`：interrupt
- `mcause[4:0]`：填写本节定义的 cause code
- 其余未使用高位清零

### 4.6 `mtval` 的精确定义

`mtval` 更新规则如下：

| trap 类型 | `mtval` 值 |
| --- | --- |
| Illegal instruction | 当前 32 位指令字 |
| Instruction address misaligned | 错误 target 地址 |
| Load address misaligned | 错误 load 地址 |
| Store/AMO address misaligned | 错误 store 地址 |
| Instruction access fault | 取指地址 |
| Load access fault | load 有效地址 |
| Store/AMO access fault | store 有效地址 |
| `ECALL` from M-mode | `0` |
| `EBREAK` | `0` |
| interrupt | `0` |

### 4.7 trap 进入行为

当 trap 被采纳时，核心必须按如下顺序完成架构更新：

1. 写 `mepc`
2. 写 `mcause`
3. 写 `mtval`
4. 更新 `mstatus`
5. 将 `pc` 重定向到 trap 入口

trap 入口地址规则：

- `ASSUMPTION`：第一版只支持 direct mode
- trap target = `{mtvec[31:2], 2'b00}`
- 第一版不支持 vectored mode

### 4.8 trap 进入时 `mstatus` 的行为

任意 interrupt 或 exception 被采纳时：

- `mstatus.MPIE <= mstatus.MIE`
- `mstatus.MIE <= 1'b0`
- `mstatus.MPP <= 2'b11`

### 4.9 `MRET` 的行为

执行 `MRET` 时必须满足：

- `pc <= {mepc[31:2], 2'b00}`
- `mstatus.MIE <= mstatus.MPIE`
- `mstatus.MPIE <= 1'b1`

`ASSUMPTION`：由于核心仅支持 `M-mode`，`mstatus.MPP` 按 WARL 字段处理，但对软件可见值固定为 `2'b11`；软件对 `MPP` 的写入被忽略。

### 4.10 嵌套中断策略

第一版基线规则如下：

- 硬件不提供自动嵌套中断上下文堆栈
- 架构上只有一套 trap 上下文寄存器：`mepc/mcause/mtval`
- trap 进入时自动清 `mstatus.MIE`
- 软件默认应认为 ISR 期间中断关闭，除非显式重新打开

`ASSUMPTION`：第一版验证不要求支持嵌套中断。如果软件在 ISR 中重新置位 `MIE`，后续中断可能覆盖当前这套 trap 上下文，保存旧上下文是软件责任。

## 5. CSR 最小集合与行为

### 5.1 必须实现的 CSR

第一版必须实现：

| CSR | 地址 | 访问属性 | 说明 |
| --- | ---: | --- | --- |
| `mstatus` | `0x300` | RW/WARL | 仅实现 `MIE`、`MPIE`、`MPP` |
| `misa` | `0x301` | RO | 读返回只读常量；最简实现可返回 `0` |
| `mie` | `0x304` | RW | 仅实现已支持中断源对应 bit |
| `mtvec` | `0x305` | RW/WARL | 仅 direct mode，低 2 bit 强制为 0 |
| `mscratch` | `0x340` | RW | 软件自用 scratch |
| `mepc` | `0x341` | RW/WARL | 低 2 bit 强制为 0 |
| `mcause` | `0x342` | RW | trap handler 可写 |
| `mtval` | `0x343` | RW | trap handler 可写 |
| `mip` | `0x344` | 已实现位只读，未实现位读 0 写忽略 | 已实现 standard machine pending 位反映外部/平台输入 |

### 5.2 `misa` 与未实现 CSR

- 第一版实现只读 `misa`
- `misa` 读返回只读常量；最简实现允许返回 `0`
- 对 `misa` 的写入不支持；写 `misa` 的 CSR 指令触发 `Illegal Instruction`
- 除 `misa` 外，访问其他未实现 CSR 地址，触发 `Illegal Instruction`

### 5.3 CSR 指令语义

CSR 指令遵循标准 Zicsr 读改写语义：

- `rd` 获取 CSR 旧值；若 `rd = x0`，则不写 GPR
- 只有指令语义要求写 CSR 时，才更新 CSR
- `CSRRS/CSRRC` 在 `rs1 = x0` 时仅执行读
- `CSRRSI/CSRRCI` 在 `uimm = 0` 时仅执行读
- WARL 字段写入后需被掩码到支持值

### 5.4 `mstatus`

已实现的软件可见位定义如下：

| bit | 字段 | 语义 |
| --- | --- | --- |
| 3 | `MIE` | 全局 machine interrupt enable |
| 7 | `MPIE` | trap 前机器中断使能保存位 |
| 12:11 | `MPP` | WARL，软件可见值固定为 `2'b11` |

其余 bit：

- 读为 `0`
- 写入忽略

复位值：

- `MIE = 0`
- `MPIE = 1`
- `MPP = 2'b11`

### 5.5 `mie`

支持位如下：

| bit | 字段 | 含义 |
| --- | --- | --- |
| 3 | `MSIE` | machine software interrupt enable |
| 7 | `MTIE` | machine timer interrupt enable |
| 11 | `MEIE` | machine external interrupt enable |

未实现源对应位：

- 读为 `0`
- 写入忽略

`mie` 与 `mip` 的语义必须严格区分：

- `mie` 是软件可写的 enable 位
- `mip` 的已实现 standard machine pending 位是只读状态反映，不是普通可写控制位

### 5.6 `mip`

pending 位定义如下：

| bit | 字段 | 含义 |
| --- | --- | --- |
| 3 | `MSIP` | machine software interrupt pending |
| 7 | `MTIP` | machine timer interrupt pending |
| 11 | `MEIP` | machine external interrupt pending |

规则：

- 已实现 pending 位由顶层同步后的外部输入反映
- 已实现 standard machine pending 位按只读语义反映外部 / 平台输入
- 核心内部 CSR 写操作不能设置、清除或修改这些已实现 pending 位
- 外部环境负责撤销中断源
- 未实现位读为 `0`，写入忽略

### 5.7 `mtvec`

规则：

- `mtvec[1:0]` 固定为 `2'b00`
- 软件写入 `mtvec` 时，低 2 bit 必须被清零
- trap target 直接取掩码后的 `mtvec`

### 5.8 `mepc`

规则：

- `mepc[1:0]` 固定为 `2'b00`
- 软件写入时，低 2 bit 必须被清零
- trap 进入时按第 4.4 节规则更新

## 6. PC 与取指规则

### 6.1 PC 对齐

由于不支持压缩指令：

- 任意合法取指地址都必须 4 字节对齐
- `pc[1:0]` 必须恒为 `2'b00`

### 6.2 Instruction Address Misaligned

当控制流目标不是 4 字节对齐时，触发 instruction-address-misaligned：

- 被采纳的 `JAL` target 且 `target[1:0] != 2'b00`
- 被采纳的 `JALR` target，先应用 `bit[0]=0` 规则后，仍满足 `target[1:0] != 2'b00`
- 被采纳的 branch target 且 `target[1:0] != 2'b00`

其行为为：

- 触发该异常的 branch/jump 指令不提交其控制流跳转副作用
- `mepc` 记录该 branch/jump 指令地址
- `mtval` 记录错误 target 地址

### 6.3 Instruction Access Fault

当取指请求完成且 `imem_err = 1` 时，触发 instruction access fault。

其行为为：

- `mepc` 记录当前 fetch PC
- `mtval` 记录当前 fetch 地址

## 7. Load / Store 与访存语义

### 7.1 端序

核心采用 little-endian。

### 7.2 对齐策略

对齐规则如下：

- `LB/LBU/SB`：任意字节地址均可
- `LH/LHU/SH`：地址必须 2 字节对齐
- `LW/SW`：地址必须 4 字节对齐

对 misaligned access 的处理策略：

- 先产生同步异常，再决定不发起外部访存
- 不得对外产生内存副作用
- load 不得写回目标 GPR

### 7.3 load 语义

必须支持：

- `LB`：按字节读取并符号扩展
- `LBU`：按字节读取并零扩展
- `LH`：按半字读取并符号扩展
- `LHU`：按半字读取并零扩展
- `LW`：按 32 位直接读取
- 对于 `rd = x0` 的 load，仍必须执行完整访存、等待响应并进行全部异常 / 错误检测；仅最终不写回 GPR

### 7.4 store 语义

必须支持：

- `SB`：只写 1 个 byte lane
- `SH`：只写 2 个 byte lane
- `SW`：写满 4 个 byte lane
- `wmask[3:0]` 表示字节写使能

### 7.5 access fault 语义

当内存接口完成响应且 `err = 1` 时，产生 access fault。

规则：

- load access fault 不写目的寄存器
- store access fault 不得产生已提交的内存写
- `mtval` 记录有效地址

## 8. 本地 memory 接口语义

### 8.1 Harvard 分离

第一版 RTL 使用逻辑 Harvard 结构：

- IFU 访问 IMEM
- LSU 访问 DMEM

仿真底层可以映射到统一内存数组，但 RTL 可见接口保持分离。

### 8.2 IMEM 接口建议

建议信号如下：

| 信号 | 方向 | 含义 |
| --- | --- | --- |
| `imem_req` | 输出 | 取指请求有效 |
| `imem_addr[31:0]` | 输出 | 字节地址 |
| `imem_ready` | 输入 | 当前取指响应完成 |
| `imem_rdata[31:0]` | 输入 | 返回指令字 |
| `imem_err` | 输入 | 取指 access fault 指示 |

握手语义：

- 当 `imem_req && imem_ready` 时，本次取指完成
- 当 `imem_ready = 0` 时，核心必须 stall，并保持 `imem_req/imem_addr` 稳定
- 完成周期同时采样 `imem_rdata` 和 `imem_err`

### 8.3 DMEM 接口建议

建议信号如下：

| 信号 | 方向 | 含义 |
| --- | --- | --- |
| `dmem_req` | 输出 | 数据访存请求有效 |
| `dmem_wen` | 输出 | `1` 表示 store，`0` 表示 load |
| `dmem_addr[31:0]` | 输出 | 字节地址 |
| `dmem_wdata[31:0]` | 输出 | 写数据 |
| `dmem_wmask[3:0]` | 输出 | 字节写使能 |
| `dmem_ready` | 输入 | 当前数据访存响应完成 |
| `dmem_rdata[31:0]` | 输入 | 读返回数据 |
| `dmem_err` | 输入 | 数据 access fault 指示 |

握手语义：

- 当 `dmem_req && dmem_ready` 时，本次访问完成
- 当 `dmem_ready = 0` 时，核心必须 stall，并保持请求信号稳定
- store 只有在完成且 `dmem_err = 0` 时才算架构提交
- load 在完成周期采样 `dmem_rdata` 和 `dmem_err`

## 9. AXI 关闭与打开两种模式

### 9.1 共同行为约束

AXI 关闭和打开时，架构行为必须完全一致：

- ISA 可见结果一致
- trap 行为一致
- 对齐策略一致
- 精确 interrupt / exception 语义一致

唯一允许不同的是访问延迟。

### 9.2 AXI 关闭模式

当 AXI 关闭时：

- 核心直接连接第 8 节定义的本地 IMEM / DMEM 接口
- 本地接口可为零等待，也可为有限等待

### 9.3 AXI 打开模式

当 AXI 打开时：

- 核心内部仍然使用同一套本地 request/response 抽象
- `axi_adapter` 负责把本地请求转换为 AXI 事务
- 适配层可以插入任意等待周期
- 核心只通过 `ready/err` 感知等待与错误

### 9.4 AXI 适配层约束

第一版 AXI 约束定义如下：

- 每个端口同一时刻最多 1 笔事务
- 不支持 burst
- 不支持 out-of-order completion
- 不支持多个 outstanding
- 核心逻辑不得依赖 cache、lock、QoS、复杂 protection 等高级特性

`ASSUMPTION`：第一版只需要 single-beat 的 AXI 子集，不要求高级 AXI 特性。

## 10. 模块划分建议

建议的模块边界如下：

- `core_top`：顶层集成
- `ifu`：取指控制与取指侧 stall 处理
- `idu`：译码、立即数生成、指令分类
- `exu`：ALU、比较、branch/jump target 生成
- `lsu`：地址生成、对齐检查、写掩码生成、load 数据扩展
- `wbu`：写回选择与提交信息打包
- `regfile`：32 x 32b，2R1W，`x0=0`
- `csr_trap`：CSR 与 trap 控制集中块
- `mem_if`：可选的本地接口封装层
- `axi_adapter`：可选 AXI 适配层

推荐的 `csr_trap` 内部分层：

- `csr_file`：CSR 存储与 CSR 指令读写
- `trap_ctrl`：trap 判定、优先级仲裁、`mstatus` 更新、`pc` 重定向

关键约束：

- trap 与 CSR 副作用必须集中管理
- 异常检测可以分散在 IFU / IDU / EXU / LSU
- 最终的 trap 仲裁与提交必须收敛到单一控制点

## 11. 顶层接口草案

### 11.1 推荐的核心顶层接口

推荐核心本体使用如下顶层接口：

```text
module core_top (
    input         clk,
    input         rst_n,              // ASSUMPTION: 异步低有效复位

    input         ext_irq_i,
    input         timer_irq_i,
    input         soft_irq_i,

    output        imem_req_o,
    output [31:0] imem_addr_o,
    input         imem_ready_i,
    input  [31:0] imem_rdata_i,
    input         imem_err_i,

    output        dmem_req_o,
    output        dmem_wen_o,
    output [31:0] dmem_addr_o,
    output [31:0] dmem_wdata_o,
    output [3:0]  dmem_wmask_o,
    input         dmem_ready_i,
    input  [31:0] dmem_rdata_i,
    input         dmem_err_i
);
```

### 11.2 推荐增加的验证辅助输出

强烈建议增加仅用于验证的非架构输出：

- `commit_valid_o`
- `commit_pc_o`
- `commit_instr_o`
- `commit_rd_we_o`
- `commit_rd_idx_o`
- `commit_rd_data_o`
- `trap_taken_o`
- `trap_mcause_o`

这些信号仅用于 DiffTest / directed test，不得反向影响核心行为。

### 11.3 推荐的 AXI 集成形态

为了保持核心规格稳定，建议：

- `core_top` 保持本地 memory 接口
- AXI 通过 `axi_adapter` 或一层薄 wrapper 接入
- 不让 AXI 协议细节泄漏到 IFU / LSU 内部

## 12. 复位与初始状态

`ASSUMPTION`：第一版统一采用异步低有效复位 `rst_n`。这是本项目第一版的 implementation choice，不是 RISC-V 架构强制要求。

以下复位状态约定用于第一版 RTL 收敛与验证；其中部分取值属于 implementation choice / verification choice，而非 RISC-V 架构强制要求：

- `pc <= RESET_PC`
- `mtvec <= MTVEC_RESET_VALUE`
- `mstatus.MIE <= 0`
- `mstatus.MPIE <= 1`
- `mstatus.MPP <= 2'b11`
- `mie <= 0`
- `mip` 反映同步后的外部输入，否则为 `0`
- `mepc <= 0`
- `mcause <= 0`
- `mtval <= 0`
- `mscratch <= 0`

补充说明：

- `mstatus.MPIE` 的复位取值作为本项目第一版实现约定处理
- `mstatus.MPP` 固定为 `2'b11` 既体现 M-mode only 设计决定，也作为本项目第一版的软件可见实现约定
- `ASSUMPTION`：为了仿真与验证可重复，除 `x0` 外其余 GPR 在复位后清零；这是 verification choice，不是 RISC-V 架构强制要求

## 13. 验证关注点

第一版 RTL 应重点覆盖以下验证点。

### 13.1 ISA 与控制流

- 全 RV32I 算术、逻辑、比较指令
- `JAL`、`JALR`、全部 branch 条件
- `FENCE` 按 no-op 提交
- `WFI` 作为合法指令并按 no-op 提交
- `x0` 恒为 0

### 13.2 CSR 与 trap

- 所有已实现 CSR 的读写
- `misa` 返回只读常量，写 `misa` 触发 illegal instruction
- 访问未实现 CSR 触发 illegal instruction
- `mstatus`、`mie`、`mip`、`mtvec`、`mepc`、`mcause`、`mtval`、`mscratch` 行为
- `MRET` 恢复路径

### 13.3 exception 覆盖

- illegal instruction
- `ECALL`
- `EBREAK`
- instruction address misaligned
- load/store address misaligned
- instruction/data access fault

### 13.4 interrupt 覆盖

- `mstatus.MIE = 0` 时中断被屏蔽
- `mie` 对应 bit 为 `0` 时中断被屏蔽
- 多个中断同时 pending 时遵循 `MEI > MSI > MTI`
- 中断只在指令边界响应
- stall 中的访存指令先完成，再处理中断
- 仅取指等待时允许直接转入 trap，不必等待该次取指完成
- interrupt 进入时 `mepc` 记录下一条架构 PC

### 13.5 接口与等待覆盖

- IMEM wait-state stall
- IMEM wait-state 期间的 interrupt 响应规则
- DMEM wait-state stall
- AXI 适配层引入 stall
- 同一程序、同一中断注入规则下，AXI 开关两种模式的架构结果一致

### 13.6 副作用安全性检查

- misaligned load/store 触发异常且无内存副作用
- `rd = x0` 的 load 仍执行完整访存与异常检测，但不写回 GPR
- faulting store 不产生已提交写入
- faulting instruction 不更新 GPR，也不更新非 trap CSR

## 14. 当前采用的临时假设汇总

为使第一版规格可落地，当前采用以下 `ASSUMPTION`：

1. 第一版至少实现 `MEI` 和 `MTI`，`MSI` 可 tie-off。
2. `mtvec` 第一版仅支持 direct mode。
3. `mstatus.MPP` 在 M-only 核中对软件可见值固定为 `2'b11`。
4. 第一版验证不要求支持嵌套中断。
5. 统一使用异步低有效复位 `rst_n`。
6. 除 `x0` 外其余 GPR 在复位后清零。
7. AXI 第一版只要求 single-beat、无 burst、无 outstanding 的子集。


## 15. 后续增强规划（非当前第一版实现范围）

本章内容用于指导后续项目迭代，不属于当前第一版 RTL 的 must 范围。
当前第一版的实现收敛边界截至 AXI 阶段；`Zicntr`、`riscv-tests`、`riscv-arch-test` 与 CoreMark 均属于 AXI 之后的后续增强。
如进入 Phase 9，建议以 `docs/zicntr_phase9_spec.md` 作为 `Zicntr` 的直接实施细化规格。

### 15.1 `Zicntr` 扩展规划

后续阶段计划引入 `Zicntr`，以支持性能计数、benchmark 计时和 trace-like 观测辅助能力。

建议最小实现范围如下：

- `cycle` (`0xC00`) / `cycleh` (`0xC80`)
- `time` (`0xC01`) / `timeh` (`0xC81`)
- `instret` (`0xC02`) / `instreth` (`0xC82`)

建议规则：

- RV32 下以上计数器按 64 位语义实现
- `cycle` 统计 DUT 执行周期
- `instret` 仅在指令真正提交时递增
- faulting instruction 不得错误增加 `instret`
- `time/timeh` 第一版默认由 testbench / 简单平台定时源模型驱动
- `time` 作为平台提供的单调时间源
- 后续如需更完整的平台模型，可再替换为独立 RTC / `mtime` 类来源
- `time` 允许与 `cycle` 频率不同，不要求与 `cycle` 等价

### 15.2 最小计数控制建议

`mcountinhibit` 作为 `Zicntr` 的配套最小控制面，在后续 `Zicntr` 第一版中一并实现。

建议第一版只支持以下 bit：

- `CY`
- `IR`

建议规则：

- 当 `mcountinhibit.CY = 1` 时，`cycle` 停止递增
- 当 `mcountinhibit.IR = 1` 时，`instret` 停止递增
- `time` 不受 `mcountinhibit` 控制

### 15.3 后续验证与性能阶段

在 AXI 阶段完成后，建议新增以下后续阶段：

1. `Zicntr` 与最小计数控制
2. `riscv-tests` 集成
3. `riscv-arch-test` 集成
4. CoreMark 移植与性能报告

### 15.4 与现有提交级 trace 的关系

本项目现有的：

- `commit_valid`
- `commit_pc`
- `commit_instr`
- `commit_rd_we`
- `commit_rd_idx`
- `commit_rd_data`
- `trap_taken`
- `trap_mcause`

仍然作为当前第一版功能验证和 DiffTest 的主观测接口。

后续引入 `Zicntr` 后：

- `commit_* / trap_*` 负责提交级功能观测
- `cycle/time/instret` 负责性能计数与 benchmark 计量
- `commit_* / trap_*` 不作为 `Zicntr` 的替代
- `Zicntr` 也不作为提交级 DiffTest 的前置条件

二者互补，不互相替代。
