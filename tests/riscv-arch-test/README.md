# Phase 11 `riscv-arch-test` Integration Notes

Phase 11 integrates the official upstream `riscv-arch-test` source tree while
keeping it separate from the existing Phase 10 `riscv-tests` flow.

## Upstream Source Tree

The official upstream source tree is vendored locally at:

- `tests/riscv-arch-test.upstream/`

Project-local target/config/build files live under:

- `tests/riscv-arch-test/`

This keeps upstream sources intact while allowing a target environment that
matches the current core and platform model.

## Current Integration Model

This repository does **not** currently use the full ACT4 Sail-based
self-checking flow. The current WSL environment does not provide the required
`sail_riscv_sim` executable, so Phase 11 uses the following equivalent
conformance-style loop:

1. Compile official upstream `riscv-arch-test` sources with a project-local
   ACT4-style target environment.
2. Run the generated ELF/binary on the DUT in Verilator.
3. Export the DUT signature from `begin_signature .. end_signature`.
4. Run the same binary on the local reference model.
5. Export the reference signature.
6. Compare DUT vs reference signatures and report the first mismatch.

This preserves the essential `riscv-arch-test` contract:

- official upstream sources are used directly
- a DUT/target config layer exists
- signature generation is used as the architectural verdict
- pass/fail is reproducible in script form

## Project-Local Target Environment

The current target environment lives at:

- `tests/riscv-arch-test/config/rv_core_rv32i_zicsr_m/`

Key files:

- `riscv_arch_test.h`
- `rvmodel_macros.h`
- `rvtest_config.h`
- `link.ld`
- `test_config.yaml`
- `rv_core_rv32i_zicsr_m.yaml`

The target is intentionally narrowed to the current implemented boundary:

- RV32I
- Zicsr
- M-mode only
- direct `mtvec`
- precise synchronous exceptions
- machine interrupt support exists in the DUT, but current Phase 11 selection
  prioritizes ISA/conformance tests that fit the simple platform model
- misaligned load/store trap instead of split-access completion

## Pass / Fail / Signature Contract

- Reset PC: `0x00000000`
- Entry symbol: `rvtest_entry_point`
- `tohost` is emitted after the signature region
- PASS: write `1` to `tohost`
- FAIL: write any other non-zero word to `tohost`

Signature outputs:

- DUT AXI-off: `tests/riscv-arch-test/build/signatures/dut/local/*.signature.hex`
- REF AXI-off: `tests/riscv-arch-test/build/signatures/ref/local/*.signature.hex`
- DUT AXI-on: `tests/riscv-arch-test/build/signatures/dut/axi/*.signature.hex`
- REF AXI-on: `tests/riscv-arch-test/build/signatures/ref/axi/*.signature.hex`

The runner compares DUT vs REF signatures line-by-line and reports the first
mismatch with line number and differing words.

## Build / Run Entry Points

- Build selected upstream tests:
  - `tests/riscv-arch-test/build_upstream_arch_tests.sh`
- Run Phase 11 arch-tests:
  - `sim/run_arch_tests.sh`

Phase 10 remains separate:

- `sim/run_riscv_tests.sh`

Quick local smoke remains separate:

- `sim/run_riscv_smoke.sh`

## Current Selection Rules

Only official upstream tests that match the current implementation boundary are
selected:

- `rv32i/I/*` for integer ALU, branch/jump, load/store, and legal `FENCE`
- `rv32i/Zicsr/*` for CSR instruction behavior on supported CSRs

Currently skipped:

- `rv32i/Misalign/*`
  - upstream tests require `MISALIGNED_LDST: true`
  - this core traps on misaligned load/store
- tests for unsupported extensions: `M/A/C/F/D/...`
- tests requiring S/U-mode execution
- tests requiring MMU/PMP/Debug/platform models beyond the current DUT wrapper
- `riscv-arch-test` `Zicntr` coverage is deferred because Phase 11 focuses on
  the core Phase 1-8 architectural baseline plus existing CSR support

## AXI Policy

- Run the selected batch in AXI-off mode first
- Run a representative subset in AXI-on mode
- AXI-on is expected to differ only in timing, not in signature, pass/fail, or
  architectural outcome
