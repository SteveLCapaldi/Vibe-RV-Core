`timescale 1ns / 1ps

`include "core_params.vh"

module wbu #(
    parameter XLEN       = `RV_XLEN,
    parameter GPR_ADDR_W = `RV_GPR_ADDR_W
) (
    input                       rd_we_i,
    input  [GPR_ADDR_W-1:0]     rd_idx_i,
    input  [XLEN-1:0]           alu_result_i,
    output                      rd_we_o,
    output [GPR_ADDR_W-1:0]     rd_idx_o,
    output [XLEN-1:0]           rd_data_o
);

// -----------------------------------------------------------------------------
// Phase 1 write-back unit
// -----------------------------------------------------------------------------
// Only ALU/U-type results are supported in this phase. The write-back unit still
// performs the final "rd == x0" suppression so downstream modules can rely on a
// single architectural write-enable definition.

assign rd_we_o   = rd_we_i && (rd_idx_i != {GPR_ADDR_W{1'b0}});
assign rd_idx_o  = rd_idx_i;
assign rd_data_o = alu_result_i;

endmodule
