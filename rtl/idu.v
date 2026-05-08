`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module idu #(
    parameter XLEN       = `RV_XLEN,
    parameter GPR_ADDR_W = `RV_GPR_ADDR_W
) (
    input  [31:0]                instr_i,
    output                       valid_o,
    output                       illegal_instr_o,
    output [GPR_ADDR_W-1:0]      rs1_idx_o,
    output [GPR_ADDR_W-1:0]      rs2_idx_o,
    output [GPR_ADDR_W-1:0]      rd_idx_o,
    output [XLEN-1:0]            imm_o,
    output [`RV_OP1_SEL_W-1:0]   op1_sel_o,
    output [`RV_OP2_SEL_W-1:0]   op2_sel_o,
    output [`RV_ALU_OP_W-1:0]    alu_op_o,
    output                       rd_we_o,
    output [`RV_CTRL_FLOW_W-1:0] ctrl_flow_o,
    output [2:0]                 branch_funct3_o,
    output                       mem_valid_o,
    output                       mem_write_o,
    output [`RV_MEM_SIZE_W-1:0]  mem_size_o,
    output                       load_unsigned_o,
    output                       csr_valid_o,
    output [`RV_CSR_OP_W-1:0]    csr_op_o,
    output                       csr_use_imm_o,
    output [`RV_CSR_ADDR_W-1:0]  csr_addr_o,
    output [`RV_SYSTEM_OP_W-1:0] system_op_o
);

wire [6:0] opcode_w;
wire [2:0] funct3_w;
wire [6:0] funct7_w;

reg                         decode_valid_r;
reg                         decode_illegal_r;
reg [XLEN-1:0]              imm_r;
reg [`RV_OP1_SEL_W-1:0]     op1_sel_r;
reg [`RV_OP2_SEL_W-1:0]     op2_sel_r;
reg [`RV_ALU_OP_W-1:0]      alu_op_r;
reg                         rd_we_r;
reg [`RV_CTRL_FLOW_W-1:0]   ctrl_flow_r;
reg                         mem_valid_r;
reg                         mem_write_r;
reg [`RV_MEM_SIZE_W-1:0]    mem_size_r;
reg                         load_unsigned_r;
reg                         csr_valid_r;
reg [`RV_CSR_OP_W-1:0]      csr_op_r;
reg                         csr_use_imm_r;
reg [`RV_CSR_ADDR_W-1:0]    csr_addr_r;
reg [`RV_SYSTEM_OP_W-1:0]   system_op_r;

assign opcode_w  = instr_i[`RV_OPCODE_MSB:`RV_OPCODE_LSB];
assign funct3_w  = instr_i[`RV_FUNCT3_MSB:`RV_FUNCT3_LSB];
assign funct7_w  = instr_i[`RV_FUNCT7_MSB:`RV_FUNCT7_LSB];

assign rs1_idx_o = instr_i[`RV_RS1_MSB:`RV_RS1_LSB];
assign rs2_idx_o = instr_i[`RV_RS2_MSB:`RV_RS2_LSB];
assign rd_idx_o  = instr_i[`RV_RD_MSB:`RV_RD_LSB];

always @(*) begin
    // Safe defaults:
    // - Unsupported instructions are illegal
    // - No write-back side effect unless a supported instruction overrides it
    decode_valid_r   = 1'b0;
    decode_illegal_r = 1'b1;
    imm_r            = {XLEN{1'b0}};
    op1_sel_r        = `RV_OP1_SEL_RS1;
    op2_sel_r        = `RV_OP2_SEL_RS2;
    alu_op_r         = `RV_ALU_OP_ADD;
    rd_we_r          = 1'b0;
    ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
    mem_valid_r      = 1'b0;
    mem_write_r      = 1'b0;
    mem_size_r       = `RV_MEM_SIZE_B;
    load_unsigned_r  = 1'b0;
    csr_valid_r      = 1'b0;
    csr_op_r         = `RV_CSR_OP_RW;
    csr_use_imm_r    = 1'b0;
    csr_addr_r       = {`RV_CSR_ADDR_W{1'b0}};
    system_op_r      = `RV_SYSTEM_OP_NONE;

    case (opcode_w)
        `RV_OPCODE_LUI: begin
            decode_valid_r   = 1'b1;
            decode_illegal_r = 1'b0;
            imm_r            = {instr_i[31:12], 12'b0};
            op1_sel_r        = `RV_OP1_SEL_ZERO;
            op2_sel_r        = `RV_OP2_SEL_IMM;
            alu_op_r         = `RV_ALU_OP_ADD;
            rd_we_r          = 1'b1;
        end

        `RV_OPCODE_AUIPC: begin
            decode_valid_r   = 1'b1;
            decode_illegal_r = 1'b0;
            imm_r            = {instr_i[31:12], 12'b0};
            op1_sel_r        = `RV_OP1_SEL_PC;
            op2_sel_r        = `RV_OP2_SEL_IMM;
            alu_op_r         = `RV_ALU_OP_ADD;
            rd_we_r          = 1'b1;
        end

        `RV_OPCODE_OP_IMM: begin
            case (funct3_w)
                `RV_FUNCT3_ADD_SUB: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_SLT: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_SLT;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_SLTU: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_SLTU;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_XOR: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_XOR;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_OR: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_OR;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_AND: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_AND;
                    rd_we_r          = 1'b1;
                end

                `RV_FUNCT3_SLL: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        imm_r            = {{27{1'b0}}, instr_i[24:20]};
                        op1_sel_r        = `RV_OP1_SEL_RS1;
                        op2_sel_r        = `RV_OP2_SEL_IMM;
                        alu_op_r         = `RV_ALU_OP_SLL;
                        rd_we_r          = 1'b1;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        imm_r            = {XLEN{1'b0}};
                        op1_sel_r        = `RV_OP1_SEL_RS1;
                        op2_sel_r        = `RV_OP2_SEL_RS2;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_SRL_SRA: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        imm_r            = {{27{1'b0}}, instr_i[24:20]};
                        op1_sel_r        = `RV_OP1_SEL_RS1;
                        op2_sel_r        = `RV_OP2_SEL_IMM;
                        alu_op_r         = `RV_ALU_OP_SRL;
                        rd_we_r          = 1'b1;
                    end else begin
                        if (funct7_w == `RV_FUNCT7_SUB_SRA) begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            imm_r            = {{27{1'b0}}, instr_i[24:20]};
                            op1_sel_r        = `RV_OP1_SEL_RS1;
                            op2_sel_r        = `RV_OP2_SEL_IMM;
                            alu_op_r         = `RV_ALU_OP_SRA;
                            rd_we_r          = 1'b1;
                        end else begin
                            decode_valid_r   = 1'b0;
                            decode_illegal_r = 1'b1;
                            imm_r            = {XLEN{1'b0}};
                            op1_sel_r        = `RV_OP1_SEL_RS1;
                            op2_sel_r        = `RV_OP2_SEL_RS2;
                            alu_op_r         = `RV_ALU_OP_ADD;
                            rd_we_r          = 1'b0;
                        end
                    end
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    imm_r            = {XLEN{1'b0}};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_RS2;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                end
            endcase
        end

        `RV_OPCODE_JAL: begin
            decode_valid_r   = 1'b1;
            decode_illegal_r = 1'b0;
            imm_r            = {{12{instr_i[31]}},
                                instr_i[19:12],
                                instr_i[20],
                                instr_i[30:21],
                                1'b0};
            op1_sel_r        = `RV_OP1_SEL_PC;
            op2_sel_r        = `RV_OP2_SEL_IMM;
            alu_op_r         = `RV_ALU_OP_ADD;
            rd_we_r          = 1'b1;
            ctrl_flow_r      = `RV_CTRL_FLOW_JAL;
        end

        `RV_OPCODE_JALR: begin
            if (funct3_w == `RV_FUNCT3_ADD_SUB) begin
                decode_valid_r   = 1'b1;
                decode_illegal_r = 1'b0;
                imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                op1_sel_r        = `RV_OP1_SEL_RS1;
                op2_sel_r        = `RV_OP2_SEL_IMM;
                alu_op_r         = `RV_ALU_OP_ADD;
                rd_we_r          = 1'b1;
                ctrl_flow_r      = `RV_CTRL_FLOW_JALR;
            end else begin
                decode_valid_r   = 1'b0;
                decode_illegal_r = 1'b1;
                imm_r            = {XLEN{1'b0}};
                op1_sel_r        = `RV_OP1_SEL_RS1;
                op2_sel_r        = `RV_OP2_SEL_RS2;
                alu_op_r         = `RV_ALU_OP_ADD;
                rd_we_r          = 1'b0;
                ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
            end
        end

        `RV_OPCODE_BRANCH: begin
            case (funct3_w)
                `RV_BRANCH_BEQ,
                `RV_BRANCH_BNE,
                `RV_BRANCH_BLT,
                `RV_BRANCH_BGE,
                `RV_BRANCH_BLTU,
                `RV_BRANCH_BGEU: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}},
                                        instr_i[7],
                                        instr_i[30:25],
                                        instr_i[11:8],
                                        1'b0};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_RS2;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    ctrl_flow_r      = `RV_CTRL_FLOW_BRANCH;
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    imm_r            = {XLEN{1'b0}};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_RS2;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
                end
            endcase
        end

        `RV_OPCODE_MISC_MEM: begin
            if (funct3_w == `RV_FUNCT3_ADD_SUB) begin
                decode_valid_r   = 1'b1;
                decode_illegal_r = 1'b0;
                imm_r            = {XLEN{1'b0}};
                op1_sel_r        = `RV_OP1_SEL_RS1;
                op2_sel_r        = `RV_OP2_SEL_RS2;
                alu_op_r         = `RV_ALU_OP_ADD;
                rd_we_r          = 1'b0;
                ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
            end else begin
                decode_valid_r   = 1'b0;
                decode_illegal_r = 1'b1;
                imm_r            = {XLEN{1'b0}};
                op1_sel_r        = `RV_OP1_SEL_RS1;
                op2_sel_r        = `RV_OP2_SEL_RS2;
                alu_op_r         = `RV_ALU_OP_ADD;
                rd_we_r          = 1'b0;
                ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
            end
        end

        `RV_OPCODE_LOAD: begin
            case (funct3_w)
                `RV_LOAD_LB: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_B;
                    load_unsigned_r  = 1'b0;
                end

                `RV_LOAD_LBU: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_B;
                    load_unsigned_r  = 1'b1;
                end

                `RV_LOAD_LH: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_H;
                    load_unsigned_r  = 1'b0;
                end

                `RV_LOAD_LHU: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_H;
                    load_unsigned_r  = 1'b1;
                end

                `RV_LOAD_LW: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:20]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b1;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_WORD;
                    load_unsigned_r  = 1'b1;
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    imm_r            = {XLEN{1'b0}};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_RS2;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
                    mem_valid_r      = 1'b0;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_B;
                    load_unsigned_r  = 1'b0;
                end
            endcase
        end

        `RV_OPCODE_STORE: begin
            case (funct3_w)
                `RV_STORE_SB: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:25], instr_i[11:7]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b1;
                    mem_size_r       = `RV_MEM_SIZE_B;
                    load_unsigned_r  = 1'b0;
                end

                `RV_STORE_SH: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:25], instr_i[11:7]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b1;
                    mem_size_r       = `RV_MEM_SIZE_H;
                    load_unsigned_r  = 1'b0;
                end

                `RV_STORE_SW: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    imm_r            = {{20{instr_i[31]}}, instr_i[31:25], instr_i[11:7]};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_IMM;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    mem_valid_r      = 1'b1;
                    mem_write_r      = 1'b1;
                    mem_size_r       = `RV_MEM_SIZE_WORD;
                    load_unsigned_r  = 1'b0;
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    imm_r            = {XLEN{1'b0}};
                    op1_sel_r        = `RV_OP1_SEL_RS1;
                    op2_sel_r        = `RV_OP2_SEL_RS2;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                    ctrl_flow_r      = `RV_CTRL_FLOW_NONE;
                    mem_valid_r      = 1'b0;
                    mem_write_r      = 1'b0;
                    mem_size_r       = `RV_MEM_SIZE_B;
                    load_unsigned_r  = 1'b0;
                end
            endcase
        end

        `RV_OPCODE_OP: begin
            op1_sel_r = `RV_OP1_SEL_RS1;
            op2_sel_r = `RV_OP2_SEL_RS2;
            rd_we_r   = 1'b1;

            case (funct3_w)
                `RV_FUNCT3_ADD_SUB: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_ADD;
                    end else begin
                        if (funct7_w == `RV_FUNCT7_SUB_SRA) begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            alu_op_r         = `RV_ALU_OP_SUB;
                        end else begin
                            decode_valid_r   = 1'b0;
                            decode_illegal_r = 1'b1;
                            alu_op_r         = `RV_ALU_OP_ADD;
                            rd_we_r          = 1'b0;
                        end
                    end
                end

                `RV_FUNCT3_AND: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_AND;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_OR: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_OR;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_XOR: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_XOR;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_SLT: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_SLT;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_SLTU: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_SLTU;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_SLL: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_SLL;
                    end else begin
                        decode_valid_r   = 1'b0;
                        decode_illegal_r = 1'b1;
                        alu_op_r         = `RV_ALU_OP_ADD;
                        rd_we_r          = 1'b0;
                    end
                end

                `RV_FUNCT3_SRL_SRA: begin
                    if (funct7_w == `RV_FUNCT7_BASE) begin
                        decode_valid_r   = 1'b1;
                        decode_illegal_r = 1'b0;
                        alu_op_r         = `RV_ALU_OP_SRL;
                    end else begin
                        if (funct7_w == `RV_FUNCT7_SUB_SRA) begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            alu_op_r         = `RV_ALU_OP_SRA;
                        end else begin
                            decode_valid_r   = 1'b0;
                            decode_illegal_r = 1'b1;
                            alu_op_r         = `RV_ALU_OP_ADD;
                            rd_we_r          = 1'b0;
                        end
                    end
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    alu_op_r         = `RV_ALU_OP_ADD;
                    rd_we_r          = 1'b0;
                end
            endcase
        end

        `RV_OPCODE_SYSTEM: begin
            case (funct3_w)
                `RV_FUNCT3_ADD_SUB: begin
                    case (instr_i[31:20])
                        `RV_SYSTEM_IMM_ECALL: begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            rd_we_r          = 1'b0;
                            system_op_r      = `RV_SYSTEM_OP_ECALL;
                        end

                        `RV_SYSTEM_IMM_EBREAK: begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            rd_we_r          = 1'b0;
                            system_op_r      = `RV_SYSTEM_OP_EBREAK;
                        end

                        `RV_SYSTEM_IMM_MRET: begin
                            decode_valid_r   = 1'b1;
                            decode_illegal_r = 1'b0;
                            rd_we_r          = 1'b0;
                            system_op_r      = `RV_SYSTEM_OP_MRET;
                        end

                        default: begin
                            decode_valid_r   = 1'b0;
                            decode_illegal_r = 1'b1;
                            rd_we_r          = 1'b0;
                            system_op_r      = `RV_SYSTEM_OP_NONE;
                        end
                    endcase
                end

                `RV_FUNCT3_CSRRW: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RW;
                    csr_use_imm_r    = 1'b0;
                    csr_addr_r       = instr_i[31:20];
                end

                `RV_FUNCT3_CSRRS: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RS;
                    csr_use_imm_r    = 1'b0;
                    csr_addr_r       = instr_i[31:20];
                end

                `RV_FUNCT3_CSRRC: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RC;
                    csr_use_imm_r    = 1'b0;
                    csr_addr_r       = instr_i[31:20];
                end

                `RV_FUNCT3_CSRRWI: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RW;
                    csr_use_imm_r    = 1'b1;
                    csr_addr_r       = instr_i[31:20];
                end

                `RV_FUNCT3_CSRRSI: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RS;
                    csr_use_imm_r    = 1'b1;
                    csr_addr_r       = instr_i[31:20];
                end

                `RV_FUNCT3_CSRRCI: begin
                    decode_valid_r   = 1'b1;
                    decode_illegal_r = 1'b0;
                    rd_we_r          = 1'b1;
                    csr_valid_r      = 1'b1;
                    csr_op_r         = `RV_CSR_OP_RC;
                    csr_use_imm_r    = 1'b1;
                    csr_addr_r       = instr_i[31:20];
                end

                default: begin
                    decode_valid_r   = 1'b0;
                    decode_illegal_r = 1'b1;
                    rd_we_r          = 1'b0;
                    csr_valid_r      = 1'b0;
                    csr_op_r         = `RV_CSR_OP_RW;
                    csr_use_imm_r    = 1'b0;
                    csr_addr_r       = {`RV_CSR_ADDR_W{1'b0}};
                end
            endcase
        end

        default: begin
            decode_valid_r   = 1'b0;
            decode_illegal_r = 1'b1;
            imm_r            = {XLEN{1'b0}};
            op1_sel_r        = `RV_OP1_SEL_RS1;
            op2_sel_r        = `RV_OP2_SEL_RS2;
            alu_op_r         = `RV_ALU_OP_ADD;
            rd_we_r          = 1'b0;
        end
    endcase
end

assign valid_o         = decode_valid_r;
assign illegal_instr_o = decode_illegal_r;
assign imm_o           = imm_r;
assign op1_sel_o       = op1_sel_r;
assign op2_sel_o       = op2_sel_r;
assign alu_op_o        = alu_op_r;
assign rd_we_o         = rd_we_r;
assign ctrl_flow_o     = ctrl_flow_r;
assign branch_funct3_o = funct3_w;
assign mem_valid_o     = mem_valid_r;
assign mem_write_o     = mem_write_r;
assign mem_size_o      = mem_size_r;
assign load_unsigned_o = load_unsigned_r;
assign csr_valid_o     = csr_valid_r;
assign csr_op_o        = csr_op_r;
assign csr_use_imm_o   = csr_use_imm_r;
assign csr_addr_o      = csr_addr_r;
assign system_op_o     = system_op_r;

endmodule
