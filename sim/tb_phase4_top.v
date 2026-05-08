`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module tb_phase4_top (
    input                        clk,
    input                        rst_n,
    input  [31:0]                pc_i,
    input  [31:0]                instr_i,
    input                        soft_irq_i,
    input                        timer_irq_i,
    input                        ext_irq_i,
    output                       valid_o,
    output                       illegal_instr_o,
    output                       csr_valid_o,
    output                       csr_illegal_o,
    output [`RV_GPR_ADDR_W-1:0]  rs1_idx_o,
    output [`RV_GPR_ADDR_W-1:0]  rs2_idx_o,
    output [`RV_GPR_ADDR_W-1:0]  rd_idx_o,
    output [`RV_CSR_ADDR_W-1:0]  csr_addr_o,
    output [`RV_XLEN-1:0]        rs1_data_o,
    output [`RV_XLEN-1:0]        csr_rdata_o,
    output [`RV_XLEN-1:0]        alu_result_o,
    output [`RV_XLEN-1:0]        mstatus_o,
    output [`RV_XLEN-1:0]        misa_o,
    output [`RV_XLEN-1:0]        mie_o,
    output [`RV_XLEN-1:0]        mip_o,
    output [`RV_XLEN-1:0]        mtvec_o,
    output [`RV_XLEN-1:0]        mepc_o,
    output [`RV_XLEN-1:0]        mcause_o,
    output [`RV_XLEN-1:0]        mtval_o,
    output [`RV_XLEN-1:0]        mscratch_o,
    output                       commit_valid_o,
    output                       commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0]  commit_rd_idx_o,
    output [`RV_XLEN-1:0]        commit_rd_data_o
);

wire                       idu_valid_w;
wire                       idu_illegal_instr_w;
wire [`RV_XLEN-1:0]        imm_w;
wire [`RV_OP1_SEL_W-1:0]   op1_sel_w;
wire [`RV_OP2_SEL_W-1:0]   op2_sel_w;
wire [`RV_ALU_OP_W-1:0]    alu_op_w;
wire                       rd_we_dec_w;
wire [`RV_CTRL_FLOW_W-1:0] ctrl_flow_w;
wire [2:0]                 branch_funct3_w;
wire                       mem_valid_w;
wire                       mem_write_unused_w;
wire [`RV_MEM_SIZE_W-1:0]  mem_size_unused_w;
wire                       load_unsigned_unused_w;
wire [`RV_CSR_OP_W-1:0]    csr_op_w;
wire                       csr_use_imm_w;
wire [`RV_SYSTEM_OP_W-1:0] system_op_unused_w;
wire [`RV_XLEN-1:0]        rs2_data_unused_w;
wire [`RV_XLEN-1:0]        op1_data_unused_w;
wire [`RV_XLEN-1:0]        op2_data_unused_w;
wire                       cmp_eq_unused_w;
wire                       cmp_lt_unused_w;
wire                       cmp_ltu_unused_w;
wire                       ctrl_flow_taken_unused_w;
wire [`RV_XLEN-1:0]        ctrl_flow_target_unused_w;
wire                       instr_addr_misaligned_unused_w;
wire                       trap_taken_unused_w;
wire [`RV_XLEN-1:0]        trap_target_unused_w;
wire                       interrupt_taken_unused_w;
wire [4:0]                 interrupt_cause_unused_w;
wire                       mret_taken_unused_w;
wire [`RV_XLEN-1:0]        mret_target_unused_w;
wire                       wbu_rd_we_w;
wire [`RV_GPR_ADDR_W-1:0]  wbu_rd_idx_w;
wire [`RV_XLEN-1:0]        wbu_rd_data_w;

idu u_idu (
    .instr_i          (instr_i),
    .valid_o          (idu_valid_w),
    .illegal_instr_o  (idu_illegal_instr_w),
    .rs1_idx_o        (rs1_idx_o),
    .rs2_idx_o        (rs2_idx_o),
    .rd_idx_o         (rd_idx_o),
    .imm_o            (imm_w),
    .op1_sel_o        (op1_sel_w),
    .op2_sel_o        (op2_sel_w),
    .alu_op_o         (alu_op_w),
    .rd_we_o          (rd_we_dec_w),
    .ctrl_flow_o      (ctrl_flow_w),
    .branch_funct3_o  (branch_funct3_w),
    .mem_valid_o      (mem_valid_w),
    .mem_write_o      (mem_write_unused_w),
    .mem_size_o       (mem_size_unused_w),
    .load_unsigned_o  (load_unsigned_unused_w),
    .csr_valid_o      (csr_valid_o),
    .csr_op_o         (csr_op_w),
    .csr_use_imm_o    (csr_use_imm_w),
    .csr_addr_o       (csr_addr_o),
    .system_op_o      (system_op_unused_w)
);

