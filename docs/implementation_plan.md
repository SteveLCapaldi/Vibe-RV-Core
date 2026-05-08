# RV32 单周期处理器核实施计划

## 1. 文档目的

本文档基于 `docs/rtl_spec.md` 制定实施准备阶段的开发计划，用于指导后续 RTL 分阶段实现。

当前基线采用以下项目决定：

- 第一版最小中断集合：`MEI + MTI`
- `MSI` 保留编码，但实现可 tie-off
- AXI 采用 single-beat `AXI4` 子集
- 核心内部保持单周期模型，外部等待统一通过 stall 处理

本文档不包含 RTL 代码，仅定义实施顺序、模块边界与阶段验收动作。

### 1.1 当前基线与后续阶段边界

当前文档基线将“第一版 must 范围”收敛到 Phase 8：

- Phase 0 到 Phase 8 对应当前第一版实现与验证闭环
- Phase 9 到 Phase 12 明确属于 AXI 之后的后续增强阶段
- `Zicntr`、`riscv-tests`、`riscv-arch-test`、CoreMark 均不是当前第一版的前置实现条件

本计划中的后续阶段用于提前固定演进顺序，避免后续实现阶段与验证阶段脱节；它们不改变当前第一版的收敛边界。

## 2. 推荐目录结构

建议在仓库中逐步形成如下目录结构：

```text
AGENTS.md

docs/
  AGENTS.md
  rv32_single_cycle_core_spec_v0_1.md
  rtl_spec.md
  open_questions.md
  implementation_plan.md
  verification_spec.md
  zicntr_phase9_spec.md
  implementation_notes.md

rtl/
  core_top.v
  ifu.v
  idu.v
  exu.v
  lsu.v
  wbu.v
  regfile.v
  csr_trap.v
  axi_adapter.v
  include/
    core_defines.vh
    csr_defines.vh
    trap_defines.vh
    axi_defines.vh

sim/
  tb_main.cpp
  mem_model.h
  mem_model.cpp
  difftest_ref.h
  difftest_ref.cpp
  trace_helpers.h
```

说明：

- `core_top.v` 始终只暴露本地 IMEM / DMEM 接口
- `axi_adapter.v` 作为外部桥接层，不把 AXI 协议细节扩散到 `ifu/lsu`
- `csr_trap.v` 对外保持集中边界，内部如有必要可再拆分为 `csr_file` 与 `trap_ctrl`

## 3. 模块职责与依赖关系

### 3.1 核心模块职责

- `regfile`
  - 提供 32 x 32b 通用寄存器
  - 两读一写
  - 保证 `x0 = 0`
- `ifu`
  - 维护当前 PC
  - 发起取指请求
  - 支持 jump/branch/trap/mret 重定向
  - 处理 IMEM wait stall
- `idu`
  - 解析指令字段
  - 生成立即数与控制信号
  - 识别 CSR/system/trap 类指令
  - 识别非法指令
- `exu`
  - 完成 ALU 运算
  - 完成比较与 branch 判定
  - 计算 jump/branch target
  - 生成 LSU 有效地址基础输入
- `lsu`
  - 进行地址对齐检查
  - 生成本地 DMEM 请求
  - 处理 byte mask
  - 处理 load 扩展
  - 产生访存异常 / fault 信息
- `wbu`
  - 选择写回数据
  - 产生 GPR 写回控制
  - 输出提交相关验证辅助信息
- `csr_trap`
  - 维护 CSR
  - 处理 CSR 指令读写
  - 统一仲裁异常 / 中断
  - 处理 `mstatus/mepc/mcause/mtval`
  - 处理 `MRET`
- `core_top`
  - 例化并连接核心模块
  - 输出本地 IMEM / DMEM 接口
  - 暴露中断输入与验证辅助信号
- `axi_adapter`
  - 将本地访存请求转换为 single-beat `AXI4` 子集事务
  - 向核心返回 `ready/rdata/err`

