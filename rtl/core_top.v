`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module core_top #(
    parameter XLEN = `RV_XLEN
) (
    input                        clk,
    input                        rst_n,
    input                        ext_irq_i,
    input                        timer_irq_i,
    input                        soft_irq_i,
    input  [63:0]                time_i,

    output                       imem_req_o,
    output [XLEN-1:0]            imem_addr_o,
    input                        imem_ready_i,
    input  [XLEN-1:0]            imem_rdata_i,
    input                        imem_err_i,

    output                       dmem_req_o,
    output                       dmem_wen_o,
    output [XLEN-1:0]            dmem_addr_o,
    output [XLEN-1:0]            dmem_wdata_o,
    output [3:0]                 dmem_wmask_o,
    input                        dmem_ready_i,
    input  [XLEN-1:0]            dmem_rdata_i,
    input                        dmem_err_i,

    output                       commit_valid_o,
    output [XLEN-1:0]            commit_pc_o,
    output [XLEN-1:0]            commit_instr_o,
    output                       commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0]  commit_rd_idx_o,
    output [XLEN-1:0]            commit_rd_data_o,
    output                       trap_taken_o,
    output [XLEN-1:0]            trap_mcause_o
);

// -----------------------------------------------------------------------------
// Phase 7 system-level core integration
// -----------------------------------------------------------------------------
// This top-level is the first closed-loop integration of the core pipeline
// slices built in earlier phases. It keeps the architectural execution model
// intentionally simple:
// - At most one architectural instruction is active at a time
// - IMEM is only queried when there is no held instruction waiting on DMEM
// - A load/store instruction is held locally while the DMEM response is pending
// - Interrupt sampling follows the Phase 6 rules:
//   * instruction boundary only
//   * no preemption during a waiting load/store
//   * pure IMEM wait may enter trap directly
//
// The top-level also exposes the minimal commit/trap signals required by the
// Phase 7 DiffTest harness.

reg                       instr_valid_r;
reg  [XLEN-1:0]           instr_r;

wire [XLEN-1:0]           instr_exec_w;
wire                       instr_active_w;
wire                       imem_wait_w;
wire                       imem_fault_w;
wire                       ifu_stall_w;
wire                       interrupt_sample_w;

wire                       idu_valid_w;
wire                       idu_illegal_instr_w;
wire [`RV_GPR_ADDR_W-1:0]  rs1_idx_w;
wire [`RV_GPR_ADDR_W-1:0]  rs2_idx_w;
wire [`RV_GPR_ADDR_W-1:0]  rd_idx_w;
wire [`RV_XLEN-1:0]        imm_w;
wire [`RV_OP1_SEL_W-1:0]   op1_sel_w;
wire [`RV_OP2_SEL_W-1:0]   op2_sel_w;
wire [`RV_ALU_OP_W-1:0]    alu_op_w;
wire                       rd_we_dec_w;
wire [`RV_CTRL_FLOW_W-1:0] ctrl_flow_w;
wire [2:0]                 branch_funct3_w;
wire                       mem_valid_w;
wire                       mem_write_w;
wire [`RV_MEM_SIZE_W-1:0]  mem_size_w;
wire                       load_unsigned_w;
wire                       csr_valid_w;
wire [`RV_CSR_OP_W-1:0]    csr_op_w;
wire                       csr_use_imm_w;
wire [`RV_CSR_ADDR_W-1:0]  csr_addr_w;
wire [`RV_SYSTEM_OP_W-1:0] system_op_w;

wire [XLEN-1:0]            pc_w;
wire [XLEN-1:0]            seq_pc_w;
wire [XLEN-1:0]            next_pc_w;
wire [XLEN-1:0]            rs1_data_w;
wire [XLEN-1:0]            rs2_data_w;
wire [XLEN-1:0]            op1_data_unused_w;
wire [XLEN-1:0]            op2_data_unused_w;
wire [XLEN-1:0]            alu_result_w;
wire                       cmp_eq_unused_w;
wire                       cmp_lt_unused_w;
wire                       cmp_ltu_unused_w;
wire                       ctrl_flow_taken_w;
wire [XLEN-1:0]            ctrl_flow_target_w;
wire                       instr_addr_misaligned_w;

wire                       lsu_stall_w;
wire                       lsu_resp_valid_w;
wire [XLEN-1:0]            load_data_w;
wire                       load_addr_misaligned_w;
wire                       store_addr_misaligned_w;
wire                       load_access_fault_w;
wire                       store_access_fault_w;
wire [XLEN-1:0]            fault_addr_w;

