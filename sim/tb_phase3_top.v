`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module tb_phase3_top (
    input                        clk,
    input                        rst_n,
    input  [31:0]                instr_i,
    input                        dmem_ready_i,
    input  [31:0]                dmem_rdata_i,
    input                        dmem_err_i,
    output [31:0]                pc_o,
    output [31:0]                seq_pc_o,
    output [31:0]                next_pc_o,
    output                       valid_o,
    output                       illegal_instr_o,
    output [`RV_GPR_ADDR_W-1:0]  rs1_idx_o,
    output [`RV_GPR_ADDR_W-1:0]  rs2_idx_o,
    output [`RV_GPR_ADDR_W-1:0]  rd_idx_o,
    output [`RV_XLEN-1:0]        imm_o,
    output [`RV_XLEN-1:0]        rs1_data_o,
    output [`RV_XLEN-1:0]        rs2_data_o,
    output [`RV_XLEN-1:0]        alu_result_o,
    output                       mem_valid_o,
    output                       mem_write_o,
    output [`RV_MEM_SIZE_W-1:0]  mem_size_o,
    output                       load_unsigned_o,
    output                       dmem_req_o,
    output                       dmem_wen_o,
    output [31:0]                dmem_addr_o,
    output [31:0]                dmem_wdata_o,
    output [3:0]                 dmem_wmask_o,
    output                       lsu_stall_o,
    output [31:0]                load_data_o,
    output                       load_addr_misaligned_o,
    output                       store_addr_misaligned_o,
    output                       load_access_fault_o,
    output                       store_access_fault_o,
    output [31:0]                fault_addr_o,
    output                       commit_valid_o,
    output                       commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0]  commit_rd_idx_o,
    output [`RV_XLEN-1:0]        commit_rd_data_o
);

wire [`RV_OP1_SEL_W-1:0]   op1_sel_w;
wire [`RV_OP2_SEL_W-1:0]   op2_sel_w;
wire [`RV_ALU_OP_W-1:0]    alu_op_w;
wire                       rd_we_dec_w;
wire [`RV_CTRL_FLOW_W-1:0] ctrl_flow_w;
wire [2:0]                 branch_funct3_w;
wire                       idu_valid_w;
wire                       idu_illegal_instr_w;
wire [`RV_XLEN-1:0]        op1_data_unused_w;
wire [`RV_XLEN-1:0]        op2_data_unused_w;
wire                       cmp_eq_unused_w;
wire                       cmp_lt_unused_w;
wire                       cmp_ltu_unused_w;
wire                       ctrl_flow_taken_w;
wire [`RV_XLEN-1:0]        ctrl_flow_target_w;
wire                       instr_addr_misaligned_w;
wire                       lsu_resp_valid_w;
wire                       mem_fault_w;
wire                       mem_success_w;
wire                       wbu_rd_we_w;
wire [`RV_GPR_ADDR_W-1:0]  wbu_rd_idx_w;
wire [`RV_XLEN-1:0]        wbu_rd_data_w;
wire                       commit_rd_we_mem_w;
wire                       csr_valid_w;
wire [`RV_CSR_OP_W-1:0]    csr_op_unused_w;
wire                       csr_use_imm_unused_w;
wire [`RV_CSR_ADDR_W-1:0]  csr_addr_unused_w;
wire [`RV_SYSTEM_OP_W-1:0] system_op_unused_w;

ifu u_ifu (
    .clk               (clk),
    .rst_n             (rst_n),
    .stall_i           (lsu_stall_o),
    .redirect_valid_i  (ctrl_flow_taken_w),
    .redirect_fault_i  (instr_addr_misaligned_w),
    .redirect_target_i (ctrl_flow_target_w),
    .pc_o              (pc_o),
    .seq_pc_o          (seq_pc_o),
    .next_pc_o         (next_pc_o)
);

