# Zicntr Phase 9 实施级细化规格

## 1. 文档目的与边界

本文档用于细化 Phase 9：`Zicntr` 的实施级规格，使后续 RTL 实现与 directed tests 编写可以直接据此展开。

边界约定如下：

- 本文档只覆盖 `Zicntr` 第一版最小实现范围
- 本文档不改变当前第一版 must 截止到 Phase 8 的项目边界
- `Zicntr` 仍属于 AXI 之后的后续增强阶段，不是当前第一版必须功能
- 本文档与 `docs/rtl_spec.md`、`docs/implementation_plan.md`、`docs/verification_spec.md` 保持一致；若冲突，以后续同步修订后的实施级规格为准

## 2. CSR 地址表与访问规则

Phase 9 最小实现范围内建议支持如下 CSR：

| CSR | 地址 | 访问属性 | 说明 |
| --- | ---: | --- | --- |
| `cycle` | `0xC00` | RO | 周期计数器低 32 位 |
| `time` | `0xC01` | RO | 平台单调时间源低 32 位 |
| `instret` | `0xC02` | RO | 已提交指令计数器低 32 位 |
| `cycleh` | `0xC80` | RO | 周期计数器高 32 位 |
| `timeh` | `0xC81` | RO | 平台单调时间源高 32 位 |
| `instreth` | `0xC82` | RO | 已提交指令计数器高 32 位 |
| `mcountinhibit` | `0x320` | RW/WARL | `Zicntr` 最小控制面 |

访问规则：

- `cycle/time/instret` 及其高半寄存器在 Phase 9 中按只读 CSR 处理
- 对上述只读计数 CSR 发起写语义的 CSR 指令时，触发 `Illegal Instruction`
- 对 `mcountinhibit` 仅实现本文档定义的有效位；未实现位按读 `0`、写忽略处理
- 除本节列出的 CSR 外，其余计数类 CSR 在 Phase 9 中仍视为未实现，访问触发 `Illegal Instruction`

补充约定：

- `CSRRS/CSRRC` 在 `rs1 = x0` 时对只读计数 CSR 允许作为纯读取使用
- `CSRRSI/CSRRCI` 在 `uimm = 0` 时对只读计数 CSR 允许作为纯读取使用
- 任意会导致实际写入只读计数 CSR 的 CSR 指令都应触发 `Illegal Instruction`

## 3. `mcountinhibit` 位定义

`mcountinhibit` 作为 `Zicntr` 的配套最小控制面，Phase 9 第一版只实现如下位定义：

| bit | 字段 | 访问属性 | 语义 |
| --- | --- | --- | --- |
| 0 | `CY` | RW/WARL | 控制 `cycle/cycleh` 是否继续递增 |
| 1 | `TM` | 未实现 | 读 `0`、写忽略 |
| 2 | `IR` | RW/WARL | 控制 `instret/instreth` 是否继续递增 |
| 31:3 | 保留/未实现 | 未实现 | 读 `0`、写忽略 |

具体规则：

- `mcountinhibit.CY = 1` 时，`cycle` 停止递增
- `mcountinhibit.IR = 1` 时，`instret` 停止递增
- `time` 不受 `mcountinhibit` 影响
- 复位后 `mcountinhibit = 0`

## 4. 计数更新时机

### 4.1 复位值

Phase 9 建议复位约定如下：

- `cycle/cycleh = 0`
- `time/timeh` 的可见值由外部 `time_i` 决定；若 testbench 或平台模型在复位期驱动为 `0`，则软件可见值为 `0`
- `instret/instreth = 0`
- `mcountinhibit = 0`

### 4.2 `cycle` 更新规则

`cycle` 的更新规则定义如下：

- 在复位释放后，只要时钟前进且 `mcountinhibit.CY = 0`，`cycle` 每个时钟递增 `1`
- `cycle` 统计的是核心可见执行周期，而不是已提交指令数
- 因此在以下场景中，`cycle` 仍然递增：
  - IMEM wait stall
  - DMEM wait stall
  - AXI wait stall
  - trap 进入与 trap handler 执行期间
  - `MRET` 返回路径期间
- `cycle` 与是否有指令提交无关

为避免实现歧义，项目建议约定：

- 对 `mcountinhibit` 的写入在对应 CSR 指令提交后生效
- 因此，设置 `CY=1` 的那条 CSR 指令本身不因本次写入而回溯性取消当前周期计数

### 4.3 `instret` 更新规则

`instret` 的更新规则定义如下：

- 当且仅当一条指令发生“成功的架构提交”且 `mcountinhibit.IR = 0` 时，`instret` 递增 `1`
- 每条成功提交的指令最多使 `instret` 递增一次
- `instret` 递增与 `commit_valid` 的架构含义保持一致

应计入 `instret` 的指令包括：

- 普通整数 ALU 指令
- `JAL/JALR`
- taken 与 not-taken 的 branch
- 成功完成并提交的 load/store
- 成功提交的 CSR 指令
- 按合法 no-op 提交的 `FENCE`
- 按合法 no-op 提交的 `WFI`
- 成功提交的 `MRET`

不应计入 `instret` 的情况包括：

- 触发同步异常的 faulting instruction
  - Illegal Instruction
  - `ECALL`
  - `EBREAK`
  - instruction-address-misaligned
  - load/store misaligned
  - instruction/data access fault
- 尚未完成的 load/store 等待周期
- 仅因 pending interrupt 而进入 trap 的“中断入口动作”本身

interrupt 边界规则：