wire [XLEN-1:0]            csr_rdata_w;
wire                       csr_illegal_w;
wire                       trap_taken_w;
wire [XLEN-1:0]            trap_target_w;
wire                       interrupt_taken_w;
wire [4:0]                 interrupt_cause_w;
wire                       mret_taken_w;
wire [XLEN-1:0]            mret_target_w;
wire [XLEN-1:0]            mstatus_unused_w;
wire [XLEN-1:0]            misa_unused_w;
wire [XLEN-1:0]            mie_unused_w;
wire [XLEN-1:0]            mip_unused_w;
wire [XLEN-1:0]            mtvec_unused_w;
wire [XLEN-1:0]            mepc_unused_w;
wire [XLEN-1:0]            mcause_unused_w;
wire [XLEN-1:0]            mtval_unused_w;
wire [XLEN-1:0]            mscratch_unused_w;

wire                       mem_success_w;
wire                       exception_trap_valid_w;
wire [4:0]                 exception_trap_cause_w;
wire [XLEN-1:0]            exception_trap_tval_w;
wire                       normal_commit_w;
wire [XLEN-1:0]            next_arch_pc_w;
wire                       redirect_valid_w;
wire [XLEN-1:0]            redirect_target_w;
wire                       csr_rd_we_w;
wire                       alu_rd_we_w;
wire [`RV_GPR_ADDR_W-1:0]  alu_rd_idx_w;
wire [XLEN-1:0]            alu_rd_data_w;

assign instr_exec_w   = instr_valid_r ? instr_r : imem_rdata_i;
assign instr_active_w = instr_valid_r || imem_ready_i;
assign imem_wait_w    = !instr_valid_r && !imem_ready_i;
assign imem_fault_w   = !instr_valid_r && imem_ready_i && imem_err_i;

assign imem_req_o  = !instr_valid_r && !lsu_stall_w;
assign imem_addr_o = pc_w;

ifu u_ifu (
    .clk               (clk),
    .rst_n             (rst_n),
    .stall_i           (ifu_stall_w),
    .redirect_valid_i  (redirect_valid_w),
    .redirect_fault_i  (1'b0),
    .redirect_target_i (redirect_target_w),
    .pc_o              (pc_w),
    .seq_pc_o          (seq_pc_w),
    .next_pc_o         (next_pc_w)
);

idu u_idu (
    .instr_i          (instr_exec_w),
    .valid_o          (idu_valid_w),
    .illegal_instr_o  (idu_illegal_instr_w),
    .rs1_idx_o        (rs1_idx_w),
    .rs2_idx_o        (rs2_idx_w),
    .rd_idx_o         (rd_idx_w),
    .imm_o            (imm_w),
    .op1_sel_o        (op1_sel_w),
    .op2_sel_o        (op2_sel_w),
    .alu_op_o         (alu_op_w),
    .rd_we_o          (rd_we_dec_w),
    .ctrl_flow_o      (ctrl_flow_w),
    .branch_funct3_o  (branch_funct3_w),
    .mem_valid_o      (mem_valid_w),
    .mem_write_o      (mem_write_w),
    .mem_size_o       (mem_size_w),
    .load_unsigned_o  (load_unsigned_w),
    .csr_valid_o      (csr_valid_w),
    .csr_op_o         (csr_op_w),
    .csr_use_imm_o    (csr_use_imm_w),
    .csr_addr_o       (csr_addr_w),
    .system_op_o      (system_op_w)
);

regfile u_regfile (
    .clk        (clk),
    .rst_n      (rst_n),
    .rs1_idx_i  (rs1_idx_w),
    .rs2_idx_i  (rs2_idx_w),
    .rs1_data_o (rs1_data_w),
    .rs2_data_o (rs2_data_w),
    .rd_we_i    (commit_rd_we_o),
    .rd_idx_i   (commit_rd_idx_o),
    .rd_data_i  (commit_rd_data_o)
);

exu u_exu (
    .pc_i                    (pc_w),
    .rs1_data_i              (rs1_data_w),
    .rs2_data_i              (rs2_data_w),
    .imm_i                   (imm_w),
    .op1_sel_i               (op1_sel_w),
    .op2_sel_i               (op2_sel_w),
    .alu_op_i                (alu_op_w),
    .ctrl_flow_i             (ctrl_flow_w),
    .branch_funct3_i         (branch_funct3_w),
    .op1_data_o              (op1_data_unused_w),
    .op2_data_o              (op2_data_unused_w),
    .alu_result_o            (alu_result_w),
    .cmp_eq_o                (cmp_eq_unused_w),
    .cmp_lt_o                (cmp_lt_unused_w),
    .cmp_ltu_o               (cmp_ltu_unused_w),
    .ctrl_flow_taken_o       (ctrl_flow_taken_w),
    .ctrl_flow_target_o      (ctrl_flow_target_w),
    .instr_addr_misaligned_o (instr_addr_misaligned_w)
);

lsu u_lsu (
    .mem_valid_i               (instr_active_w && mem_valid_w),
    .mem_write_i               (mem_write_w),
    .mem_size_i                (mem_size_w),
    .load_unsigned_i           (load_unsigned_w),
    .addr_i                    (alu_result_w),
    .store_data_i              (rs2_data_w),
    .dmem_ready_i              (dmem_ready_i),
    .dmem_rdata_i              (dmem_rdata_i),
    .dmem_err_i                (dmem_err_i),
    .dmem_req_o                (dmem_req_o),
    .dmem_wen_o                (dmem_wen_o),
    .dmem_addr_o               (dmem_addr_o),
    .dmem_wdata_o              (dmem_wdata_o),
    .dmem_wmask_o              (dmem_wmask_o),
    .stall_o                   (lsu_stall_w),
    .resp_valid_o              (lsu_resp_valid_w),
    .load_data_o               (load_data_w),
    .load_addr_misaligned_o    (load_addr_misaligned_w),
    .store_addr_misaligned_o   (store_addr_misaligned_w),
    .load_access_fault_o       (load_access_fault_w),
    .store_access_fault_o      (store_access_fault_w),
    .fault_addr_o              (fault_addr_w)
);

csr_trap u_csr_trap (
    .clk               (clk),
    .rst_n             (rst_n),
    .soft_irq_i        (soft_irq_i),
    .timer_irq_i       (timer_irq_i),
    .ext_irq_i         (ext_irq_i),
    .csr_valid_i       (instr_active_w && csr_valid_w),
    .csr_op_i          (csr_op_w),
    .csr_use_imm_i     (csr_use_imm_w),
    .csr_addr_i        (csr_addr_w),
    .rs1_idx_i         (rs1_idx_w),
    .rs1_data_i        (rs1_data_w),
    .trap_valid_i      (exception_trap_valid_w),
    .trap_cause_i      (exception_trap_cause_w),
    .trap_tval_i       (exception_trap_tval_w),
    .trap_pc_i         (pc_w),
    .interrupt_sample_i(interrupt_sample_w),
    .interrupt_pc_i    (next_arch_pc_w),
    .time_i            (time_i),
    .commit_valid_i    (normal_commit_w),
    .mret_valid_i      (normal_commit_w && (system_op_w == `RV_SYSTEM_OP_MRET)),
    .csr_rdata_o       (csr_rdata_w),
    .illegal_access_o  (csr_illegal_w),
    .trap_taken_o      (trap_taken_w),
    .trap_target_o     (trap_target_w),
    .interrupt_taken_o (interrupt_taken_w),
    .interrupt_cause_o (interrupt_cause_w),
    .mret_taken_o      (mret_taken_w),
    .mret_target_o     (mret_target_w),
    .mstatus_o         (mstatus_unused_w),
    .misa_o            (misa_unused_w),
    .mie_o             (mie_unused_w),
    .mip_o             (mip_unused_w),
    .mtvec_o           (mtvec_unused_w),
    .mepc_o            (mepc_unused_w),
    .mcause_o          (mcause_unused_w),
    .mtval_o           (mtval_unused_w),
    .mscratch_o        (mscratch_unused_w)
);

