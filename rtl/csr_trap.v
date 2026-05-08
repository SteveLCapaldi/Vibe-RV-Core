`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module csr_trap #(
    parameter XLEN                         = `RV_XLEN,
    parameter GPR_ADDR_W                   = `RV_GPR_ADDR_W,
    parameter [XLEN-1:0] MISA_RESET_VALUE  = {XLEN{1'b0}},
    parameter [XLEN-1:0] MTVEC_RESET_VALUE = {XLEN{1'b0}},
    parameter IMPLEMENT_MSI               = 1'b0,
    parameter IMPLEMENT_MTI               = 1'b1,
    parameter IMPLEMENT_MEI               = 1'b1
) (
    input                           clk,
    input                           rst_n,
    input                           soft_irq_i,
    input                           timer_irq_i,
    input                           ext_irq_i,
    input                           csr_valid_i,
    input  [`RV_CSR_OP_W-1:0]       csr_op_i,
    input                           csr_use_imm_i,
    input  [`RV_CSR_ADDR_W-1:0]     csr_addr_i,
    input  [GPR_ADDR_W-1:0]         rs1_idx_i,
    input  [XLEN-1:0]               rs1_data_i,
    input                           trap_valid_i,
    input  [4:0]                    trap_cause_i,
    input  [XLEN-1:0]               trap_tval_i,
    input  [XLEN-1:0]               trap_pc_i,
    input                           interrupt_sample_i,
    input  [XLEN-1:0]               interrupt_pc_i,
    input  [63:0]                   time_i,
    input                           commit_valid_i,
    input                           mret_valid_i,
    output [XLEN-1:0]               csr_rdata_o,
    output                          illegal_access_o,
    output                          trap_taken_o,
    output [XLEN-1:0]               trap_target_o,
    output                          interrupt_taken_o,
    output [4:0]                    interrupt_cause_o,
    output                          mret_taken_o,
    output [XLEN-1:0]               mret_target_o,
    output [XLEN-1:0]               mstatus_o,
    output [XLEN-1:0]               misa_o,
    output [XLEN-1:0]               mie_o,
    output [XLEN-1:0]               mip_o,
    output [XLEN-1:0]               mtvec_o,
    output [XLEN-1:0]               mepc_o,
    output [XLEN-1:0]               mcause_o,
    output [XLEN-1:0]               mtval_o,
    output [XLEN-1:0]               mscratch_o
);

reg [XLEN-1:0] mstatus_r;
reg [XLEN-1:0] mie_r;
reg [XLEN-1:0] mtvec_r;
reg [XLEN-1:0] mepc_r;
reg [XLEN-1:0] mcause_r;
reg [XLEN-1:0] mtval_r;
reg [XLEN-1:0] mscratch_r;
reg [63:0]     cycle_r;
reg [63:0]     time_sample_r;
reg [63:0]     instret_r;
reg [XLEN-1:0] mcountinhibit_r;

reg [XLEN-1:0] csr_rdata_r;
reg            csr_supported_r;
reg [XLEN-1:0] csr_write_data_r;
reg            write_intent_r;
reg [XLEN-1:0] csr_candidate_value_r;
reg [XLEN-1:0] sanitized_value_r;

wire [XLEN-1:0] mip_w;
wire            misa_write_illegal_w;
wire            counter_write_illegal_w;
wire            csr_illegal_access_w;
wire [XLEN-1:0] trap_pc_aligned_w;
wire [XLEN-1:0] interrupt_pc_aligned_w;
wire            msip_pending_w;
wire            mtip_pending_w;
wire            meip_pending_w;
wire            msip_enabled_w;
wire            mtip_enabled_w;
wire            meip_enabled_w;
wire            interrupt_global_enable_w;
wire            interrupt_taken_w;
reg  [4:0]      interrupt_cause_r;

assign msip_pending_w = IMPLEMENT_MSI ? soft_irq_i : 1'b0;
assign mtip_pending_w = IMPLEMENT_MTI ? timer_irq_i : 1'b0;
assign meip_pending_w = IMPLEMENT_MEI ? ext_irq_i : 1'b0;
assign mip_w = ({XLEN{1'b0}} |
                ({{(XLEN-`RV_CSR_MIP_MSIP_BIT-1){1'b0}}, msip_pending_w, {`RV_CSR_MIP_MSIP_BIT{1'b0}}}) |
                ({{(XLEN-`RV_CSR_MIP_MTIP_BIT-1){1'b0}}, mtip_pending_w, {`RV_CSR_MIP_MTIP_BIT{1'b0}}}) |
                ({{(XLEN-`RV_CSR_MIP_MEIP_BIT-1){1'b0}}, meip_pending_w, {`RV_CSR_MIP_MEIP_BIT{1'b0}}}));
assign trap_pc_aligned_w = trap_pc_i & ~{{(XLEN-2){1'b0}}, 2'b11};
assign interrupt_pc_aligned_w = interrupt_pc_i & ~{{(XLEN-2){1'b0}}, 2'b11};
assign msip_enabled_w = IMPLEMENT_MSI ? mie_r[`RV_CSR_MIE_MSIE_BIT] : 1'b0;
assign mtip_enabled_w = IMPLEMENT_MTI ? mie_r[`RV_CSR_MIE_MTIE_BIT] : 1'b0;
assign meip_enabled_w = IMPLEMENT_MEI ? mie_r[`RV_CSR_MIE_MEIE_BIT] : 1'b0;
assign interrupt_global_enable_w = mstatus_r[`RV_CSR_MSTATUS_MIE_BIT];

always @(*) begin
    if (meip_pending_w && meip_enabled_w) begin
        interrupt_cause_r = `RV_IRQ_MEXT;
    end else begin
        if (msip_pending_w && msip_enabled_w) begin
            interrupt_cause_r = `RV_IRQ_MSOFT;
        end else begin
            if (mtip_pending_w && mtip_enabled_w) begin
                interrupt_cause_r = `RV_IRQ_MTIMER;
            end else begin
                interrupt_cause_r = 5'b00000;
            end
        end
    end
end

assign interrupt_taken_w = interrupt_sample_i &&
                           interrupt_global_enable_w &&
                           (interrupt_cause_r != 5'b00000);

always @(*) begin
    case (csr_addr_i)
        `RV_CSR_MSTATUS: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mstatus_r;
        end

        `RV_CSR_MISA: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = MISA_RESET_VALUE;
        end

        `RV_CSR_MIE: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mie_r;
        end

        `RV_CSR_MTVEC: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mtvec_r;
        end

        `RV_CSR_MSCRATCH: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mscratch_r;
        end

        `RV_CSR_MEPC: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mepc_r;
        end

        `RV_CSR_MCAUSE: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mcause_r;
        end

        `RV_CSR_MTVAL: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mtval_r;
        end

        `RV_CSR_MIP: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mip_w;
        end

        `RV_CSR_MCOUNTINHIBIT: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = mcountinhibit_r;
        end

        `RV_CSR_CYCLE: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = cycle_r[31:0];
        end

        `RV_CSR_TIME: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = time_sample_r[31:0];
        end

        `RV_CSR_INSTRET: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = instret_r[31:0];
        end

        `RV_CSR_CYCLEH: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = cycle_r[63:32];
        end

        `RV_CSR_TIMEH: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = time_sample_r[63:32];
        end

        `RV_CSR_INSTRETH: begin
            csr_supported_r = 1'b1;
            csr_rdata_r     = instret_r[63:32];
        end

        default: begin
            csr_supported_r = 1'b0;
            csr_rdata_r     = {XLEN{1'b0}};
        end
    endcase
end

always @(*) begin
    if (csr_use_imm_i) begin
        csr_write_data_r = {{(XLEN-GPR_ADDR_W){1'b0}}, rs1_idx_i};
    end else begin
        csr_write_data_r = rs1_data_i;
    end
end

always @(*) begin
    case (csr_op_i)
        `RV_CSR_OP_RW: begin
            write_intent_r = 1'b1;
        end

        `RV_CSR_OP_RS,
        `RV_CSR_OP_RC: begin
            write_intent_r = (rs1_idx_i != {GPR_ADDR_W{1'b0}});
        end

        default: begin
            write_intent_r = 1'b0;
        end
    endcase
end

always @(*) begin
    case (csr_op_i)
        `RV_CSR_OP_RW: begin
            csr_candidate_value_r = csr_write_data_r;
        end

        `RV_CSR_OP_RS: begin
            csr_candidate_value_r = csr_rdata_r | csr_write_data_r;
        end

        `RV_CSR_OP_RC: begin
            csr_candidate_value_r = csr_rdata_r & ~csr_write_data_r;
        end

        default: begin
            csr_candidate_value_r = csr_rdata_r;
        end
    endcase
end

always @(*) begin
    case (csr_addr_i)
        `RV_CSR_MSTATUS: begin
            sanitized_value_r = {XLEN{1'b0}};
            sanitized_value_r[`RV_CSR_MSTATUS_MIE_BIT] = csr_candidate_value_r[`RV_CSR_MSTATUS_MIE_BIT];
            sanitized_value_r[`RV_CSR_MSTATUS_MPIE_BIT] = csr_candidate_value_r[`RV_CSR_MSTATUS_MPIE_BIT];
            sanitized_value_r[`RV_CSR_MSTATUS_MPP_MSB:`RV_CSR_MSTATUS_MPP_LSB] = 2'b11;
        end

        `RV_CSR_MIE: begin
            sanitized_value_r = {XLEN{1'b0}};
            sanitized_value_r[`RV_CSR_MIE_MSIE_BIT] = IMPLEMENT_MSI ? csr_candidate_value_r[`RV_CSR_MIE_MSIE_BIT] : 1'b0;
            sanitized_value_r[`RV_CSR_MIE_MTIE_BIT] = IMPLEMENT_MTI ? csr_candidate_value_r[`RV_CSR_MIE_MTIE_BIT] : 1'b0;
            sanitized_value_r[`RV_CSR_MIE_MEIE_BIT] = IMPLEMENT_MEI ? csr_candidate_value_r[`RV_CSR_MIE_MEIE_BIT] : 1'b0;
        end

        `RV_CSR_MTVEC: begin
            sanitized_value_r = {csr_candidate_value_r[XLEN-1:2], 2'b00};
        end

        `RV_CSR_MEPC: begin
            sanitized_value_r = {csr_candidate_value_r[XLEN-1:2], 2'b00};
        end

        `RV_CSR_MCAUSE,
        `RV_CSR_MTVAL,
        `RV_CSR_MSCRATCH: begin
            sanitized_value_r = csr_candidate_value_r;
        end

        `RV_CSR_MCOUNTINHIBIT: begin
            sanitized_value_r = {XLEN{1'b0}};
            sanitized_value_r[`RV_CSR_MCOUNTINHIBIT_CY_BIT] =
                csr_candidate_value_r[`RV_CSR_MCOUNTINHIBIT_CY_BIT];
            sanitized_value_r[`RV_CSR_MCOUNTINHIBIT_IR_BIT] =
                csr_candidate_value_r[`RV_CSR_MCOUNTINHIBIT_IR_BIT];
        end

        default: begin
            sanitized_value_r = csr_candidate_value_r;
        end
    endcase
end

assign misa_write_illegal_w = csr_valid_i && (csr_addr_i == `RV_CSR_MISA) && write_intent_r;
assign counter_write_illegal_w = csr_valid_i && write_intent_r &&
                                 ((csr_addr_i == `RV_CSR_CYCLE) ||
                                  (csr_addr_i == `RV_CSR_TIME) ||
                                  (csr_addr_i == `RV_CSR_INSTRET) ||
                                  (csr_addr_i == `RV_CSR_CYCLEH) ||
                                  (csr_addr_i == `RV_CSR_TIMEH) ||
                                  (csr_addr_i == `RV_CSR_INSTRETH));
assign csr_illegal_access_w = csr_valid_i &&
                              (!csr_supported_r || misa_write_illegal_w || counter_write_illegal_w);
assign illegal_access_o     = csr_illegal_access_w;
assign trap_taken_o         = trap_valid_i || interrupt_taken_w;
assign trap_target_o        = {mtvec_r[XLEN-1:2], 2'b00};
assign interrupt_taken_o    = !trap_valid_i && interrupt_taken_w;
assign interrupt_cause_o    = interrupt_cause_r;
assign mret_taken_o         = mret_valid_i && !trap_valid_i && !interrupt_taken_w;
assign mret_target_o        = {mepc_r[XLEN-1:2], 2'b00};

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        mstatus_r  <= ({XLEN{1'b0}} |
                       ({{(XLEN-`RV_CSR_MSTATUS_MPIE_BIT-1){1'b0}}, 1'b1, {`RV_CSR_MSTATUS_MPIE_BIT{1'b0}}}) |
                       ({{(XLEN-`RV_CSR_MSTATUS_MPP_MSB-1){1'b0}}, 2'b11, {`RV_CSR_MSTATUS_MPP_LSB{1'b0}}}));
        mie_r      <= {XLEN{1'b0}};
        mtvec_r    <= {MTVEC_RESET_VALUE[XLEN-1:2], 2'b00};
        mepc_r     <= {XLEN{1'b0}};
        mcause_r   <= {XLEN{1'b0}};
        mtval_r    <= {XLEN{1'b0}};
        mscratch_r <= {XLEN{1'b0}};
        cycle_r    <= 64'd0;
        time_sample_r <= 64'd0;
        instret_r  <= 64'd0;
        mcountinhibit_r <= {XLEN{1'b0}};
    end else begin
        time_sample_r <= time_i;

        if (!mcountinhibit_r[`RV_CSR_MCOUNTINHIBIT_CY_BIT]) begin
            cycle_r <= cycle_r + 64'd1;
        end else begin
            cycle_r <= cycle_r;
        end

        if (commit_valid_i && !mcountinhibit_r[`RV_CSR_MCOUNTINHIBIT_IR_BIT]) begin
            instret_r <= instret_r + 64'd1;
        end else begin
            instret_r <= instret_r;
        end

        if (trap_valid_i) begin
            mepc_r                                       <= trap_pc_aligned_w;
            mcause_r                                     <= {{(XLEN-5){1'b0}}, trap_cause_i};
            mtval_r                                      <= trap_tval_i;
            mstatus_r                                    <= mstatus_r;
            mstatus_r[`RV_CSR_MSTATUS_MPIE_BIT]          <= mstatus_r[`RV_CSR_MSTATUS_MIE_BIT];
            mstatus_r[`RV_CSR_MSTATUS_MIE_BIT]           <= 1'b0;
            mstatus_r[`RV_CSR_MSTATUS_MPP_MSB:`RV_CSR_MSTATUS_MPP_LSB] <= 2'b11;
        end else begin
            if (interrupt_taken_w) begin
                mepc_r                                       <= interrupt_pc_aligned_w;
                mcause_r                                     <= {1'b1, {(XLEN-6){1'b0}}, interrupt_cause_r};
                mtval_r                                      <= {XLEN{1'b0}};
                mstatus_r                                    <= mstatus_r;
                mstatus_r[`RV_CSR_MSTATUS_MPIE_BIT]          <= mstatus_r[`RV_CSR_MSTATUS_MIE_BIT];
                mstatus_r[`RV_CSR_MSTATUS_MIE_BIT]           <= 1'b0;
                mstatus_r[`RV_CSR_MSTATUS_MPP_MSB:`RV_CSR_MSTATUS_MPP_LSB] <= 2'b11;
            end else begin
                if (mret_valid_i) begin
                    mstatus_r                                           <= mstatus_r;
                    mstatus_r[`RV_CSR_MSTATUS_MIE_BIT]                  <= mstatus_r[`RV_CSR_MSTATUS_MPIE_BIT];
                    mstatus_r[`RV_CSR_MSTATUS_MPIE_BIT]                 <= 1'b1;
                    mstatus_r[`RV_CSR_MSTATUS_MPP_MSB:`RV_CSR_MSTATUS_MPP_LSB] <= 2'b11;
                end else begin
                    if (csr_valid_i && !illegal_access_o && write_intent_r) begin
                        case (csr_addr_i)
                            `RV_CSR_MSTATUS: begin
                                mstatus_r <= sanitized_value_r;
                            end

                            `RV_CSR_MIE: begin
                                mie_r <= sanitized_value_r;
                            end

                            `RV_CSR_MTVEC: begin
                                mtvec_r <= sanitized_value_r;
                            end

                            `RV_CSR_MSCRATCH: begin
                                mscratch_r <= sanitized_value_r;
                            end

                            `RV_CSR_MCOUNTINHIBIT: begin
                                mcountinhibit_r <= sanitized_value_r;
                            end

                            `RV_CSR_MEPC: begin
                                mepc_r <= sanitized_value_r;
                            end

                            `RV_CSR_MCAUSE: begin
                                mcause_r <= sanitized_value_r;
                            end

                            `RV_CSR_MTVAL: begin
                                mtval_r <= sanitized_value_r;
                            end

                            default: begin
                                mstatus_r  <= mstatus_r;
                                mie_r      <= mie_r;
                                mtvec_r    <= mtvec_r;
                                mepc_r     <= mepc_r;
                                mcause_r   <= mcause_r;
                                mtval_r    <= mtval_r;
                                mscratch_r <= mscratch_r;
                                mcountinhibit_r <= mcountinhibit_r;
                            end
                        endcase
                    end else begin
                        mstatus_r  <= mstatus_r;
                        mie_r      <= mie_r;
                        mtvec_r    <= mtvec_r;
                        mepc_r     <= mepc_r;
                        mcause_r   <= mcause_r;
                        mtval_r    <= mtval_r;
                        mscratch_r <= mscratch_r;
                        mcountinhibit_r <= mcountinhibit_r;
                    end
                end
            end
        end
    end
end

assign csr_rdata_o = csr_rdata_r;
assign mstatus_o   = mstatus_r;
assign misa_o      = MISA_RESET_VALUE;
assign mie_o       = mie_r;
assign mip_o       = mip_w;
assign mtvec_o     = mtvec_r;
assign mepc_o      = mepc_r;
assign mcause_o    = mcause_r;
assign mtval_o     = mtval_r;
assign mscratch_o  = mscratch_r;

endmodule
