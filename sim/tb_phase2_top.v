`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module tb_phase2_top (
    input                       clk,
    input                       rst_n,
    input  [31:0]               instr_i,
    output [31:0]               pc_o,
    output [31:0]               seq_pc_o,
    output [31:0]               next_pc_o,
    output                      valid_o,
    output                      illegal_instr_o,
    output [`RV_GPR_ADDR_W-1:0] rs1_idx_o,
    output [`RV_GPR_ADDR_W-1:0] rs2_idx_o,
    output [`RV_GPR_ADDR_W-1:0] rd_idx_o,
    output [`RV_XLEN-1:0]       imm_o,
    output [`RV_XLEN-1:0]       rs1_data_o,
    output [`RV_XLEN-1:0]       rs2_data_o,
    output [`RV_XLEN-1:0]       op1_data_o,
    output [`RV_XLEN-1:0]       op2_data_o,
    output [`RV_XLEN-1:0]       alu_result_o,
    output                      cmp_eq_o,
    output                      cmp_lt_o,
    output                      cmp_ltu_o,
    output [`RV_CTRL_FLOW_W-1:0] ctrl_flow_o,
    output [2:0]               branch_funct3_o,
    output                      ctrl_flow_taken_o,
    output [`RV_XLEN-1:0]       ctrl_flow_target_o,
    output                      instr_addr_misaligned_o,
    output                      commit_valid_o,
    output                      commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0] commit_rd_idx_o,
    output [`RV_XLEN-1:0]       commit_rd_data_o
);

wire                       idu_valid_w;
wire                       idu_illegal_instr_w;
wire [`RV_OP1_SEL_W-1:0]   op1_sel_w;
wire [`RV_OP2_SEL_W-1:0]   op2_sel_w;
wire [`RV_ALU_OP_W-1:0]    alu_op_w;
wire                       rd_we_dec_w;
wire                       mem_valid_w;
wire                       mem_write_unused_w;
wire [`RV_MEM_SIZE_W-1:0]  mem_size_unused_w;
wire                       load_unsigned_unused_w;
wire                       csr_valid_w;
wire [`RV_CSR_OP_W-1:0]    csr_op_unused_w;
wire                       csr_use_imm_unused_w;
wire [`RV_CSR_ADDR_W-1:0]  csr_addr_unused_w;
wire [`RV_SYSTEM_OP_W-1:0] system_op_unused_w;

ifu u_ifu (
    .clk              (clk),
    .rst_n            (rst_n),
    .stall_i          (1'b0),
    .redirect_valid_i (ctrl_flow_taken_o),
    .redirect_fault_i (instr_addr_misaligned_o),
    .redirect_target_i (ctrl_flow_target_o),
    .pc_o             (pc_o),
    .seq_pc_o         (seq_pc_o),
    .next_pc_o        (next_pc_o)
);

idu u_idu (
    .instr_i         (instr_i),
    .valid_o         (idu_valid_w),
    .illegal_instr_o (idu_illegal_instr_w),
    .rs1_idx_o       (rs1_idx_o),
    .rs2_idx_o       (rs2_idx_o),
    .rd_idx_o        (rd_idx_o),
    .imm_o           (imm_o),
    .op1_sel_o       (op1_sel_w),
    .op2_sel_o       (op2_sel_w),
    .alu_op_o        (alu_op_w),
    .rd_we_o         (rd_we_dec_w),
    .ctrl_flow_o     (ctrl_flow_o),
    .branch_funct3_o (branch_funct3_o),
    .mem_valid_o     (mem_valid_w),
    .mem_write_o     (mem_write_unused_w),
    .mem_size_o      (mem_size_unused_w),
    .load_unsigned_o (load_unsigned_unused_w),
    .csr_valid_o     (csr_valid_w),
    .csr_op_o        (csr_op_unused_w),
    .csr_use_imm_o   (csr_use_imm_unused_w),
    .csr_addr_o      (csr_addr_unused_w),
    .system_op_o     (system_op_unused_w)
);

regfile u_regfile (
    .clk        (clk),
    .rst_n      (rst_n),
    .rs1_idx_i  (rs1_idx_o),
    .rs2_idx_i  (rs2_idx_o),
    .rs1_data_o (rs1_data_o),
    .rs2_data_o (rs2_data_o),
    .rd_we_i    (commit_rd_we_o),
    .rd_idx_i   (commit_rd_idx_o),
    .rd_data_i  (commit_rd_data_o)
);

exu u_exu (
    .pc_i         (pc_o),
    .rs1_data_i   (rs1_data_o),
    .rs2_data_i   (rs2_data_o),
    .imm_i        (imm_o),
    .op1_sel_i    (op1_sel_w),
    .op2_sel_i    (op2_sel_w),
    .alu_op_i     (alu_op_w),
    .ctrl_flow_i  (ctrl_flow_o),
    .branch_funct3_i (branch_funct3_o),
    .op1_data_o   (op1_data_o),
    .op2_data_o   (op2_data_o),
    .alu_result_o (alu_result_o),
    .cmp_eq_o     (cmp_eq_o),
    .cmp_lt_o     (cmp_lt_o),
    .cmp_ltu_o    (cmp_ltu_o),
    .ctrl_flow_taken_o (ctrl_flow_taken_o),
    .ctrl_flow_target_o (ctrl_flow_target_o),
    .instr_addr_misaligned_o (instr_addr_misaligned_o)
);

assign valid_o         = idu_valid_w && !mem_valid_w && !csr_valid_w &&
                         (system_op_unused_w == `RV_SYSTEM_OP_NONE);
assign illegal_instr_o = idu_illegal_instr_w || mem_valid_w || csr_valid_w ||
                         (system_op_unused_w != `RV_SYSTEM_OP_NONE);
assign commit_valid_o  = valid_o && !illegal_instr_o && !instr_addr_misaligned_o;

wbu u_wbu (
    .rd_we_i      (rd_we_dec_w && commit_valid_o),
    .rd_idx_i     (rd_idx_o),
    .alu_result_i (alu_result_o),
    .rd_we_o      (commit_rd_we_o),
    .rd_idx_o     (commit_rd_idx_o),
    .rd_data_o    (commit_rd_data_o)
);

endmodule