regfile u_regfile (
    .clk        (clk),
    .rst_n      (rst_n),
    .rs1_idx_i  (rs1_idx_o),
    .rs2_idx_i  (rs2_idx_o),
    .rs1_data_o (rs1_data_o),
    .rs2_data_o (rs2_data_unused_w),
    .rd_we_i    (commit_rd_we_o),
    .rd_idx_i   (commit_rd_idx_o),
    .rd_data_i  (commit_rd_data_o)
);

exu u_exu (
    .pc_i                      (pc_i),
    .rs1_data_i                (rs1_data_o),
    .rs2_data_i                ({`RV_XLEN{1'b0}}),
    .imm_i                     (imm_w),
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
    .ctrl_flow_taken_o         (ctrl_flow_taken_unused_w),
    .ctrl_flow_target_o        (ctrl_flow_target_unused_w),
    .instr_addr_misaligned_o   (instr_addr_misaligned_unused_w)
);

csr_trap u_csr_trap (
    .clk              (clk),
    .rst_n            (rst_n),
    .soft_irq_i       (soft_irq_i),
    .timer_irq_i      (timer_irq_i),
    .ext_irq_i        (ext_irq_i),
    .csr_valid_i      (csr_valid_o),
    .csr_op_i         (csr_op_w),
    .csr_use_imm_i    (csr_use_imm_w),
    .csr_addr_i       (csr_addr_o),
    .rs1_idx_i        (rs1_idx_o),
    .rs1_data_i       (rs1_data_o),
    .trap_valid_i     (1'b0),
    .trap_cause_i     (5'b0),
    .trap_tval_i      ({`RV_XLEN{1'b0}}),
    .trap_pc_i        ({`RV_XLEN{1'b0}}),
    .interrupt_sample_i(1'b0),
    .interrupt_pc_i   ({`RV_XLEN{1'b0}}),
    .time_i           (64'b0),
    .commit_valid_i   (commit_valid_o),
    .mret_valid_i     (1'b0),
    .csr_rdata_o      (csr_rdata_o),
    .illegal_access_o (csr_illegal_o),
    .trap_taken_o     (trap_taken_unused_w),
    .trap_target_o    (trap_target_unused_w),
    .interrupt_taken_o(interrupt_taken_unused_w),
    .interrupt_cause_o(interrupt_cause_unused_w),
    .mret_taken_o     (mret_taken_unused_w),
    .mret_target_o    (mret_target_unused_w),
    .mstatus_o        (mstatus_o),
    .misa_o           (misa_o),
    .mie_o            (mie_o),
    .mip_o            (mip_o),
    .mtvec_o          (mtvec_o),
    .mepc_o           (mepc_o),
    .mcause_o         (mcause_o),
    .mtval_o          (mtval_o),
    .mscratch_o       (mscratch_o)
);

wbu u_wbu (
    .rd_we_i      (rd_we_dec_w && valid_o && !illegal_instr_o && !csr_valid_o),
    .rd_idx_i     (rd_idx_o),
    .alu_result_i (alu_result_o),
    .rd_we_o      (wbu_rd_we_w),
    .rd_idx_o     (wbu_rd_idx_w),
    .rd_data_o    (wbu_rd_data_w)
);

assign valid_o          = idu_valid_w && !mem_valid_w && (ctrl_flow_w == `RV_CTRL_FLOW_NONE) &&
                          (system_op_unused_w == `RV_SYSTEM_OP_NONE);
assign illegal_instr_o  = idu_illegal_instr_w || mem_valid_w ||
                          (ctrl_flow_w != `RV_CTRL_FLOW_NONE) || (csr_valid_o && csr_illegal_o) ||
                          (system_op_unused_w != `RV_SYSTEM_OP_NONE);
assign commit_valid_o   = valid_o && !illegal_instr_o;
assign commit_rd_we_o   = csr_valid_o ? (commit_valid_o && (rd_idx_o != {`RV_GPR_ADDR_W{1'b0}})) : wbu_rd_we_w;
assign commit_rd_idx_o  = csr_valid_o ? rd_idx_o : wbu_rd_idx_w;
assign commit_rd_data_o = csr_valid_o ? csr_rdata_o : wbu_rd_data_w;

endmodule