idu u_idu (
    .instr_i          (instr_i),
    .valid_o          (idu_valid_w),
    .illegal_instr_o  (idu_illegal_instr_w),
    .rs1_idx_o        (rs1_idx_o),
    .rs2_idx_o        (rs2_idx_o),
    .rd_idx_o         (rd_idx_o),
    .imm_o            (imm_o),
    .op1_sel_o        (op1_sel_w),
    .op2_sel_o        (op2_sel_w),
    .alu_op_o         (alu_op_w),
    .rd_we_o          (rd_we_dec_w),
    .ctrl_flow_o      (ctrl_flow_w),
    .branch_funct3_o  (branch_funct3_w),
    .mem_valid_o      (mem_valid_o),
    .mem_write_o      (mem_write_o),
    .mem_size_o       (mem_size_o),
    .load_unsigned_o  (load_unsigned_o),
    .csr_valid_o      (csr_valid_w),
    .csr_op_o         (csr_op_unused_w),
    .csr_use_imm_o    (csr_use_imm_unused_w),
    .csr_addr_o       (csr_addr_unused_w),
    .system_op_o      (system_op_unused_w)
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
    .pc_i                      (pc_o),
    .rs1_data_i                (rs1_data_o),
    .rs2_data_i                (rs2_data_o),
    .imm_i                     (imm_o),
    .op1_sel_i                 (op1_sel_w),
    .op2_sel_i                 (op2_sel_w),
    .alu_op_i                  (alu_op_w),
    .ctrl_flow_i               (ctrl_flow_w),
    .branch_funct3_i           (branch_funct3_w),
    .op1_data_o                (op1_data_unused_w),
    .op2_data_o                (op2_data_unused_w),
    .alu_result_o              (alu_result_o),
    .cmp_eq_o                  (cmp_eq_unused_w),
    .cmp_lt_o                  (cmp_lt_unused_w),
    .cmp_ltu_o                 (cmp_ltu_unused_w),
    .ctrl_flow_taken_o         (ctrl_flow_taken_w),
    .ctrl_flow_target_o        (ctrl_flow_target_w),
    .instr_addr_misaligned_o   (instr_addr_misaligned_w)
);

lsu u_lsu (
    .mem_valid_i               (mem_valid_o),
    .mem_write_i               (mem_write_o),
    .mem_size_i                (mem_size_o),
    .load_unsigned_i           (load_unsigned_o),
    .addr_i                    (alu_result_o),
    .store_data_i              (rs2_data_o),
    .dmem_ready_i              (dmem_ready_i),
    .dmem_rdata_i              (dmem_rdata_i),
    .dmem_err_i                (dmem_err_i),
    .dmem_req_o                (dmem_req_o),
    .dmem_wen_o                (dmem_wen_o),
    .dmem_addr_o               (dmem_addr_o),
    .dmem_wdata_o              (dmem_wdata_o),
    .dmem_wmask_o              (dmem_wmask_o),
    .stall_o                   (lsu_stall_o),
    .resp_valid_o              (lsu_resp_valid_w),
    .load_data_o               (load_data_o),
    .load_addr_misaligned_o    (load_addr_misaligned_o),
    .store_addr_misaligned_o   (store_addr_misaligned_o),
    .load_access_fault_o       (load_access_fault_o),
    .store_access_fault_o      (store_access_fault_o),
    .fault_addr_o              (fault_addr_o)
);

wbu u_wbu (
    .rd_we_i      (rd_we_dec_w && valid_o && !illegal_instr_o && !instr_addr_misaligned_w && !mem_valid_o),
    .rd_idx_i     (rd_idx_o),
    .alu_result_i (alu_result_o),
    .rd_we_o      (wbu_rd_we_w),
    .rd_idx_o     (wbu_rd_idx_w),
    .rd_data_o    (wbu_rd_data_w)
);

assign mem_fault_w        = load_addr_misaligned_o || store_addr_misaligned_o ||
                            load_access_fault_o || store_access_fault_o;
assign mem_success_w      = mem_valid_o && lsu_resp_valid_w && !mem_fault_w;
assign valid_o            = idu_valid_w && !csr_valid_w &&
                            (system_op_unused_w == `RV_SYSTEM_OP_NONE);
assign illegal_instr_o    = idu_illegal_instr_w || csr_valid_w ||
                            (system_op_unused_w != `RV_SYSTEM_OP_NONE);
assign commit_valid_o     = (valid_o && !illegal_instr_o && !instr_addr_misaligned_w && !mem_valid_o) ||
                            (valid_o && !illegal_instr_o && !instr_addr_misaligned_w && mem_success_w);
assign commit_rd_we_mem_w = mem_success_w && !mem_write_o && (rd_idx_o != {`RV_GPR_ADDR_W{1'b0}});
assign commit_rd_we_o     = mem_valid_o ? commit_rd_we_mem_w : wbu_rd_we_w;
assign commit_rd_idx_o    = mem_valid_o ? rd_idx_o : wbu_rd_idx_w;
assign commit_rd_data_o   = mem_valid_o ? load_data_o : wbu_rd_data_w;

endmodule
