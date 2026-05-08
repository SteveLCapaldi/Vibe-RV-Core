#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

bash ./tests/coremark/build_coremark.sh

verilator --cc --exe --build -Wall -Wno-fatal --top-module core_top -Irtl/include \
    rtl/core_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v \
    rtl/csr_trap.v sim/mem_model.cpp sim/axi_mem_model.cpp sim/coremark_loader.cpp sim/coremark_main.cpp \
    --Mdir obj_dir_phase12_coremark_local

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase12_axi_top -Irtl/include \
    sim/tb_phase12_axi_top.v rtl/core_axi_top.v rtl/core_top.v rtl/ifu.v rtl/regfile.v \
    rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v rtl/csr_trap.v rtl/axi_adapter.v \
    sim/mem_model.cpp sim/axi_mem_model.cpp sim/coremark_loader.cpp sim/coremark_axi_main.cpp \
    --Mdir obj_dir_phase12_coremark_axi

./obj_dir_phase12_coremark_local/Vcore_top
./obj_dir_phase12_coremark_axi/Vtb_phase12_axi_top
