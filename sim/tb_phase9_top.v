`timescale 1ns / 1ps

`include "core_params.vh"

module tb_phase9_top (
    input                        clk,
    input                        rst_n,
    input                        ext_irq_i,
    input                        timer_irq_i,
    input                        soft_irq_i,
    input  [63:0]                time_i,

    output                       imem_req_o,
    output [31:0]                imem_addr_o,
    input                        imem_ready_i,
    input  [31:0]                imem_rdata_i,
    input                        imem_err_i,

    output                       dmem_req_o,
    output                       dmem_wen_o,
    output [31:0]                dmem_addr_o,
    output [31:0]                dmem_wdata_o,
    output [3:0]                 dmem_wmask_o,
    input                        dmem_ready_i,
    input  [31:0]                dmem_rdata_i,
    input                        dmem_err_i,

    output                       commit_valid_o,
    output [31:0]                commit_pc_o,
    output [31:0]                commit_instr_o,
    output                       commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0]  commit_rd_idx_o,
    output [31:0]                commit_rd_data_o,
    output                       trap_taken_o,
    output [31:0]                trap_mcause_o,

    output [31:0]                pc_o,
    output                       imem_wait_o,
    output                       dmem_wait_o,
    output [63:0]                cycle_o,
    output [63:0]                time_sample_o,
    output [63:0]                instret_o,
    output [31:0]                mcountinhibit_o,
    output [31:0]                mstatus_o,
    output [31:0]                mie_o,
    output [31:0]                mip_o,
    output [31:0]                mtvec_o,
    output [31:0]                mepc_o,
    output [31:0]                mcause_o,
    output [31:0]                mtval_o,
    output [31:0]                mscratch_o
);

core_top u_core (
    .clk             (clk),
    .rst_n           (rst_n),
    .ext_irq_i       (ext_irq_i),
    .timer_irq_i     (timer_irq_i),
    .soft_irq_i      (soft_irq_i),
    .time_i          (time_i),
    .imem_req_o      (imem_req_o),
    .imem_addr_o     (imem_addr_o),
    .imem_ready_i    (imem_ready_i),
    .imem_rdata_i    (imem_rdata_i),
    .imem_err_i      (imem_err_i),
    .dmem_req_o      (dmem_req_o),
    .dmem_wen_o      (dmem_wen_o),
    .dmem_addr_o     (dmem_addr_o),
    .dmem_wdata_o    (dmem_wdata_o),
    .dmem_wmask_o    (dmem_wmask_o),
    .dmem_ready_i    (dmem_ready_i),
    .dmem_rdata_i    (dmem_rdata_i),
    .dmem_err_i      (dmem_err_i),
    .commit_valid_o  (commit_valid_o),
    .commit_pc_o     (commit_pc_o),
    .commit_instr_o  (commit_instr_o),
    .commit_rd_we_o  (commit_rd_we_o),
    .commit_rd_idx_o (commit_rd_idx_o),
    .commit_rd_data_o(commit_rd_data_o),
    .trap_taken_o    (trap_taken_o),
    .trap_mcause_o   (trap_mcause_o)
);

assign pc_o             = u_core.u_ifu.pc_o;
assign imem_wait_o      = u_core.imem_wait_w;
assign dmem_wait_o      = u_core.lsu_stall_w;
assign cycle_o          = u_core.u_csr_trap.cycle_r;
assign time_sample_o    = u_core.u_csr_trap.time_sample_r;
assign instret_o        = u_core.u_csr_trap.instret_r;
assign mcountinhibit_o  = u_core.u_csr_trap.mcountinhibit_r;
assign mstatus_o        = u_core.u_csr_trap.mstatus_r;
assign mie_o            = u_core.u_csr_trap.mie_r;
assign mip_o            = u_core.u_csr_trap.mip_w;
assign mtvec_o          = u_core.u_csr_trap.mtvec_r;
assign mepc_o           = u_core.u_csr_trap.mepc_r;
assign mcause_o         = u_core.u_csr_trap.mcause_r;
assign mtval_o          = u_core.u_csr_trap.mtval_r;
assign mscratch_o       = u_core.u_csr_trap.mscratch_r;

endmodule
