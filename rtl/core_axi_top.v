`timescale 1ns / 1ps

`include "core_params.vh"

module core_axi_top #(
    parameter XLEN = `RV_XLEN
) (
    input                        clk,
    input                        rst_n,
    input                        ext_irq_i,
    input                        timer_irq_i,
    input                        soft_irq_i,
    input  [63:0]                time_i,

    output                       imem_axi_awvalid_o,
    input                        imem_axi_awready_i,
    output [XLEN-1:0]            imem_axi_awaddr_o,
    output [7:0]                 imem_axi_awlen_o,
    output [2:0]                 imem_axi_awsize_o,
    output [1:0]                 imem_axi_awburst_o,
    output                       imem_axi_wvalid_o,
    input                        imem_axi_wready_i,
    output [XLEN-1:0]            imem_axi_wdata_o,
    output [3:0]                 imem_axi_wstrb_o,
    output                       imem_axi_wlast_o,
    input                        imem_axi_bvalid_i,
    output                       imem_axi_bready_o,
    input  [1:0]                 imem_axi_bresp_i,
    output                       imem_axi_arvalid_o,
    input                        imem_axi_arready_i,
    output [XLEN-1:0]            imem_axi_araddr_o,
    output [7:0]                 imem_axi_arlen_o,
    output [2:0]                 imem_axi_arsize_o,
    output [1:0]                 imem_axi_arburst_o,
    input                        imem_axi_rvalid_i,
    output                       imem_axi_rready_o,
    input  [XLEN-1:0]            imem_axi_rdata_i,
    input  [1:0]                 imem_axi_rresp_i,
    input                        imem_axi_rlast_i,

    output                       dmem_axi_awvalid_o,
    input                        dmem_axi_awready_i,
    output [XLEN-1:0]            dmem_axi_awaddr_o,
    output [7:0]                 dmem_axi_awlen_o,
    output [2:0]                 dmem_axi_awsize_o,
    output [1:0]                 dmem_axi_awburst_o,
    output                       dmem_axi_wvalid_o,
    input                        dmem_axi_wready_i,
    output [XLEN-1:0]            dmem_axi_wdata_o,
    output [3:0]                 dmem_axi_wstrb_o,
    output                       dmem_axi_wlast_o,
    input                        dmem_axi_bvalid_i,
    output                       dmem_axi_bready_o,
    input  [1:0]                 dmem_axi_bresp_i,
    output                       dmem_axi_arvalid_o,
    input                        dmem_axi_arready_i,
    output [XLEN-1:0]            dmem_axi_araddr_o,
    output [7:0]                 dmem_axi_arlen_o,
    output [2:0]                 dmem_axi_arsize_o,
    output [1:0]                 dmem_axi_arburst_o,
    input                        dmem_axi_rvalid_i,
    output                       dmem_axi_rready_o,
    input  [XLEN-1:0]            dmem_axi_rdata_i,
    input  [1:0]                 dmem_axi_rresp_i,
    input                        dmem_axi_rlast_i,

    output                       commit_valid_o,
    output [XLEN-1:0]            commit_pc_o,
    output [XLEN-1:0]            commit_instr_o,
    output                       commit_rd_we_o,
    output [`RV_GPR_ADDR_W-1:0]  commit_rd_idx_o,
    output [XLEN-1:0]            commit_rd_data_o,
    output                       trap_taken_o,
    output [XLEN-1:0]            trap_mcause_o
);

wire                core_imem_req_w;
wire [XLEN-1:0]     core_imem_addr_w;
wire                core_imem_ready_w;
wire [XLEN-1:0]     core_imem_rdata_w;
wire                core_imem_err_w;

wire                core_dmem_req_w;
wire                core_dmem_wen_w;
wire [XLEN-1:0]     core_dmem_addr_w;
wire [XLEN-1:0]     core_dmem_wdata_w;
wire [3:0]          core_dmem_wmask_w;
wire                core_dmem_ready_w;
wire [XLEN-1:0]     core_dmem_rdata_w;
wire                core_dmem_err_w;

core_top u_core (
    .clk             (clk),
    .rst_n           (rst_n),
    .ext_irq_i       (ext_irq_i),
    .timer_irq_i     (timer_irq_i),
    .soft_irq_i      (soft_irq_i),
    .time_i          (time_i),
    .imem_req_o      (core_imem_req_w),
    .imem_addr_o     (core_imem_addr_w),
    .imem_ready_i    (core_imem_ready_w),
    .imem_rdata_i    (core_imem_rdata_w),
    .imem_err_i      (core_imem_err_w),
    .dmem_req_o      (core_dmem_req_w),
    .dmem_wen_o      (core_dmem_wen_w),
    .dmem_addr_o     (core_dmem_addr_w),
    .dmem_wdata_o    (core_dmem_wdata_w),
    .dmem_wmask_o    (core_dmem_wmask_w),
    .dmem_ready_i    (core_dmem_ready_w),
    .dmem_rdata_i    (core_dmem_rdata_w),
    .dmem_err_i      (core_dmem_err_w),
    .commit_valid_o  (commit_valid_o),
    .commit_pc_o     (commit_pc_o),
    .commit_instr_o  (commit_instr_o),
    .commit_rd_we_o  (commit_rd_we_o),
    .commit_rd_idx_o (commit_rd_idx_o),
    .commit_rd_data_o(commit_rd_data_o),
    .trap_taken_o    (trap_taken_o),
    .trap_mcause_o   (trap_mcause_o)
);