wbu u_wbu (
    .rd_we_i      (rd_we_dec_w && normal_commit_w && !mem_valid_w && !csr_valid_w &&
                   (system_op_w == `RV_SYSTEM_OP_NONE)),
    .rd_idx_i     (rd_idx_w),
    .alu_result_i (alu_result_w),
    .rd_we_o      (alu_rd_we_w),
    .rd_idx_o     (alu_rd_idx_w),
    .rd_data_o    (alu_rd_data_w)
);

assign mem_success_w = mem_valid_w && lsu_resp_valid_w &&
                       !load_addr_misaligned_w && !store_addr_misaligned_w &&
                       !load_access_fault_w && !store_access_fault_w;

assign exception_trap_valid_w = imem_fault_w ||
                                (instr_active_w && (idu_illegal_instr_w || (csr_valid_w && csr_illegal_w))) ||
                                (instr_active_w && (system_op_w == `RV_SYSTEM_OP_ECALL)) ||
                                (instr_active_w && (system_op_w == `RV_SYSTEM_OP_EBREAK)) ||
                                (instr_active_w && instr_addr_misaligned_w) ||
                                load_addr_misaligned_w ||
                                load_access_fault_w ||
                                store_addr_misaligned_w ||
                                store_access_fault_w;

assign exception_trap_cause_w = imem_fault_w ? `RV_EXC_INST_ACCESS_FAULT :
                                (instr_active_w && (idu_illegal_instr_w || (csr_valid_w && csr_illegal_w))) ?
                                `RV_EXC_ILLEGAL_INSTR :
                                ((system_op_w == `RV_SYSTEM_OP_ECALL) && instr_active_w) ? `RV_EXC_ECALL_MMODE :
                                ((system_op_w == `RV_SYSTEM_OP_EBREAK) && instr_active_w) ? `RV_EXC_BREAKPOINT :
                                (instr_addr_misaligned_w && instr_active_w) ? `RV_EXC_INST_ADDR_MISALIGNED :
                                load_addr_misaligned_w ? `RV_EXC_LOAD_ADDR_MISALIGNED :
                                load_access_fault_w ? `RV_EXC_LOAD_ACCESS_FAULT :
                                store_addr_misaligned_w ? `RV_EXC_STORE_ADDR_MISALIGNED :
                                `RV_EXC_STORE_ACCESS_FAULT;