### 3.2 依赖关系

建议按以下依赖理解模块关系：

- `regfile` 被 `idu/wbu/core_top` 依赖
- `ifu` 依赖 `csr_trap` / `wbu` 输出的 PC 重定向结果
- `idu` 依赖 `ifu` 提供的 `pc/instr`
- `exu` 依赖 `idu + regfile`
- `lsu` 依赖 `idu + exu + regfile`
- `wbu` 依赖 `exu + lsu + csr_trap + ifu`
- `csr_trap` 依赖 `idu/exu/lsu/ifu` 上报的 trap 信息与 CSR 操作信息
- `core_top` 依赖所有核心子模块
- `axi_adapter` 仅依赖 `core_top` 的本地接口，不反向参与核心控制

### 3.3 推荐实施顺序上的依赖约束

- 在 `ifu/idu/exu/wbu/regfile` 打通前，不建议进入 CSR / trap 实现
- 在本地 IMEM / DMEM 接口跑通前，不建议进入 AXI 适配
- 在 `csr_trap` 路径跑通前，不建议接入 DiffTest 的 trap 对比

## 4. 分阶段实现顺序

### 4.1 Phase 0：公共约定与骨架准备

目标：

- 建立目录结构
- 固定头文件与常量定义位置
- 固定 `core_top` 本地接口形态
- 固定验证辅助信号命名

产出建议：

- `rtl/include/*.vh`
- `rtl/core_top.v` 骨架
- `sim/tb_main.cpp` 骨架
- `sim/mem_model.*` 骨架

完成后验证动作：

- 检查文档与目录一致
- 检查模块命名、参数命名、CSR/Trap 定义位置已经固定

### 4.2 Phase 1：最小算术执行路径

目标：

- 实现 `regfile`
- 实现 `idu`
- 实现 `exu`
- 实现 `wbu`
- 先不加入完整 LSU / CSR / trap

支持范围：

- `LUI/AUIPC`
- `ADDI` 与寄存器 ALU 类
- 比较类基础能力

完成后验证动作：

- directed tests：寄存器读写、`x0` 恒零、立即数解码、ALU 运算
- Verilator 跑最小裸组合/时序测试

### 4.3 Phase 2：PC 与控制流

目标：

- 实现 `ifu`
- 打通顺序 `PC + 4`
- 打通 `JAL/JALR/Branch`
- 打通 instruction address misaligned 检测

完成后验证动作：

- directed tests：顺序执行、branch taken/not-taken、`JAL/JALR`
- 检查 PC 重定向优先级
- 检查 misaligned target 异常行为

### 4.4 Phase 3：本地访存路径

目标：

- 实现 `lsu`
- 打通本地 DMEM 接口
- 支持 `LB/LBU/LH/LHU/LW/SB/SH/SW`
- 实现 misaligned access 策略
- 实现 `rd = x0` load 规则
- 实现 access fault 输入通路

完成后验证动作：

- directed tests：字节 / 半字 / 字读写、符号扩展、零扩展
- misaligned load/store 异常测试
- `rd = x0` load 仍访存且仍做异常检测测试
- DMEM wait stall 测试

### 4.5 Phase 4：CSR 指令与最小 CSR 集

目标：

- 实现 `csr_trap` 中的 CSR 存储部分
- 支持 `mstatus/misa/mie/mip/mtvec/mepc/mcause/mtval/mscratch`
- 支持全部 `Zicsr` 指令
- 实现 `misa` 只读常量规则
- 实现 `mip` 已实现位只读反映规则

完成后验证动作：

- directed tests：6 条 CSR 指令全覆盖
- 未实现 CSR 访问非法测试
- `misa` 读常量 / 写非法测试
- `mie/mip/mstatus` 位级读写测试

### 4.6 Phase 5：异常与 `MRET`

目标：