- 若某条普通指令先成功提交、随后在指令边界响应 interrupt，则该指令正常计入 `instret`
- 若当前无未完成架构指令、仅在等待下一条 IMEM 响应时直接响应 interrupt，则不额外增加 `instret`

与 `mcountinhibit.IR` 的关系：

- 设置 `IR=1` 的 CSR 指令在其自身成功提交后，才对后续指令的 `instret` 抑制生效
- 因此，写 `mcountinhibit.IR` 的那条成功提交的 CSR 指令本身仍按正常提交规则计入 `instret`

### 4.4 `time` 输入与生效规则

`time` 的规则如下：

- `time/timeh` 第一版默认由 testbench / 简单平台定时源模型驱动
- 核心内部不实现一个自增式“真实定时器”
- `time` 作为平台提供的单调时间源，对软件表现为只读 64 位时间值
- `time` 与 `cycle` 不要求同频，也不要求等价
- Phase 9 中不要求 `time` 与任何 wall-clock 单位绑定，只要求单调、可重复、便于验证
- 后续若引入更完整的平台模型，可再替换为独立 RTC / `mtime` 类来源

RTL 实现建议：

- 在时钟边界同步采样外部 `time_i`
- CSR 读取 `time/timeh` 时，返回当前采样后的 64 位时间值对应的低半/高半
- 不为 `time` 额外增加 ready/valid 握手机制；Phase 9 先按稳定平台输入处理

## 5. RV32 下 64 位计数器读取语义

在 RV32 下，`cycle/time/instret` 按 64 位语义实现，但软件通过低半 CSR 与高半 CSR 分别读取。

拼接规则：

- 完整 64 位值 = `{high_32, low_32}`
- 其中：
  - `cycle64 = {cycleh, cycle}`
  - `time64 = {timeh, time}`
  - `instret64 = {instreth, instret}`

一致性说明：

- 单次 32 位 CSR 读取是原子的
- 两次独立读取高半与低半之间，不保证天然跨 64 位原子一致
- 因此软件或 directed tests 不应假定“随便读两次高低半”必然得到一致的 64 位快照

建议的软件/测试读取策略：

1. 先读一次高半
2. 再读低半
3. 再读一次高半
4. 若前后两次高半不同，则重试

测试建议：

- 对 `cycle` 与 `instret`，可在受控场景下使用 `mcountinhibit` 稳定计数后读取
- 对 `time`，可由 testbench 在读取窗口内暂时保持 `time_i` 不变，或使用上述高-低-高重试策略验证一致性

## 6. 顶层接口草案

### 6.1 推荐接口形态

为保持实现简单、边界清晰，Phase 9 建议在 `core_top` 上直接增加：

```text
input [63:0] time_i
```

推荐理由：

- 直接体现“`time` 来自平台，而非 core 内部生成”
- 避免在 Phase 9 引入额外总线协议或复杂握手
- 便于 testbench 与简化平台模型直接驱动
- 便于后续 wrapper 将更完整平台模型的时间源接入核心

### 6.2 备选接口形态

若顶层不希望直接暴露单个 64 位输入，也可采用 wrapper 组织方式，例如：

- wrapper 暴露 `time_i[63:0]`
- wrapper 内部再传给 `core_top` 或 `csr_trap`

但 Phase 9 不推荐以下做法：

- 在 core 内部自行累加生成 `time`
- 把 `time` 做成与 IMEM/DMEM 类似的请求-响应端口

### 6.3 与 testbench / 平台模型的配合

testbench / 简单平台模型建议按以下方式配合：

- 维护一个 64 位单调计数变量作为 `time_i`
- 每个仿真周期可按脚本化规则更新 `time_i`
- 可选择让 `time_i` 每周期加一，也可按更慢速率递增
- 必须保证同一测试输入下的 `time_i` 演化可重复

## 7. 与现有验证接口的分层

Phase 9 必须继续保持如下分层关系：

- `commit_* / trap_*`
  - 当前功能验证与提交级观测主接口
  - 当前 DiffTest 的主对比边界
- `cycle/time/instret`
  - 后续性能计数与 benchmark 计量接口
  - 也可作为 trace-like 辅助观测

约束：

- `commit_* / trap_*` 与 `Zicntr` 二者互补，不互相替代
- `Zicntr` 不应改变现有提交级功能验证接口的主地位
- directed tests 与 DiffTest 仍应优先基于提交级架构行为判定正确性

## 8. Phase 9 建议验证关注点

建议后续 directed tests 至少覆盖：

- 7 个 CSR 的地址与访问属性
- 对只读计数 CSR 的非法写访问
- `mcountinhibit.CY/IR` 的位级行为
- `cycle` 在 stall 周期内是否继续递增
- `instret` 是否只在成功提交时递增
- faulting instruction 不计入 `instret`
- interrupt 边界不额外制造错误的 `instret`
- `MRET` 正常提交时是否计入 `instret`
- `time_i` 驱动下的 `time/timeh` 可见值是否正确
- 64 位高低半读取一致性策略

## 9. 进入 RTL 实现前的收敛结论

基于当前项目决定，Phase 9 已收敛为以下默认方案：

- 实现 `cycle/time/instret` 及其高半 CSR
- 实现 `mcountinhibit(0x320)`，仅支持 `CY + IR`
- `time` 来自 testbench / 简单平台定时源模型，而非 core 内部自增
- `time` 不受 inhibit 控制
- 推荐通过 `core_top.time_i[63:0]` 将平台时间源送入核心

在此基础上，下一轮可以直接开始：

- Phase 9 RTL 设计
- 对应 directed tests 编写
- `tb_main.cpp` / wrapper 的 `time_i` 驱动接入
