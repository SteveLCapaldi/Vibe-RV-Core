#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_regfile -Irtl/include \
    sim/tb_regfile.v rtl/regfile.v sim/test_regfile.cpp --Mdir obj_dir_regfile

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase1_top -Irtl/include \
    sim/tb_phase1_top.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/wbu.v \
    sim/test_phase1_alu.cpp --Mdir obj_dir_phase1

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase2_top -Irtl/include \
    sim/tb_phase2_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/wbu.v \
    sim/test_phase2_ctrl.cpp --Mdir obj_dir_phase2

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase3_top -Irtl/include \
    sim/tb_phase3_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v \
    sim/test_phase3_lsu.cpp --Mdir obj_dir_phase3

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase4_top -Irtl/include \
    sim/tb_phase4_top.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/wbu.v rtl/csr_trap.v \
    sim/test_phase4_csr.cpp --Mdir obj_dir_phase4

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase5_top -Irtl/include \
    sim/tb_phase5_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v \
    rtl/csr_trap.v sim/test_phase5_trap.cpp --Mdir obj_dir_phase5

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase6_top -Irtl/include \
    sim/tb_phase6_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v \
    rtl/csr_trap.v sim/test_phase6_irq.cpp --Mdir obj_dir_phase6

verilator --cc --exe --build -Wall -Wno-fatal --top-module core_top -Irtl/include \
    rtl/core_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v rtl/lsu.v rtl/wbu.v \
    rtl/csr_trap.v sim/tb_main.cpp sim/mem_model.cpp sim/difftest_ref.cpp --Mdir obj_dir_phase7

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_axi_adapter_basic -Irtl/include \
    sim/tb_axi_adapter_basic.v rtl/axi_adapter.v sim/axi_mem_model.cpp sim/test_axi_adapter_basic.cpp \
    --Mdir obj_dir_axi_basic

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase8_top -Irtl/include \
    sim/tb_phase8_top.v rtl/core_top.v rtl/core_axi_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v \
    rtl/exu.v rtl/lsu.v rtl/wbu.v rtl/csr_trap.v rtl/axi_adapter.v sim/mem_model.cpp \
    sim/axi_mem_model.cpp sim/test_phase8_axi.cpp --Mdir obj_dir_phase8

verilator --cc --exe --build -Wall -Wno-fatal --top-module tb_phase9_top -Irtl/include \
    sim/tb_phase9_top.v rtl/core_top.v rtl/ifu.v rtl/regfile.v rtl/idu.v rtl/exu.v \
    rtl/lsu.v rtl/wbu.v rtl/csr_trap.v sim/mem_model.cpp sim/test_phase9_zicntr.cpp \
    --Mdir obj_dir_phase9

./obj_dir_regfile/Vtb_regfile
./obj_dir_phase1/Vtb_phase1_top
./obj_dir_phase2/Vtb_phase2_top
./obj_dir_phase3/Vtb_phase3_top
./obj_dir_phase4/Vtb_phase4_top
./obj_dir_phase5/Vtb_phase5_top
./obj_dir_phase6/Vtb_phase6_top
./obj_dir_phase7/Vcore_top
./obj_dir_axi_basic/Vtb_axi_adapter_basic
./obj_dir_phase8/Vtb_phase8_top
./obj_dir_phase9/Vtb_phase9_top
