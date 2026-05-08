# RV32 RTL 规格整理结果

本文档记录当前基线下已经收敛的项目决定，以及仍需项目 owner 拍板的问题。

## 1. 已决定事项

- 特权级固定为 `M-mode only`，不引入 `S/U-mode`。
- `mstatus.MPP` 对软件可见值固定为 `2'b11`；软件对 `MPP` 的写入被忽略。
- 第一版不承诺支持并验证嵌套中断。
  - 若软件在 ISR 中重新打开 `MIE`，可能覆盖单套 trap 上下文，旧上下文保存由软件负责。
- 中断只在指令边界采样。
  - 等待中的 load/store 不被中断抢占。
  - 当前无未完成架构指令、仅等待下一条 IMEM 取指响应时，允许直接转入 trap。
- `WFI` 第一版作为合法指令处理，架构行为先按 NOP。
  - 后续版本可扩展为真正的等待 / idle 行为，但需保持 ISA 可见兼容。
- `misa` 第一版实现为只读常量。
  - 最简实现允许返回 `0`。
  - 对 `misa` 的写入不支持，写 `misa` 的 CSR 指令触发 `Illegal Instruction`。
- `mip` 的已实现 standard machine pending 位按只读状态反映外部 / 平台输入。
  - 软件 CSR 写操作不能改变这些已实现 pending 位。
  - 未实现位读 `0`、写忽略。
- access fault 已纳入当前实施级规格。
  - 本地 IMEM / DMEM 接口包含 `err` 响应信号。
  - IFU / LSU 基于该错误信号产生 instruction/data access fault。
- AXI 采用“核心本地接口 + 外部 adapter/wrapper”的组织方式。
  - `core_top` 保持本地 IMEM / DMEM 接口。
  - AXI 协议细节不直接渗入核心主体模块。
- 顶层接口形态已按“稳定 core-local 接口 + 外层桥接”收敛，不再作为待确认项。
- CSR 与 trap 的模块边界已按“外部集中、内部可细分”收敛。
  - 对外建议采用集中控制块，如 `csr_trap`。
  - 内部可拆成 `csr_file` 与 `trap_ctrl`。
- 统一使用项目当前选定的复位风格：异步低有效 `rst_n`。
  - 这是本项目第一版 implementation choice，不是 RISC-V 架构强制要求。
- 除 `x0` 外其余 GPR 复位后清零。
  - 这是本项目第一版的实现 / 验证约定，用于提高仿真与 DiffTest 的确定性。
- 第一版最小中断集合默认采用 `MEI + MTI`，`MSI` 保留编码但实现可 tie-off。
- AXI 默认采用 single-beat `AXI4` 子集。
- access fault、本地接口响应语义、AXI 解耦形态、中断采样点等内容，均已在 `docs/rtl_spec.md` 中明确，可直接用于后续 RTL 设计。
- 当前源规格文件统一使用 `docs/rv32_single_cycle_core_spec_v0_1.md` 这一实际仓库路径。
- 后续迭代已决定引入 `Zicntr`，用于性能计数、benchmark 计量与功能验证辅助观测。
  - 计划支持的最小集合为：
    - `cycle/cycleh`
    - `time/timeh`
    - `instret/instreth`
  - `time/timeh` 第一版默认由 testbench / 简单平台定时源模型驱动
  - `time` 作为平台提供的单调时间源，与 `cycle` 不要求同频，也不要求等价
  - 后续如需更完整的平台模型，可再替换为独立 RTC / `mtime` 类来源
  - `mcountinhibit` 作为 `Zicntr` 的配套最小控制面，在第一版中一并实现
    - 只支持 `CY` 与 `IR`
    - `CY` 控制 `cycle`
    - `IR` 控制 `instret`
    - `time` 不受 inhibit 影响
- 后续阶段顺序已收敛为：
  - Phase 9：`Zicntr`
  - Phase 10：`riscv-tests`
  - Phase 11：`riscv-arch-test`
  - Phase 12：CoreMark / 性能评估
- `commit_* / trap_*` 与 `Zicntr` 的分层已明确：
  - `commit_* / trap_*` 用于功能验证、提交级观测与 DiffTest
  - `Zicntr` 用于性能计数、trace-like 观测与 benchmark 计量
  - `riscv-tests` 用于 ISA regression
  - `riscv-arch-test` 用于架构符合性检查
  - CoreMark 用于性能评估
- Phase 9 的实施细化规格已单独整理到 `docs/zicntr_phase9_spec.md`
  - 后续 RTL 与 directed tests 可直接据此展开

## 2. 仍待确认事项

- 当前基线下无额外必须拍板的 open question。
- 若后续进入更完整平台建模阶段，可再评估：
  - `time/timeh` 是否需要从 testbench / 简单平台模型升级为独立 RTC / `mtime` 类来源
  - `mcountinhibit` 是否需要超出 `CY + IR` 的更完整支持

## 3. 建议默认方案

- 第一版最小中断集合：`MEI + MTI`，`MSI` 保留编码但实现可 tie-off
- AXI 具体变体：single-beat `AXI4` 子集
- 后续阶段顺序：`Zicntr -> riscv-tests -> riscv-arch-test -> CoreMark`
- `Zicntr` 默认建议方案：
  - 支持 `cycle/time/instret` 及其 RV32 高半寄存器
  - `time` 默认由 testbench / 简单平台定时源模型驱动
  - `mcountinhibit` 默认最小支持 `CY` 与 `IR`

基于上述默认方案，当前 `docs/rtl_spec.md` 已足以继续展开实施准备与后续 RTL 设计。
