`timescale 1ns / 1ps

`include "core_params.vh"

module tb_regfile (
    input                       clk,
    input                       rst_n,
    input  [`RV_GPR_ADDR_W-1:0] rs1_idx_i,
    input  [`RV_GPR_ADDR_W-1:0] rs2_idx_i,
    output [`RV_XLEN-1:0]       rs1_data_o,
    output [`RV_XLEN-1:0]       rs2_data_o,
    input                       rd_we_i,
    input  [`RV_GPR_ADDR_W-1:0] rd_idx_i,
    input  [`RV_XLEN-1:0]       rd_data_i
);

regfile u_regfile (
    .clk        (clk),
    .rst_n      (rst_n),
    .rs1_idx_i  (rs1_idx_i),
    .rs2_idx_i  (rs2_idx_i),
    .rs1_data_o (rs1_data_o),
    .rs2_data_o (rs2_data_o),
    .rd_we_i    (rd_we_i),
    .rd_idx_i   (rd_idx_i),
    .rd_data_i  (rd_data_i)
);

endmodule
