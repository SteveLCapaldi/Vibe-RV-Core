`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module exu #(
    parameter XLEN = `RV_XLEN
) (
    input  [XLEN-1:0]              pc_i,
    input  [XLEN-1:0]              rs1_data_i,
    input  [XLEN-1:0]              rs2_data_i,
    input  [XLEN-1:0]              imm_i,
    input  [`RV_OP1_SEL_W-1:0]     op1_sel_i,
    input  [`RV_OP2_SEL_W-1:0]     op2_sel_i,
    input  [`RV_ALU_OP_W-1:0]      alu_op_i,
    input  [`RV_CTRL_FLOW_W-1:0]   ctrl_flow_i,
    input  [2:0]                   branch_funct3_i,
    output [XLEN-1:0]              op1_data_o,
    output [XLEN-1:0]              op2_data_o,
    output [XLEN-1:0]              alu_result_o,
    output                         cmp_eq_o,
    output                         cmp_lt_o,
    output                         cmp_ltu_o,
    output                         ctrl_flow_taken_o,
    output [XLEN-1:0]              ctrl_flow_target_o,
    output                         instr_addr_misaligned_o
);

reg [XLEN-1:0] alu_result_r;
reg            branch_taken_r;

wire [XLEN-1:0] seq_pc_w;
wire [XLEN-1:0] jal_target_w;
wire [XLEN-1:0] jalr_target_w;
wire [XLEN-1:0] branch_target_w;

assign op1_data_o = (op1_sel_i == `RV_OP1_SEL_PC)   ? pc_i :
                    (op1_sel_i == `RV_OP1_SEL_ZERO) ? {XLEN{1'b0}} :
                                                      rs1_data_i;

assign op2_data_o = (op2_sel_i == `RV_OP2_SEL_IMM) ? imm_i : rs2_data_i;

// These compare results are exported even in Phase 1 so later branch support
// can reuse the same data-path primitives and the tests can validate the basic
// signed/unsigned comparison semantics now.
assign cmp_eq_o  = (op1_data_o == op2_data_o);
assign cmp_lt_o  = ($signed(op1_data_o) < $signed(op2_data_o));
assign cmp_ltu_o = (op1_data_o < op2_data_o);

assign seq_pc_w       = pc_i + {{(XLEN-3){1'b0}}, 3'b100};
assign jal_target_w   = pc_i + imm_i;
assign jalr_target_w  = (rs1_data_i + imm_i) & ~{{(XLEN-1){1'b0}}, 1'b1};
assign branch_target_w = pc_i + imm_i;

always @(*) begin
    case (branch_funct3_i)
        `RV_BRANCH_BEQ: begin
            branch_taken_r = cmp_eq_o;
        end

        `RV_BRANCH_BNE: begin
            branch_taken_r = !cmp_eq_o;
        end

        `RV_BRANCH_BLT: begin
            branch_taken_r = cmp_lt_o;
        end

        `RV_BRANCH_BGE: begin
            branch_taken_r = !cmp_lt_o;
        end

        `RV_BRANCH_BLTU: begin
            branch_taken_r = cmp_ltu_o;
        end

        `RV_BRANCH_BGEU: begin
            branch_taken_r = !cmp_ltu_o;
        end

        default: begin
            branch_taken_r = 1'b0;
        end
    endcase
end

assign ctrl_flow_taken_o = (ctrl_flow_i == `RV_CTRL_FLOW_JAL)  ? 1'b1 :
                           (ctrl_flow_i == `RV_CTRL_FLOW_JALR) ? 1'b1 :
                           (ctrl_flow_i == `RV_CTRL_FLOW_BRANCH) ? branch_taken_r :
                           1'b0;

assign ctrl_flow_target_o = (ctrl_flow_i == `RV_CTRL_FLOW_JAL)    ? jal_target_w :
                            (ctrl_flow_i == `RV_CTRL_FLOW_JALR)   ? jalr_target_w :
                            (ctrl_flow_i == `RV_CTRL_FLOW_BRANCH) ? branch_target_w :
                                                                     {XLEN{1'b0}};

assign instr_addr_misaligned_o = ctrl_flow_taken_o && (ctrl_flow_target_o[1:0] != 2'b00);

always @(*) begin
    if ((ctrl_flow_i == `RV_CTRL_FLOW_JAL) || (ctrl_flow_i == `RV_CTRL_FLOW_JALR)) begin
        // JAL/JALR write back the architectural link address (PC + 4).
        alu_result_r = seq_pc_w;
    end else begin
        case (alu_op_i)
            `RV_ALU_OP_ADD: begin
                alu_result_r = op1_data_o + op2_data_o;
            end

            `RV_ALU_OP_SUB: begin
                alu_result_r = op1_data_o - op2_data_o;
            end

            `RV_ALU_OP_AND: begin
                alu_result_r = op1_data_o & op2_data_o;
            end

            `RV_ALU_OP_OR: begin
                alu_result_r = op1_data_o | op2_data_o;
            end

            `RV_ALU_OP_XOR: begin
                alu_result_r = op1_data_o ^ op2_data_o;
            end

            `RV_ALU_OP_SLT: begin
                alu_result_r = {{(XLEN-1){1'b0}}, cmp_lt_o};
            end

            `RV_ALU_OP_SLTU: begin
                alu_result_r = {{(XLEN-1){1'b0}}, cmp_ltu_o};
            end

            `RV_ALU_OP_SLL: begin
                alu_result_r = op1_data_o << op2_data_o[4:0];
            end

            `RV_ALU_OP_SRL: begin
                alu_result_r = op1_data_o >> op2_data_o[4:0];
            end

            `RV_ALU_OP_SRA: begin
                alu_result_r = $signed(op1_data_o) >>> op2_data_o[4:0];
            end

            default: begin
                alu_result_r = {XLEN{1'b0}};
            end
        endcase
    end
end

assign alu_result_o = alu_result_r;

endmodule
