# Phase 10 `riscv-tests` Integration Notes

Phase 10 now has two layers:

- `sim/run_riscv_smoke.sh`
  Quick project-local smoke suite used for fast bring-up and debugging.
- `sim/run_riscv_tests.sh`
  Official upstream `riscv-tests` integration flow.

## Upstream Source Tree

The official upstream source tree is vendored locally at:

- `tests/riscv-tests.upstream/`

This is a direct checkout of the upstream repository plus its `env/` submodule.
Project-local integration files remain under:

- `tests/riscv-tests/`

This separation keeps upstream sources intact while allowing a custom target
environment that matches the current core/platform boundary.

## Project-Local Target Environment

The current core is not compatible with the stock upstream `env/p` setup,
because the stock environment assumes additional platform/privilege setup such
as PMP, `satp`, trap delegation, and multicore boot filtering.

Phase 10 therefore provides a project-local target environment here:

- `tests/riscv-tests/env/p/riscv_test.h`
- `tests/riscv-tests/env/p/link.ld`

This custom environment preserves the upstream test contract:

- tests still include `riscv_test.h`
- tests still use `RVTEST_PASS` / `RVTEST_FAIL`
- tests still emit `tohost`, `begin_signature`, and `end_signature`

But it narrows initialization to what the current machine-mode-only core can
actually support.

## Pass / Fail / Signature Contract

- Reset PC: `0x00000000`
- Trap vector set by test environment inside `.text.init`
- `tohost`: linked at `0x00000300`
- signature/data region: starts at `0x00000400`

Pass/fail convention:

- Store `1` to `tohost`: PASS
- Store any other non-zero word to `tohost`: FAIL

The upstream runners additionally dump the signature region after each test:

- AXI-off signatures: `tests/riscv-tests/build/signatures/local/*.signature.hex`
- AXI-on signatures: `tests/riscv-tests/build/signatures/axi/*.signature.hex`

Phase 10 does not yet do golden-signature comparison; that belongs more
naturally with later conformance-style flows.

## Build Requirements

This repository uses a workspace-local prebuilt cross-toolchain:

- `tools/xpack-riscv-none-elf-gcc-15.2.0-1/`

The Phase 10 build script is:

- `tests/riscv-tests/build_upstream_tests.sh`

The script compiles selected upstream `.S` tests into:

- ELF
- flat binary image
- disassembly dump
- per-test metadata used by the Verilator runners

All generated artifacts live under:

- `tests/riscv-tests/build/`

## Current Test Selection Rules

Only upstream tests that match the current implemented feature boundary are
selected:

- RV32I integer ALU
- branch / jump
- load / store
- machine-mode exception paths that fit the current target environment

The following categories are intentionally skipped for now:

- unsupported ISA extensions: `M/A/C/F/D/...`
- tests depending on S/U-mode execution model
- tests depending on extra platform CSRs or delegation behavior not implemented
- `riscv-arch-test`
- CoreMark

Examples of currently skipped official tests:

- immediate-ALU tests for operations not yet implemented, such as `andi`
- CSR tests that assume additional privilege/platform counters or mode switching
- interrupt/platform environment tests that exceed the current simple TVM

## AXI Use In Phase 10

- Run the selected upstream batch in AXI-off mode first
- Run a representative subset in AXI-on mode
- AXI-on vs AXI-off must agree on pass/fail architectural outcome