assign exception_trap_tval_w = imem_fault_w ? pc_w :
                               (instr_active_w && (idu_illegal_instr_w || (csr_valid_w && csr_illegal_w))) ?
                               instr_exec_w :
                               (instr_addr_misaligned_w && instr_active_w) ? ctrl_flow_target_w :
                               load_addr_misaligned_w ? fault_addr_w :
                               load_access_fault_w ? fault_addr_w :
                               store_addr_misaligned_w ? fault_addr_w :
                               store_access_fault_w ? fault_addr_w :
                               {XLEN{1'b0}};

assign normal_commit_w = instr_active_w && !imem_fault_w && !exception_trap_valid_w &&
                         (!mem_valid_w || mem_success_w);

assign next_arch_pc_w = imem_wait_w ? pc_w :
                        ((system_op_w == `RV_SYSTEM_OP_MRET) && normal_commit_w) ? mret_target_w :
                        (normal_commit_w && ctrl_flow_taken_w && !instr_addr_misaligned_w &&
                         (system_op_w == `RV_SYSTEM_OP_NONE)) ? ctrl_flow_target_w :
                        seq_pc_w;

assign interrupt_sample_w = normal_commit_w || imem_wait_w;
assign ifu_stall_w        = lsu_stall_w || (imem_wait_w && !trap_taken_w);

assign redirect_valid_w = trap_taken_w || mret_taken_w ||
                          (normal_commit_w && ctrl_flow_taken_w &&
                           !instr_addr_misaligned_w && (system_op_w == `RV_SYSTEM_OP_NONE));
assign redirect_target_w = trap_taken_w ? trap_target_w :
                           mret_taken_w ? mret_target_w :
                           ctrl_flow_target_w;

assign csr_rd_we_w = normal_commit_w && csr_valid_w && (rd_idx_w != {`RV_GPR_ADDR_W{1'b0}});

assign commit_valid_o = normal_commit_w;
assign commit_pc_o    = commit_valid_o ? pc_w : {XLEN{1'b0}};
assign commit_instr_o = commit_valid_o ? instr_exec_w : {XLEN{1'b0}};

assign commit_rd_we_o = mem_valid_w ? (mem_success_w && !mem_write_w &&
                                       (rd_idx_w != {`RV_GPR_ADDR_W{1'b0}})) :
                        csr_rd_we_w ? 1'b1 :
                        alu_rd_we_w;
assign commit_rd_idx_o = mem_valid_w ? rd_idx_w :
                         csr_rd_we_w ? rd_idx_w :
                         alu_rd_idx_w;
assign commit_rd_data_o = mem_valid_w ? load_data_w :
                          csr_rd_we_w ? csr_rdata_w :
                          alu_rd_data_w;

assign trap_taken_o  = trap_taken_w;
assign trap_mcause_o = trap_taken_w ?
                       (interrupt_taken_w ? ({32'h8000_0000} | {{27{1'b0}}, interrupt_cause_w}) :
                        {{27{1'b0}}, exception_trap_cause_w}) :
                       {XLEN{1'b0}};

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        instr_valid_r <= 1'b0;
        instr_r       <= {XLEN{1'b0}};
    end else begin
        if (lsu_stall_w) begin
            instr_valid_r <= 1'b1;
            if (!instr_valid_r) begin
                instr_r <= imem_rdata_i;
            end
        end else begin
            instr_valid_r <= 1'b0;
            if (!instr_valid_r && imem_ready_i) begin
                instr_r <= imem_rdata_i;
            end
        end
    end
end

endmodule
