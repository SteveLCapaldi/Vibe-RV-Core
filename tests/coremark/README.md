# CoreMark Integration

This directory contains the project-local bare-metal port and build flow for
official upstream CoreMark sources stored in `tests/coremark.upstream/`.

Layout:

- `crt0.S`
  Minimal reset entry that clears `.bss`, sets the stack, calls `main`, and
  leaves completion signaling to software.
- `link.ld`
  Bare-metal linker script for the local IMEM/DMEM memory map used by the
  Verilator runners.
- `core_portme.h`
  Project-specific CoreMark port header.
- `core_portme.c`
  Project-specific timing, logging, result publishing, and pass/fail handling.
- `coremark_wrapper.c`
  Wrapper `main()` that calls upstream CoreMark, publishes the result block,
  and writes `tohost`.
- `build_coremark.sh`
  Reproducible build script for validation and performance binaries.

Official upstream CoreMark sources are not modified. The project compiles:

- `core_list_join.c`
- `core_main.c`
- `core_matrix.c`
- `core_state.c`
- `core_util.c`
- `barebones/ee_printf.c`

from `tests/coremark.upstream/`, and combines them with the local port files in
this directory.

Default benchmark cases built by `build_coremark.sh`:

- `coremark-validation`
  Validation seeds, smaller fixed iteration count, intended to confirm correct
  operation and exercise the runner quickly.
- `coremark-performance`
  Performance seeds, larger fixed iteration count, intended for reproducible
  cycle/instret-based reporting.

Performance reporting in this project is based on software-visible
`cycle/cycleh` and `instret/instreth`, not on host wall-clock time. The
CoreMark internal "Total time" line is preserved for compatibility with the
upstream program flow, but the benchmark report consumed by this project is the
result block exported by the wrapper and summarized by `sim/run_coremark.sh`.
