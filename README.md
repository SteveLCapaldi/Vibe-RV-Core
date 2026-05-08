# Vibe RV Core

A clean, modular, verification-ready **32-bit RISC-V single-cycle processor core** designed for education, experimentation, and small prototype scenarios.

## Overview

Vibe RV Core is a **Machine-Mode-only** RISC-V processor implementing the **RV32I** base integer instruction set plus the **Zicsr** CSR extension. It uses a single-cycle microarchitecture with stall support for memory/bus wait states, making it simple to understand yet capable of running real bare-metal workloads including the CoreMark benchmark.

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
- **CoreMark** — performance benchmark (validation + performance runs, AXI-on/off comparison)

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

### 2. Run CoreMark (local memory interface)

```bash
bash sim/run_coremark.sh
```

This will:
1. Rebuild CoreMark ELF/binaries if needed
2. Compile the RTL + C++ testbench via Verilator
3. Run the `coremark-validation` and `coremark-performance` cases
4. Report cycles, instruction count, CPI, and CoreMark/MHz

### 3. Run other test suites

```bash
bash sim/run_riscv_tests.sh      # ISA regression tests
bash sim/run_arch_tests.sh       # Architectural compatibility tests
bash sim/run_riscv_smoke.sh      # Smoke tests
bash sim/run_regress.sh          # Full regression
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
| 12 | CoreMark benchmark integration | Done |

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
6. **CoreMark tohost detection** — Requires the `extern` qualifier on `tohost`/`fromhost` in `coremark_wrapper.c` for reliable linker symbol resolution across toolchain versions.

## License

This project is provided for educational and research purposes. See upstream repositories for the licenses of included third-party code (CoreMark, riscv-tests, riscv-arch-test).
