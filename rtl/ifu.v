`timescale 1ns / 1ps

`include "core_params.vh"

module ifu #(
    parameter XLEN     = `RV_XLEN,
    parameter RESET_PC = `RV_RESET_PC
) (
    input                   clk,
    input                   rst_n,
    input                   stall_i,
    input                   redirect_valid_i,
    input                   redirect_fault_i,
    input  [XLEN-1:0]       redirect_target_i,
    output [XLEN-1:0]       pc_o,
    output [XLEN-1:0]       seq_pc_o,
    output [XLEN-1:0]       next_pc_o
);

// -----------------------------------------------------------------------------
// Phase 2 instruction fetch / PC sequencer
// -----------------------------------------------------------------------------
// This module only manages the architectural PC path required for Phase 2.
// Memory handshake, trap redirection, and wait-state handling are intentionally
// deferred to later phases.
//
// Temporary Phase 2 rule:
// - If a control-flow target is flagged misaligned, the redirect is suppressed
//   and the IFU falls back to sequential PC + 4 progression.
// - Full trap redirection for instruction-address-misaligned is intentionally
//   deferred to the later trap/CSR phases.

reg [XLEN-1:0] pc_r;

assign pc_o     = pc_r;
assign seq_pc_o = pc_r + {{(XLEN-3){1'b0}}, 3'b100};
assign next_pc_o = (redirect_valid_i && !redirect_fault_i) ? redirect_target_i : seq_pc_o;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        pc_r <= RESET_PC;
    end else begin
        if (!stall_i) begin
            pc_r <= next_pc_o;
        end
    end
end

endmodule
