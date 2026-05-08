`timescale 1ns / 1ps

`include "core_params.vh"

module regfile #(
    parameter XLEN       = `RV_XLEN,
    parameter GPR_NUM    = `RV_GPR_NUM,
    parameter GPR_ADDR_W = `RV_GPR_ADDR_W
) (
    input                   clk,
    input                   rst_n,
    input  [GPR_ADDR_W-1:0] rs1_idx_i,
    input  [GPR_ADDR_W-1:0] rs2_idx_i,
    output [XLEN-1:0]       rs1_data_o,
    output [XLEN-1:0]       rs2_data_o,
    input                   rd_we_i,
    input  [GPR_ADDR_W-1:0] rd_idx_i,
    input  [XLEN-1:0]       rd_data_i
);

// -----------------------------------------------------------------------------
// 32 x XLEN integer register file
// -----------------------------------------------------------------------------
// Architectural contract:
// - Two asynchronous read ports
// - One synchronous write port
// - x0 is always hard-wired to zero
//
// Project-specific implementation choice for Phase 1:
// - All GPRs are cleared on reset for deterministic bring-up and easier debug
//   in simulation. This aligns with the project documentation and must not be
//   mistaken for a RISC-V architectural requirement.

reg [XLEN-1:0] gpr_q [0:GPR_NUM-1];
integer gpr_idx;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        for (gpr_idx = 0; gpr_idx < GPR_NUM; gpr_idx = gpr_idx + 1) begin
            gpr_q[gpr_idx] <= {XLEN{1'b0}};
        end
    end else begin
        if (rd_we_i && (rd_idx_i != {GPR_ADDR_W{1'b0}})) begin
            gpr_q[rd_idx_i] <= rd_data_i;
        end
        gpr_q[0] <= {XLEN{1'b0}};
    end
end

assign rs1_data_o = (rs1_idx_i == {GPR_ADDR_W{1'b0}}) ? {XLEN{1'b0}} : gpr_q[rs1_idx_i];
assign rs2_data_o = (rs2_idx_i == {GPR_ADDR_W{1'b0}}) ? {XLEN{1'b0}} : gpr_q[rs2_idx_i];

endmodule
