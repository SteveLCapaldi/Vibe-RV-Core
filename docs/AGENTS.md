# AGENTS.md

## 项目定位
本仓库实现一个简化的 32 位 RISC-V 处理器核，目标是：
- 单周期核心执行模型
- Machine Mode only
- 支持异常与中断
- 使用 Verilator 进行仿真
- 使用 C++ 模拟外部 IMEM / DMEM
- 使用 DiffTest 思想验证架构行为

本仓库的“源规格”文件为：
- `docs/rv32_single_cycle_core_spec_v0_1.md`

在开始 RTL 实现之前，必须先阅读源规格并整理出更可实施的规格文档。

---

## 工作流程要求
### 总原则
- 先规格，后实现。
- 先澄清边界，后写代码。
- 先最小可运行版本，后做增强特性。
- 不要在需求有明显歧义时直接猜测实现；应先记录问题并收敛规格。

### 必须遵守的阶段顺序
1. 阅读 `docs/rv32_single_cycle_core_spec_v0_1.md`
2. 产出 `docs/rtl_spec.md`
3. 产出 `docs/open_questions.md`
4. 在规格足够清晰后，产出 `docs/implementation_plan.md`
5. 按模块逐步实现 RTL、仿真环境与测试
6. 每完成一个阶段，都要进行最小验证并记录结果

### 禁止事项
- 在 `docs/rtl_spec.md` 尚未完成前，不要直接开始大规模 RTL 实现
- 不要未经说明地扩展 ISA 范围
- 不要擅自引入流水线、Cache、MMU、S/U Mode 等超出规格的复杂特性
- 不要把多个大模块耦合成一个难以维护的单体文件
- 不要跳过测试直接宣称完成

---

## 架构约束
### ISA 与特权级
- 基线按 `RV32I + CSR/Trap 所需最小支持` 理解
- Machine Mode only
- 支持异常与中断
- 支持 `MRET`
- 第一版将 `WFI` 作为合法指令处理，行为可先按 NOP
- 第一阶段不实现 `M / A / C / F / D`
- 第一阶段不实现 S-mode / U-mode
- 第一阶段不实现 MMU / PMP / Debug Mode / Cache / Branch Predictor

### 单周期约束
- 核心内部采用单周期执行模型
- 如果启用 AXI，则通过适配层或清晰定义的 stall 机制处理等待
- 不要因为接入 AXI 就把核心偷偷改成多级流水
- 所有与“单周期”假设冲突的点，必须在 `rtl_spec.md` 中明确说明

### 中断与异常
- 必须明确定义 trap / interrupt 的进入条件、优先级、保存现场规则、返回规则
- 必须写清楚 `mepc`、`mcause`、`mtval`、`mstatus` 的行为
- 如果暂不支持硬件自动嵌套中断，必须明确写出
- 如果支持受控嵌套，必须写清楚规则和前提

### 存储器与接口
- 明确 IMEM / DMEM 的接口语义
- 默认 little-endian
- 明确地址对齐要求
- 明确 misaligned access 的处理策略
- AXI 接口是否启用由宏定义 / ifdef 控制
- 如果启用 AXI，需保证关闭 AXI 时仍能以简洁本地接口运行

---

## 代码风格要求
### Verilog / SystemVerilog 风格
- 使用模块化设计
- 支持参数化例化，但不要过度参数化
- 简单组合逻辑优先使用 `assign`
- 较复杂组合逻辑可以使用 `always @(*)`
- 时序逻辑使用 `always @(posedge clk)` 或项目统一约定的复位形式
- 所有需要 `begin / end` 的地方必须显式写出
- 所有 `if` / `else` / `case` 分支体都必须使用 `begin / end`
- 避免锁存器推断
- 避免隐式网线
- 命名要统一、可读、可搜索

### 注释要求
- 对模块功能写清楚输入、输出、时序行为
- 对 CSR 行为写清楚副作用
- 对 trap / interrupt / 返回路径写清楚状态变化
- 对 AXI 或本地 memory 接口写清楚握手语义
- 对参数含义写清楚默认值与影响范围
- 对任何“为了简化实现而做的约定”写清楚原因

---

## 推荐模块划分
建议至少包含以下模块，允许在不破坏清晰性的前提下细分：

- `ifu`：取指
- `idu`：译码
- `exu`：执行 / ALU / 分支比较
- `lsu`：Load / Store
- `wbu`：写回与 next-PC 选择
- `regfile`：通用寄存器堆
- `csr_trap`：CSR、异常、中断、mret 等控制
- `mem_if`：本地 memory 接口层
- `axi_adapter`：AXI 适配层（仅在启用 AXI 时）

说明：
- `csr_trap` 尽量单独成模块，不要把 trap 逻辑分散到多个模块中
- `axi_adapter` 尽量与核心主体解耦

---

## 文档产出要求
在实现过程中，应维护以下文档：

- `docs/rv32_single_cycle_core_spec_v0_1.md`：源规格，原则上不直接覆盖原始意图
- `docs/rtl_spec.md`：实施级规格
- `docs/open_questions.md`：未决问题、歧义、权衡记录
- `docs/implementation_plan.md`：实现计划与阶段拆分
- `docs/verification_spec.md`：验证策略、DiffTest 对比点、测试范围
- `docs/implementation_notes.md`：每阶段已实现内容与剩余问题

---

## 验证要求
### 基本要求
- 每实现一个模块，都要补最小可运行测试
- 每完成一个阶段，都要执行至少一轮 Verilator 仿真
- 该测试由你把测试代码写好，并给出完整的执行建议，由我自己去虚拟机环境跑，跑完把结果返回给你，再进行下一个模块的测试
- 不要在没有验证的情况下宣称“完成”

### DiffTest 思路
需要尽量对齐架构状态，至少关注：
- `pc`
- 通用寄存器
- 关键 CSR
- trap 进入与返回行为
- Load / Store 行为

### 测试优先级
按以下顺序推进：
1. ALU / Decoder 基础指令
2. PC / 跳转 / 分支
3. Load / Store
4. CSR 读写
5. 异常
6. 中断
7. AXI 打开后的访问行为

---

## 实现策略建议
### 第一阶段目标
先做最小可运行版本：
- 能执行基础整数指令
- 能正确更新 PC
- 能完成基础 Load / Store
- 能运行简单裸机程序
- 能通过最小 directed tests

### 第二阶段目标
补齐：
- CSR
- trap / exception
- `mret`
- 中断响应

### 第三阶段目标
增强：
- AXI 适配
- 将 `WFI` 从合法 NOP 扩展为真正的等待 / idle 语义
- 可选嵌套中断 / 更复杂的中断优先级策略
- 更完整的验证与回归

### 第四阶段目标
增强：
- 引入 `Zicntr`，支持基础性能计数（`cycle/time/instret`）
- 接入 `riscv-tests`，形成 ISA regression
- 接入 `riscv-arch-test`，形成更正式的架构符合性检查
- 移植并运行 CoreMark，输出基础性能报告

---

## 遇到歧义时的处理规则
如果发现需求不明确：
1. 不要静默猜测
2. 先在 `docs/open_questions.md` 中记录问题
3. 给出推荐方案与理由
4. 在 `docs/rtl_spec.md` 中仅写入“当前采用的临时假设”，并明确标注为 assumption

---

## 交付完成标准
只有同时满足以下条件，某个阶段才可视为完成：
- 对应文档已更新
- 代码可构建
- 最小测试通过
- 已记录已知限制
- 已说明后续工作项

如果无法完全完成，应明确说明：
- 已完成部分
- 未完成部分
- 风险点
- 下一步建议