- 打通同步异常处理
- 实现 `mcause/mepc/mtval/mstatus` trap 更新
- 实现 direct `mtvec`
- 实现 `MRET`

完成后验证动作：

- directed tests：illegal instruction、`ECALL`、`EBREAK`
- instruction/load/store access fault 测试
- `MRET` 返回路径测试
- trap 后正常指令副作用被抑制测试

### 4.7 Phase 6：中断

目标：

- 接入 `MEI + MTI`
- `MSI` 保留编码但实现可 tie-off
- 实现 `MEI > MSI > MTI` 固定优先级
- 实现“指令边界采样”
- 实现“等待中的 load/store 不可被中断抢占”
- 实现“仅取指等待可直接进 trap”

完成后验证动作：

- directed tests：`mie` / `mstatus.MIE` 屏蔽行为
- `MEI/MTI` 响应测试
- 多中断同时 pending 优先级测试
- load/store wait 时中断延迟测试
- IMEM wait 时中断直接响应测试

### 4.8 Phase 7：DiffTest 接入

目标：

- 在 `core_top` 暴露提交辅助信号
- 接入参考模型
- 实现按提交点对比

完成后验证动作：

- 对齐 `pc`
- 对齐 32 个 GPR
- 对齐关键 CSR
- 对齐 trap 进入 / 返回行为
- 对齐内存写行为

### 4.9 Phase 8：AXI 适配

目标：

- 实现 `axi_adapter`
- 保持核心本体接口不变
- 采用 single-beat `AXI4` 子集
- 验证 AXI-on / AXI-off 行为一致，仅延迟不同

完成后验证动作：

- AXI handshake directed tests
- IMEM/DMEM 访问经 AXI 的功能正确性
- AXI wait stall 测试
- AXI 开关两种模式跑同一程序并比较架构结果

### 4.10 Phase 9：`Zicntr` 与基础性能计数

实施细化规格建议固定为：

- `docs/zicntr_phase9_spec.md`

目标：

- 引入 `Zicntr`
- 支持：
  - `cycle/cycleh`
  - `time/timeh`
  - `instret/instreth`
- 在 RV32 下提供 64 位计数语义
- `time/timeh` 默认由 testbench / 简单平台定时源模型驱动
- `time` 作为平台提供的单调时间源
- `time` 与 `cycle` 不要求同频，也不要求等价
- 保证 `instret` 仅在指令真正提交时递增
- 同时实现最小 `mcountinhibit` 控制面：
  - `CY`
  - `IR`
  - `CY` 控制 `cycle`
  - `IR` 控制 `instret`
  - `time` 不受 inhibit 影响

完成后验证动作：

- directed tests：`cycle/time/instret` 基本读数测试
- `time` 由 testbench / 平台模型驱动的单调性测试
- RV32 高低半读取一致性测试
- `instret` 只对已提交指令计数测试
- trap / `MRET` / interrupt 边界计数测试
- `mcountinhibit` 的 `CY/IR` inhibit 行为测试
- 顶层 `time_i[63:0]` 或等效 wrapper 接口的接入验证

### 4.11 Phase 10：`riscv-tests` 集成

目标：

- 建立 `riscv-tests` 运行入口
- 提供启动代码、链接脚本、pass/fail 约定和测试装载流程
- 跑通与当前实现范围匹配的最小 ISA 测试集合
- 形成可重复执行的 ISA regression 流程

完成后验证动作：

- 跑通最小 `rv32ui` / 对应子集 smoke tests
- 记录通过 / 失败用例
- 在 AXI-off 与 AXI-on 两种模式下重复验证
- 确认失败时能导出足够的提交级 trace / trap 信息辅助定位

### 4.12 Phase 11：`riscv-arch-test` / ACT4

目标：

- 建立 `riscv-arch-test` 运行入口
- 提供 DUT 配置、链接脚本、必要宏定义、signature 导出路径
- 运行与当前 ISA/特权配置匹配的 ACT 测试集
- 将其作为更正式的架构符合性检查阶段