axi_adapter #(
    .XLEN      (XLEN),
    .READ_ONLY (1'b1)
) u_imem_axi_adapter (
    .clk            (clk),
    .rst_n          (rst_n),
    .local_req_i    (core_imem_req_w),
    .local_wen_i    (1'b0),
    .local_addr_i   (core_imem_addr_w),
    .local_wdata_i  ({XLEN{1'b0}}),
    .local_wmask_i  (4'b0000),
    .local_ready_o  (core_imem_ready_w),
    .local_rdata_o  (core_imem_rdata_w),
    .local_err_o    (core_imem_err_w),
    .axi_awvalid_o  (imem_axi_awvalid_o),
    .axi_awready_i  (imem_axi_awready_i),
    .axi_awaddr_o   (imem_axi_awaddr_o),
    .axi_awlen_o    (imem_axi_awlen_o),
    .axi_awsize_o   (imem_axi_awsize_o),
    .axi_awburst_o  (imem_axi_awburst_o),
    .axi_wvalid_o   (imem_axi_wvalid_o),
    .axi_wready_i   (imem_axi_wready_i),
    .axi_wdata_o    (imem_axi_wdata_o),
    .axi_wstrb_o    (imem_axi_wstrb_o),
    .axi_wlast_o    (imem_axi_wlast_o),
    .axi_bvalid_i   (imem_axi_bvalid_i),
    .axi_bready_o   (imem_axi_bready_o),
    .axi_bresp_i    (imem_axi_bresp_i),
    .axi_arvalid_o  (imem_axi_arvalid_o),
    .axi_arready_i  (imem_axi_arready_i),
    .axi_araddr_o   (imem_axi_araddr_o),
    .axi_arlen_o    (imem_axi_arlen_o),
    .axi_arsize_o   (imem_axi_arsize_o),
    .axi_arburst_o  (imem_axi_arburst_o),
    .axi_rvalid_i   (imem_axi_rvalid_i),
    .axi_rready_o   (imem_axi_rready_o),
    .axi_rdata_i    (imem_axi_rdata_i),
    .axi_rresp_i    (imem_axi_rresp_i),
    .axi_rlast_i    (imem_axi_rlast_i)
);

axi_adapter #(
    .XLEN      (XLEN),
    .READ_ONLY (1'b0)
) u_dmem_axi_adapter (
    .clk            (clk),
    .rst_n          (rst_n),
    .local_req_i    (core_dmem_req_w),
    .local_wen_i    (core_dmem_wen_w),
    .local_addr_i   (core_dmem_addr_w),
    .local_wdata_i  (core_dmem_wdata_w),
    .local_wmask_i  (core_dmem_wmask_w),
    .local_ready_o  (core_dmem_ready_w),
    .local_rdata_o  (core_dmem_rdata_w),
    .local_err_o    (core_dmem_err_w),
    .axi_awvalid_o  (dmem_axi_awvalid_o),
    .axi_awready_i  (dmem_axi_awready_i),
    .axi_awaddr_o   (dmem_axi_awaddr_o),
    .axi_awlen_o    (dmem_axi_awlen_o),
    .axi_awsize_o   (dmem_axi_awsize_o),
    .axi_awburst_o  (dmem_axi_awburst_o),
    .axi_wvalid_o   (dmem_axi_wvalid_o),
    .axi_wready_i   (dmem_axi_wready_i),
    .axi_wdata_o    (dmem_axi_wdata_o),
    .axi_wstrb_o    (dmem_axi_wstrb_o),
    .axi_wlast_o    (dmem_axi_wlast_o),
    .axi_bvalid_i   (dmem_axi_bvalid_i),
    .axi_bready_o   (dmem_axi_bready_o),
    .axi_bresp_i    (dmem_axi_bresp_i),
    .axi_arvalid_o  (dmem_axi_arvalid_o),
    .axi_arready_i  (dmem_axi_arready_i),
    .axi_araddr_o   (dmem_axi_araddr_o),
    .axi_arlen_o    (dmem_axi_arlen_o),
    .axi_arsize_o   (dmem_axi_arsize_o),
    .axi_arburst_o  (dmem_axi_arburst_o),
    .axi_rvalid_i   (dmem_axi_rvalid_i),
    .axi_rready_o   (dmem_axi_rready_o),
    .axi_rdata_i    (dmem_axi_rdata_i),
    .axi_rresp_i    (dmem_axi_rresp_i),
    .axi_rlast_i    (dmem_axi_rlast_i)
);

endmodule
