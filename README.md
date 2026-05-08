# Why VIBE
这个repo的代码是本人无聊的时候拿Codex用不完的token跑的项目，用来测试Codex的RTL水平以及他是否能访问WSL。
This repo is created by Codex fully to test its availability in RTL coding and Windows WSL accessing.
Refer to other RV open source repos for project study cases.
> 第一版是用CC接Deepseek帮我PUSH上来的，Contributor竟然挂了个CC（绷）
# Vibe RV Core

A clean, modular, verification-ready **32-bit RISC-V single-cycle processor core** designed for education, experimentation, and small prototype scenarios.

## Overview

Vibe RV Core is a **Machine-Mode-only** RISC-V processor implementing the **RV32I** base integer instruction set plus the **Zicsr** CSR extension and **Zicntr** performance counters. It uses a single-cycle microarchitecture with stall support for memory/bus wait states, making it simple to understand yet capable of running bare-metal workloads.

> **Current status (May 2026):** Phases 0–11 (RV32I, Zicsr, Zicntr, exceptions, interrupts, AXI4, DiffTest, riscv-tests, riscv-arch-test) are implemented and verified. **Phase 12 (CoreMark) is integrated but has known bugs preventing successful execution** — see [Known Bugs](#known-bugs-coremark) below for details and fix plans.

**Key design principles:**
- Modular RTL with clear module boundaries
- Single-cycle execution model (stall on external waits)
- Harvard-style IMEM/DMEM with optional AXI4 adapter
- Verilator-based simulation with C++ memory models
- DiffTest-style architectural verification against a C++ golden reference

## Features

### ISA & Privilege
- **RV32I** — full base integer instruction set (47 instructions)
- **Zicsr** — CSR access instructions (CSRRW, CSRRS, CSRRC, CSRRWI, CSRRSI, CSRRCI)
- **Zicntr** — performance counters (`cycle`, `time`, `instret` with 64-bit semantics)
- **Machine Mode only** (no User/Supervisor mode)
- `MRET` trap return, `WFI` (NOP), `FENCE` (NOP)

### Microarchitecture
- Single-cycle core datapath (IF → ID → EX → MEM → WB)
- Stall mechanism for IMEM wait, DMEM wait, and AXI handshake
- PC redirection priority: Reset > Trap/Interrupt > MRET > Jump/Branch > PC+4
- `x0` hardwired to zero

### Exception & Interrupt
- **Synchronous exceptions:** Illegal instruction, ECALL, EBREAK, address misaligned, access fault
- **Interrupts:** MEI (Machine External), MTI (Machine Timer), MSI (Machine Software, optional)
- Fixed priority: MEI > MSI > MTI
- Precise exception/interrupt semantics at instruction boundaries
- Trap entry/return via `mtvec`/`mepc` with full CSR state save/restore

### Memory & Bus
- Harvard architecture (separate IMEM/DMEM interfaces)
- Simple local memory interface (`req`, `addr`, `rdata`, `wdata`, `wmask`, `wen`, `ready`, `err`)
- **Optional AXI4 adapter** — single-beat AXI4-Lite subset, controlled by compile-time macro
- Little-endian, naturally-aligned accesses only (misaligned triggers exception)

### Verification
- **Verilator** simulation with C++ testbench
- **DiffTest** — cycle-by-cycle comparison against a C++ ISA golden reference model
- **riscv-tests** — ISA regression smoke tests
- **riscv-arch-test** — RISC-V architectural compatibility suite
- **CoreMark** — performance benchmark integration (WIP — build & simulation infrastructure ready, runtime bugs under investigation)

## Directory Structure

```
Vibe_RV_Core/
├── rtl/                          # RTL source (Verilog)
│   ├── core_top.v                #   Core top-level (local memory interface)
│   ├── core_axi_top.v            #   Core top-level with AXI wrappers
│   ├── ifu.v                     #   Instruction Fetch Unit
│   ├── idu.v                     #   Instruction Decode Unit
│   ├── exu.v                     #   Execution Unit (ALU, branch, address calc)
│   ├── lsu.v                     #   Load-Store Unit
│   ├── wbu.v                     #   Write-Back Unit
│   ├── regfile.v                 #   Register File (32 x 32-bit)
│   ├── csr_trap.v                #   CSR file + trap/interrupt controller
│   ├── axi_adapter.v             #   AXI4 single-beat adapter
│   └── include/                  #   Shared definitions
│       ├── core_params.vh        #     Core-wide parameters
│       ├── core_defines.vh       #     Opcodes, CSR addresses, encoding constants
│       └── axi_defines.vh        #     AXI signal width definitions
├── sim/                          # Simulation & testbench (C++)
│   ├── mem_model.h / .cpp        #   Local memory model (IMEM + DMEM)
│   ├── axi_mem_model.h / .cpp    #   AXI memory model
│   ├── difftest_ref.h / .cpp     #   C++ ISA golden reference model
│   ├── tb_main.cpp               #   Phase 0-8 integration testbench
│   ├── coremark_main.cpp         #   CoreMark runner (AXI-off)
│   ├── coremark_axi_main.cpp     #   CoreMark runner (AXI-on)
│   ├── coremark_loader.h / .cpp  #   CoreMark binary loader & result parser
│   ├── riscv_tests_main.cpp      #   riscv-tests runner
│   ├── riscv_arch_main.cpp       #   riscv-arch-test runner
│   ├── tb_phase12_axi_top.v      #   AXI system-level testbench wrapper
│   └── run_*.sh                  #   Build & run scripts
├── tests/                        # Test suites & benchmarks
│   ├── coremark/                 #   CoreMark bare-metal port
│   │   ├── crt0.S                #     Startup code
│   │   ├── link.ld               #     Linker script
│   │   ├── core_portme.h / .c    #     Platform port (timing, logging, results)
│   │   ├── coremark_wrapper.c    #     Main wrapper (calls CoreMark, signals tohost)
│   │   ├── ee_printf.c           #     Minimal printf → log buffer
│   │   ├── build_coremark.sh     #     Reproducible build script
│   │   └── build/                #     Build outputs (ELF, BIN, metadata)
│   ├── coremark.upstream/        #   Official CoreMark source (unmodified)
│   ├── riscv-tests/              #   riscv-tests integration
│   ├── riscv-tests.upstream/     #   Official riscv-tests source
│   ├── riscv-arch-test/          #   riscv-arch-test integration
│   └── riscv-arch-test.upstream/ #   Official riscv-arch-test source
├── docs/                         # Documentation
│   ├── AGENTS.md                 #   Agent guidelines & project conventions
│   ├── rv32_single_cycle_core_spec_v0_1.md  #   Source specification
│   ├── rtl_spec.md               #   Implementation-level spec
│   ├── implementation_plan.md    #   Phased implementation plan
│   ├── verification_spec.md      #   Verification strategy
│   ├── open_questions.md         #   Design decisions & tradeoffs
│   └── zicntr_phase9_spec.md     #   Zicntr extension spec
└── tools/                        # RISC-V GNU toolchain (xpack)
    └── xpack-riscv-none-elf-gcc-15.2.0-1/
```

## Prerequisites

- **Verilator** (tested with v5.0+)
- **GCC / G++** (C++17 or later)
- **GNU Make**
- **RISC-V GNU Toolchain** — included at `tools/xpack-riscv-none-elf-gcc-15.2.0-1/` (Linux x86-64)
- **WSL** (Windows users; all tooling is Linux-native)

## Quick Start

### 1. Build the CoreMark test binaries

```bash
cd Vibe_RV_Core
bash tests/coremark/build_coremark.sh
```

### 2. Run CoreMark (local memory interface) — **WIP**

```bash
bash sim/run_coremark.sh
```

This will build and attempt to run the CoreMark cases. However, **CoreMark is not yet passing** due to known bugs — see [Known Bugs](#known-bugs-coremark) below. The build infrastructure (RISC-V binary compilation, Verilator simulation harness, memory model) is fully in place; the remaining issues are in the software/hardware integration layer.

### 3. Run other test suites (verified working)

```bash
bash sim/run_riscv_tests.sh      # ISA regression tests (PASS)
bash sim/run_arch_tests.sh       # Architectural compatibility tests (PASS)
bash sim/run_riscv_smoke.sh      # Smoke tests (PASS)
```

## What's Implemented (Phase 0–12)

| Phase | Feature | Status |
|-------|---------|--------|
| 0 | Directory structure, constants, skeleton | Done |
| 1 | Register file, IDU, EXU, WBU (ALU path) | Done |
| 2 | IFU, PC control flow (JAL/JALR/Branch) | Done |
| 3 | LSU, local memory load/store | Done |
| 4 | CSR instructions, minimal CSR set | Done |
| 5 | Exception handling, MRET | Done |
| 6 | Interrupt handling (MEI + MTI) | Done |
| 7 | DiffTest integration | Done |
| 8 | AXI4 adapter (single-beat) | Done |
| 9 | Zicntr performance counters | Done |
| 10 | riscv-tests integration | Done |
| 11 | riscv-arch-test integration | Done |
| 12 | CoreMark benchmark integration | Buggy (see Known Bugs) |

### RTL Modules

| Module | File | Description |
|--------|------|-------------|
| `regfile` | [rtl/regfile.v](rtl/regfile.v) | 32 × 32-bit GPR, 2-read 1-write, x0=0 |
| `ifu` | [rtl/ifu.v](rtl/ifu.v) | PC management, fetch requests, redirection |
| `idu` | [rtl/idu.v](rtl/idu.v) | Instruction decode, immediate generation, control signals |
| `exu` | [rtl/exu.v](rtl/exu.v) | ALU, branch comparison, address calculation |
| `lsu` | [rtl/lsu.v](rtl/lsu.v) | Load/store, alignment check, byte mask, sign extension |
| `wbu` | [rtl/wbu.v](rtl/wbu.v) | Write-back data selection, GPR write control |
| `csr_trap` | [rtl/csr_trap.v](rtl/csr_trap.v) | CSR file, exception/interrupt arbitration, MRET, Zicntr counters |
| `core_top` | [rtl/core_top.v](rtl/core_top.v) | Top-level integration (local memory interface) |
| `core_axi_top` | [rtl/core_axi_top.v](rtl/core_axi_top.v) | Top-level with AXI adapters |
| `axi_adapter` | [rtl/axi_adapter.v](rtl/axi_adapter.v) | Local-to-AXI4 single-beat bridge |

### Supported CSRs

| CSR | Address | Description |
|-----|---------|-------------|
| `mstatus` | 0x300 | Machine status (MIE, MPIE, MPP) |
| `misa` | 0x301 | ISA info (read-only) |
| `mie` | 0x304 | Machine interrupt enable |
| `mtvec` | 0x305 | Machine trap vector |
| `mcountinhibit` | 0x320 | Counter inhibit (CY, IR) |
| `mscratch` | 0x340 | Machine scratch |
| `mepc` | 0x341 | Machine exception PC |
| `mcause` | 0x342 | Machine trap cause |
| `mtval` | 0x343 | Machine trap value |
| `mip` | 0x344 | Machine interrupt pending |
| `cycle` / `cycleh` | 0xC00 / 0xC80 | Cycle counter (64-bit) |
| `time` / `timeh` | 0xC01 / 0xC81 | Timer (64-bit, platform-driven) |
| `instret` / `instreth` | 0xC02 / 0xC82 | Retired instruction counter (64-bit) |

## What's NOT Implemented (Future Work)

### ISA Extensions
- **RV32M** — Integer multiply/divide
- **RV32A** — Atomic instructions
- **RV32C** — Compressed instructions (16-bit)
- **RV32F / RV32D** — Single/double-precision floating point
- **Zmmul** — Multiply-only subset
- **Zba / Zbb / Zbc / Zbs** — Bit-manipulation extensions

### Privilege & System
- **User Mode (U-mode)** — Application-level privilege
- **Supervisor Mode (S-mode)** — OS-level privilege
- **MMU / Page Tables** — Virtual memory support
- **PMP (Physical Memory Protection)** — Memory access control
- **Debug Mode** — External debug support (JTAG)
- **Hardware nested interrupt** — Automatic interrupt preemption
- **Vectored interrupt** — `mtvec` vectored mode

### Microarchitecture
- **Pipeline** — Multi-stage pipelined execution
- **Branch predictor** — Static/dynamic branch prediction
- **Cache** — Instruction/data caches
- **Multi-issue / Superscalar** — Multiple instructions per cycle
- **Out-of-order execution** — Instruction reordering
- **AXI Burst** — Multi-beat AXI transactions
- **Multiple outstanding AXI transactions**
- **Unaligned memory access** — Hardware misaligned load/store support

### Tooling & Infrastructure
- **FPGA synthesis** — Currently simulation-only
- **Clock gating** — RTL-level low-power implementation
- **Formal verification** — Property-based verification

## Design Conventions

- **Reset:** Asynchronous, active-low (`rst_n`)
- **Naming:** Lowercase with underscores for modules/signals, UPPERCASE for constants
- **Combinational logic:** `assign` preferred; `always @(*)` for complex cases
- **Sequential logic:** `always @(posedge clk or negedge rst_n)`
- **Block discipline:** All `if/else/case` bodies use explicit `begin/end`
- **No latch inference:** Every output defined in every branch
- **Parameterization:** Core width, reset values, interrupt enables, memory sizes

## Known Limitations

1. **`WFI` is a NOP** — The Wait-for-Interrupt instruction is recognized but does not actually pause the core. Future versions may implement true wait/idle behavior.
2. **`FENCE` is a NOP** — No store buffer or observable reordering exists in the single-cycle model.
3. **No hardware nested interrupts** — Entering a trap disables global interrupts (`mstatus.MIE` = 0). Software may re-enable for controlled nesting.
4. **`misa` returns 0** — A read-only constant; writes trigger illegal instruction exceptions.
5. **No non-aligned access** — Misaligned loads/stores trigger exceptions; no hardware splicing.
6. **AXI-off only tested** — The AXI-on path (`coremark_axi_main.cpp`) compiles but has not been fully validated.

## Known Bugs (CoreMark — Phase 12)

CoreMark build and simulation infrastructure is fully integrated, but the benchmark does not run to completion. The following bugs have been identified through code audit. **No files have been modified yet** — these are diagnostic findings with fix plans.

### P0: `tohost` symbol linking ambiguity (likely cause of timeout)

**Files:** [tests/coremark/coremark_wrapper.c](tests/coremark/coremark_wrapper.c#L3-L4), [tests/coremark/link.ld](tests/coremark/link.ld#L32-L39)

**Symptom:** Simulation runs for the full `max_cycles` (300M) and times out — the `tohost` write is never detected.

**Root cause:** `coremark_wrapper.c` declares:
```c
volatile ee_u32 tohost;    // tentative definition → placed in .bss
volatile ee_u32 fromhost;
```
The linker script also defines these symbols:
```ld
.tohost : ALIGN(4) {
    tohost = .;    // linker-script assignment
    LONG(0)
    fromhost = .;
    LONG(0)
} > DMEM
```
Without the `extern` keyword, the C declarations are **tentative definitions** that the compiler places in `.bss`. The linker script also defines `tohost` as a section symbol. Which definition wins is **linker-version-dependent**. If the `.bss` allocation takes precedence, `tohost = status;` writes to the wrong address and the simulation never detects completion.

**Fix plan:**
1. Change `coremark_wrapper.c` lines 3–4 to use `extern`:
   ```c
   extern volatile ee_u32 tohost;
   extern volatile ee_u32 fromhost;
   ```
2. Rebuild CoreMark binaries: `bash tests/coremark/build_coremark.sh`
3. Re-run: `bash sim/run_coremark.sh`

### P1: `crt0.S` does not clear `.bss`

**Files:** [tests/coremark/crt0.S](tests/coremark/crt0.S)

**Symptom:** Uninitialized global variables (`coremark_result`, `coremark_log_buffer[4096]`, `coremark_log_length`, static variables in `core_portme.c`) may contain garbage values, causing incorrect benchmark results or undefined behavior.

**Root cause:** The startup code jumps directly to `main` without zeroing the `.bss` section:
```asm
_start:
    la sp, __stack_top
    call main       // .bss NOT cleared before this
```
The memory model's zero-initialization currently masks this bug, but it is not guaranteed.

**Fix plan:** Add a `.bss` clearing loop in `crt0.S` before `call main`:
```asm
    la t0, __bss_start
    la t1, __bss_end
1:  bge t0, t1, 2f
    sw zero, 0(t0)
    addi t0, t0, 4
    j 1b
2:  call main
```

### P1: No trap handler — `mtvec` uninitialized

**Files:** [rtl/include/core_params.vh](rtl/include/core_params.vh), [tests/coremark/crt0.S](tests/coremark/crt0.S)

**Symptom:** If any exception occurs during CoreMark execution (illegal instruction, access fault, etc.), the core jumps to `mtvec` = `0x00000000` (reset value), which is the `_start` entry point. This causes an infinite loop: exception → restart → run → exception → restart.

**Root cause:** Two missing pieces:
1. `core_params.vh` has no `MTVEC_RESET_VALUE` macro (the default is `{XLEN{1'b0}}` = `0x00000000`)
2. `crt0.S` does not configure `mtvec` to point to a trap handler

**Fix plan:**
1. Add a minimal trap handler in `crt0.S` that reports the trap cause via `tohost` and halts
2. Set `mtvec` in `crt0.S` before calling `main`

### P2: Binary loader writes to both IMEM and DMEM indiscriminately

**File:** [sim/coremark_loader.cpp](sim/coremark_loader.cpp#L149-L165)

**Symptom:** The raw binary (generated by `objcopy -O binary`) is a flat image covering addresses `0x00000000` through `~0x00012000`. Code sections (`.text`, `.rodata` at `0x0000xxxx`) get copied into DMEM, and data sections (`.data`, `.tohost` at `0x0001xxxx`) get copied into IMEM. While functionally masked by the Harvard memory split (the core only fetches instructions from IMEM and data from DMEM), this is semantically incorrect and would cause failures if memory sizes were tightened.

**Root cause:** The `write_byte` lambda writes every byte to **both** `mem->write_imem_word()` and `mem->write_dmem_word()`, regardless of the target address.

**Fix plan:** Route writes based on the address:
- `addr < 0x00010000` → write IMEM only
- `addr >= 0x00010000` → write DMEM only

### P2: `settle_dut` processes IMEM before DMEM — potential commit suppression

**File:** [sim/coremark_main.cpp](sim/coremark_main.cpp#L24-L45)

**Symptom:** On the cycle when `tohost = status;` (a store) executes, the IMEM request for the *next* instruction is processed before the DMEM write response. If the next instruction fetch triggers an exception (e.g., fetching from an unmapped address after the program end), `exception_trap_valid_w` could suppress the store's commit, causing the `tohost` write to be lost.

**Root cause:** `settle_dut` calls `mem->step_imem()` first, then `mem->step_dmem()`. The IMEM response feeds `dut->eval()` before the DMEM response is processed.

**Fix plan:** Reorder `settle_dut` to process DMEM before IMEM, or restructure the simulation loop to use a strict single-instruction-per-cycle model where IMEM fetch and DMEM access are handled atomically.

### P3: Direct access to Verilator internal signal names

**Files:** [sim/coremark_main.cpp](sim/coremark_main.cpp#L147), [sim/coremark_axi_main.cpp](sim/coremark_axi_main.cpp#L226-L233)

**Symptom:** Compilation failure with different Verilator versions due to changed internal signal naming conventions.

**Root cause:** Error/debug paths access Verilator internals like:
```cpp
dut.core_top__DOT__u_ifu__DOT__pc_r
dut.core_top__DOT__u_regfile__DOT__gpr_q[12]
```
These names are Verilator-version-specific and not part of the public API.

**Fix plan:** Either:
- Annotate relevant signals in the RTL with `/* verilator public */` to generate stable accessors, or
- Add dedicated debug output ports to `core_top` that expose PC, GPRs, and other state for testbench observation.

### P3: Manifest uses absolute WSL paths

**Files:** [tests/coremark/build/manifest_local.tsv](tests/coremark/build/manifest_local.tsv), [tests/coremark/build/meta/*.meta](tests/coremark/build/meta/)

**Symptom:** Simulation fails when run from a different directory or environment because the manifest and metadata files contain hardcoded absolute paths like `/mnt/c/Users/Steve.L.Capaladi/...`.

**Fix plan:** Change `build_coremark.sh` to emit **relative paths** (relative to the project root) in the manifest and meta files. Update `coremark_loader.cpp` to resolve paths relative to the project root or the manifest location.

---

## License

This project is provided for educational and research purposes. See upstream repositories for the licenses of included third-party code (CoreMark, riscv-tests, riscv-arch-test).