完成后验证动作：

- 跑通当前配置支持范围内的 arch-test 子集
- 导出 signature 并与预期结果比对
- 对失败用例保留最小可复现脚本与 trace 辅助信息

### 4.13 Phase 12：CoreMark 移植与性能评估

目标：

- 建立 bare-metal CoreMark 运行环境
- 提供：
  - 启动代码
  - 链接脚本
  - benchmark 入口
  - 必要的 `portme` 适配
- 在 AXI-off 与 AXI-on 模式下运行 CoreMark
- 输出基础性能报告

完成后验证动作：

- 跑通 CoreMark validation 配置
- 跑通 CoreMark performance 配置
- 输出：
  - 总周期
  - 总指令数
  - CPI
  - CoreMark/MHz
  - AXI-off / AXI-on 对比
- 若已实现 `Zicntr`，优先使用 `cycle/instret` 作为计量依据

## 5. 每阶段完成标准

每个阶段完成前，至少满足：

- 对应 RTL / sim / docs 更新完成
- 有最小 directed tests
- 若已具备条件，则完成至少一轮 Verilator 仿真
- 已记录本阶段已知限制
- 不引入超规格功能

## 6. 最小 bring-up 路径

推荐最小 bring-up 路径如下：

1. `regfile + idu + exu + wbu`
2. 加入 `ifu`，跑通顺序执行与 branch/jump
3. 加入 `lsu`，跑通本地 IMEM/DMEM 与 load/store
4. 跑一批最小裸机程序，不含 trap
5. 加入 `csr_trap` 的 CSR 基础路径
6. 加入异常处理
7. 加入 `MRET`
8. 加入 `MEI + MTI`
9. 接入 DiffTest
10. 最后接入 `axi_adapter`
11. 加入 `Zicntr`
12. 接入 `riscv-tests`
13. 接入 `riscv-arch-test`
14. 移植并运行 CoreMark
15. 输出性能报告与 AXI-on / AXI-off 对比

这样可以保证：

- 先完成功能实现
- 再进行 ISA 回归和架构符合性验证
- 最后再进行 benchmark 与性能评估

## 7. 阶段与验证动作映射

| 阶段 | 核心目标 | 最小验证动作 |
| --- | --- | --- |
| Phase 0 | 目录与骨架 | 文档/接口自检 |
| Phase 1 | ALU 与寄存器 | ALU/解码 directed tests |
| Phase 2 | PC 与控制流 | branch/jump/misaligned tests |
| Phase 3 | LSU 与本地访存 | load/store/misaligned/wait tests |
| Phase 4 | CSR | CSR 指令与位级测试 |
| Phase 5 | exception + `MRET` | trap/mret directed tests |
| Phase 6 | interrupt | irq mask/priority/sampling tests |
| Phase 7 | DiffTest | 提交点对比 |
| Phase 8 | AXI | AXI on/off 对比验证 |
| Phase 9 | `Zicntr` | counter/inhibit directed tests |
| Phase 10 | `riscv-tests` | ISA smoke / regression |
| Phase 11 | `riscv-arch-test` | arch-test / signature 比对 |
| Phase 12 | CoreMark | benchmark / 性能报告 |

补充说明：

- Phase 0 到 Phase 8 组成当前第一版的实施主路径
- Phase 9 到 Phase 12 组成当前已决定但尚未实施的后续增强路径
- 后续阶段默认顺序保持为：`Zicntr -> riscv-tests -> riscv-arch-test -> CoreMark`
## 8. 实施注意事项

- 以 `docs/rtl_spec.md` 为唯一实施主规格
- 若实现时发现新歧义，先更新文档，再写 RTL
- 避免把 trap 逻辑分散到多个模块中
- 避免为了接 AXI 改变核心单周期本质
- 在 AXI 阶段之前，核心必须已经能通过本地接口稳定运行
